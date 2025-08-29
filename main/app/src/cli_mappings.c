
#include <stddef.h>

#include "cli.h"

// #include "flow_handlers.h"
// #include "data_handlers.h"
// #include "info_handlers.h"

static int test_handler(int argc, const char **argv) {
    const char *arg;
    char c;
    for (int i = 0; i < argc; i++) {
        arg = argv[i];
        cli_printf("%d -> |%s|\n  |-> ", i, arg);
        while ( (c = *(arg++)) != '\0') {
            cli_printf("0x%02x, ", c);
        } 
        cli_printf("\b\b \n");
    }
    return 0;
}

const cmd_elem_t command_mapping[] = {
//     // Control Flow
//     {"break", "b", break_handler},
//     {"reset", NULL, reset_handler},
//     {"halt", "h", halt_handler},
//     {"continue", "c", continue_handler},
//     {"step", "s", step_handler},
//     {"next", "n", step_handler}, // Same as step 
//     {"status", "stat", status_handler},
//     // Data Management
//     {"memory", "mem", memory_handler},
//     {"register", "reg", register_handler},
//     // Information
//     {"information", "info", information_handler}, // TODO: Not done
//     {"port", NULL, port_handler},  // TODO: Not done
//     {"help", NULL, help_handler}, // TODO: Not done
    // {"host", NULL, host_handler}, 
    {"test", NULL, test_handler},
};

const int command_mapping_size = sizeof(command_mapping) / sizeof(cmd_elem_t);