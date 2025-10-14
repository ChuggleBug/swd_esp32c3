## SWD for ESP32
An implementation and demonstration of the Single Wire Debug protocol as well as a primitive debug interface for an [ADIv5.0](https://developer.arm.com/documentation/ihi0031/a/Introduction/About-the-ARM-Debug-Interface-version-5--ADIv5-) compliant, ARMv7-M microcontrollers, such as an ARM Cortex-M4 based microcontroller
## Usage
### CLI Usage
A comprehensive command guide can be under `help.txt` inside of [this repository](./main/resource/help.txt)
### Hardware Usage
Because this implementation is relies on the synchronous variant of the protocol, two IO signals, SWDIO and SWCLK are required. These two signals need to be connected to corresponding target's IO port.

## Installation and Building
The required directories can be created using the following commands under the project root:
```
mkdir lib
git clone https://github.com/ChuggleBug/libswd.git lib/libswd
git clone https://github.com/ChuggleBug/cli.git lib/cli

mkdir main/app/src/impl
```
### Implementation Dependent files
To provide flexibility implementation files need to by symbolically linked under `main/app/src/impl` when building. These allow control of the debug host-target and host-user communication interface. Premade implementation files are provided under `main/impl`. More information about implementation can be found under each projects documentation

The follow files need to be linked. Each files describes their usage:
- One of `cli_impl*.c`
- One of `swd_driver_impl*.c`
- One of `swd_log_impl*.c` only if `SWD_USE_CUSTOM_PRINT` is defined in `libswd/inc/swd_conf.h`. An implementation of this file is not currently provided so the interface at `libswd/inc/swd_log.h` should be followed

### Additional Help
When using Visual Studio Code's [ESP IDF Extension](https://marketplace.visualstudio.com/items?itemName=espressif.esp-idf-extension), the parition table might not be found and might need to be manually enabled using the framework's parition editor

Additionally, when creating a new symbomic link in `src/impl` with the same name but a different realpath, CMake might not recognize it as a new file and not recompile it. The best way to prevent this is to either provide an different name or to clean the project

## Additional Notes
This project was tested with a esp32-s3. While the two main libraries, [libswd](https://github.com/ChuggleBug/libswd.git) and [cli](https://github.com/ChuggleBug/cli.git), are framework independent, this might not be the case for all aspects of the application code
