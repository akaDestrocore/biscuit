cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME GENX_X00_203)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Avoid linking newlib
option(GENX_NO_NEWLIB "Link without newlib" ON)

if(GENX_NO_NEWLIB)
    string(REPLACE "--specs=nano.specs" "" CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS}")
    string(APPEND CMAKE_EXE_LINKER_FLAGS " -nostdlib")
    # drop lm
    set(TOOLCHAIN_LINK_LIBRARIES "")
endif()

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# HAL/CMSIS headers only
add_library(genx_hal_headers INTERFACE)

target_include_directories(genx_hal_headers INTERFACE
    ${CMAKE_SOURCE_DIR}/Drivers/STM32F4xx_HAL_Driver/Inc
    ${CMAKE_SOURCE_DIR}/Drivers/CMSIS/Device/ST/STM32F4xx/Include
    ${CMAKE_SOURCE_DIR}/Drivers/CMSIS/Include
)

target_compile_definitions(genx_hal_headers INTERFACE
    USE_HAL_DRIVER
    STM32F407xx
)

# Components shared with the bootloader
add_subdirectory(common)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user sources here
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/core.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/monopolar.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/bipolar.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/touch.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/plate.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/error.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/input.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/alarm.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/selftest.c"

    $<$<CONFIG:Debug>:${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/dbglog_port.c>
    $<$<CONFIG:Debug>:${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/dbglog_ext.c>
    $<$<CONFIG:Debug>:${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/dbgshell.c>
)

# Add project symbols
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE 
    # Add user defined symbols
    STM32F407xx
)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx

    # Add user defined libraries
    genx_nextion
    genx_image_fmt
    genx_dbglog
)

if(GENX_NO_NEWLIB)
    target_link_libraries(${CMAKE_PROJECT_NAME} genx_libc_min)
    add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -DNM=${TOOLCHAIN_PREFIX}nm
            -DELF=$<TARGET_FILE:${CMAKE_PROJECT_NAME}> -P ${CMAKE_SOURCE_DIR}/cmake/check_no_newlib.cmake
    VERBATIM)
endif()

find_program(STM32_PROGRAMMER_CLI STM32_Programmer_CLI)
if(NOT STM32_PROGRAMMER_CLI)
    message(WARNING "STM32_Programmer_CLI not found on PATH")
endif()

add_custom_target(flash
    COMMAND ${STM32_PROGRAMMER_CLI} -c port=SWD -w $<TARGET_FILE:${CMAKE_PROJECT_NAME}> -v -rst
    DEPENDS ${CMAKE_PROJECT_NAME}
    COMMENT "Flashing ${CMAKE_PROJECT_NAME}.elf"
)

include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/boot_layout.cmake)