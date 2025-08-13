
#include <ctype.h>
#include <string.h>
#include <stdio.h>

#include "sdkconfig.h"


#include <libswd/libswd.h>
#include "esp_log.h"

#include "driver/uart.h"
#include "esp_log.h"

#define UART_PORT   UART_NUM_0  // Or UART_NUM_1 / UART_NUM_2
#define UART_TX_PIN 43
#define UART_RX_PIN 44
#define BUF_SIZE    1024

extern "C" {    
    #include <cli.h>
}

#include "esp32mini_driver.h"

// Note for tm4c123gh6pm
//  - SWDIO <--> TMS
//  - SWCLK <--> TCK
// device is AHB-AP MEM-AP
// by default, DRW transactions are 8 bits. check CSW register
// by default, TAR auto are off for DRW transactions, check CSW

// tm4c123gh6pm is set to JTAG by default
// needs to be converted

// const char *TAG = "logger";

// Simple class for logging
class Esp32Logger : public Logger {

  public:
    void begin(uint32_t baud) {
    const uart_config_t uart_config = {
        .baud_rate = (int)baud,
        .data_bits = UART_DATA_8_BITS,
        .parity    = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE
    };

    // Install UART driver
    ESP_ERROR_CHECK(uart_driver_install(UART_PORT, BUF_SIZE, BUF_SIZE, 0, NULL, 0));

    // Configure parameters
    ESP_ERROR_CHECK(uart_param_config(UART_PORT, &uart_config));

    // Set pins (you can use UART_PIN_NO_CHANGE if pins are fixed to console defaults)
    ESP_ERROR_CHECK(uart_set_pin(UART_PORT, UART_TX_PIN, UART_RX_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
}

  protected:
    virtual void write(const char *str) override { printf("%s", str); }

};

// Implementation specific classes
static Esp32Driver driver;
static Esp32Logger logger;

// High level debug
// In reality the dap should not need to be initialized here
// but is done to expose the DAP port
auto dap = swd::dap::DAP(&driver);
auto host = swd::SWDHost(&driver);

void PC_inject_tiva_example();
void PC_inject_stm32_example();
void FPB_inject_example();

extern "C" {
    extern uint8_t tiva_data[];
    extern uint32_t tiva_data_size;
    extern uint8_t stm32_data[];
    extern uint32_t stm32_data_size;
}

extern "C" void loop();

extern "C" void app_main() {  
    // Technically also Serial so two calls
    // aren't needed  
    logger.begin(115200);

    LogLevel ll = LogLevel::INFO;

    Logger::setLogger(&logger);
    Logger::setLogLevel(ll);

    for (int i = 0; i < 10'000; i = i + 1) { }
    printf("Starting Host");

    // dap.reset();
    host.reset();
    loop();
}

void loop() {
    // uint32_t base = 0x20000220;
    // uint8_t data[] = {0xab, 0xcd, 0xef, 0x89};
    // host.memoryWriteBlock(base, data, 4);

    // host.memoryRead(base).andThen( [=](uint32_t data) {
    //     printf("Data read at 0x%08lx: 0x%08lx\n", base, data);
    // });

    // return;

    while (1) {

        printf("Entering CLI loop\n");

        // "exit" to run manual code
        cli_loop();
        
        printf("Testing Manual Code\n");

        PC_inject_tiva_example();

        printf("Entering CLI\n");       

    }
}

void PC_inject_stm32_example() {
    // Example code inject using the PC

    // Needs to be aligned on any word address.
    // Technically Thumb-2 targets can have halfword alignment
    uint32_t base = 0x2000001C;

    printf("Writing Progam binary at 0x%08lx\n\r", base);
    host.memoryWriteBlock(base, stm32_data, stm32_data_size);

    printf("Halting processor");
    host.haltTarget();

    printf("Setting Program Counter to continue at 0x%08lx\n\r", base);
    host.registerWrite(swd::target::REG::DebugReturnAddress, base);

    printf("Continuing Processor");
    host.continueTarget();
}

void PC_inject_tiva_example() {
    // Example code inject using the PC

    // Step 1:
    // Needs to be aligned on any word address.
    // Technically Thumb-2 targets can have halfword alignment
    uint32_t base = 0x20000220;

    // Step 2:
    printf("Writing Progam binary at 0x%08lx\n\r", base);
    printf("Data to be written (%ld bytes):\n", tiva_data_size);
    int entry_per_row = 10;
    int entry_cnt = 0;
    printf("\t");
    for (int i = 0; i < tiva_data_size; i++) {
        printf("0x%02x, ", tiva_data[i]);
        entry_cnt++;
        if (entry_cnt == entry_per_row) {
            printf("\b\b \n\t");
            entry_cnt = 0;
        }
    }
    printf("\b\b \n");
    host.memoryWriteBlock(base, tiva_data, tiva_data_size);


    // Step 3:
    printf("Halting processor");
    host.haltTarget();

    // Step 4:
    printf("Setting Program Counter to continue at 0x%08lx\n\r", base);
    host.registerWrite(swd::target::REG::DebugReturnAddress, base);

    // Step 5:
    printf("Continuing Processor");
    host.continueTarget();
}


// IGNORE ME
void FPB_inject_example() {
    // Needs to be aligned according to ARMv7-M Architectural Reference C1.11.4
    // In this case it is 8 word alignment


    uint32_t base = 0x200020E0;

    // Instruction address to jump from
    // this is known beforehand
    uint32_t instruction_addr = 0x2e0; 

    

    printf("Writing Progam binary at 0x%08lx\n\r", base);
    host.memoryWriteBlock(base+2, tiva_data, tiva_data_size);

    printf("Setting Flash Patch remap address");
    host.setRemapAddress(base);

    printf("Setting remap comparator address");
    host.addRemapComparator(instruction_addr);

    printf("Resetting host for good measure");
    host.reset();
}
