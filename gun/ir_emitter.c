/**
 * @file ir_emitter.c
 * @brief IR LED Emitter Implementation
 */

#include "ir_emitter.h"
#include "gun_config.h"
#include <driver/gpio.h>
#include <driver/ledc.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_timer.h>
#include <esp_log.h>

static const char *TAG = "ir_emitter";

// IR timing constants (microseconds)
#define IR_LEADER_HIGH_US     4000
#define IR_LEADER_LOW_US      2000
#define IR_BIT1_HIGH_US       1000
#define IR_BIT1_LOW_US        500
#define IR_BIT0_HIGH_US       500
#define IR_BIT0_LOW_US        500
#define IR_SHORT_PAUSE_US     500

static bool s_initialized = false;
static bool s_transmitting = false;
static uint8_t s_power_percent = 100;
static TaskHandle_t s_send_task = NULL;

// GPIO pins for IR LEDs
static const gpio_num_t s_ir_gpios[] = {
    GPIO_IR_EMIT_1,
    GPIO_IR_EMIT_2,
    GPIO_IR_EMIT_3,
    GPIO_IR_EMIT_4,
    GPIO_IR_EMIT_5
};

#define IR_GPIO_COUNT (sizeof(s_ir_gpios) / sizeof(s_ir_gpios[0]))

// RMT channel for IR modulation
#define IR_RMT_TX_CHANNEL    0

// ----------------------------------------------------------------------------
// Static Functions
// ----------------------------------------------------------------------------

static void ir_gpio_init(void) {
    for (int i = 0; i < IR_GPIO_COUNT; i++) {
        gpio_set_direction(s_ir_gpios[i], GPIO_MODE_OUTPUT);
        gpio_set_level(s_ir_gpios[i], 0);
    }
}

static void ir_gpio_deinit(void) {
    for (int i = 0; i < IR_GPIO_COUNT; i++) {
        gpio_reset_pin(s_ir_gpios[i]);
    }
}

static void ir_emit_pulse(void) {
    // Drive all IR LEDs high for carrier modulation
    for (int i = 0; i < IR_GPIO_COUNT; i++) {
        gpio_set_level(s_ir_gpios[i], 1);
    }
    
    // Actual modulation is done via rapid on/off in task
}

static void ir_emit_off(void) {
    for (int i = 0; i < IR_GPIO_COUNT; i++) {
        gpio_set_level(s_ir_gpios[i], 0);
    }
}

static void ir_send_bit(bool bit) {
    if (bit) {
        // Bit 1: 1000us high, 500us low
        ir_emit_pulse();
        ets_delay_us(IR_BIT1_HIGH_US);
        ir_emit_off();
        ets_delay_us(IR_BIT1_LOW_US);
    } else {
        // Bit 0: 500us high, 500us low
        ir_emit_pulse();
        ets_delay_us(IR_BIT0_HIGH_US);
        ir_emit_off();
        ets_delay_us(IR_BIT0_LOW_US);
    }
}

static void ir_send_leader(void) {
    // Leader: 4000us high, 2000us low
    ir_emit_pulse();
    ets_delay_us(IR_LEADER_HIGH_US);
    ir_emit_off();
    ets_delay_us(IR_LEADER_LOW_US);
}

static void ir_send_byte(uint8_t byte) {
    // Send MSB first
    for (int i = 7; i >= 0; i--) {
        ir_send_bit((byte >> i) & 0x01);
    }
}

static void ir_send_data(const uint8_t *data, size_t len) {
    ir_send_leader();
    
    // Send data bytes
    for (size_t i = 0; i < len; i++) {
        ir_send_byte(data[i]);
        ets_delay_us(IR_SHORT_PAUSE_US);
    }
    
    // Send stop bit
    ir_emit_off();
}

static void ir_send_task_func(void *params) {
    uint32_t packet = *(uint32_t *)params;
    uint8_t bits = *(uint8_t *)((uint8_t *)params + sizeof(uint32_t));
    
    s_transmitting = true;
    
    // Encode: Leader + Team(2bits) + PlayerID(8bits) + Weapon(4bits) + Damage(4bits) + Check(8bits) + Stop
    uint8_t encoded[4];
    encoded[0] = (packet >> 24) & 0xFF;  // Team + Player high
    encoded[1] = (packet >> 16) & 0xFF;  // Player low + Weapon
    encoded[2] = (packet >> 8) & 0xFF;   // Damage + Flags
    encoded[3] = packet & 0xFF;          // Checksum
    
    ir_send_data(encoded, 4);
    
    s_transmitting = false;
    vTaskDelete(NULL);
}

// ----------------------------------------------------------------------------
// Public API
// ----------------------------------------------------------------------------

esp_err_t ir_emitter_init(void) {
    if (s_initialized) {
        return ESP_OK;
    }
    
    ESP_LOGI(TAG, "Initializing IR emitter");
    
    ir_gpio_init();
    
    s_initialized = true;
    ESP_LOGI(TAG, "IR emitter initialized");
    
    return ESP_OK;
}

esp_err_t ir_emitter_deinit(void) {
    if (!s_initialized) {
        return ESP_OK;
    }
    
    ir_gpio_off();
    ir_gpio_deinit();
    
    s_initialized = false;
    
    return ESP_OK;
}

ir_status_t ir_emitter_send(uint32_t data, uint8_t bits) {
    if (!s_initialized) {
        return IR_ERR_NOT_INITIALIZED;
    }
    
    if (s_transmitting) {
        return IR_ERR_HW_FAILURE;
    }
    
    // Create packet with timing-critical sending
    s_transmitting = true;
    
    // Calculate checksum (simple XOR)
    uint8_t checksum = 0;
    for (int i = 0; i < bits / 8; i++) {
        checksum ^= (data >> (i * 8)) & 0xFF;
    }
    
    // Build packet
    uint8_t packet[5];
    packet[0] = 0xAA;  // Leader
    for (int i = 0; i < 4; i++) {
        packet[i + 1] = (data >> ((3 - i) * 8)) & 0xFF;
    }
    
    // Send with task for non-blocking
    ir_send_data(packet, 5);
    
    s_transmitting = false;
    
    return IR_OK;
}

ir_status_t ir_emitter_send_shot(uint8_t shooter_id, uint8_t team_id,
                                  uint8_t weapon_id, uint8_t damage) {
    if (!s_initialized) {
        return IR_ERR_NOT_INITIALIZED;
    }
    
    // Build 32-bit shot packet:
    // [Team(2)] [PlayerID(8)] [Weapon(4)] [Damage(4)] [Reserved(6)] [Checksum(8)]
    
    uint32_t packet = 0;
    packet |= ((uint32_t)(team_id & 0x03)) << 30;
    packet |= ((uint32_t)(shooter_id & 0xFF)) << 22;
    packet |= ((uint32_t)(weapon_id & 0x0F)) << 18;
    packet |= ((uint32_t)(damage & 0x0F)) << 14;
    
    // Calculate checksum
    uint8_t checksum = 0;
    checksum ^= (packet >> 24) & 0xFF;
    checksum ^= (packet >> 16) & 0xFF;
    checksum ^= (packet >> 8) & 0xFF;
    packet |= checksum;
    
    return ir_emitter_send(packet, 32);
}

bool ir_emitter_is_transmitting(void) {
    return s_transmitting;
}

void ir_emitter_set_power(uint8_t power_percent) {
    s_power_percent = (power_percent > 100) ? 100 : power_percent;
}
