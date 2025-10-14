
set(REQUIRE bt nvs_flash esp_driver_uart esp_driver_gpio vfs fatfs)

file(GLOB SOURCE "app/src/*.c" 
                 "app/src/impl/*.c"
                 "lib/cli/*.c" 
                 "lib/libswd/*.c")

set(INCLUDE "app/inc"
            "../lib/cli/include" 
            "../lib/libswd/inc")

set(IMAGE "resource")

idf_component_register(SRCS ${SOURCE}
                    INCLUDE_DIRS ${INCLUDE}
                    PRIV_REQUIRES ${REQUIRE})

target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror)

# Additional flash configurations
# Allows the target device to read and write in the parition
fatfs_create_spiflash_image(storage ${IMAGE} FLASH_IN_PROJECT)