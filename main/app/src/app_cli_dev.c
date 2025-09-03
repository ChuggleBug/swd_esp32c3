
#include <string.h>
#include <strings.h>
#include <stdbool.h>

#include "cli_config.h"
#include "cli_io.h"

#include "app_cli.h"
#include "main.h"

int host_handler(int argc, const char** argv) {
    swd_err_t err;

    bool start_cmd = false;
    bool stop_cmd = false;

    if (argc < 2) {
        return CLI_EFEWARG;
    }

    if (strcasecmp(argv[1], "start") == 0) {
        start_cmd = true;
    }
    else if (strcasecmp(argv[1], "stop") == 0) {
        stop_cmd = true;
    } 
    else {
        return CLI_EINVAL;
    }

    if (start_cmd) {
        err = swd_host_start(&swd_host);
        if (err != SWD_OK) {
            cli_printf("Host failed to start" NEWLINE);
            app_swd_perror(err);
            return CLI_EHOSTCOM;
        }
        
        return CLI_OK;
    }
    else if (stop_cmd) {
        err = swd_host_stop(&swd_host);
        if (err != SWD_OK) {
            cli_printf("Host failed to stop" NEWLINE);
            app_swd_perror(err);
            return CLI_EHOSTCOM;
        }

        return CLI_OK;
    }

    return CLI_EINCMDSTATE;
}
int target_handler(int argc, const char** argv) {
    swd_err_t err;
    uint32_t pc;

    bool start_cmd = false;
    bool stop_cmd = false;
    bool reset_cmd = false;

    if (argc < 2) {
        return CLI_EFEWARG;
    }

    if (strcasecmp(argv[1], "start") == 0) {
        start_cmd = true;
    }
    else if (strcasecmp(argv[1], "stop") == 0) {
        stop_cmd = true;
    } 
    else if (strcasecmp(argv[1], "reset") == 0) {
        reset_cmd = true;
    } 
    else {
        return CLI_EINVAL;
    }

    if (start_cmd) {
        err = swd_dap_start(&swd_dap);
        if (err != SWD_OK) {
            cli_printf("Target DAP failed to start" NEWLINE);
            app_swd_perror(err);
            return CLI_EHOSTCOM;
        }

        return CLI_OK;
    }
    else if (stop_cmd) {
        err = swd_dap_stop(&swd_dap);
        if (err != SWD_OK) {
            cli_printf("Target DAP failed to stop" NEWLINE);
            app_swd_perror(err);
            return CLI_EHOSTCOM;
        }

        return CLI_OK;
    }
    else if (reset_cmd) {
        // Additional argument "catch" was given
        if ( argc >= 3 && (strcasecmp(argv[2], "catch") == 0) ) {
            err = swd_host_halt_reset_target(&swd_host);
            if (err != SWD_OK) {
                cli_printf("Failed to reset target" NEWLINE);
                app_swd_perror(err);
                return CLI_EHOSTCOM;
            }
            err = swd_host_register_read(&swd_host, REG_DEBUG_RETURN_ADDRESS, &pc);
            if (err == SWD_OK) {
                cli_printf("Next instruction = " PRIx32_FMT NEWLINE, pc);
            } else {
                cli_printf("Target reset but could not fext instruction address (%s)" NEWLINE, swd_err_as_str(err));
            }
        } else {
            err = swd_host_reset_target(&swd_host);
            if (err != SWD_OK) {
                cli_printf("Failed to reset target" NEWLINE);
                app_swd_perror(err);
                return CLI_EHOSTCOM;
            }
        }

        return CLI_OK;
    }

    return CLI_EINCMDSTATE;
}

int status_handler(int argc, const char** argv) {
    swd_err_t err;
    uint32_t rdata;
    char* str;
    bool is_halted;
    char fmt_buf[11];

    cli_printf("####### Status Report #######" NEWLINE);

    // Constants
    cli_printf("Host state:     %s" NEWLINE, swd_host.is_stopped ? "Stopped" : "Started");
    cli_printf("DAP state:      %s" NEWLINE, swd_dap.is_stopped ? "Stopped" : "Started");
    
    // Constants which require port reading
    err = swd_dap_port_read(&swd_dap, DP_IDCODE, &rdata);
    if (err != SWD_OK) {
        str = "Uknown";
    } else {
        snprintf(fmt_buf, 11, PRIx32_FMT, rdata);
        str = fmt_buf;
    }
    cli_printf("DP IDCOE:       %s" NEWLINE, str);
    
    err = swd_dap_port_read(&swd_dap, AP_IDR, &rdata);
    if (err != SWD_OK) {
        str = "Uknown";
    } else {
        snprintf(fmt_buf, 11, PRIx32_FMT, rdata);
        str = fmt_buf;
    }
    cli_printf("AP IDR:         %s" NEWLINE, str);
    
    err = swd_host_get_breakpoint_count(&swd_host, &rdata);
    if (err != SWD_OK) {
        str = "Uknown";
    } else {
        snprintf(fmt_buf, 11, "%" PRIi32, rdata);
        str = fmt_buf;
    }
    cli_printf("Number of HW breakpoints: %s" NEWLINE, str);

    // Mutable values
    err = swd_host_is_target_halted(&swd_host, &is_halted);
    if (err != SWD_OK) {
        str = "Unknown";
    } else {
        str = is_halted ? "Halted" : "Running";
    }
    cli_printf("Target state:   %s" NEWLINE, str);

    return CLI_OK;
}