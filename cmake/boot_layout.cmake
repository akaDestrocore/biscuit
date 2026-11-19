if(NOT TARGET ${CMAKE_PROJECT_NAME})
    message(FATAL_ERROR "boot_layout.cmake must be included after add_executable(${CMAKE_PROJECT_NAME})")
endif()

set(APP_TARGET ${CMAKE_PROJECT_NAME})

# ----------------------------------------------------------------------------
# Flash layout
# ----------------------------------------------------------------------------
set(BOOT_FLASH_BASE 0x08000000)
set(BOOT_FLASH_END  0x08100000)
set(BOOT_BL_BASE    0x08000000)
set(BOOT_BL_SIZE    0x4000)
set(BOOT_APP_BASE   0x08004000)

# ----------------------------------------------------------------------------
# Tools
# ----------------------------------------------------------------------------
find_program(BOOT_PYTHON NAMES python3 python REQUIRED)
find_program(STM32_PROGRAMMER_CLI STM32_Programmer_CLI)

# -DBOOT_PROG_CONNECT="port=SWD;mode=UR"
set(BOOT_PROG_CONNECT "port=SWD" CACHE STRING "STM32_Programmer_CLI -c arguments")


set(_ldflags "${CMAKE_EXE_LINKER_FLAGS}")
string(REGEX REPLACE "-T[ \t]*\"[^\"]*\"" "" _ldflags "${_ldflags}")
string(REGEX REPLACE "-T[ \t]*[^ \t\"]+" "" _ldflags "${_ldflags}")
string(REGEX REPLACE "-Wl,-Map=[^ \t]+" "" _ldflags "${_ldflags}")
string(REGEX REPLACE "[ \t]+" " " _ldflags "${_ldflags}")
string(STRIP "${_ldflags}" _ldflags)

if(_ldflags MATCHES "(^| )-T")
    message(FATAL_ERROR "boot_layout: could not strip -T from CMAKE_EXE_LINKER_FLAGS: '${_ldflags}'")
endif()
set(CMAKE_EXE_LINKER_FLAGS "${_ldflags}")

# ----------------------------------------------------------------------------
# Git hash
# ----------------------------------------------------------------------------
execute_process(
    COMMAND git rev-parse --short=8 HEAD
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    OUTPUT_VARIABLE BOOT_GIT_HASH
    RESULT_VARIABLE _git_rc
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)
if(NOT _git_rc EQUAL 0 OR "${BOOT_GIT_HASH}" STREQUAL "")
    set(BOOT_GIT_HASH "00000000")
endif()
string(SUBSTRING "${BOOT_GIT_HASH}" 0 8 BOOT_GIT_HASH)
message(STATUS "Boot layout: git hash ${BOOT_GIT_HASH}")

# ----------------------------------------------------------------------------
# Bootloader
# ----------------------------------------------------------------------------
set(BOOT_BL_BIN ${CMAKE_BINARY_DIR}/bootloader.bin)
add_subdirectory(${CMAKE_SOURCE_DIR}/bootloader ${CMAKE_BINARY_DIR}/boot_build)

# ----------------------------------------------------------------------------
# App
# ----------------------------------------------------------------------------
set(BOOT_APP_MAP     ${CMAKE_BINARY_DIR}/${APP_TARGET}.map)
set(BOOT_APP_BIN_RAW ${CMAKE_BINARY_DIR}/app_raw.bin)
set(BOOT_APP_BIN     ${CMAKE_BINARY_DIR}/app.bin)

target_sources(${APP_TARGET} PRIVATE
    ${CMAKE_SOURCE_DIR}/Core/Src/image_header.c
)

target_include_directories(${APP_TARGET} PRIVATE
    ${CMAKE_SOURCE_DIR}/common/Inc
)

target_compile_definitions(${APP_TARGET} PRIVATE
    GIT_COMMIT_HASH="${BOOT_GIT_HASH}"
)

