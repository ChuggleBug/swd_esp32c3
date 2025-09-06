
#include <errno.h>

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "esp_err.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include "sdkconfig.h"

#include "arch/cc.h"
#include "lwip/sockets.h"
#include "sys/poll.h"

#include "cli_config.h"
#include "cli_io.h"
#include "main.h"

static const char *TAG   = "cli_impl";
const char *SHELL_PROMPT = "swd tcp $ ";

/* Define Guard */
#if (!defined(CLI_TEXT_INPUT_STREAM) && !defined(CLI_TEXT_INPUT_PACKET)) || \
    (defined(CLI_TEXT_INPUT_STREAM) && defined(CLI_TEXT_INPUT_PACKET))
#error "One of the two CLI_TEXT_INPUT_* options needs to be selected"
#endif

/* WIFI Network Defines */
#define CLI_WIFI_SSID CONFIG_WIFI_SSID
#define CLI_WIFI_PASSWORD CONFIG_WIFI_PASSWORD
#define WIFI_RETRY_COUNT 5
#define WIFI_AUTHMODE WIFI_AUTH_WPA2_PSK
#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT BIT1

/* Socket communication Defines */
#define PORT_NUMBER 2001
#ifdef CLI_TEXT_INPUT_STREAM
#define READ_BUFSZ 1
#endif // CLI_TEXT_INPUT_STREAM
#ifdef CLI_TEXT_INPUT_PACKET
#define READ_BUFSZ CMD_STR_BUFZ
#endif // CLI_TEXT_INPUT_PACKET
char rd_buf[READ_BUFSZ];

/* WIFI Network Private Variables */
static int wifi_retry_count = 0;
static int server_fd        = -1;
static int client_fd        = -1;
static esp_netif_t *netif   = NULL;
static esp_event_handler_instance_t ip_event_handler;
static esp_event_handler_instance_t wifi_event_handler;
static EventGroupHandle_t s_wifi_event_group = NULL;

/*
 * CLI IO Implementations
 * Can either use stream or packet based communication
 */
void cli_printf(const char *fmt, ...);
#ifdef CLI_TEXT_INPUT_PACKET
const char *cli_read_str(void);
#endif // CLI_TEXT_INPUT_PACKET
#ifdef CLI_TEXT_INPUT_STREAM
char cli_read_char(void);
#endif // CLI_TEXT_INPUT_STREAM
bool cli_read_ready(void);

/* LED utilities */
extern void app_led_init();
extern void app_led_set();
extern void app_led_reset();

/* String utilities */
char *str_prettify(const char* str);

/* Network Management */
TaskHandle_t listen_task = NULL;
void cli_impl_init_task(void *args);
static void network_listener_task(void *args);
static void ip_event_cb(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data);
static void wifi_event_cb(void *arg, esp_event_base_t event_base, int32_t event_id,
                          void *event_data);

void cli_printf(const char *fmt, ...) {
    va_list arg;
    va_start(arg, fmt);
    vdprintf(client_fd, fmt, arg);
    va_end(arg);
}

#ifdef CLI_TEXT_INPUT_PACKET
const char *cli_read_str(void) {
    return rd_buf;
}

bool cli_read_ready(void) {
    struct pollfd pfd;
    ssize_t rd_cnt;
    char* pretty_buf;

    while (1) {
        memset(&pfd, 0, sizeof(pfd));
        pfd.fd     = client_fd;
        pfd.events = POLLIN;

        if (poll(&pfd, 1, -1) == -1) {
            ESP_LOGE(TAG, "Error polling client fd: %s", strerror(errno));
            return false;
        }

        // Handle disconnect/error
        if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) {
            ESP_LOGW(TAG, "Client disconnected. Waiting for new connection...");
            close(client_fd);
            client_fd = -1;

            app_led_set();
            xTaskNotifyGive(listen_task);
            ulTaskNotifyTake(pdPASS, portMAX_DELAY); // wait for accept task
            cli_printf("%s", SHELL_PROMPT);
            ESP_LOGI(TAG, "New client connected, resuming poll...");
            continue;
        }

        // Data ready
        if (pfd.revents & POLLIN) {
            rd_cnt = read(client_fd, rd_buf, READ_BUFSZ - 1);
            if (rd_cnt <= 0) {
                ESP_LOGW(TAG, "Read failed or connection closed");
                close(client_fd);
                client_fd = -1;

                app_led_set();
                xTaskNotifyGive(listen_task);
                ulTaskNotifyTake(pdPASS, portMAX_DELAY);
                continue;
            }

            rd_buf[rd_cnt] = '\0';

            pretty_buf = str_prettify(rd_buf);

            ESP_LOGI(TAG, "Data read from client (%d bytes): |%s|", (int)rd_cnt, pretty_buf);
            free(pretty_buf);
            return true;
        }
    }
}
#endif // CLI_TEXT_INPUT_PACKET

