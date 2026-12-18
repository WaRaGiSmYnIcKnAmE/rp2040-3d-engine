# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Initialise pico_sdk from installed location
# (note this can come from environment, CMake cache etc)

# == DO NEVER EDIT THE NEXT LINES for Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.0.0)
set(toolchainVersion 13_2_Rel1)
set(picotoolVersion 2.0.0)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico_w CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(3d-renderer C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# Add executable. Default name is the project name, version 0.1

add_executable(3d-renderer
                        3d-renderer.cpp
                        ILI9341.cpp
                        engine/Fixed.cpp
                        engine/Vector3.cpp
                        engine/Vector2.cpp
                        engine/Matrix4.cpp
                        engine/Mesh.cpp
                        engine/Color.cpp
                        engine/Renderer.cpp
                        engine/Object.cpp
                        engine/Camera.cpp)

pico_set_program_name(3d-renderer "3d-renderer")
pico_set_program_version(3d-renderer "0.2")

# Modify the below lines to enable/disable output over UART/USB
pico_enable_stdio_uart(3d-renderer 0)
pico_enable_stdio_usb(3d-renderer 0)

# Add the standard library to the build
target_link_libraries(3d-renderer
        pico_stdlib
        hardware_spi
        hardware_dma
        pico_platform
        pico_printf)

# Add the standard include files to the build
target_include_directories(3d-renderer PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}
    ${CMAKE_CURRENT_LIST_DIR}/.. # for our common lwipopts or any other standard includes, if required
)

set(ILI9341_SPI_HZ 32000000 CACHE STRING "Requested LCD SPI rate in Hz (actual rate is reported in HUD)")
target_compile_definitions(3d-renderer PRIVATE ILI9341_SPI_HZ=${ILI9341_SPI_HZ})
target_compile_options(3d-renderer PRIVATE $<$<CONFIG:Release>:-O3>)
pico_add_extra_outputs(3d-renderer)


