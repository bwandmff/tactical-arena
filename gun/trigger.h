/**
 * @file trigger.h
 * @brief Trigger Input Handler
 */

#ifndef TRIGGER_H
#define TRIGGER_H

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
    TRIGGER_EVENT_NONE = 0,
    TRIGGER_EVENT_PRESS,
    TRIGGER_EVENT_HOLD,
    TRIGGER_EVENT_RELEASE
} trigger_event_t;

// Callback type
typedef void (*trigger_callback_t)(trigger_event_t event, uint32_t hold_time_ms, void *arg);

// ============================================================================
// Public API
// ============================================================================

/**
 * @brief Initialize trigger input
 */
esp_err_t trigger_init(void);

/**
 * @brief Deinitialize trigger
 */
esp_err_t trigger_deinit(void);

/**
 * @brief Register trigger callback
 */
void trigger_on_event(trigger_callback_t callback, void *arg);

/**
 * @brief Check if trigger is currently pressed
 */
bool trigger_is_pressed(void);

/**
 * @brief Get trigger hold time in milliseconds
 */
uint32_t trigger_get_hold_time_ms(void);

#ifdef __cplusplus
}
#endif

#endif /* TRIGGER_H */
