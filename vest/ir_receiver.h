/**
 * @file ir_receiver.h
 * @brief IR Receiver for Hit Detection
 */

#ifndef IR_RECEIVER_H
#define IR_RECEIVER_H

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// Types
// ============================================================================

typedef enum {
    ZONE_HEAD = 0,
    ZONE_CHEST,
    ZONE_BACK,
    ZONE_SHOULDER
} hit_zone_t;

// Hit callback
typedef void (*hit_callback_t)(uint8_t shooter_id, uint8_t team_id, 
                               uint8_t zone, uint8_t damage, void *arg);

// ============================================================================
// Public API
// ============================================================================

/**
 * @brief Initialize IR receiver system
 */
esp_err_t ir_receiver_init(void);

/**
 * @brief Deinitialize IR receiver
 */
esp_err_t ir_receiver_deinit(void);

/**
 * @brief Register hit callback
 */
void ir_receiver_on_hit(hit_callback_t cb, void *arg);

/**
 * @brief Enable/disable receiver
 */
void ir_receiver_set_enable(bool enable);

/**
 * @brief Check if receiver is enabled
 */
bool ir_receiver_is_enabled(void);

#ifdef __cplusplus
}
#endif

#endif /* IR_RECEIVER_H */
