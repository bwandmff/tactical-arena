/**
 * @file led_strip.c
 * @brief RGB LED Strip Implementation (WS2812B)
 */

#include "led_strip.h"
#include "vest_config.h"
#include <driver/gpio.h>
#include <driver/rmt.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_log.h>
#include <string.h>

static const char *TAG = "led_strip";

#define LED_RMT_TX_CHANNEL    0

// Color definitions (RGB)
typedef struct {
    uint8_t r, g, b;
} rgb_t;

static const rgb_t s_colors[] = {
    [COLOR_NONE]   = {0,   0,   0  },
    [COLOR_RED]    = {255, 0,   0  },
    [COLOR_BLUE]   = {0,   0,   255},
    [COLOR_GREEN]  = {0,   255, 0  },
    [COLOR_YELLOW] = {255, 255, 0  },
    [COLOR_WHITE]  = {255, 255, 255},
    [COLOR_ORANGE] = {255, 128, 0  },
    [COLOR_PURPLE] = {128, 0,   128},
};

static bool s_initialized = false;
static uint8_t s_pixels[LED_COUNT][3];
static uint8_t s_brightness = 255;
static TaskHandle_t s_task_handle = NULL;
static bool s_effect_running = false;

// ----------------------------------------------------------------------------
// WS2812B RMT Output
// ----------------------------------------------------------------------------

static void ws2812_write_bytes(uint8_t *data, size_t len) {
    // WS2812B timing: T0H=0.35us, T0L=0.8us, T1H=0.7us, T1L=0.6us
    // Using RMT transmitter
    
    rmt_item32_t items[32];
    memset(items, 0, sizeof(items));
    
    size_t item_idx = 0;
    
    for (size_t i = 0; i < len && item_idx < 32; i++) {
        uint8_t byte = data[i];
        
        for (int bit = 7; bit >= 0 && item_idx < 32; bit--) {
            bool is_one = (byte >> bit) & 0x01;
            
            if (is_one) {
                // T1H + T1L
                items[item_idx].level0 = 1;
                items[item_idx].duration0 = 9;  // ~0.7us at 80MHz/div8
                items[item_idx].level1 = 0;
                items[item_idx].duration1 = 6;  // ~0.6us
            } else {
                // T0H + T0L
                items[item_idx].level0 = 1;
                items[item_idx].duration0 = 4;   // ~0.35us
                items[item_idx].level1 = 0;
                items[item_idx].duration1 = 8;  // ~0.8us
            }
            item_idx++;
        }
    }
    
    if (item_idx > 0) {
        rmt_write_items(LED_RMT_TX_CHANNEL, items, item_idx, true);
    }
}

static void led_strip_write(void) {
    uint8_t data[LED_COUNT * 3];
    
    for (int i = 0; i < LED_COUNT; i++) {
        uint8_t r = (s_pixels[i][0] * s_brightness) >> 8;
        uint8_t g = (s_pixels[i][1] * s_brightness) >> 8;
        uint8_t b = (s_pixels[i][2] * s_brightness) >> 8;
        
        // WS2812B is GRB format
        data[i * 3 + 0] = g;
        data[i * 3 + 1] = r;
        data[i * 3 + 2] = b;
    }
    
    ws2812_write_bytes(data, sizeof(data));
}

// ----------------------------------------------------------------------------
// Effects Task
// ----------------------------------------------------------------------------

