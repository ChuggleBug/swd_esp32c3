
#include <stdint.h>

#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"
#include "sdkconfig.h"

#include "led_strip.h"

#define BRIGHTNESS 4
#define BLINK_GPIO GPIO_NUM_38

static const char *TAG = "led-strip";

static led_strip_handle_t led_strip;

void app_led_init();
void app_led_set();
void app_led_reset();

void app_led_init() {
    ESP_LOGI(TAG, "Setting up on board led");

    /* LED strip initialization with the GPIO and pixels number*/
    led_strip_config_t strip_config = {
        .strip_gpio_num = BLINK_GPIO,
        .max_leds       = 1, // at least one LED on board
    };
    led_strip_rmt_config_t rmt_config = {
        .resolution_hz  = 10 * 1000 * 1000, // 10MHz
        .flags.with_dma = false,
    };
    ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip_config, &rmt_config, &led_strip));

    led_strip_clear(led_strip);
}

void app_led_set() {
    led_strip_set_pixel(led_strip, 0, BRIGHTNESS, BRIGHTNESS, BRIGHTNESS);
    led_strip_refresh(led_strip);
}

void app_led_reset() {
    led_strip_clear(led_strip);
}