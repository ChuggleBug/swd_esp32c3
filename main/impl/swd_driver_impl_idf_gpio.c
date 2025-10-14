
#include <stdint.h>

#include "driver/swd_driver.h"
#include "swd_conf.h"
#include "swd_err.h"
#include "swd_log.h"

#include "driver/gpio.h"

#include "esp_err.h"
#include "sdkconfig.h"

#include "main.h"

#define SWCLK GPIO_NUM_6
#define SWDIO GPIO_NUM_16

// This value is mostly used "for fun"
// Represents the number of times `swd_driver.hold` is called
// This would represent the time required to complete a transaction
// so it is important to keep the delay for a hold as low as possible
uint64_t hold_count = 0;

static swd_err_t driver_init();
static swd_err_t driver_deinit();
static uint8_t driver_SWDIO_read();
static void driver_SWDIO_write(uint8_t bit);
static void driver_SWDIO_cfg_in();
static void driver_SWDIO_cfg_out();
static void driver_SWCLK_set();
static void driver_SWCLK_clear();
static void driver_hold();

swd_driver_t swd_driver = {
    .init          = driver_init,
    .deinit        = driver_deinit,
    .SWDIO_read    = driver_SWDIO_read,
    .SWDIO_write   = driver_SWDIO_write,
    .SWDIO_cfg_in  = driver_SWDIO_cfg_in,
    .SWDIO_cfg_out = driver_SWDIO_cfg_out,
    .SWCLK_set     = driver_SWCLK_set,
    .SWCLK_clear   = driver_SWCLK_clear,
    .hold          = driver_hold,
};

swd_err_t driver_init() {
    SWD_LOGI("Starting Driver");

    ESP_ERROR_CHECK(gpio_set_direction(SWCLK, GPIO_MODE_OUTPUT));
    ESP_ERROR_CHECK(gpio_set_level(SWCLK, 0));

    ESP_ERROR_CHECK(gpio_set_direction(SWDIO, GPIO_MODE_OUTPUT));
    ESP_ERROR_CHECK(gpio_set_level(SWDIO, 0));

    return SWD_OK;
}

swd_err_t driver_deinit() {
    return SWD_OK;
}

uint8_t driver_SWDIO_read() {
    return gpio_get_level(SWDIO);
}

void driver_SWDIO_write(uint8_t bit) {
    ESP_ERROR_CHECK(gpio_set_level(SWDIO, bit & 1));
}

void driver_SWDIO_cfg_in() {
    ESP_ERROR_CHECK(gpio_set_direction(SWDIO, GPIO_MODE_INPUT));
    ESP_ERROR_CHECK(gpio_pulldown_en(SWDIO)); // Enable pulldown
}

void driver_SWDIO_cfg_out() {
    ESP_ERROR_CHECK(gpio_set_direction(SWDIO, GPIO_MODE_OUTPUT));
}

void driver_SWCLK_set() {
    ESP_ERROR_CHECK(gpio_set_level(SWCLK, 1));
}

void driver_SWCLK_clear() {
    ESP_ERROR_CHECK(gpio_set_level(SWCLK, 0));
}

void driver_hold() {
    esp_rom_delay_us(1);
    hold_count++;
}