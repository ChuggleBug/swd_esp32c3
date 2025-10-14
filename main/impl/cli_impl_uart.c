
#include <stdarg.h>
#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "sdkconfig.h"

#include "cli_config.h"

#include "main.h"

static const char *TAG   = "cli-uart";
const char *SHELL_PROMPT = "swd uart $ ";

#define CLI_UART_TXD (GPIO_NUM_43)
#define CLI_UART_RXD (GPIO_NUM_44)
#define CLI_UART_RTS (UART_PIN_NO_CHANGE)
#define CLI_UART_CTS (UART_PIN_NO_CHANGE)

#define CLI_UART_PORT_NUM (UART_NUM_0)
#define CLI_UART_BAUD_RATE (115200)
#define CLI_UART_RX_BUFSZ (1024)
#define CLI_UART_TX_BUFSZ (0)

#define CLI_PRINT_BUFSZ (1024)
char print_buf[CLI_PRINT_BUFSZ];

/* 
 * CLI Setup and IO operations
 */
void cli_impl_init_task(void *arg);
#ifdef CLI_TEXT_INPUT_PACKET
#error "This uart cli io implementation relies on the stream input config to to be set"
#endif // CLI_TEXT_INPUT_PACKET
void cli_printf(const char *fmt, ...);
char cli_read_char(void);
bool cli_read_ready(void);


void cli_impl_init_task(void *arg) {
    /* Configure parameters of an UART driver,
     * communication pins and install the driver */
    uart_config_t uart_config = {
        .baud_rate  = CLI_UART_BAUD_RATE,
        .data_bits  = UART_DATA_8_BITS,
        .parity     = UART_PARITY_DISABLE,
        .stop_bits  = UART_STOP_BITS_1,
        .flow_ctrl  = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    int intr_alloc_flags = 0;

    ESP_ERROR_CHECK(uart_driver_install(CLI_UART_PORT_NUM, CLI_UART_RX_BUFSZ, CLI_UART_TX_BUFSZ, 0,
                                        NULL, intr_alloc_flags));
    ESP_ERROR_CHECK(uart_param_config(CLI_UART_PORT_NUM, &uart_config));
    ESP_ERROR_CHECK(
        uart_set_pin(CLI_UART_PORT_NUM, CLI_UART_TXD, CLI_UART_RXD, CLI_UART_RTS, CLI_UART_CTS));

    ESP_LOGI(TAG, "Uart installed");

    xTaskNotifyGive(cli_main_task);
    vTaskDelete(NULL);
}

void cli_printf(const char *fmt, ...) {
    int len;
    va_list arg;
    va_start(arg, fmt);
    len = vsnprintf(print_buf, CLI_PRINT_BUFSZ, fmt, arg);
    uart_write_bytes(CLI_UART_PORT_NUM, print_buf, len);
    va_end(arg);
}

#ifdef CLI_TEXT_INPUT_STREAM
char cli_read_char(void) {
    // Data should be present
    char c;
    if (uart_read_bytes(CLI_UART_PORT_NUM, &c, 1, 0) < 1) {
        ESP_LOGW(TAG, "Intended to read bytes from a buffer which should not be empty");
        return '\0';
    }
    printf("%c", c);
    fflush(stdout);
    return c;
}
#endif // CLI_TEXT_INPUT_STREAM

bool cli_read_ready() {
    size_t len;
    ESP_ERROR_CHECK(uart_get_buffered_data_len(CLI_UART_PORT_NUM, &len));
    // Prevent timeout
    if (len == 0) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    return (len != 0);
}