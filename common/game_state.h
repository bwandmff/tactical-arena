/**
 * @file game_state.h
 * @brief Game State Machine
 */

#ifndef GAME_STATE_H
#define GAME_STATE_H

#include <stdint.h>
#include <stdbool.h>
#include "protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// Constants
// ============================================================================

#define GAME_STATE_MAX_AMMO     30
#define GAME_STATE_MAX_HP       100
#define GAME_STATE_MAX_LIVES    3

// ============================================================================
// Callbacks
// ============================================================================

typedef void (*game_state_changed_cb_t)(game_state_t old_state, game_state_t new_state);
typedef void (*hp_changed_cb_t)(uint8_t hp, uint8_t lives);
typedef void (*ammo_changed_cb_t)(uint8_t ammo);
typedef void (*hit_received_cb_t)(uint8_t shooter_id, uint8_t zone, uint8_t damage);
typedef void (*shot_fired_cb_t)(uint8_t ammo_left);
typedef void (*game_over_cb_t)(uint8_t winner_team, uint16_t score);

// ============================================================================
// Game Context
// ============================================================================

typedef struct {
    // Player info
    uint8_t  player_id;
    uint8_t  team_id;
    
    // Game state
    game_state_t game_state;
    uint32_t game_id;
    uint8_t  game_mode;
    uint16_t game_duration;
    uint16_t game_time_remaining;
    
    // Player stats
    uint8_t  hp;
    uint8_t  max_hp;
    uint8_t  lives;
    uint8_t  max_lives;
    uint8_t  ammo;
    uint8_t  max_ammo;
    uint16_t score;
    uint16_t kills;
    uint16_t deaths;
    
    // Weapon config
    uint8_t  weapon_type;
    uint8_t  damage;
    uint8_t  fire_rate;  // shots per second
    
    // Timing
    uint32_t last_shot_time;
    uint32_t last_reload_time;
    uint32_t reload_duration;  // ms
    
} game_context_t;

// ============================================================================
// Public API
// ============================================================================

/**
 * @brief Initialize game state machine
 */
void game_state_init(void);

/**
 * @brief Reset game state
 */
void game_state_reset(void);

/**
 * @brief Get current game context
 */
const game_context_t* game_state_get_context(void);

/**
 * @brief Set player info
 */
void game_state_set_player(uint8_t player_id, uint8_t team_id);

/**
 * @brief Configure weapon
 */
void game_state_set_weapon(uint8_t weapon_type, uint8_t damage, uint8_t fire_rate);

/**
 * @brief Start game
 */
void game_state_start(uint32_t game_id, uint8_t game_mode, uint16_t duration,
                     uint8_t init_hp, uint8_t init_lives);

/**
 * @brief End game
 */
void game_state_end(uint8_t winner_team);

/**
 * @brief Pause game
 */
void game_state_pause(void);

/**
 * @brief Resume game
 */
void game_state_resume(void);

/**
 * @brief Can player shoot (checks ammo and fire rate)
 */
bool game_state_can_shoot(void);

/**
 * @brief Shoot (consumes ammo)
 * @return true if shot was fired
 */
bool game_state_shoot(void);

/**
 * @brief Reload
 * @return true if reload started
 */
bool game_state_reload(void);

/**
 * @brief Check if reloading
 */
bool game_state_is_reloading(void);

/**
 * @brief Receive hit
 */
void game_state_receive_hit(uint8_t shooter_id, uint8_t zone, uint8_t damage);

/**
 * @brief Register state change callback
 */
void game_state_on_state_changed(game_state_changed_cb_t cb);

/**
 * @brief Register HP change callback
 */
void game_state_on_hp_changed(hp_changed_cb_t cb);

/**
 * @brief Register ammo change callback
 */
void game_state_on_ammo_changed(ammo_changed_cb_t cb);

/**
 * @brief Register hit received callback
 */
void game_state_on_hit_received(hit_received_cb_t cb);

/**
 * @brief Register shot fired callback
 */
void game_state_on_shot_fired(shot_fired_cb_t cb);

/**
 * @brief Register game over callback
 */
void game_state_on_game_over(game_over_cb_t cb);

/**
 * @brief Update game timer (call periodically)
 */
void game_state_update(uint32_t dt_ms);

#ifdef __cplusplus
}
#endif

#endif /* GAME_STATE_H */
