/**
 * @file sound.c
 * @brief Sound Effects Implementation
 */

#include "sound.h"
#include <driver/gpio.h>
#include <driver/ledc.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_log.h>

static const char *TAG = "sound";

#ifdef CONFIG_IDF_TARGET_ESP32S3
#define SOUND_GPIO GPIO_NUM_10
#else
#define SOUND_GPIO GPIO_NUM_10
#endif

#define SOUND_TIMER_GROUP LEDC_TIMER_0
#define SOUND_CHANNEL LEDC_CHANNEL_0

static bool s_initialized = false;

// Sound frequencies for different effects
static const uint16_t s_shoot_freqs[] = {800, 600, 400};  // Descending tone
static const uint16_t s_hit_freqs[] = {200, 150};         // Low thud
static const uint16_t s_reload_freqs[] = {400, 600, 800, 1000};  // Ascending
static const uint16_t s_empty_freqs[] = {300};  // Single click
static const uint16_t s_start_freqs[] = {523, 659, 784};  // C-E-G chord
static const uint16_t s_gameover_freqs[] = {392, 330, 262, 196};  // Descending

esp_err_t sound_init(void) {
    if (s_initialized) return ESP_OK;
    
    ESP_LOGI(TAG, "Initializing sound");
    
    // Configure LEDC (PWM) for buzzer
    ledc_timer_config_t ledc_timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .timer_num = SOUND_TIMER_GROUP,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .freq_hz = 1000,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    
    ESP_ERROR_CHECK(ledc_timer_config(&ledc_timer));
    
    ledc_channel_config_t ledc_channel = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = SOUND_CHANNEL,
        .timer_sel = SOUND_TIMER_GROUP,
        .gpio_num = SOUND_GPIO,
        .duty = 0,
        .hpoint = 0,
    };
    
    ESP_ERROR_CHECK(ledc_channel_config(&ledc_channel));
    
    s_initialized = true;
    return ESP_OK;
}

esp_err_t sound_deinit(void) {
    if (!s_initialized) return ESP_OK;
    
    ledc_stop(LEDC_LOW_SPEED_MODE, SOUND_CHANNEL, 0);
    gpio_reset_pin(SOUND_GPIO);
    
    s_initialized = false;
    return ESP_OK;
}

static void play_tone(uint16_t freq_hz, uint16_t duration_ms, uint16_t volume) {
    if (!s_initialized) return;
    
    // Set frequency
    ledc_set_freq(LEDC_LOW_SPEED_MODE, SOUND_TIMER_GROUP, freq_hz);
    
    // Set duty cycle (volume)
    uint32_t duty = (volume * 1023) / 100;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, SOUND_CHANNEL, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, SOUND_CHANNEL);
    
    vTaskDelay(pdMS_TO_TICKS(duration_ms));
    
    // Stop
    ledc_set_duty(LEDC_LOW_SPEED_MODE, SOUND_CHANNEL, 0);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, SOUND_CHANNEL);
}

static void play_sequence(const uint16_t *freqs, size_t count, size_t duration_ms) {
    if (!s_initialized) return;
    
    size_t per_note = duration_ms / count;
    
    for (size_t i = 0; i < count; i++) {
        play_tone(freqs[i], per_note, 50);
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

void sound_play_shoot(void) {
    play_sequence(s_shoot_freqs, sizeof(s_shoot_freqs)/sizeof(s_shoot_freqs[0]), 150);
}

void sound_play_hit(void) {
    play_sequence(s_hit_freqs, sizeof(s_hit_freqs)/sizeof(s_hit_freqs[0]), 200);
}

void sound_play_reload(void) {
    play_sequence(s_reload_freqs, sizeof(s_reload_freqs)/sizeof(s_reload_freqs[0]), 400);
}

void sound_play_empty(void) {
    play_tone(s_empty_freqs[0], 50, 30);
}

void sound_play_start(void) {
    play_sequence(s_start_freqs, sizeof(s_start_freqs)/sizeof(s_start_freqs[0]), 500);
}

void sound_play_gameover(void) {
    play_sequence(s_gameover_freqs, sizeof(s_gameover_freqs)/sizeof(s_gameover_freqs[0]), 800);
}

void sound_play(sound_effect_t effect) {
    switch (effect) {
        case SOUND_SHOOT: sound_play_shoot(); break;
        case SOUND_HIT: sound_play_hit(); break;
        case SOUND_RELOAD: sound_play_reload(); break;
        case SOUND_EMPTY: sound_play_empty(); break;
        case SOUND_START: sound_play_start(); break;
        case SOUND_GAMEOVER: sound_play_gameover(); break;
        default: break;
    }
}

void sound_beep(uint16_t freq_hz, uint16_t duration_ms) {
    play_tone(freq_hz, duration_ms, 50);
}
