/**
 * @file vibration.h
 * @brief Vibration Motor Control
 */

#ifndef VIBRATION_H
#define VIBRATION_H

#include <stdint.h>
#include <esp_err.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize vibration motor
 */
esp_err_t vibration_init(void);

/**
 * @brief Deinitialize vibration
 */
esp_err_t vibration_deinit(void);

/**
 * @brief Vibrate for duration (ms)
 */
void vibration_vibrate(uint32_t duration_ms);

/**
 * @brief Stop vibration immediately
 */
void vibration_stop(void);

#ifdef __cplusplus
}
#endif

#endif /* VIBRATION_H */
