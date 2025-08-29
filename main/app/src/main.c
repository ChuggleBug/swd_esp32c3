
#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_log.h"
#include "esp_err.h"
#include "sdkconfig.h"

#include "driver/swd_driver.h"
#include "swd_dap.h"
#include "swd_host.h"

#include "cli_loop.h"

#include "main.h"


static const char* TAG = "app-main";

TaskHandle_t cli_main_task;

swd_driver_t swd_driver;
swd_dap_t swd_dap;
swd_host_t swd_host;


static void subroutine(void);

void app_main() {
    BaseType_t ret;
    cli_main_task = xTaskGetCurrentTaskHandle();

    ESP_LOGI(TAG, "Initializing Dependencies");
    
    
    ESP_LOGI(TAG, "Waiting on serial communication to be established");
    ret = xTaskCreate(cli_impl_init_task, "CLI Impl Init Task", 4096, NULL, 5, NULL);
    if ( ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to init cli implementations: %d", ret);
        return;
    }
    
    // Wait for value to init to be set
    ulTaskNotifyTake(pdPASS, portMAX_DELAY);
    
    while (1) {
        ESP_LOGI(TAG, "Enter CLI Loop");
        cli_loop();
        ESP_LOGI(TAG, "Running Predefined Subroutine");
        subroutine();
    }
}

static void subroutine(void) {
    printf("Hello From Subroutine\n");
}