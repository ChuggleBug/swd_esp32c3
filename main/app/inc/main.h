
#ifndef __MAIN_H
#define __MAIN_H

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "driver/swd_driver.h"
#include "swd_dap.h"
#include "swd_host.h"

/*
 * Single Wire Debug Components
 */
extern swd_driver_t swd_driver;
extern swd_dap_t swd_dap;
extern swd_host_t swd_host;

/*
 * In the event where the CLI task's state needs to be modified, its handle
 * is provided
 */
extern TaskHandle_t cli_main_task;

/*
 * CLI implementation initalization task. Responsible for setting up the
 * required interface
*/
extern void cli_impl_init_task(void *arg);


#endif // __MAIN_H