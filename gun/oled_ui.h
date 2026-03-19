/**
 * @file oled_ui.h
 * @brief OLED Display UI
 */

#ifndef OLED_UI_H
#define OLED_UI_H

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "game_state.h"

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// Display Pages
// ============================================================================

typedef enum {
    PAGE_BOOT = 0,
    PAGE_CONNECTING,
    PAGE_IDLE,
    PAGE_WAITING,
    PAGE_PLAYING,
    PAGE_HIT,
    PAGE_RELOADING,
    PAGE_GAME_OVER,
    PAGE_COUNT
} oled_page_t;

// ============================================================================
// Public API
// ============================================================================

/**
 * @brief Initialize OLED display
 */
esp_err_t oled_ui_init(void);

/**
 * @brief Deinitialize OLED display
 */
esp_err_t oled_ui_deinit(void);

/**
 * @brief Show specific page
 */
void oled_ui_show_page(oled_page_t page);

/**
 * @brief Update game info on display
 */
void oled_ui_update_game(uint8_t hp, uint8_t lives, uint8_t ammo, 
                         uint8_t team_id, uint16_t score);

/**
 * @brief Update connection status
 */
void oled_ui_update_connection(bool connected, int8_t rssi);

/**
 * @brief Show hit effect (flash screen)
 */
void oled_ui_show_hit(uint8_t damage);

/**
 * @brief Show shoot effect
 */
void oled_ui_show_shoot(void);

/**
 * @brief Clear screen
 */
void oled_ui_clear(void);

#ifdef __cplusplus
}
#endif

#endif /* OLED_UI_H */
