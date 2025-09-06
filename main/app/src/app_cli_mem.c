
#include <string.h>
#include <strings.h>
#include <stdbool.h>

#include "cli_config.h"
#include "cli_io.h"

#include "app_cli.h"
#include "main.h"

int memory_handler(int argc, const char** argv) {
    swd_err_t err;

    int32_t cnt = 1;
    uint32_t baseaddr = 0x0UL;

    // Current arg index to parse
    int argi = 0;
    char *endptr = NULL;
    const char **wdata_start = NULL;
        
    bool do_read = false;
    bool do_write = false;
    bool word_fmt = true;

    // All commands need at least three arguments
    if (argc < 3) {
        return CLI_EFEWARG;
    }

    // Required Argument: Read or Write
    // Fails if not specified
    if (strcasecmp(argv[1], "read") == 0) {
        do_read = true;
    } else if (strcasecmp(argv[1], "write") == 0) {
        do_write = true;
    } else {
        return CLI_EINVAL;
    }

    // argv[0] and argv[1] are parsed
    // current value to parse is argv[2]
    argi = 2;

    // Optional Argument: cnt
    // Defaults to 1 if argv[2] is not able to be parsed
    cnt = (int32_t)strtol(argv[argi], &endptr, 0);
    if (*endptr == '\0') {
        if (cnt < 1) {
            return CLI_EINVAL;
        }
        argi++;
    } else {
        cnt = 1;
    }

    // Optional Argument: format
    // Can either be argv[2] or argv[3] based on
    // the previous 'cnt' argument
    // Defaults to "word" if not provided
    if (argi < argc) {
        if (strcasecmp(argv[argi], "word") == 0) {
            word_fmt = true;
            argi++;
        } else if (strcasecmp(argv[argi], "byte") == 0) {
            word_fmt = false;
            argi++;
        }
    } else {
        return CLI_EFEWARG;
    }

    // Required Argument: baseaddr
    // Number representing the starting address
    // of the read or write operation
    // Can be either arg[2], argv[3], or arg[4] based on
    // the previous two arguments
    if (argi >= argc) {
        return CLI_EFEWARG;
    }

    baseaddr = (uint32_t)strtoul(argv[argi], &endptr, 0);
    if (*endptr != '\0') {
        cli_printf("Error parsing %s" NEWLINE, argv[argi]);
        return CLI_EINVAL;
    }
    argi++;

    if (do_write) {
        if (cnt > argc - argi) {
            cli_printf("cnt was %" PRIi32 ", but only %d values were provided. Reduing cnt" NEWLINE, cnt, argc - argi);
            cnt = argc - argi;
        }
        wdata_start = &argv[argi];
    }

    if (do_read) {
        if (word_fmt) {
            uint32_t *rdata_buf = malloc(cnt * sizeof(uint32_t));
            err = swd_host_memory_read_word_block(&swd_host, baseaddr, rdata_buf, cnt);
            if (err != SWD_OK) {
                free(rdata_buf);
                app_swd_perror(err);
                return CLI_EHOSTCOM;
            }

            for (uint32_t i = 0; i < cnt; i++) {
                cli_printf(PRIx32_FMT " ", rdata_buf[i]);
            }
            cli_printf(NEWLINE);

            free(rdata_buf);
            return CLI_OK;
        } else {
            if (cnt < 4) {
                cli_printf("Byte reads under 4 are not allowed");
                return CLI_EINVAL;
            }

            uint8_t *rdata_buf = malloc(cnt * sizeof(uint8_t));
            err = swd_host_memory_read_byte_block(&swd_host, baseaddr, rdata_buf, cnt);
            if (err != SWD_OK) {
                app_swd_perror(err);
                free(rdata_buf);
                return CLI_EHOSTCOM;
            }

            for (uint32_t i = 0; i < cnt; i++) {
                cli_printf(PRIx8_FMT " ", rdata_buf[i]);
            }
            cli_printf(NEWLINE);

            free(rdata_buf);
            return CLI_OK;
        }
    }
    else if (do_write) {
        // Dont bother allocating if writing under 4 bytes
        if (!word_fmt && cnt < 4) {
            cli_printf("Byte writes under 4 are not allowed");
            return CLI_EINVAL;
        }

        // Parse arguments and place into buffer
        void* wdata_buf = malloc(cnt * (word_fmt ? sizeof(uint32_t) : sizeof(uint8_t)));
        for (uint32_t i = 0; i < cnt; i++) {
            if (word_fmt) {
                ((uint32_t *)wdata_buf)[i] = (uint32_t)strtoul(wdata_start[i], &endptr, 0);
            } else {
                ((uint8_t *)wdata_buf)[i] = (uint8_t)strtoul(wdata_start[i], &endptr, 0);
            }
            if (*endptr != '\0') {
                cli_printf("Error parsing %s (index %" PRIi32 ")"  NEWLINE, wdata_start[i], i);
            }
        }


        if (word_fmt) {
            err = swd_host_memory_write_word_block(&swd_host, baseaddr, (uint32_t *)wdata_buf, cnt);
            if (err != SWD_OK) {
                app_swd_perror(err);
                free(wdata_buf);
                return CLI_EHOSTCOM;
            }
            
            free(wdata_buf);
            return CLI_OK;
        } else {
            // cnt > 4
            err = swd_host_memory_write_byte_block(&swd_host, baseaddr, (uint8_t *)wdata_buf, cnt);
            if (err != SWD_OK) {
                app_swd_perror(err);
                free(wdata_buf);
                return CLI_EHOSTCOM;
            }
            
            free(wdata_buf);
            return CLI_OK;
        }
    }
    

    return CLI_EINCMDSTATE;
}


int register_handler(int argc, const char** argv) {
    if (argc < 2) {
        return CLI_EFEWARG;
    }

    swd_err_t err;
    bool read_cmd = false;
    bool write_cmd = false; 
    uint32_t data;
    swd_target_register_t reg;

    if (strcasecmp(argv[1], "read") == 0) {
        read_cmd = true;
    }
    else if (strcasecmp(argv[1], "write") == 0) {
        write_cmd = true;
    }
    else {
        return CLI_EINVAL;
    }

    if (!swd_target_register_from_str(argv[2], &reg)) {
        cli_printf("Invalid register: %s" NEWLINE, argv[2]);
        return CLI_EINVAL;
    }


    // Make sure write has an additional argument
    if (write_cmd && argc < 3) {
        return CLI_EFEWARG;
    }

    if (read_cmd) {
        err = swd_host_register_read(&swd_host, reg, &data);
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

        err = swd_host_register_write(&swd_host, reg, data);
        if (err != SWD_OK) {
            app_swd_perror(err);
            return CLI_EHOSTCOM;
        }

        return CLI_OK;
    }

    return CLI_EINCMDSTATE;
}