
#include <stddef.h>

#include "cli_config.h"
#include "cli_io.h"

#include "app_cli.h"

#include "swd_err.h"

// Helpful for inspecing bytes
static int test_handler(int argc, const char **argv);

const cmd_elem_t command_table[] = {
    /* Device Operations */
    // {"target ", NULL, reset_handler},
    // {"host", NULL, host_handler}, 
    {"status", "stat", status_handler},
    
    /* Program Flow Management  */
    {"break", "b", break_handler},
    {"halt", "h", halt_handler},
    {"continue", "c", continue_handler},
    {"step", "s", step_handler},
    {"next", "n", step_handler}, // No difference between next and step

    /* Data Management */
    // {"memory", "mem", memory_handler},
    // {"register", "reg", register_handler},

    /* */
    // {"information", "info", information_handler}, // TODO: Not done
    // {"port", NULL, port_handler},  // TODO: Not done
    // {"help", NULL, help_handler}, // TODO: Not done

    /* Testing command */
    {"test", NULL, test_handler},
    {0, 0, 0}
};

const cmd_err_elem_t command_err_table[] = {
    {CLI_EINCMDSTATE, "Invalid command state"},
    {CLI_EFEWARG, "Not enough arguments"},
    {CLI_EINVAL, "Invalid argument"},
    {CLI_EHOSTSTATE, "Host state error"},
    {CLI_EHOSTCOM, "Host communication error"},
    {0, 0}
};

static int test_handler(int argc, const char **argv) {
    const char *arg;
    char c;
    for (int i = 0; i < argc; i++) {
        arg = argv[i];
        cli_printf("%d -> |%s|" NEWLINE "      |-> ", i, arg);
        while ( (c = *(arg++)) != '\0') {
            cli_printf("0x%02x, ", c);
        } 
        cli_printf("\b\b " NEWLINE);
    }
    return 0;
}

void app_swd_perror(swd_err_t err) {
    cli_printf("SWD: %s" NEWLINE, swd_err_as_str(err));
}