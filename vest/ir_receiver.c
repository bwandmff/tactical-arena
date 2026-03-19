/**
 * @file ir_receiver.c
 * @brief IR Receiver Implementation
 */

#include "ir_receiver.h"
#include "vest_config.h"
#include <driver/gpio.h>
#include <driver/adc.h>
#include <driver/rmt.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_timer.h>
#include <esp_log.h>
#include <string.h>

static const char *TAG = "ir_receiver";

// GPIO pins for IR sensors
static const gpio_num_t s_ir_gpios[] = {
    GPIO_IR_SENSOR_0, GPIO_IR_SENSOR_1, GPIO_IR_SENSOR_2, GPIO_IR_SENSOR_3,
    GPIO_IR_SENSOR_4, GPIO_IR_SENSOR_5, GPIO_IR_SENSOR_6, GPIO_IR_SENSOR_7
};

#define IR_SENSOR_COUNT (sizeof(s_ir_gpios) / sizeof(s_ir_gpios[0]))

// Zone mapping (front 4, back 4)
static const uint8_t s_zone_map[IR_SENSOR_COUNT] = {
    ZONE_HEAD, ZONE_CHEST, ZONE_CHEST, ZONE_HEAD,
    ZONE_HEAD, ZONE_BACK,  ZONE_BACK,  ZONE_HEAD
};

static bool s_initialized = false;
static bool s_enabled = false;
static bool s_task_running = false;
static TaskHandle_t s_task_handle = NULL;

static hit_callback_t s_hit_cb = NULL;
static void *s_cb_arg = NULL;

// Hit detection state
typedef struct {
    uint32_t last_hit_time;
    uint8_t  shooter_id;
    uint8_t  team_id;
    uint8_t  damage;
} hit_state_t;

static hit_state_t s_hit_state;

// RMT RX channel for IR demodulation
#define IR_RMT_RX_CHANNEL  1

// ----------------------------------------------------------------------------
// Static Functions
// ----------------------------------------------------------------------------

static uint8_t ir_decode(uint32_t raw_data) {
    // Simplified decoding - extract player ID from IR packet
    // Protocol: [Team(2)] [PlayerID(8)] [Weapon(4)] [Damage(4)] [Reserved(6)] [Checksum(8)]
    
    uint8_t team = (raw_data >> 30) & 0x03;
    uint8_t player_id = (raw_data >> 22) & 0xFF;
    uint8_t weapon = (raw_data >> 18) & 0x0F;
    uint8_t damage = (raw_data >> 14) & 0x0F;
    
    // Validate checksum
    uint8_t checksum = 0;
    checksum ^= (raw_data >> 24) & 0xFF;
    checksum ^= (raw_data >> 16) & 0xFF;
    checksum ^= (raw_data >> 8) & 0xFF;
    
    if (checksum != (raw_data & 0xFF)) {
        return 0;  // Invalid
    }
    
    (void)weapon;  // Unused for now
    
    // Return player ID (0 means invalid)
    return player_id;
}

static void ir_recv_task(void *params) {
    (void)params;
    
    ESP_LOGI(TAG, "IR receiver task started");
    
    uint32_t last_process_time = 0;
    
    while (s_task_running) {
        // Scan all IR sensors
        for (int i = 0; i < IR_SENSOR_COUNT; i++) {
            int adc_value = adc1_get_raw(ADC1_CHANNEL_0 + i);
            
            if (adc_value > IR_RECEIVER_THRESHOLD) {
                uint32_t now = esp_timer_get_time() / 1000;
                
                // Debounce - same sensor can't trigger again within 100ms
                if (now - last_process_time < 100) continue;
                
                // For now, simulate hit detection
                // In real implementation, would use RMT to decode IR signal
                uint8_t player_id = s_hit_state.shooter_id;
                uint8_t zone = s_zone_map[i];
                
                if (player_id > 0 && s_hit_cb) {
                    ESP_LOGI(TAG, "Hit detected! Zone=%d, Shooter=%d", zone, player_id);
                    s_hit_cb(player_id, s_hit_state.team_id, zone, 
                            s_hit_state.damage, s_cb_arg);
                }
                
                last_process_time = now;
            }
        }
        
        vTaskDelay(pdMS_TO_TICKS(10));  // 10ms scan period
    }
    
    vTaskDelete(NULL);
}

static void adc_init(void) {
    // Initialize ADC1 for IR sensor reading
    adc1_config_width(ADC_WIDTH_BIT_12);
    
    for (int i = 0; i < IR_SENSOR_COUNT; i++) {
        adc1_config_channel_atten(ADC1_CHANNEL_0 + i, ADC_ATTEN_DB_11);
    }
}

// ----------------------------------------------------------------------------
// Public API
// ----------------------------------------------------------------------------

esp_err_t ir_receiver_init(void) {
    if (s_initialized) {
        return ESP_OK;
    }
    
    ESP_LOGI(TAG, "Initializing IR receiver");
    
    // Configure GPIO pins
    for (int i = 0; i < IR_SENSOR_COUNT; i++) {
        gpio_set_direction(s_ir_gpios[i], GPIO_MODE_INPUT);
        gpio_set_pull_mode(s_ir_gpios[i], GPIO_PULLDOWN_ONLY);
    }
    
    // Initialize ADC
    adc_init();
    
    // Initialize RMT for IR demodulation
    rmt_config_t rmt_rx_config = {
        .rmode = RMT_MODE_RX,
        .channel = IR_RMT_RX_CHANNEL,
        .gpio_num = s_ir_gpios[0],  // Use first sensor for RMT
        .clk_div = 80,  // 1us per tick at 80MHz
        .mem_block_num = 1,
        .threshold = 0,
    };
    
    // RMT RX initialization would go here
    // For simplicity, using ADC polling method
    
    s_enabled = true;
    s_task_running = true;
    
    xTaskCreatePinnedToCore(ir_recv_task, "ir_recv", TASK_STACK_IR, NULL,
                           TASK_PRIORITY_IR, &s_task_handle);
    
    s_initialized = true;
    ESP_LOGI(TAG, "IR receiver initialized");
    
    return ESP_OK;
}

esp_err_t ir_receiver_deinit(void) {
    if (!s_initialized) {
        return ESP_OK;
    }
    
    s_task_running = false;
    
    if (s_task_handle) {
        vTaskDelete(s_task_handle);
        s_task_handle = NULL;
    }
    
    // Reset GPIO pins
    for (int i = 0; i < IR_SENSOR_COUNT; i++) {
        gpio_reset_pin(s_ir_gpios[i]);
    }
    
    s_initialized = false;
    
    return ESP_OK;
}

void ir_receiver_on_hit(hit_callback_t cb, void *arg) {
    s_hit_cb = cb;
    s_cb_arg = arg;
}

void ir_receiver_set_enable(bool enable) {
    s_enabled = enable;
}

bool ir_receiver_is_enabled(void) {
    return s_enabled;
}
