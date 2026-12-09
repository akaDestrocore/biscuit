set(GENX_COMMON_DIR ${CMAKE_CURRENT_LIST_DIR})

# Image header format from image.h
add_library(genx_image_fmt INTERFACE)
target_include_directories(genx_image_fmt INTERFACE ${GENX_COMMON_DIR}/Inc)

# Nextion driver
add_library(genx_nextion INTERFACE)
target_sources(genx_nextion INTERFACE ${GENX_COMMON_DIR}/Src/nextion.c)
target_include_directories(genx_nextion INTERFACE ${GENX_COMMON_DIR}/Inc)
target_link_libraries(genx_nextion INTERFACE genx_hal_headers)

# Flash programming module
add_library(genx_flash INTERFACE)
target_sources(genx_flash INTERFACE ${GENX_COMMON_DIR}/Src/flash.c)
target_include_directories(genx_flash INTERFACE ${GENX_COMMON_DIR}/Inc)
target_link_libraries(genx_flash INTERFACE genx_hal_headers)

# Common nanoprintf
add_library(genx_nanoprintf INTERFACE)
target_sources(genx_nanoprintf INTERFACE ${GENX_COMMON_DIR}/Src/nanoprintf.c)
target_include_directories(genx_nanoprintf INTERFACE ${GENX_COMMON_DIR}/Inc)

# Debug logging (gives `DEBUG` configuration if linked)
add_library(genx_dbglog INTERFACE)
target_sources(genx_dbglog INTERFACE $<$<CONFIG:Debug>:${GENX_COMMON_DIR}/Src/dbglog.c>)
target_compile_definitions(genx_dbglog INTERFACE $<$<CONFIG:Debug>:DEBUG>)
target_include_directories(genx_dbglog INTERFACE ${GENX_COMMON_DIR}/Inc)
target_link_libraries(genx_dbglog INTERFACE genx_hal_headers genx_nanoprintf)

# -lgcc instead of libc
add_library(genx_libc_min INTERFACE)
target_sources(genx_libc_min INTERFACE ${GENX_COMMON_DIR}/Src/libc_min.c)
target_link_libraries(genx_libc_min INTERFACE gcc)
