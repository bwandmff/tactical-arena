/**
 * @file main.c
 * @brief V-Pro Vest Main Entry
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

#include "protocol.h"
#include "wifi_manager.h"
#include "game_state.h"
#include "ir_receiver.h"
#include "led_strip.h"
#include "vibration.h"

static const char *TAG = "main";

// Configuration
#define WIFI_SSID     "TacticalArena"
#define WIFI_PASS     "arena2026"
#define SERVER_IP     "192.168.1.100"
#define SERVER_PORT   9001

static uint32_t s_device_id = 0;
static bool s_registered = false;

// ============================================================================
// Callbacks
// ============================================================================

static void on_hit_received(uint8_t shooter_id, uint8_t team_id, 
                           uint8_t zone, uint8_t damage, void *arg) {
    (void)arg;
    
    const game_context_t *ctx = game_state_get_context();
    
    // Don't register hits from same team (friendly fire off by default)
    if (ctx->team_id == team_id) return;
    
    // Apply hit to game state
    game_state_receive_hit(shooter_id, zone, damage);
    
    // Send hit report to server
    protocol_message_t msg;
    protocol_create_hit(&msg, s_device_id, ctx->player_id, shooter_id, zone, damage,
                       ctx->hp, ctx->lives);
    wifi_manager_send(&msg);
    
    // Visual/haptic feedback
    led_strip_play_hit_effect();
    vibration_vibrate(damage * 20);  // Vibration proportional to damage
    
    ESP_LOGI(TAG, "HIT! Shooter=%d, Zone=%d, Damage=%d, HP=%d, Lives=%d",
             shooter_id, zone, damage, ctx->hp, ctx->lives);
}

static void on_wifi_connected(void) {
    ESP_LOGI(TAG, "WiFi connected");
    
    // Send registration
    protocol_message_t msg;
    const game_context_t *ctx = game_state_get_context();
    protocol_create_register(&msg, s_device_id, DEVICE_TYPE_VEST, ctx->team_id, ctx->player_id);
    wifi_manager_send(&msg);
    
    s_registered = true;
}

static void on_wifi_disconnected(void) {
    ESP_LOGI(TAG, "WiFi disconnected");
    s_registered = false;
}

static void on_game_message(const protocol_message_t *msg, void *arg) {
    (void)arg;
    
    switch (msg->header.msg_type) {
        case MSG_GAME_START: {
            const game_start_payload_t *p = &msg->payload.game_start;
            game_state_start(p->game_id, p->game_mode, p->duration, p->init_hp, p->init_lives);
            game_state_set_player(p->player_id, p->team_id);
            
            // Set team color on LED
            if (p->team_id == TEAM_RED) {
                led_strip_set_color(COLOR_RED);
            } else {
                led_strip_set_color(COLOR_BLUE);
            }
            
            vibration_vibrate(500);  // Long vibration to signal game start
            ESP_LOGI(TAG, "Game started! Team=%d, Player=%d, HP=%d, Lives=%d",
                     p->team_id, p->player_id, p->init_hp, p->init_lives);
            break;
        }
        
        case MSG_GAME_OVER: {
            const game_over_payload_t *p = &msg->payload.game_over;
            game_state_end(p->winner_team);
            
            // Victory/defeat animation
            if (p->winner_team == game_state_get_context()->team_id) {
                // Victory - green pulse
                led_strip_set_color(COLOR_GREEN);
            } else {
                // Defeat - red
                led_strip_set_color(COLOR_RED);
            }
            
            ESP_LOGI(TAG, "Game over! Winner=Team%d, Rank=%d, Score=%d",
                     p->winner_team, p->player_rank, p->score);
            break;
        }
        
        case MSG_HP_UPDATE: {
            const hp_update_payload_t *p = &msg->payload.hp_update;
            ESP_LOGI(TAG, "HP Update: HP=%d, Lives=%d, Status=%d",
                     p->hp, p->lives, p->status);
            
            // Update LED based on HP percentage
            if (p->hp > 60) {
                // Healthy - team color
                uint8_t team = game_state_get_context()->team_id;
                led_strip_set_color(team == TEAM_RED ? COLOR_RED : COLOR_BLUE);
            } else if (p->hp > 30) {
                // Warning - yellow
                led_strip_set_color(COLOR_YELLOW);
            } else {
                // Critical - flash red
                led_strip_set_color(COLOR_ORANGE);
            }
            break;
        }
        
        case MSG_DEVICE_CTRL: {
            const device_ctrl_payload_t *p = &msg->payload.ctrl;
            switch (p->command) {
                case 0x01:  // Vibrate
                    vibration_vibrate(p->value);
                    break;
                case 0x02:  // LED
                    led_strip_set_color(p->param);
                    break;
                case 0x03:  // Enable/disable
                    ir_receiver_set_enable(p->param);
                    break;
            }
            break;
        }
        
        default:
            break;
    }
}

static void on_hp_changed(uint8_t hp, uint8_t lives) {
    ESP_LOGI(TAG, "HP Changed: HP=%d, Lives=%d", hp, lives);
    
    if (lives == 0 || hp == 0) {
        // Player eliminated
        led_strip_clear();
        led_strip_show();
    }
}

// ============================================================================
// Main
// ============================================================================

void app_main(void) {
    ESP_LOGI(TAG, "===========================================");
    ESP_LOGI(TAG, "  Tactical Arena - V-Pro Vest v1.0");
    ESP_LOGI(TAG, "===========================================");
    
    // Initialize NVS
    ESP_ERROR_CHECK(nvs_flash_init());
    
    // Initialize modules
    protocol_init();
    game_state_init();
    
    // Get device ID
    s_device_id = wifi_manager_get_device_id();
    ESP_LOGI(TAG, "Device ID: %08X", s_device_id);
    
    // Initialize hardware
    ESP_ERROR_CHECK(ir_receiver_init());
    ESP_ERROR_CHECK(led_strip_init());
    ESP_ERROR_CHECK(vibration_init());
    
    // Register callbacks
    ir_receiver_on_hit(on_hit_received, NULL);
    game_state_on_hp_changed(on_hp_changed);
    
    // Initialize WiFi
    wifi_manager_init(WIFI_SSID, WIFI_PASS, SERVER_IP, SERVER_PORT);
    wifi_manager_on_connected(on_wifi_connected);
    wifi_manager_on_disconnected(on_wifi_disconnected);
    wifi_manager_on_message(on_game_message, NULL);
    
    // Connect
    ESP_ERROR_CHECK(wifi_manager_start());
    
    // Start-up animation
    led_strip_set_color(COLOR_WHITE);
    vTaskDelay(pdMS_TO_TICKS(500));
    led_strip_clear();
    led_strip_show();
    
    // Main loop
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(100));
        
        // Keep LED updated based on game state
        if (s_registered) {
            const game_context_t *ctx = game_state_get_context();
            
            if (ctx->game_state == GAME_STATE_PLAYING) {
                // Pulse effect while playing
                static int pulse = 0;
                pulse = (pulse + 1) % 100;
                uint8_t intensity = (pulse < 50) ? pulse * 5 : (100 - pulse) * 5;
                
                if (ctx->team_id == TEAM_RED) {
                    led_strip_set_rgb(intensity, 0, 0);
                } else {
                    led_strip_set_rgb(0, 0, intensity);
                }
            }
        }
    }
}
