/**
 * @file main.c
 * @brief T-Pro Gun Main Entry
 * @version 1.0
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_err.h"
#include "nvs_flash.h"
#include "driver/gpio.h"

#include "protocol.h"
#include "wifi_manager.h"
#include "game_state.h"
#include "ir_emitter.h"
#include "trigger.h"
#include "oled_ui.h"
#include "sound.h"
#include "vibration.h"

static const char *TAG = "main";

// Configuration - should be in flash/NVS in production
#define WIFI_SSID     "TacticalArena"
#define WIFI_PASS     "arena2026"
#define SERVER_IP     "192.168.1.100"
#define SERVER_PORT   9001

// Game state
static uint32_t s_device_id = 0;
static bool s_registered = false;

// ============================================================================
// Callbacks
// ============================================================================

static void on_trigger_event(trigger_event_t event, uint32_t hold_time_ms, void *arg) {
    (void)arg;
    
    const game_context_t *ctx = game_state_get_context();
    
    switch (event) {
        case TRIGGER_EVENT_PRESS:
            if (ctx->game_state == GAME_STATE_PLAYING) {
                if (game_state_can_shoot()) {
                    if (game_state_shoot()) {
                        // Send shot via IR
                        ir_emitter_send_shot(ctx->player_id, ctx->team_id,
                                            ctx->weapon_type, ctx->damage);
                        
                        // Feedback
                        vibration_vibrate(50);
                        sound_play_shoot();
                        
                        ESP_LOGI(TAG, "Shot fired! Ammo: %d", ctx->ammo - 1);
                    }
                } else if (ctx->ammo == 0) {
                    // Empty - play click
                    sound_play_empty();
                }
            }
            break;
            
        case TRIGGER_EVENT_RELEASE:
            if (hold_time_ms > 1000 && ctx->game_state == GAME_STATE_PLAYING) {
                // Long press - reload
                if (game_state_reload()) {
                    oled_ui_show_page(PAGE_RELOADING);
                    sound_play_reload();
                    ESP_LOGI(TAG, "Reloading...");
                }
            }
            break;
            
        default:
            break;
    }
}

static void on_wifi_connected(void) {
    ESP_LOGI(TAG, "WiFi connected");
    oled_ui_show_page(PAGE_CONNECTING);
    
    // Send registration
    protocol_message_t msg;
    const game_context_t *ctx = game_state_get_context();
    protocol_create_register(&msg, s_device_id, DEVICE_TYPE_GUN, ctx->team_id, ctx->player_id);
    wifi_manager_send(&msg);
    
    s_registered = true;
}

static void on_wifi_disconnected(void) {
    ESP_LOGI(TAG, "WiFi disconnected");
    s_registered = false;
    oled_ui_show_page(PAGE_CONNECTING);
}

static void on_game_message(const protocol_message_t *msg, void *arg) {
    (void)arg;
    
    switch (msg->header.msg_type) {
        case MSG_GAME_START: {
            const game_start_payload_t *p = &msg->payload.game_start;
            game_state_start(p->game_id, p->game_mode, p->duration, p->init_hp, p->init_lives);
            game_state_set_player(p->player_id, p->team_id);
            oled_ui_show_page(PAGE_PLAYING);
            sound_play_start();
            ESP_LOGI(TAG, "Game started! ID=%u, Team=%d, Player=%d", 
                     p->game_id, p->team_id, p->player_id);
            break;
        }
        
        case MSG_GAME_OVER: {
            const game_over_payload_t *p = &msg->payload.game_over;
            game_state_end(p->winner_team);
            oled_ui_show_page(PAGE_GAME_OVER);
            sound_play_gameover();
            ESP_LOGI(TAG, "Game over! Winner: Team %d, Rank: %d, Score: %d",
                     p->winner_team, p->player_rank, p->score);
            break;
        }
        
        case MSG_HP_UPDATE: {
            const hp_update_payload_t *p = &msg->payload.hp_update;
            // Update local state
            ESP_LOGI(TAG, "HP Update: Player %d, HP=%d, Lives=%d, Status=%d",
                     p->player_id, p->hp, p->lives, p->status);
            
            if (p->status == 0) {  // Hit
                oled_ui_show_hit(p->hp);
                vibration_vibrate(200);
                sound_play_hit();
            }
            break;
        }
        
        case MSG_DEVICE_CTRL: {
            const device_ctrl_payload_t *p = &msg->payload.ctrl;
            switch (p->command) {
                case 0x01:  // Vibrate
                    vibration_vibrate(p->value);
                    break;
                case 0x02:  // Play sound
                    if (p->param == 1) sound_play_shoot();
                    else if (p->param == 2) sound_play_hit();
                    else if (p->param == 3) sound_play_reload();
                    break;
                case 0x03:  // Set LED
                    // TODO: set_led_color(p->param);
                    break;
            }
            break;
        }
        
        default:
            ESP_LOGW(TAG, "Unknown message type: 0x%02X", msg->header.msg_type);
            break;
    }
}

static void on_hp_changed(uint8_t hp, uint8_t lives) {
    const game_context_t *ctx = game_state_get_context();
    oled_ui_update_game(hp, lives, ctx->ammo, ctx->team_id, ctx->score);
}

static void on_ammo_changed(uint8_t ammo) {
    const game_context_t *ctx = game_state_get_context();
    oled_ui_update_game(ctx->hp, ctx->lives, ammo, ctx->team_id, ctx->score);
}

// ============================================================================
// Main
// ============================================================================

void app_main(void) {
    ESP_LOGI(TAG, "===========================================");
    ESP_LOGI(TAG, "  Tactical Arena - T-Pro Gun v1.0");
    ESP_LOGI(TAG, "===========================================");
    
    // Initialize NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    
    // Initialize modules
    protocol_init();
    game_state_init();
    
    // Get device ID from MAC
    s_device_id = wifi_manager_get_device_id();
    ESP_LOGI(TAG, "Device ID: %08X", s_device_id);
    
    // Set default weapon
    game_state_set_weapon(WEAPON_RIFLE, 10, 3);
    
    // Initialize hardware
    ESP_ERROR_CHECK(ir_emitter_init());
    ESP_ERROR_CHECK(trigger_init());
    ESP_ERROR_CHECK(oled_ui_init());
    ESP_ERROR_CHECK(sound_init());
    ESP_ERROR_CHECK(vibration_init());
    
    // Register callbacks
    trigger_on_event(on_trigger_event, NULL);
    game_state_on_hp_changed(on_hp_changed);
    game_state_on_ammo_changed(on_ammo_changed);
    
    // Initialize WiFi
    wifi_manager_init(WIFI_SSID, WIFI_PASS, SERVER_IP, SERVER_PORT);
    wifi_manager_on_connected(on_wifi_connected);
    wifi_manager_on_disconnected(on_wifi_disconnected);
    wifi_manager_on_message(on_game_message, NULL);
    
    // Show boot screen
    oled_ui_show_page(PAGE_BOOT);
    vTaskDelay(pdMS_TO_TICKS(2000));
    
    // Connect to WiFi
    oled_ui_show_page(PAGE_CONNECTING);
    ret = wifi_manager_start();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to connect to WiFi");
        oled_ui_show_page(PAGE_IDLE);
    }
    
    // Main loop - update game state periodically
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(100));
        
        if (s_registered) {
            // Update display with current state
            const game_context_t *ctx = game_state_get_context();
            if (ctx->game_state == GAME_STATE_PLAYING) {
                oled_ui_update_game(ctx->hp, ctx->lives, ctx->ammo, 
                                 ctx->team_id, ctx->score);
            }
        }
    }
}
