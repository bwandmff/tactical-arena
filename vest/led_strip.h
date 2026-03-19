/**
 * @file led_strip.h
 * @brief RGB LED Strip Control (WS2812B)
 */

#ifndef LED_STRIP_H
#define LED_STRIP_H

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// Types
// ============================================================================

typedef enum {
    COLOR_NONE = 0,
    COLOR_RED,
    COLOR_BLUE,
    COLOR_GREEN,
    COLOR_YELLOW,
    COLOR_WHITE,
    COLOR_ORANGE,
    COLOR_PURPLE
} led_color_t;

// ============================================================================
// Public API
// ============================================================================

/**
 * @brief Initialize LED strip
 */
esp_err_t led_strip_init(void);

/**
 * @brief Deinitialize LED strip
 */
esp_err_t led_strip_deinit(void);

/**
 * @brief Set all LEDs to a color
 */
void led_strip_set_color(led_color_t color);

/**
 * @brief Set LED at index
 */
void led_strip_set_pixel(uint8_t index, led_color_t color);

/**
 * @brief Set all pixels with RGB values
 */
void led_strip_set_rgb(uint8_t r, uint8_t g, uint8_t b);

/**
 * @brief Clear all LEDs
 */
void led_strip_clear(void);

/**
 * @brief Set brightness (0-255)
 */
void led_strip_set_brightness(uint8_t brightness);

/**
 * @brief Show/refresh LED strip
 */
void led_strip_show(void);

/**
 * @brief Play hit effect animation
 */
void led_strip_play_hit_effect(void);

/**
 * @brief Play team color animation
 */
void led_strip_play_team_animation(uint8_t team_id);

#ifdef __cplusplus
}
#endif

#endif /* LED_STRIP_H */
