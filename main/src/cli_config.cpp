
#include <stdbool.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "driver/uart.h"
#include "esp_log.h"

#define UART_PORT       UART_NUM_0
#define UART_TX_PIN     43  // Default for ESP32-S3 DevKitC-1
#define UART_RX_PIN     44
#define BUF_SIZE        1024

extern "C" {
    #include <cli_config.h>
}

const char *SHELL_PROMPT = "swd $ "; 

void write_str(const char* str, int cnt) {
    printf("%s", str);
    fflush(stdout);
    // Serial.print(str);
    // Serial.flush();
}

void write_char(char c) {
    printf("%c", c);
    fflush(stdout);
    // Serial.print(c);
    // Serial.flush();
}

void write_fmt(const char* fmt, ...) {
    char buffer[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    write_str(buffer, strlen(buffer));
}

bool read_ready() {
    size_t length;
    uart_get_buffered_data_len(UART_PORT, &length);
    return (length > 0);
}

char read_char() {
    uint8_t data;
    int len = uart_read_bytes(UART_PORT, &data, 1, portMAX_DELAY);
    return (len > 0) ? (char)data : '\0';
}

void clear_read_buf() {
    uint8_t flush_buf[BUF_SIZE];
    while (read_ready()) {
        uart_read_bytes(UART_PORT, flush_buf, sizeof(flush_buf), portMAX_DELAY);
    }
}
