// esp32mini_driver.h

// libswd driver implementation for the espressif esp32 super mini

#ifndef __ESP_DRIVER_H
#define __ESP_DRIVER_H

#include "driver/gpio.h"
#include "esp_timer.h"

// Replace these with your actual SWD pin numbers
#define SWCLK GPIO_NUM_6
#define SWDIO GPIO_NUM_16

class Esp32Driver : public swd::SWDDriver {
public:
    Esp32Driver() {
        // Configure SWCLK as output, initial LOW
        gpio_set_direction(SWCLK, GPIO_MODE_OUTPUT);
        gpio_set_level(SWCLK, 0);

        // Configure SWDIO as output, initial LOW
        gpio_set_direction(SWDIO, GPIO_MODE_OUTPUT);
        gpio_set_level(SWDIO, 0);
    }

    ~Esp32Driver() {
        // Nothing special needed for destruction
    }

    virtual void cfgSWDIOOut() override {
        gpio_set_direction(SWDIO, GPIO_MODE_OUTPUT);
    }

    virtual void cfgSWDIOIn() override {
        gpio_set_direction(SWDIO, GPIO_MODE_INPUT);
        gpio_pulldown_en(SWDIO);  // Enable pulldown
    }

protected:
    virtual uint8_t readSWDIO() override {
        return gpio_get_level(SWDIO);
    }

    virtual void writeSWDIO(uint8_t b) override {
        gpio_set_level(SWDIO, b & 1);
    }

    virtual void setSWCLK() override {
        gpio_set_level(SWCLK, 1);
    }

    virtual void clearSWCLK() override {
        gpio_set_level(SWCLK, 0);
    }

    virtual void hold() override {
        // Delay 1 microsecond
        esp_rom_delay_us(1);  
        // Or esp_timer_usleep(1) for more precise sleep
    }
};

#endif // __ESP_DRIVER_H