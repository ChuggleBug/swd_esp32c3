
#ifndef __APP_CLI_H
#define __APP_CLI_H

#include <inttypes.h>
#include <stdint.h>

#include "cli_config.h"
#include "cli_types.h"

#include "swd_err.h"

// Convience macro to print uint32_t as hex
#define PRIx32_FMT "0x%08" PRIx32
#define PRIx8_FMT "0x%02" PRIx8

enum CLI_ERRNO {
    CLI_OK = 0,
    CLI_EINCMDSTATE,
    CLI_EFEWARG,
    CLI_EINVAL,
    CLI_EHOSTSTATE,
    CLI_EHOSTCOM,
};


/*
 * SWD program utilities
 */
void app_swd_perror(swd_err_t err);

/* 
 * Device Management
 * Responsible for managing/inspecting the state of 
 * the target debug hardware and host internal debug structures
 */
int host_handler(int argc, const char** argv);
int target_handler(int argc, const char** argv);
int status_handler(int argc, const char** argv);

/* 
 * Program Flow Management
 * Responsible for changing the state of the target processor
 */
int break_handler(int argc, const char** argv);
int halt_handler(int argc, const char** argv);
int continue_handler(int argc, const char** argv);
int step_handler(int argc, const char** argv);

/*
* Memory management
* Responsible for reading or writing to memory/registers 
*/
int memory_handler(int argc, const char** argv);
int register_handler(int argc, const char** argv);

/* 
 * Other Commands
*/
int port_handler(int argc, const char** argv);
int help_handler(int argc, const char** argv);

#endif // __APP_CLI_H