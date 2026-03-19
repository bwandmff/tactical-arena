/**
 * @file ir_emitter.h
 * @brief IR LED Emitter Control
 */

#ifndef IR_EMITTER_H
#define IR_EMITTER_H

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
    IR_OK = 0,
    IR_ERR_INVALID_PARAM,
    IR_ERR_NOT_INITIALIZED,
    IR_ERR_HW_FAILURE
} ir_status_t;

// ============================================================================
// Public API
// ============================================================================

/**
 * @brief Initialize IR emitter
 */
esp_err_t ir_emitter_init(void);

/**
 * @brief Deinitialize IR emitter
 */
esp_err_t ir_emitter_deinit(void);

/**
 * @brief Send IR data packet
 * @param data Data to send (up to 32 bits)
 * @param bits Number of bits to send
 * @return IR_OK on success
 */
ir_status_t ir_emitter_send(uint32_t data, uint8_t bits);

/**
 * @brief Send shot event
 * @param shooter_id Shooter player ID
 * @param team_id Team ID
 * @param weapon_id Weapon type
 * @param damage Damage value
 */
ir_status_t ir_emitter_send_shot(uint8_t shooter_id, uint8_t team_id, 
                                uint8_t weapon_id, uint8_t damage);

/**
 * @brief Check if IR is currently transmitting
 */
bool ir_emitter_is_transmitting(void);

/**
 * @brief Set transmission power (0-100%)
 */
void ir_emitter_set_power(uint8_t power_percent);

#ifdef __cplusplus
}
#endif

#endif /* IR_EMITTER_H */