static void led_effect_task(void *params) {
    uint32_t effect = *(uint32_t *)params;
    free(params);
    
    s_effect_running = true;
    
    if (effect == 1) {
        // Hit effect - flash white then return to team color
        for (int flash = 0; flash < 3; flash++) {
            for (int i = 0; i < LED_COUNT; i++) {
                s_pixels[i][0] = 255;
                s_pixels[i][1] = 255;
                s_pixels[i][2] = 255;
            }
            led_strip_write();
            vTaskDelay(pdMS_TO_TICKS(100));
            
            led_strip_clear();
            led_strip_write();
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    } else if (effect == 2) {
        // Team animation - breathe effect
        for (int breath = 0; breath < 10; breath++) {
            uint8_t intensity = (breath < 5) ? (breath * 50) : ((10 - breath) * 50);
            for (int i = 0; i < LED_COUNT; i++) {
                s_pixels[i][0] = intensity;
                s_pixels[i][1] = 0;
                s_pixels[i][2] = intensity;
            }
            led_strip_write();
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }
    
    s_effect_running = false;
    vTaskDelete(NULL);
}

// ----------------------------------------------------------------------------
// Public API
// ----------------------------------------------------------------------------

esp_err_t led_strip_init(void) {
    if (s_initialized) return ESP_OK;
    
    ESP_LOGI(TAG, "Initializing LED strip");
    
    // Configure GPIO
    gpio_set_direction(GPIO_LED_STRIP, GPIO_MODE_OUTPUT);
    
    // Configure RMT
    rmt_config_t rmt_tx_config = {
        .rmode = RMT_MODE_TX,
        .channel = LED_RMT_TX_CHANNEL,
        .gpio_num = GPIO_LED_STRIP,
        .clk_div = 8,  // 80MHz / 8 = 10MHz (0.1us per tick)
        .mem_block_num = 1,
        .tx_config = {
            .carrier_freq_hz = 0,
            .carrier_level = (rmt_carrier_level_t)0,
            .idle_level = (rmt_idle_level_t)0,
            .loop_en = false,
        },
    };
    
    ESP_ERROR_CHECK(rmt_config(&rmt_tx_config));
    ESP_ERROR_CHECK(rmt_driver_install(rmt_tx_config.channel, 0, 0));
    
    memset(s_pixels, 0, sizeof(s_pixels));
    led_strip_write();
    
    s_initialized = true;
    ESP_LOGI(TAG, "LED strip initialized");
    
    return ESP_OK;
}

esp_err_t led_strip_deinit(void) {
    if (!s_initialized) return ESP_OK;
    
    led_strip_clear();
    led_strip_write();
    
    rmt_driver_uninstall(LED_RMT_TX_CHANNEL);
    gpio_reset_pin(GPIO_LED_STRIP);
    
    s_initialized = false;
    
    return ESP_OK;
}

void led_strip_set_color(led_color_t color) {
    if (!s_initialized || color >= sizeof(s_colors) / sizeof(s_colors[0])) return;
    
    const rgb_t *c = &s_colors[color];
    for (int i = 0; i < LED_COUNT; i++) {
        s_pixels[i][0] = c->r;
        s_pixels[i][1] = c->g;
        s_pixels[i][2] = c->b;
    }
    led_strip_write();
}

void led_strip_set_pixel(uint8_t index, led_color_t color) {
    if (!s_initialized || index >= LED_COUNT) return;
    if (color >= sizeof(s_colors) / sizeof(s_colors[0])) return;
    
    const rgb_t *c = &s_colors[color];
    s_pixels[index][0] = c->r;
    s_pixels[index][1] = c->g;
    s_pixels[index][2] = c->b;
}

void led_strip_set_rgb(uint8_t r, uint8_t g, uint8_t b) {
    if (!s_initialized) return;
    
    for (int i = 0; i < LED_COUNT; i++) {
        s_pixels[i][0] = r;
        s_pixels[i][1] = g;
        s_pixels[i][2] = b;
    }
    led_strip_write();
}

void led_strip_clear(void) {
    if (!s_initialized) return;
    
    memset(s_pixels, 0, sizeof(s_pixels));
}

void led_strip_set_brightness(uint8_t brightness) {
    s_brightness = brightness;
}

void led_strip_show(void) {
    if (!s_initialized) return;
    led_strip_write();
}

void led_strip_play_hit_effect(void) {
    if (s_effect_running) return;
    
    uint32_t *effect = malloc(sizeof(uint32_t));
    *effect = 1;
    xTaskCreate(led_effect_task, "led_effect", 2048, effect, 3, &s_task_handle);
}

void led_strip_play_team_animation(uint8_t team_id) {
    if (s_effect_running) return;
    
    uint32_t *effect = malloc(sizeof(uint32_t));
    *effect = 2;
    xTaskCreate(led_effect_task, "led_effect", 2048, effect, 3, &s_task_handle);
}
