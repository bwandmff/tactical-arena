/**
 * @file trigger.c
 * @brief Trigger Input Handler Implementation
 */

#include "trigger.h"
#include "gun_config.h"
#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_timer.h>
#include <esp_log.h>

static const char *TAG = "trigger";

static bool s_initialized = false;
static bool s_pressed = false;
static uint32_t s_press_time = 0;
static trigger_callback_t s_callback = NULL;
static void *s_callback_arg = NULL;
static TaskHandle_t s_task_handle = NULL;

// Debounce time in ms
#define TRIGGER_DEBOUNCE_MS  20
#define TRIGGER_SCAN_PERIOD_MS 10

static void trigger_task(void *params) {
    bool last_state = false;
    uint32_t last_change_time = 0;
    
    while (true) {
        bool current_state = gpio_get_level(GPIO_TRIGGER) == 0;  // Active low
        
        uint32_t now = esp_timer_get_time() / 1000;
        
        if (current_state != last_state) {
            last_change_time = now;
            last_state = current_state;
        }
        
        // Debounce check
        if ((now - last_change_time) >= TRIGGER_DEBOUNCE_MS) {
            if (current_state != s_pressed) {
                s_pressed = current_state;
                
                if (s_pressed) {
                    s_press_time = now;
                    
                    // Press event
                    if (s_callback) {
                        s_callback(TRIGGER_EVENT_PRESS, 0, s_callback_arg);
                    }
                } else {
                    // Release event
                    uint32_t hold_time = now - s_press_time;
                    if (s_callback) {
                        s_callback(TRIGGER_EVENT_RELEASE, hold_time, s_callback_arg);
                    }
                }
            }
        }
        
        // Hold event (every 100ms while pressed)
        if (s_pressed && s_callback) {
            uint32_t hold_time = now - s_press_time;
            if (hold_time > 100 && (hold_time % 100) < TRIGGER_SCAN_PERIOD_MS) {
                s_callback(TRIGGER_EVENT_HOLD, hold_time, s_callback_arg);
            }
        }
        
        vTaskDelay(pdMS_TO_TICKS(TRIGGER_SCAN_PERIOD_MS));
    }
}

esp_err_t trigger_init(void) {
    if (s_initialized) {
        return ESP_OK;
    }
    
    ESP_LOGI(TAG, "Initializing trigger");
    
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << GPIO_TRIGGER),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    
    esp_err_t ret = gpio_config(&io_conf);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to configure trigger GPIO");
        return ret;
    }
    
    s_pressed = false;
    s_press_time = 0;
    
    xTaskCreatePinnedToCore(trigger_task, "trigger", 2048, NULL, 
                           TASK_PRIORITY_TRIGGER, &s_task_handle);
    
    s_initialized = true;
    ESP_LOGI(TAG, "Trigger initialized");
    
    return ESP_OK;
}

esp_err_t trigger_deinit(void) {
    if (!s_initialized) {
        return ESP_OK;
    }
    
    if (s_task_handle) {
        vTaskDelete(s_task_handle);
        s_task_handle = NULL;
    }
    
    gpio_reset_pin(GPIO_TRIGGER);
    
    s_initialized = false;
    
    return ESP_OK;
}

void trigger_on_event(trigger_callback_t callback, void *arg) {
    s_callback = callback;
    s_callback_arg = arg;
}

bool trigger_is_pressed(void) {
    return s_pressed;
}

uint32_t trigger_get_hold_time_ms(void) {
    if (!s_pressed) return 0;
    return (esp_timer_get_time() / 1000) - s_press_time;
}
