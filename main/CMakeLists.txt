
set(REQUIRE bt nvs_flash esp_driver_uart esp_driver_gpio)

file(GLOB SOURCE "app/src/*.c" 
                 "app/src/impl/*.c"
                 "lib/cli/*.c" 
                 "lib/libswd/*.c")

set(INCLUDE "app/inc"
            "../lib/cli/include" 
            "../lib/libswd/inc")

idf_component_register(SRCS ${SOURCE}
                    INCLUDE_DIRS ${INCLUDE}
                    PRIV_REQUIRES ${REQUIRE})