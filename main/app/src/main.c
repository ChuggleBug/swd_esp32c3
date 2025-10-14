
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>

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

#define ENABLE_INJECT_DEMO

static const char *TAG = "app-main";

TaskHandle_t cli_main_task;

/* Driver declared in driver implementation file*/

swd_dap_t swd_dap;
swd_host_t swd_host;

#ifdef ENABLE_INJECT_DEMO
// Test inject data labels for subroutine
// Defined in some other linked file
extern uint8_t inject_data[];
extern uint32_t inject_data_size;

static void _basic_rom_dump(void);
static void _basic_sram_inject(void);
#endif // ENABLE_INJECT_DEMO

static void init_fatfs_store(void);
static void subroutine(void);

// This value is mostly used "for fun"
// Declared in swd_driver_impl_idf_gpio.c
extern uint64_t hold_count;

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
#ifdef ENABLE_INJECT_DEMO
    // _basic_sram_inject();
    _basic_rom_dump();
#else
    cli_printf("No subroutine implemented");
#endif // ENABLE_INJECT_DEMO
}

#ifdef ENABLE_INJECT_DEMO
static void _basic_rom_dump(void) {
    hold_count = 0;

    // Read data present in flash reigon
    // In this case, the size of the flash is known (256 KB)
    // Alternatively, the flash can be read until failure, which `rd_cnt` would then report
    swd_err_t err;
    uint32_t blksz = 512;
    uint32_t blkcnt = 512;
    uint32_t rd_cnt = 0;
    uint8_t *rd_data = malloc(blksz);
    if (rd_data == NULL) {
        cli_printf("Failed to alloc read buffer (%s)" NEWLINE, strerror(errno));
        return;
    }

    // Dump a section of data and store it in local fs
    FILE* dump = fopen("/spiflash/dump.hex", "w+");
    if (dump == NULL) {
        cli_printf("Error opening /spiflash/dump.hex" NEWLINE);
        free(rd_data);
        return;
    }

    cli_printf("/spiflash/dump.hex opended" NEWLINE);

    // double prev_percent = 0;
    // double percent = 0;
    for (uint32_t i = 0; i < blkcnt; i++) {
        // Print percent counter
        cli_printf("\r%.2f%% done", (double)i/blkcnt * 100.0);
        
        err = swd_host_memory_read_byte_block(&swd_host, blksz * i, rd_data, blksz, &rd_cnt);
        if (err != SWD_OK) {
            cli_printf("Error occured when reading %" PRIu32 "KB block %" PRIu32 " (%s)" NEWLINE, blksz, i, swd_err_as_str(err));
            free(rd_data);
            fclose(dump);
            return;
        }
        if (rd_cnt != blksz) {
            cli_printf("Read was ok, but not all bytes were read on block %" PRIu32 "(%" PRIu32 " read)" NEWLINE, i, rd_cnt);
            free(rd_data);
            fclose(dump);
            return;
        }
        uint32_t wcnt = fwrite((void*)rd_data, sizeof(uint8_t), rd_cnt, dump);
        if (wcnt != rd_cnt) {
            cli_printf("Error writing block %" PRIu32 " to file" NEWLINE, i);
            free(rd_data);
            fclose(dump);
            return;
        }
    }
    cli_printf(NEWLINE);
    
    cli_printf("Data read and written to /spiflash/dump.hex" NEWLINE);
    cli_printf("Hold count: %" PRIu64 NEWLINE, hold_count);
    free(rd_data);
    fclose(dump);
}

static void _basic_sram_inject(void) {
    // Program is halted first to ensure that no faults can occur
    // This is not really important, but done regardless

    uint32_t start_addr = 0x20000200;
    cli_printf("%s" NEWLINE, swd_err_as_str(
        swd_host_halt_target(&swd_host)
    ));

    cli_printf("%s" NEWLINE, swd_err_as_str(
        swd_host_memory_write_byte_block(&swd_host, start_addr, inject_data, inject_data_size, NULL)
    ));


    cli_printf("%s" NEWLINE, swd_err_as_str(
        swd_host_register_write(&swd_host, REG_DEBUG_RETURN_ADDRESS, start_addr)
    ));

    cli_printf("%s" NEWLINE, swd_err_as_str(
        swd_host_continue_target(&swd_host)
    ));
}
#endif // ENABLE_INJECT_DEMO
