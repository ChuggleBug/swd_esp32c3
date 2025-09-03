
#include <string.h>
#include <stdbool.h>

#include "cli_config.h"
#include "cli_io.h"

#include "app_cli.h"
#include "main.h"


int break_handler(int argc, const char** argv) {
    swd_err_t err;

    // Check if host is started
    if (swd_host.is_stopped) {
        app_swd_perror(SWD_HOST_NOT_STARTED);
        return CLI_EHOSTSTATE;
    }

    bool list_cmd = false;
    bool clear_cmd = false;
    bool add_cmd = false;
    bool delete_cmd = false;

    if (argc < 2) {
        return CLI_EFEWARG;
    }

    // Get which subcommand
    if (strcasecmp(argv[1], "list") == 0) {
        list_cmd = true;
    }
    else if (strcasecmp(argv[1], "clear") == 0) {
        clear_cmd = true;
    }
    else if (strcasecmp(argv[1], "add") == 0) {
        add_cmd = true;
    }
    else if (strcasecmp(argv[1], "delete") == 0) {
        delete_cmd = true;
    }
    else {
        return CLI_EINVAL;
    }

    // Make sure add and delete have an additional argument
    if ((add_cmd || delete_cmd) && argc < 3) {
        return CLI_EFEWARG;
    }


    if (list_cmd) {
        uint32_t bkpt_cnt = 0;
        uint32_t rd_bkpts = 0; 
        err = swd_host_get_breakpoint_count(&swd_host, &bkpt_cnt);
        if (err == SWD_HOST_NOT_STARTED) {
            app_swd_perror(SWD_HOST_NOT_STARTED);
            return CLI_EHOSTSTATE;
        }
        else if (err != SWD_OK) {
            app_swd_perror(err);
            return CLI_EHOSTCOM;
        }
        uint32_t bkpts_buf[bkpt_cnt];
        err = swd_host_get_breakpoints(&swd_host, bkpts_buf, bkpt_cnt, &rd_bkpts);
        if (err == SWD_HOST_NOT_STARTED) {
            app_swd_perror(SWD_HOST_NOT_STARTED);
            return CLI_EHOSTSTATE;
        }
        else if (err != SWD_OK) {
            app_swd_perror(err);
            return CLI_EHOSTCOM;
        }
        if (rd_bkpts > 0) {
            cli_printf("Read %" PRIi32 " breakpoint(s): " NEWLINE, rd_bkpts);
            for (uint32_t i = 0; i < rd_bkpts; i++) {
                cli_printf("[%" PRIi32 "] -> " PRIx32_FMT NEWLINE, i, bkpts_buf[i]);
            }   
        } else {
            cli_printf("No breakpoints stored" NEWLINE);    
        }
        return CLI_OK;
    }
    else if (clear_cmd) {
        cli_printf("Clearing breakpoints" NEWLINE);
        err = swd_host_clear_breakpoints(&swd_host);
        if (err == SWD_HOST_NOT_STARTED) {
            app_swd_perror(SWD_HOST_NOT_STARTED);
            return CLI_EHOSTSTATE;
        }
        else if (err != SWD_OK) {
            cli_printf("Failed to clear breakpoints" NEWLINE);
            app_swd_perror(err);
            return CLI_EHOSTCOM;
        }
        return CLI_OK;
    }  
    else if (add_cmd) {
        uint32_t bkpt_addr;
        bkpt_addr = strtoul(argv[2], NULL, 16);
        
        cli_printf("Adding " PRIx32_FMT NEWLINE, bkpt_addr);
        err = swd_host_add_breakpoint(&swd_host, bkpt_addr);
        if (err == SWD_HOST_NOT_STARTED) {
            app_swd_perror(SWD_HOST_NOT_STARTED);
            return CLI_EHOSTSTATE;
        }
        else if (err != SWD_OK) {
            cli_printf("Failed to add breakpoint" NEWLINE);
            app_swd_perror(err);
            return CLI_EHOSTCOM;
        }
        return CLI_OK;
    } 
    else if (delete_cmd) {
        uint32_t bkpt_addr;
        bkpt_addr = strtoul(argv[2], NULL, 16);
        
        cli_printf("Deleting " PRIx32_FMT NEWLINE, bkpt_addr);
        err = swd_host_remove_breakpoint(&swd_host, bkpt_addr);
        if (err == SWD_HOST_NOT_STARTED) {
            app_swd_perror(SWD_HOST_NOT_STARTED);
            return CLI_EHOSTSTATE;
        }
        else if (err != SWD_OK) {
            cli_printf("Failed to delete breakpoint" NEWLINE);
            app_swd_perror(err);
            return CLI_EHOSTCOM;
        }
        return CLI_OK;
    }
    
    return CLI_EINCMDSTATE;
}

int halt_handler(int argc, const char** argv) {
    swd_err_t err;
    uint32_t pc;

    err = swd_host_halt_target(&swd_host);
    if (err == SWD_HOST_NOT_STARTED) {
        app_swd_perror(SWD_HOST_NOT_STARTED);
        return CLI_EHOSTSTATE;
    }
    else if (err != SWD_OK) {
        app_swd_perror(err);
        return CLI_EHOSTCOM;
    }

    cli_printf("Target Halted" NEWLINE);
    // Fetch current pc
    // It is ok if this fails
    err = swd_host_register_read(&swd_host, REG_DEBUG_RETURN_ADDRESS, &pc);
    if (err == SWD_OK) {
        cli_printf("Next instruction = " PRIx32_FMT NEWLINE, pc);
    } else {
        cli_printf("Target Stepped but could not fext instruction address (%s)" NEWLINE, swd_err_as_str(err));
    }

    return CLI_OK;
}

int continue_handler(int argc, const char** argv) {
    swd_err_t err;

    err = swd_host_continue_target(&swd_host);
    if (err == SWD_HOST_NOT_STARTED) {
        app_swd_perror(SWD_HOST_NOT_STARTED);
        return CLI_EHOSTSTATE;
    }
    else if (err != SWD_OK) {
        app_swd_perror(err);
        return CLI_EHOSTCOM;
    }

    return CLI_OK;
}

int step_handler(int argc, const char** argv) {
    swd_err_t err;
    uint32_t pc;


    err = swd_host_step_target(&swd_host);
    if (err == SWD_HOST_NOT_STARTED) {
        app_swd_perror(SWD_HOST_NOT_STARTED);
        return CLI_EHOSTSTATE;
    }
    else if (err != SWD_OK) {
        app_swd_perror(err);
        return CLI_EHOSTCOM;
    }

    // Try to read pc
    err = swd_host_register_read(&swd_host, REG_DEBUG_RETURN_ADDRESS, &pc);
    if (err == SWD_OK) {
        cli_printf("Next instruction = " PRIx32_FMT NEWLINE, pc);
    } else {
        cli_printf("Target Stepped but could not fext instruction address (%s)" NEWLINE, swd_err_as_str(err));
    }

    return CLI_OK;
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
