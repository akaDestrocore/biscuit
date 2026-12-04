set(BOOT_DIR     ${CMAKE_CURRENT_LIST_DIR})
set(BOOT_DRV     ${CMAKE_SOURCE_DIR}/Drivers)
set(BOOT_HAL_DIR ${BOOT_DRV}/STM32F4xx_HAL_Driver)

if(NOT DEFINED BOOT_BL_BIN)
    set(BOOT_BL_BIN ${CMAKE_BINARY_DIR}/bootloader.bin)
endif()
set(BOOT_BL_MAP ${CMAKE_BINARY_DIR}/bootloader.map)

# -DBOOT_OPT=-O0
set(BOOT_OPT "" CACHE STRING "Bootloader optimization level override")

if(BOOT_OPT STREQUAL "")
    set(_boot_opt_flag "$<IF:$<CONFIG:Debug>,-Og,-Os>")
else()
    set(_boot_opt_flag "${BOOT_OPT}")
endif()

set(BOOT_COMMON_SRC 
    "${CMAKE_SOURCE_DIR}/common/Src/nextion.c"
    "${CMAKE_SOURCE_DIR}/common/Src/flash.c"
)
set(BOOT_NEXTION_INC "${CMAKE_SOURCE_DIR}/common/Inc")

set(_boot_extra_src)
list(APPEND _boot_extra_src 
    ${BOOT_COMMON_SRC}
)

# ----------------------------------------------------------------------------
# HAL
# ----------------------------------------------------------------------------
add_library(boot_hal STATIC
    ${BOOT_HAL_DIR}/Src/stm32f4xx_hal.c
    ${BOOT_HAL_DIR}/Src/stm32f4xx_hal_cortex.c
    ${BOOT_HAL_DIR}/Src/stm32f4xx_hal_rcc.c
    ${BOOT_HAL_DIR}/Src/stm32f4xx_hal_rcc_ex.c
    ${BOOT_HAL_DIR}/Src/stm32f4xx_hal_gpio.c
    ${BOOT_HAL_DIR}/Src/stm32f4xx_hal_dma.c
    ${BOOT_HAL_DIR}/Src/stm32f4xx_hal_dma_ex.c
    ${BOOT_HAL_DIR}/Src/stm32f4xx_hal_pwr.c
    ${BOOT_HAL_DIR}/Src/stm32f4xx_hal_pwr_ex.c
    ${BOOT_HAL_DIR}/Src/stm32f4xx_hal_uart.c
    ${BOOT_HAL_DIR}/Src/stm32f4xx_hal_flash.c
    ${BOOT_HAL_DIR}/Src/stm32f4xx_hal_flash_ex.c
)

target_include_directories(boot_hal PUBLIC
    ${BOOT_DIR}/Inc
    ${BOOT_HAL_DIR}/Inc
    ${BOOT_DRV}/CMSIS/Device/ST/STM32F4xx/Include
    ${BOOT_DRV}/CMSIS/Include
    ${CMAKE_SOURCE_DIR}/common/Inc
)

target_compile_definitions(boot_hal PUBLIC
    USE_HAL_DRIVER
    STM32F407xx
)

target_compile_options(boot_hal PRIVATE ${_boot_opt_flag})

# ----------------------------------------------------------------------------
# ELF/BIN
# ----------------------------------------------------------------------------
add_executable(bootloader
    ${BOOT_DIR}/startup/startup_stm32f407vgtx.s
    ${BOOT_DIR}/Src/system_stm32f4xx.c
    ${BOOT_DIR}/Src/bootloader.c
    ${_boot_extra_src}
)

target_include_directories(bootloader PRIVATE
    ${BOOT_NEXTION_INC}
)

target_compile_options(bootloader PRIVATE ${_boot_opt_flag})

target_link_options(bootloader PRIVATE
    -T${CMAKE_SOURCE_DIR}/linker/bootloader.ld
    -Wl,-Map=${BOOT_BL_MAP}
)

target_link_libraries(bootloader PRIVATE boot_hal)

set_target_properties(bootloader PROPERTIES
    SUFFIX ".elf"
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}
    LINK_DEPENDS ${CMAKE_SOURCE_DIR}/linker/bootloader.ld
)

add_custom_command(TARGET bootloader POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:bootloader> ${BOOT_BL_BIN}
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:bootloader>
    BYPRODUCTS ${BOOT_BL_BIN} ${BOOT_BL_MAP}
    COMMENT "Generating bootloader.bin"
    VERBATIM
)
