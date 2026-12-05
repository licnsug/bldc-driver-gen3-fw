cmake_minimum_required(VERSION 3.22)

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
set(CMAKE_PROJECT_NAME AT32M412KBT7_wsdj)

# Include toolchain file
include("cmake/gcc-arm-none-eabi.cmake")

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

get_filename_component(AT32_COMPILER_DIR "${CMAKE_C_COMPILER}" DIRECTORY)
find_program(AT32_OBJCOPY_EXECUTABLE
    NAMES arm-none-eabi-objcopy
    HINTS "${AT32_COMPILER_DIR}"
    REQUIRED
)

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add at32_workbench generated sources
add_subdirectory(cmake/at32_workbench)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user sources here
    ${CMAKE_SOURCE_DIR}/IAP/iap_crc32.c
    ${CMAKE_SOURCE_DIR}/IAP/iap_record.c
    ${CMAKE_SOURCE_DIR}/IAP/iap_uart.c
    ${CMAKE_SOURCE_DIR}/IAP/iap_service.c
)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined include paths
    ${CMAKE_SOURCE_DIR}/IAP
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    at32_workbench

    # Add user defined libraries
)

# Use the App-specific linker layout.
target_link_options(${CMAKE_PROJECT_NAME} PRIVATE
    "-T${CMAKE_SOURCE_DIR}/AT32M412xB_APP.ld"
    "-Wl,-Map=${CMAKE_BINARY_DIR}/${CMAKE_PROJECT_NAME}.map"
)
set_target_properties(${CMAKE_PROJECT_NAME} PROPERTIES
    LINK_DEPENDS "${CMAKE_SOURCE_DIR}/AT32M412xB_APP.ld"
)

# Create the fixed IAP Bootloader target.
add_executable(AT32M412KBT7_boot
    ${CMAKE_SOURCE_DIR}/startup_at32m412_416.s
    ${CMAKE_SOURCE_DIR}/IAP/boot_main.c
    ${CMAKE_SOURCE_DIR}/IAP/boot_flash.c
    ${CMAKE_SOURCE_DIR}/IAP/iap_crc32.c
    ${CMAKE_SOURCE_DIR}/IAP/iap_proto.c
    ${CMAKE_SOURCE_DIR}/IAP/iap_record.c
    ${CMAKE_SOURCE_DIR}/IAP/iap_uart.c
)

target_include_directories(AT32M412KBT7_boot PRIVATE
    ${CMAKE_SOURCE_DIR}/IAP
)

target_link_libraries(AT32M412KBT7_boot PRIVATE
    AT32_Drivers
)

target_link_options(AT32M412KBT7_boot PRIVATE
    "-T${CMAKE_SOURCE_DIR}/AT32M412xB_BOOT.ld"
    "-Wl,-Map=${CMAKE_BINARY_DIR}/AT32M412KBT7_boot.map"
)
set_target_properties(AT32M412KBT7_boot PROPERTIES
    LINK_DEPENDS "${CMAKE_SOURCE_DIR}/AT32M412xB_BOOT.ld"
)

add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
    COMMAND "${AT32_OBJCOPY_EXECUTABLE}" -O binary
            $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
            ${CMAKE_BINARY_DIR}/${CMAKE_PROJECT_NAME}.bin
    COMMAND "${AT32_OBJCOPY_EXECUTABLE}" -O ihex
            $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
            ${CMAKE_BINARY_DIR}/${CMAKE_PROJECT_NAME}.hex
    VERBATIM
)

add_custom_command(TARGET AT32M412KBT7_boot POST_BUILD
    COMMAND "${AT32_OBJCOPY_EXECUTABLE}" -O binary
            $<TARGET_FILE:AT32M412KBT7_boot>
            ${CMAKE_BINARY_DIR}/AT32M412KBT7_boot.bin
    COMMAND "${AT32_OBJCOPY_EXECUTABLE}" -O ihex
            $<TARGET_FILE:AT32M412KBT7_boot>
            ${CMAKE_BINARY_DIR}/AT32M412KBT7_boot.hex
    VERBATIM
)
