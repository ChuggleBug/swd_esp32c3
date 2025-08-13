
set(PROJECT_LIB_ROOT "lib")

file(GLOB SOURCE "src/*c" 
                 "src/*.cpp" 
                 "${PROJECT_LIB_ROOT}/cli/src/*.cpp" 
                 "${PROJECT_LIB_ROOT}/cli/src/*.c" 
                 "${PROJECT_LIB_ROOT}/libswd/src/*.cpp"
                 "${PROJECT_LIB_ROOT}/libswd/src/*.c")

set(INCLUDE "./inc" "${PROJECT_LIB_ROOT}/cli/include" "${PROJECT_LIB_ROOT}/libswd/include")

idf_component_register(SRCS ${SOURCE}
                    INCLUDE_DIRS ${INCLUDE})