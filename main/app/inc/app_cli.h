
#ifndef __APP_CLI_H
#define __APP_CLI_H

#include <inttypes.h>
#include <stdint.h>

#include "cli_config.h"
#include "cli_types.h"

#include "swd_err.h"

// Convience macro to print uint32_t as hex
#define PRIx32_FMT "0x%08" PRIx32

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
 * Program Flow Management
 * Responsible for chaning the program state of the processor
 */
int break_handler(int argc, const char** argv);
int halt_handler(int argc, const char** argv);
int continue_handler(int argc, const char** argv);
int step_handler(int argc, const char** argv);
int status_handler(int argc, const char** argv);

#endif // __APP_CLI_H