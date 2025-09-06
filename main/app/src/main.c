
#include <stdio.h>

#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "sdkconfig.h"

#include "esp_vfs.h"
#include "esp_vfs_fat.h"

#include "swd_dap.h"
#include "swd_host.h"

#include "cli_loop.h"
#include "cli_io.h"

#include "main.h"

#define STORAGE_MAX_FILES 2

static const char *TAG = "app-main";

TaskHandle_t cli_main_task;

/* Driver declared in driver implementation file*/

swd_dap_t swd_dap;
swd_host_t swd_host;

// Test inject data labels for subroutine
extern uint8_t tiva_data[];
extern uint32_t tiva_data_size;

static void init_fatfs_store(void);
static void subroutine(void);

void app_main() {
    BaseType_t ret;
    cli_main_task = xTaskGetCurrentTaskHandle();

    ESP_LOGI(TAG, "Initializing Dependencies");

    ESP_LOGI(TAG, "Waiting on serial communication to be established");
    ret = xTaskCreate(cli_impl_init_task, "CLI Impl Init Task", 4096, NULL, 5, NULL);
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to init cli implementations: %d", ret);
        return;
    }

    // Initialize File System
    init_fatfs_store();

    // Wait for value to init to be set
    ulTaskNotifyTake(pdPASS, portMAX_DELAY);

    ESP_LOGI(TAG, "Setting up SWD");

    swd_dap_init(&swd_dap);
    swd_dap_set_driver(&swd_dap, &swd_driver);
    swd_host_init(&swd_host);
    swd_host_set_dap(&swd_host, &swd_dap);
    swd_host_start(&swd_host);
    
    while (1) {
        ESP_LOGI(TAG, "Enter CLI Loop");
        cli_loop();
        ESP_LOGI(TAG, "Running Predefined Subroutine");
        subroutine();
    }
}

static void init_fatfs_store(void) {
    ESP_LOGI(TAG, "Setting up fatfs storage");

    ESP_LOGI(TAG, "Mounting FAT filesystem");

    const esp_vfs_fat_mount_config_t mount_config = {
            .max_files = STORAGE_MAX_FILES,
            .format_if_mount_failed = false,
            .allocation_unit_size = CONFIG_WL_SECTOR_SIZE,
            .use_one_fat = false,
    };

    wl_handle_t wl_handle = WL_INVALID_HANDLE;

    ESP_ERROR_CHECK(esp_vfs_fat_spiflash_mount_rw_wl("/spiflash", "storage", &mount_config, &wl_handle));
}

void subroutine() {
    uint32_t start_addr = 0x20000200;
    cli_printf("%s" NEWLINE, swd_err_as_str(swd_host_memory_write_byte_block(&swd_host, start_addr, tiva_data, tiva_data_size)));
    cli_printf("%s" NEWLINE, swd_err_as_str(swd_host_halt_target(&swd_host)));
    cli_printf("%s" NEWLINE, swd_err_as_str(swd_host_register_write(&swd_host, REG_DEBUG_RETURN_ADDRESS, start_addr)));
    cli_printf("%s" NEWLINE, swd_err_as_str(swd_host_continue_target(&swd_host)));
}