
#include <string.h>
#include <strings.h>
#include <stdbool.h>
#include <stdio.h>

#include "esp_log.h"
#include "esp_err.h"
#include "sdkconfig.h"

#include "esp_vfs.h"
#include "esp_vfs_fat.h"

#include "cli_config.h"
#include "cli_io.h"

#include "app_cli.h"
#include "main.h"

#define STORAGE_MAX_FILES 2

static const char* TAG = "help-dep";
static bool fatfs_storage_init = false;

static void _setup_fatfs(void);

int port_handler(int argc, const char** argv) {
    if (argc < 2) {
        return CLI_EFEWARG;
    }

    swd_err_t err;
    bool read_cmd = false;
    bool write_cmd = false; 
    uint32_t data;
    swd_dap_port_t port;

    if (strcasecmp(argv[1], "read") == 0) {
        read_cmd = true;
    }
    else if (strcasecmp(argv[1], "write") == 0) {
        write_cmd = true;
    }
    else {
        return CLI_EINVAL;
    }

    if (!swd_dap_port_from_str(argv[2], &port)) {
        cli_printf("Invalid port: %s" NEWLINE, argv[2]);
        return CLI_EINVAL;
    }


    // Make sure write has an additional argument
    if (write_cmd && argc < 3) {
        return CLI_EFEWARG;
    }

    if (read_cmd) {
        err = swd_dap_port_read(&swd_dap, port, &data);
        if (err != SWD_OK) {
            app_swd_perror(err);
            return CLI_EHOSTCOM;
        }
        cli_printf(PRIx32_FMT NEWLINE, data);

        return CLI_OK;
    }
    else if (write_cmd) {        
        char *endptr;
        data = (uint32_t)strtoul(argv[3], &endptr, 0);
        if (*endptr != '\0') {
            cli_printf("Error parsing %s" NEWLINE, argv[2]);
            return CLI_EINVAL;
        }

        err = swd_dap_port_write(&swd_dap, port, data);
        if (err != SWD_OK) {
            app_swd_perror(err);
            return CLI_EHOSTCOM;
        }

        return CLI_OK;
    }

    return CLI_EINCMDSTATE;
}

int help_handler(int argc, const char** argv) {
    char *line;
    FILE* file;
    size_t bufsz = 64;
    int rd_cnt = 0;

    if (!fatfs_storage_init) {
        _setup_fatfs();
    }

    file = fopen("/spiflash/help.txt", "r");
    line = malloc(bufsz * sizeof(char));
    if (file == NULL || line == NULL) {
        return CLI_EINCMDSTATE;
    }

    int c = fgetc(file);
    while ( c != EOF ) {
        line[rd_cnt] = c;
        if (c == '\n') {
            line[rd_cnt] = '\0';
            cli_printf("%s" NEWLINE, line);
            rd_cnt = 0;
            line[0] = '\0';
        } else {
            rd_cnt++;
        }
        
        if (rd_cnt >= bufsz) {
            bufsz *= 2;
            line = realloc(line, bufsz * sizeof(char));
            if (line == NULL) {
                return CLI_EINCMDSTATE;
            }
        }

        c = fgetc(file);
    } 
    // Print any remaining text
    line[rd_cnt] = '\0';
    cli_printf("%s" NEWLINE, line);
    
    free(line);
    fclose(file);

    return CLI_OK;
}


static void _setup_fatfs(void) {
    if (fatfs_storage_init == true) {
        return;
    }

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
    
    fatfs_storage_init = true;
}