#ifdef CLI_TEXT_INPUT_STREAM
char cli_read_char(void) {
    return *rd_buf;
}

bool cli_read_ready(void) {    
    int ret;
    *rd_buf = '\0';

    while (1) {
        ret = read(client_fd, rd_buf, 1);
        if (ret == -1) {
            ESP_LOGI(TAG, "Lost connection to client. Reconnecting...");
            close(client_fd);
            client_fd = -1;
            app_led_set();
            xTaskNotifyGive(listen_task);
            ulTaskNotifyTake(pdPASS, portMAX_DELAY);
            continue;
        }
        // Read was successful
        break;
    }
    return true;
}
#endif // CLI_TEXT_INPUT_STREAM

char *str_prettify(const char* str) {
    uint32_t bufsz = 0;
    uint32_t len = strlen(str);
    for (size_t i = 0; i < len; i++) {
        bufsz += (isspace((int)str[i]) && str[i] != ' ') ? 2 : 1;
    }

    char *pretty_buf = (char *)malloc((bufsz + 1) * sizeof(char));
    pretty_buf[0]    = '\0';
    char esc_buf[3]; // Escape characters
    esc_buf[0] = '\\';
    esc_buf[2] = '\0';
    char cpy_buf[2]; // Regular characters
    cpy_buf[1] = '\0';
    for (size_t i = 0; i < len; i++) {
        switch (str[i]) {
        case '\n':
            esc_buf[1] = 'n';
            strncat(pretty_buf, esc_buf, bufsz + 1);
            break;
        case '\r':
            esc_buf[1] = 'r';
            strncat(pretty_buf, esc_buf, bufsz + 1);
            break;
        case '\t':
            esc_buf[1] = 't';
            strncat(pretty_buf, esc_buf, bufsz + 1);
            break;
        case '\v':
            esc_buf[1] = 'v';
            strncat(pretty_buf, esc_buf, bufsz + 1);
            break;
        case '\f':
            esc_buf[1] = 'f';
            strncat(pretty_buf, esc_buf, bufsz + 1);
            break;
        default:
            cpy_buf[0] = str[i];
            strncat(pretty_buf, cpy_buf, bufsz + 1);
            break;
        }
    }

    return pretty_buf;
}

void cli_impl_init_task(void *args) {
    /* Setup and dependencies */
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    app_led_init();

    /* Setup network interface */
    s_wifi_event_group = xEventGroupCreate();

    ESP_ERROR_CHECK(esp_wifi_set_default_wifi_sta_handlers());

    netif = esp_netif_create_default_wifi_sta();
    if (netif == NULL) {
        ESP_LOGE(TAG, "Failed to setup netif");
        vTaskDelete(NULL);
    }

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                                        &wifi_event_cb, NULL, &wifi_event_handler));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, ESP_EVENT_ANY_ID, &ip_event_cb,
                                                        NULL, &ip_event_handler));

    /* Connect to network inteface */
    wifi_config_t wifi_config = {
        .sta =
            {
                // this sets the weakest authmode accepted in fast scan mode (default)
                .threshold.authmode = WIFI_AUTHMODE,
            },
    };

    strncpy((char *)wifi_config.sta.ssid, CLI_WIFI_SSID, sizeof(wifi_config.sta.ssid));
    strncpy((char *)wifi_config.sta.password, CLI_WIFI_PASSWORD, sizeof(wifi_config.sta.password));

    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));          // default is WIFI_PS_MIN_MODEM
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM)); // default is WIFI_STORAGE_FLASH

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));

    ESP_LOGI(TAG, "Connecting to Wi-Fi network: %s", wifi_config.sta.ssid);
    ESP_ERROR_CHECK(esp_wifi_start());

    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group, WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
                                           pdFALSE, pdFALSE, portMAX_DELAY);

    if (bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI(TAG, "Connected to Wi-Fi network: %s", wifi_config.sta.ssid);
    } else if (bits & WIFI_FAIL_BIT) {
        ESP_LOGE(TAG, "Failed to connect to Wi-Fi network: %s", wifi_config.sta.ssid);
        vTaskDelete(NULL);
    } else {
        ESP_LOGE(TAG, "Unexpected Wi-Fi error");
        vTaskDelete(NULL);
    }

    ESP_LOGI(TAG, "Setting up listening socket on port %d", PORT_NUMBER);
    xTaskCreate(network_listener_task, "Network Listener Task", 4096, NULL, 5, &listen_task);

    vTaskDelete(NULL);
}

