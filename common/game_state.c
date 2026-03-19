/**
 * @file game_state.c
 * @brief Game State Machine Implementation
 */

#include "game_state.h"
#include "protocol.h"
#include <string.h>
#include <stdlib.h>

// ============================================================================
// Static Variables
// ============================================================================

static game_context_t s_ctx;
static uint32_t s_last_update_time = 0;

static game_state_changed_cb_t s_state_changed_cb = NULL;
static hp_changed_cb_t s_hp_changed_cb = NULL;
static ammo_changed_cb_t s_ammo_changed_cb = NULL;
static hit_received_cb_t s_hit_received_cb = NULL;
static shot_fired_cb_t s_shot_fired_cb = NULL;
static game_over_cb_t s_game_over_cb = NULL;

// ============================================================================
// Internal Functions
// ============================================================================

static void notify_state_changed(game_state_t old_state, game_state_t new_state) {
    if (s_state_changed_cb) {
        s_state_changed_cb(old_state, new_state);
    }
}

static void notify_hp_changed(void) {
    if (s_hp_changed_cb) {
        s_hp_changed_cb(s_ctx.hp, s_ctx.lives);
    }
}

static void notify_ammo_changed(void) {
    if (s_ammo_changed_cb) {
        s_ammo_changed_cb(s_ctx.ammo);
    }
}

static void notify_hit_received(uint8_t shooter_id, uint8_t zone, uint8_t damage) {
    if (s_hit_received_cb) {
        s_hit_received_cb(shooter_id, zone, damage);
    }
}

static void notify_shot_fired(void) {
    if (s_shot_fired_cb) {
        s_shot_fired_cb(s_ctx.ammo);
    }
}

static void notify_game_over(uint8_t winner_team, uint16_t score) {
    if (s_game_over_cb) {
        s_game_over_cb(winner_team, score);
    }
}

static void change_state(game_state_t new_state) {
    if (s_ctx.game_state == new_state) return;
    
    game_state_t old_state = s_ctx.game_state;
    s_ctx.game_state = new_state;
    
    notify_state_changed(old_state, new_state);
}

// ============================================================================
// Public API Implementation
// ============================================================================

void game_state_init(void) {
    memset(&s_ctx, 0, sizeof(s_ctx));
    
    s_ctx.game_state = GAME_STATE_IDLE;
    s_ctx.max_hp = GAME_STATE_MAX_HP;
    s_ctx.max_lives = GAME_STATE_MAX_LIVES;
    s_ctx.max_ammo = GAME_STATE_MAX_AMMO;
    s_ctx.ammo = GAME_STATE_MAX_AMMO;
    s_ctx.hp = GAME_STATE_MAX_HP;
    s_ctx.lives = GAME_STATE_MAX_LIVES;
    
    // Default weapon
    s_ctx.weapon_type = WEAPON_RIFLE;
    s_ctx.damage = 10;
    s_ctx.fire_rate = 3;  // 3 shots per second
    s_ctx.reload_duration = 2000;  // 2 seconds
    
    s_last_update_time = 0;
}

void game_state_reset(void) {
    game_state_t old_state = s_ctx.game_state;
    
    s_ctx.game_state = GAME_STATE_IDLE;
    s_ctx.game_id = 0;
    s_ctx.game_mode = 0;
    s_ctx.game_duration = 0;
    s_ctx.game_time_remaining = 0;
    
    s_ctx.hp = s_ctx.max_hp;
    s_ctx.lives = s_ctx.max_lives;
    s_ctx.ammo = s_ctx.max_ammo;
    s_ctx.score = 0;
    s_ctx.kills = 0;
    s_ctx.deaths = 0;
    
    s_ctx.last_shot_time = 0;
    s_ctx.last_reload_time = 0;
    
    notify_state_changed(old_state, GAME_STATE_IDLE);
}

const game_context_t* game_state_get_context(void) {
    return &s_ctx;
}

void game_state_set_player(uint8_t player_id, uint8_t team_id) {
    s_ctx.player_id = player_id;
    s_ctx.team_id = team_id;
}

void game_state_set_weapon(uint8_t weapon_type, uint8_t damage, uint8_t fire_rate) {
    s_ctx.weapon_type = weapon_type;
    s_ctx.damage = damage;
    s_ctx.fire_rate = fire_rate;
    
    // Set default ammo based on weapon
    switch (weapon_type) {
        case WEAPON_RIFLE:
            s_ctx.max_ammo = 30;
            s_ctx.reload_duration = 2000;
            break;
        case WEAPON_SMG:
            s_ctx.max_ammo = 50;
            s_ctx.reload_duration = 2500;
            break;
        case WEAPON_SNIPER:
            s_ctx.max_ammo = 5;
            s_ctx.reload_duration = 3000;
            break;
        case WEAPON_SHOTGUN:
            s_ctx.max_ammo = 8;
            s_ctx.reload_duration = 2500;
            break;
        default:
            s_ctx.max_ammo = 30;
            s_ctx.reload_duration = 2000;
            break;
    }
    s_ctx.ammo = s_ctx.max_ammo;
}

