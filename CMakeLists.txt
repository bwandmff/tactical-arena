cmake_minimum_required(VERSION 3.5)

# Project name
project(tactical-arena)

# Set C standard
set(CMAKE_C_STANDARD 99)

# ESP-IDF requires this
set(EXTRA_COMPONENT_DIRS components)

# Common components for both gun and vest
set(COMMON_SOURCES
    common/protocol.c
    common/wifi_manager.c
    common/game_state.c
)

set(COMMON_INCLUDES
    common/
)

# ============================================================================
# Gun Firmware (ESP32-S3)
# ============================================================================

add_executable(gun
    gun/main.c
    gun/ir_emitter.c
    gun/trigger.c
    gun/oled_ui.c
    gun/sound.c
    gun/vibration.c
    ${COMMON_SOURCES}
)

target_include_directories(gun PRIVATE
    ${COMMON_INCLUDES}
    gun/
    components/driver/include
    components/esp_system/include
    components/freertos/include
    components/esp_timer/include
)

# ESP32-S3 specific settings
idf_component_register(
    SRCS gun/main.c
    INCLUDE_DIRS ".;common;gun"
    REQUIRES driver esp_timer freertos nvs_flash
)

# ============================================================================
# Vest Firmware (ESP32-C3)
# ============================================================================

add_executable(vest
    vest/main.c
    vest/ir_receiver.c
    vest/led_strip.c
    vest/vibration.c
    ${COMMON_SOURCES}
)

target_include_directories(vest PRIVATE
    ${COMMON_INCLUDES}
    vest/
    components/driver/include
    components/esp_system/include
    components/freertos/include
    components/esp_timer/include
)

# ESP32-C3 specific settings
idf_component_register(
    SRCS vest/main.c
    INCLUDE_DIRS ".;common;vest"
    REQUIRES driver esp_timer freertos nvs_flash
)