static void network_listener_task(void *args) {
    int opt = 1;
#ifdef CLI_TEXT_INPUT_STREAM
    int flags;
#endif // CLI_TEXT_INPUT_STEAM
    struct sockaddr_in address;
    socklen_t addrlen = sizeof(address);

    // Create a TCP socket fd
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        ESP_LOGE(TAG, "Could not set up a server socket");
        vTaskDelete(NULL);
    }

    // SO_REUSEPORT
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) != 0) {
        ESP_LOGE(TAG, "Could not setup socket options");
        vTaskDelete(NULL);
    }
    address.sin_family      = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port        = htons(PORT_NUMBER);

    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        ESP_LOGE(TAG, "Could not bind socket");
        vTaskDelete(NULL);
    }

    // Only one client at a time
    if (listen(server_fd, 0) < 0) {
        ESP_LOGE(TAG, "Could not listen socket");
        vTaskDelete(NULL);
    }

    ESP_LOGI(TAG, "Waiting for accept...");
    app_led_set();
    while (1) {
        client_fd = accept(server_fd, (struct sockaddr *)&address, &addrlen);
        if (client_fd < 0) {
            ESP_LOGE(TAG, "Could not accept client (%s)", strerror(errno));
            continue;
        }

        // Socket Stream relies on blocking I/O
#ifdef CLI_TEXT_INPUT_STREAM
        // Configure to block on read
        flags = fcntl(client_fd, F_GETFL, 0);
        if (flags == -1){
            ESP_LOGW(TAG, "Issue reading client socket flags (%s)", strerror(errno));
            close(client_fd);
            continue;
        }
        flags &= ~O_NONBLOCK;
        if (fcntl(client_fd, F_SETFL, flags) == -1) {
            ESP_LOGW(TAG, "Issue setting client socket flags (%s)", strerror(errno));
            close(client_fd);
            continue;
        }
#endif // CLI_TEXT_INPUT_STREAM

        app_led_reset();
        ESP_LOGI(TAG, "Client accepted");
        xTaskNotifyGive(cli_main_task);

        ulTaskNotifyTake(pdPASS, portMAX_DELAY);
        ESP_LOGI(TAG, "Waiting for accept...");
    }
}

static void ip_event_cb(void *arg, esp_event_base_t event_base, int32_t event_id,
                        void *event_data) {
    ESP_LOGI(TAG, "Handling IP event, event code 0x%" PRIx32, event_id);
    switch (event_id) {
    case (IP_EVENT_STA_GOT_IP):
        ip_event_got_ip_t *event_ip = (ip_event_got_ip_t *)event_data;
        ESP_LOGI(TAG, "Got IP: " IPSTR, IP2STR(&event_ip->ip_info.ip));
        wifi_retry_count = 0;
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
        break;
    case (IP_EVENT_STA_LOST_IP):
        ESP_LOGI(TAG, "Lost IP");
        break;
    case (IP_EVENT_GOT_IP6):
        ip_event_got_ip6_t *event_ip6 = (ip_event_got_ip6_t *)event_data;
        ESP_LOGI(TAG, "Got IPv6: " IPV6STR, IPV62STR(event_ip6->ip6_info.ip));
        wifi_retry_count = 0;
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
        break;
    default:
        ESP_LOGI(TAG, "IP event not handled");
        break;
    }
}

static void wifi_event_cb(void *arg, esp_event_base_t event_base, int32_t event_id,
                          void *event_data) {
    ESP_LOGI(TAG, "Handling Wi-Fi event, event code 0x%" PRIx32, event_id);

    switch (event_id) {
    case (WIFI_EVENT_WIFI_READY):
        ESP_LOGI(TAG, "Wi-Fi ready");
        break;
    case (WIFI_EVENT_SCAN_DONE):
        ESP_LOGI(TAG, "Wi-Fi scan done");
        break;
    case (WIFI_EVENT_STA_START):
        ESP_LOGI(TAG, "Wi-Fi started, connecting to AP...");
        esp_wifi_connect();
        break;
    case (WIFI_EVENT_STA_STOP):
        ESP_LOGI(TAG, "Wi-Fi stopped");
        break;
    case (WIFI_EVENT_STA_CONNECTED):
        ESP_LOGI(TAG, "Wi-Fi connected");
        break;
    case (WIFI_EVENT_STA_DISCONNECTED):
        ESP_LOGI(TAG, "Wi-Fi disconnected");
        if (wifi_retry_count < WIFI_RETRY_COUNT) {
            ESP_LOGI(TAG, "Retrying to connect to Wi-Fi network...");
            esp_wifi_connect();
            wifi_retry_count++;
        } else {
            ESP_LOGI(TAG, "Failed to connect to Wi-Fi network");
            xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
        }
        break;
    case (WIFI_EVENT_STA_AUTHMODE_CHANGE):
        ESP_LOGI(TAG, "Wi-Fi authmode changed");
        break;
    default:
        ESP_LOGI(TAG, "Wi-Fi event not handled");
        break;
    }
}