void game_state_start(uint32_t game_id, uint8_t game_mode, uint16_t duration,
                     uint8_t init_hp, uint8_t init_lives) {
    s_ctx.game_id = game_id;
    s_ctx.game_mode = game_mode;
    s_ctx.game_duration = duration;
    s_ctx.game_time_remaining = duration;
    s_ctx.max_hp = init_hp;
    s_ctx.hp = init_hp;
    s_ctx.max_lives = init_lives;
    s_ctx.lives = init_lives;
    s_ctx.ammo = s_ctx.max_ammo;
    s_ctx.score = 0;
    s_ctx.kills = 0;
    s_ctx.deaths = 0;
    
    s_last_update_time = 0;
    
    change_state(GAME_STATE_PLAYING);
    notify_hp_changed();
    notify_ammo_changed();
}

void game_state_end(uint8_t winner_team) {
    change_state(GAME_STATE_OVER);
    notify_game_over(winner_team, s_ctx.score);
}

void game_state_pause(void) {
    if (s_ctx.game_state == GAME_STATE_PLAYING) {
        change_state(GAME_STATE_PAUSED);
    }
}

void game_state_resume(void) {
    if (s_ctx.game_state == GAME_STATE_PAUSED) {
        change_state(GAME_STATE_PLAYING);
    }
}

bool game_state_can_shoot(void) {
    if (s_ctx.game_state != GAME_STATE_PLAYING) return false;
    if (s_ctx.ammo == 0) return false;
    if (s_ctx.hp == 0) return false;
    if (s_ctx.lives == 0) return false;
    if (game_state_is_reloading()) return false;
    
    // Check fire rate limit
    uint32_t now = 0;  // TODO: Use actual time
    uint32_t min_interval = 1000 / s_ctx.fire_rate;
    if (now - s_ctx.last_shot_time < min_interval) return false;
    
    return true;
}

bool game_state_shoot(void) {
    if (!game_state_can_shoot()) return false;
    
    s_ctx.ammo--;
    s_ctx.last_shot_time = 0;  // TODO: Use actual time
    
    notify_shot_fired();
    notify_ammo_changed();
    
    return true;
}

bool game_state_reload(void) {
    if (s_ctx.game_state != GAME_STATE_PLAYING) return false;
    if (s_ctx.ammo == s_ctx.max_ammo) return false;
    if (game_state_is_reloading()) return false;
    
    s_ctx.last_reload_time = 0;  // TODO: Use actual time
    return true;
}

bool game_state_is_reloading(void) {
    if (s_ctx.last_reload_time == 0) return false;
    
    uint32_t now = 0;  // TODO: Use actual time
    return (now - s_ctx.last_reload_time < s_ctx.reload_duration);
}

void game_state_receive_hit(uint8_t shooter_id, uint8_t zone, uint8_t damage) {
    if (s_ctx.game_state != GAME_STATE_PLAYING) return;
    if (shooter_id == s_ctx.player_id) return;  // Can't hit yourself
    
    // Apply damage
    if (damage >= s_ctx.hp) {
        s_ctx.hp = 0;
        s_ctx.lives--;
        s_ctx.deaths++;
        s_ctx.score = (s_ctx.score > 50) ? s_ctx.score - 50 : 0;  // Death penalty
    } else {
        s_ctx.hp -= damage;
    }
    
    // Check if eliminated
    if (s_ctx.lives == 0) {
        s_ctx.hp = 0;
    }
    
    notify_hit_received(shooter_id, zone, damage);
    notify_hp_changed();
}

void game_state_on_state_changed(game_state_changed_cb_t cb) {
    s_state_changed_cb = cb;
}

void game_state_on_hp_changed(hp_changed_cb_t cb) {
    s_hp_changed_cb = cb;
}

void game_state_on_ammo_changed(ammo_changed_cb_t cb) {
    s_ammo_changed_cb = cb;
}

void game_state_on_hit_received(hit_received_cb_t cb) {
    s_hit_received_cb = cb;
}

void game_state_on_shot_fired(shot_fired_cb_t cb) {
    s_shot_fired_cb = cb;
}

void game_state_on_game_over(game_over_cb_t cb) {
    s_game_over_cb = cb;
}

void game_state_update(uint32_t dt_ms) {
    if (s_ctx.game_state != GAME_STATE_PLAYING) return;
    
    // Update game timer
    if (s_ctx.game_time_remaining > 0) {
        if (dt_ms >= s_ctx.game_time_remaining) {
            s_ctx.game_time_remaining = 0;
            game_state_end(0);  // Time's up, no winner
        } else {
            s_ctx.game_time_remaining -= dt_ms;
        }
    }
    
    // Check reload completion
    if (game_state_is_reloading()) {
        uint32_t now = 0;  // TODO: Use actual time
        if (now - s_ctx.last_reload_time >= s_ctx.reload_duration) {
            s_ctx.ammo = s_ctx.max_ammo;
            s_ctx.last_reload_time = 0;
            notify_ammo_changed();
        }
    }
}
