/**
 * @file sound.h
 * @brief Sound Effects ( buzzer)
 */

#ifndef SOUND_H
#define SOUND_H

#include <stdint.h>
#include <esp_err.h>

#ifdef __cplusplus
extern "C" {
#endif

// Sound effects
typedef enum {
    SOUND_SHOOT = 0,
    SOUND_HIT,
    SOUND_RELOAD,
    SOUND_EMPTY,
    SOUND_START,
    SOUND_GAMEOVER,
    SOUND_COUNT
} sound_effect_t;

/**
 * @brief Initialize sound
 */
esp_err_t sound_init(void);

/**
 * @brief Deinitialize sound
 */
esp_err_t sound_deinit(void);

/**
 * @brief Play sound effect
 */
void sound_play(sound_effect_t effect);

/**
 * @brief Play shoot sound
 */
void sound_play_shoot(void);

/**
 * @brief Play hit sound
 */
void sound_play_hit(void);

/**
 * @brief Play reload sound
 */
void sound_play_reload(void);

/**
 * @brief Play empty click sound
 */
void sound_play_empty(void);

/**
 * @brief Play game start sound
 */
void sound_play_start(void);

/**
 * @brief Play game over sound
 */
void sound_play_gameover(void);

/**
 * @brief Beep (simple tone)
 */
void sound_beep(uint16_t freq_hz, uint16_t duration_ms);

#ifdef __cplusplus
}
#endif

#endif /* SOUND_H */