target_link_options(${APP_TARGET} PRIVATE
    -T${CMAKE_SOURCE_DIR}/linker/app.ld
    -Wl,-Map=${BOOT_APP_MAP}
)
set_property(TARGET ${APP_TARGET} APPEND PROPERTY
    LINK_DEPENDS ${CMAKE_SOURCE_DIR}/linker/app.ld)

# ELF -> raw bin -> patched bin
add_custom_command(TARGET ${APP_TARGET} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${APP_TARGET}> ${BOOT_APP_BIN_RAW}
    COMMAND ${BOOT_PYTHON} ${CMAKE_SOURCE_DIR}/scripts/patch_image_header.py
            ${BOOT_APP_BIN_RAW} ${BOOT_APP_BIN}
            --base-addr ${BOOT_APP_BASE}
            --flash-end ${BOOT_FLASH_END}
    BYPRODUCTS ${BOOT_APP_BIN_RAW} ${BOOT_APP_BIN}
    COMMENT "Generating app.bin and patching image header"
    VERBATIM
)

# ----------------------------------------------------------------------------
# Firmware
# ----------------------------------------------------------------------------
set(BOOT_FIRMWARE_BIN ${CMAKE_BINARY_DIR}/firmware.bin)
set(BOOT_MERGE_SCRIPT ${CMAKE_SOURCE_DIR}/scripts/merge_bootloader.py)

add_custom_command(
    OUTPUT ${BOOT_FIRMWARE_BIN}
    COMMAND ${BOOT_PYTHON} ${BOOT_MERGE_SCRIPT}
            ${BOOT_BL_BIN} ${BOOT_APP_BIN} ${BOOT_FIRMWARE_BIN}
            --flash-base ${BOOT_FLASH_BASE}
            --app-addr   ${BOOT_APP_BASE}
            --bl-size    ${BOOT_BL_SIZE}
            --flash-end  ${BOOT_FLASH_END}
    DEPENDS ${BOOT_BL_BIN} ${BOOT_APP_BIN} ${BOOT_MERGE_SCRIPT}
    COMMENT "Merging bootloader  app > firmware.bin"
    VERBATIM
)
add_custom_target(firmware ALL DEPENDS ${BOOT_FIRMWARE_BIN})
add_dependencies(firmware bootloader ${APP_TARGET})

# ----------------------------------------------------------------------------
# Flash target
# ----------------------------------------------------------------------------
if(STM32_PROGRAMMER_CLI)
    add_custom_target(flash_boot
        COMMAND "${STM32_PROGRAMMER_CLI}" -c ${BOOT_PROG_CONNECT}
                -w ${BOOT_BL_BIN} ${BOOT_BL_BASE} -v -rst
        COMMENT "Flashing bootloader.bin at ${BOOT_BL_BASE}"
        VERBATIM
    )
    add_dependencies(flash_boot bootloader)

    add_custom_target(flash_app
        COMMAND "${STM32_PROGRAMMER_CLI}" -c ${BOOT_PROG_CONNECT}
                -w ${BOOT_APP_BIN} ${BOOT_APP_BASE} -v -rst
        COMMENT "Flashing app.bin at ${BOOT_APP_BASE}"
        VERBATIM
    )
    add_dependencies(flash_app ${APP_TARGET})

    add_custom_target(flash_firmware
        COMMAND "${STM32_PROGRAMMER_CLI}" -c ${BOOT_PROG_CONNECT}
                -w ${BOOT_FIRMWARE_BIN} ${BOOT_FLASH_BASE} -v -rst
        COMMENT "Flashing firmware.bin (bootloader  app) at ${BOOT_FLASH_BASE}"
        VERBATIM
    )
    add_dependencies(flash_firmware firmware)

else()
    message(WARNING "STM32_Programmer_CLI not found: flash_boot/flash_app/flash_firmware targets are not created")
endif()
    