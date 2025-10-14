
#include <stdbool.h>
#include <string.h>
#include <strings.h>

#include "cli_config.h"
#include "cli_io.h"

#include "app_cli.h"
#include "main.h"

int memory_handler(int argc, const char **argv) {
    swd_err_t err;
    uint32_t cnt             = 1;     // default count
    uint32_t baseaddr        = 0x0UL; // base address
    uint32_t success_cnt     = 0;
    int argi                 = 1;     // argv[0] is "memory"
    char *endptr             = NULL;
    const char **wdata_start = NULL;

    bool do_read  = false;
    bool do_write = false;
    bool word_fmt = true; // default = word (4 bytes)

    // --- parse subcommand ---
    if (argi >= argc) {
        cli_printf("missing subcommand (read|write)" NEWLINE);
        return CLI_EFEWARG;
    }

    if (strcasecmp(argv[argi], "read") == 0) {
        do_read = true;
    } else if (strcasecmp(argv[argi], "write") == 0) {
        do_write = true;
    } else {
        cli_printf("unknown subcommand: %s" NEWLINE, argv[argi]);
        return CLI_EINVAL;
    }
    argi++;

    // --- baseaddr (always required, first numeric) ---
    if (argi >= argc) {
        cli_printf("missing baseaddr" NEWLINE);
        return CLI_EINVAL;
    }
    baseaddr = (uint32_t)strtoul(argv[argi], &endptr, 0);
    if (*endptr != '\0') {
        cli_printf("invalid baseaddr: %s" NEWLINE, argv[argi]);
        return CLI_EINVAL;
    }
    argi++;

    // --- optional cnt ---
    if (argi < argc) {
        long val = strtol(argv[argi], &endptr, 0);
        if (*endptr == '\0') {
            // Peek ahead: if next token is "word" or "byte", this is cnt
            if ((argi + 1 < argc) &&
                (strcasecmp(argv[argi + 1], "word") == 0 || strcasecmp(argv[argi + 1], "byte") == 0)) {
                cnt = (uint32_t)val;
                argi++;
            } else if (do_read) {
                // For read, numeric before unit must be cnt
                cnt = (uint32_t)val;
                argi++;
            }
            // For write: if next is just data, don't consume as cnt
        }
    }

    // --- optional unit (word|byte) ---
    if (argi < argc) {
        if (strcasecmp(argv[argi], "word") == 0) {
            word_fmt = true;
            argi++;
        } else if (strcasecmp(argv[argi], "byte") == 0) {
            word_fmt = false;
            argi++;
        }
    }

    // --- write data (if applicable) ---
    if (do_write) {
        if (argi >= argc) {
            cli_printf("missing write data" NEWLINE);
            return -1;
        }

        int remaining = argc - argi;
        if (remaining != (int)cnt) {
            cli_printf("write command expects exactly %" PRIu32 " data arguments, got %d" NEWLINE, cnt,
                    remaining);
            return CLI_EINVAL;
        }

        wdata_start = &argv[argi];
    }

    // // --- debug dump ---
    // printf("{read=%c, write=%c, count=%ld, word=%c, byte=%c, base address=0x%08lx}\n",
    //     do_read ? 'T' : 'F',
    //     do_write ? 'T' : 'F',
    //     cnt,
    //     word_fmt ? 'T' : 'F',
    //     !word_fmt ? 'T' : 'F',
    //     baseaddr
    // );
    

    // if (wdata_start) {
    //     printf("write data (%d args):", argc - argi);
    //     for (int i = argi; i < argc; i++) {
    //         printf(" %s", argv[i]);
    //     }
    //     printf("\n");
    // }

    if (do_read) {
        if (word_fmt) {
            uint32_t *rdata_buf = malloc(cnt * sizeof(uint32_t));
            err =
                swd_host_memory_read_word_block(&swd_host, baseaddr, rdata_buf, cnt, &success_cnt);
            if (err != SWD_OK) {
                cli_printf("Was only able to read %" PRIu32 " words" NEWLINE, success_cnt);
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
                cli_printf("Byte reads under 4 are not allowed" NEWLINE);
                return CLI_EINVAL;
            }

            uint8_t *rdata_buf = malloc(cnt * sizeof(uint8_t));
            err =
                swd_host_memory_read_byte_block(&swd_host, baseaddr, rdata_buf, cnt, &success_cnt);
            if (err != SWD_OK) {
                cli_printf("Was only able to read %" PRIu32 " bytes" NEWLINE, success_cnt);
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
    } else if (do_write) {
        // Dont bother allocating if writing under 4 bytes
        if (!word_fmt && cnt < 4) {
            cli_printf("Byte writes under 4 are not allowed" NEWLINE);
            return CLI_EINVAL;
        }

        // Parse arguments and place into buffer
        void *wdata_buf = malloc(cnt * (word_fmt ? sizeof(uint32_t) : sizeof(uint8_t)));
        for (uint32_t i = 0; i < cnt; i++) {
            if (word_fmt) {
                ((uint32_t *)wdata_buf)[i] = (uint32_t)strtoul(wdata_start[i], &endptr, 0);
            } else {
                ((uint8_t *)wdata_buf)[i] = (uint8_t)strtoul(wdata_start[i], &endptr, 0);
            }
            if (*endptr != '\0') {
                cli_printf("Error parsing %s (index %" PRIi32 ")" NEWLINE, wdata_start[i], i);
            }
        }

        if (word_fmt) {
            err = swd_host_memory_write_word_block(&swd_host, baseaddr, (uint32_t *)wdata_buf, cnt,
                                                   &success_cnt);
            if (err != SWD_OK) {
                cli_printf("Was only able to write %" PRIu32 " words" NEWLINE, success_cnt);
                app_swd_perror(err);
                free(wdata_buf);
                return CLI_EHOSTCOM;
            }

            free(wdata_buf);
            return CLI_OK;
        } else {
            // cnt > 4
            err = swd_host_memory_write_byte_block(&swd_host, baseaddr, (uint8_t *)wdata_buf, cnt,
                                                   &success_cnt);
            if (err != SWD_OK) {
                cli_printf("Was only able to write %" PRIu32 " bytes" NEWLINE, success_cnt);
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

int register_handler(int argc, const char **argv) {
    if (argc < 2) {
        return CLI_EFEWARG;
    }

    swd_err_t err;
    bool read_cmd  = false;
    bool write_cmd = false;
    uint32_t data;
    swd_target_register_t reg;

    if (strcasecmp(argv[1], "read") == 0) {
        read_cmd = true;
    } else if (strcasecmp(argv[1], "write") == 0) {
        write_cmd = true;
    } else {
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
    } else if (write_cmd) {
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