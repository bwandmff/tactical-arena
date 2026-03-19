/**
 * @file vibration.c
 * @brief Vibration Motor Implementation
 */

#include "vibration.h"
#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/timers.h>
#include <esp_log.h>

static const char *TAG = "vibration";

#ifdef CONFIG_IDF_TARGET_ESP32S3
#define VIB_GPIO GPIO_NUM_12
#else
#define VIB_GPIO GPIO_NUM_9
#endif

static bool s_initialized = false;
static StaticTimer_t s_timer_buffer;
static TimerHandle_t s_timer = NULL;

static void vibration_timer_callback(TimerHandle_t xTimer) {
    (void)xTimer;
    gpio_set_level(VIB_GPIO, 0);
    ESP_LOGD(TAG, "Vibration stopped");
}

esp_err_t vibration_init(void) {
    if (s_initialized) return ESP_OK;
    
    ESP_LOGI(TAG, "Initializing vibration");
    
    gpio_set_direction(VIB_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(VIB_GPIO, 0);
    
    s_timer = xTimerCreateStatic("vibration", pdMS_TO_TICKS(1000),
                                 false, NULL, vibration_timer_callback,
                                 &s_timer_buffer);
    
    s_initialized = true;
    return ESP_OK;
}

esp_err_t vibration_deinit(void) {
    if (!s_initialized) return ESP_OK;
    
    vibration_stop();
    if (s_timer) {
        xTimerDelete(s_timer, 0);
        s_timer = NULL;
    }
    
    gpio_reset_pin(VIB_GPIO);
    s_initialized = false;
    
    return ESP_OK;
}

void vibration_vibrate(uint32_t duration_ms) {
    if (!s_initialized) return;
    
    // Stop any ongoing vibration
    xTimerStop(s_timer, 0);
    
    // Start vibration
    gpio_set_level(VIB_GPIO, 1);
    
    // Set timer to stop vibration
    xTimerChangePeriod(s_timer, pdMS_TO_TICKS(duration_ms), 0);
    xTimerStart(s_timer, 0);
}

void vibration_stop(void) {
    if (!s_initialized) return;
    gpio_set_level(VIB_GPIO, 0);
    xTimerStop(s_timer, 0);
}
