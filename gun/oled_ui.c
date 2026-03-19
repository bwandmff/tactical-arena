/**
 * @file oled_ui.c
 * @brief OLED Display UI Implementation
 */

#include "oled_ui.h"
#include "gun_config.h"
#include <driver/gpio.h>
#include <driver/i2c.h>
#include <esp_log.h>
#include <string.h>
#include "font.h"  // Simple 8x16 font

static const char *TAG = "oled_ui";

// I2C configuration
#define I2C_MASTER_NUM         I2C_NUM_0
#define I2C_MASTER_SCL_IO      GPIO_OLED_SCL
#define I2C_MASTER_SDA_IO      GPIO_OLED_SDA
#define I2C_MASTER_FREQ_HZ     OLED_I2C_FREQ

// OLED commands
#define OLED_CMD   0x00
#define OLED_DATA  0x40

#define OLED_ADDR  0x3C

// Display dimensions
#define WIDTH      128
#define HEIGHT     64
#define PAGE_HEIGHT 8

// ============================================================================
// Static Variables
// ============================================================================

static bool s_initialized = false;
static uint8_t s_display_buffer[WIDTH * HEIGHT / 8];
static oled_page_t s_current_page = PAGE_BOOT;

// ============================================================================
// I2C Functions
// ============================================================================

static esp_err_t i2c_master_init(void) {
    int i2c_master_port = I2C_MASTER_NUM;
    
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = I2C_MASTER_SDA_IO,
        .scl_io_num = I2C_MASTER_SCL_IO,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_MASTER_FREQ_HZ,
    };
    
    esp_err_t err = i2c_param_config(i2c_master_port, &conf);
    if (err != ESP_OK) return err;
    
    return i2c_driver_install(i2c_master_port, conf.mode, 0, 0, 0);
}

static void oled_send_cmd(uint8_t cmd) {
    i2c_cmd_handle_t handle = i2c_cmd_link_create();
    i2c_master_start(handle);
    i2c_master_write_byte(handle, (OLED_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(handle, OLED_CMD, true);
    i2c_master_write_byte(handle, cmd, true);
    i2c_master_stop(handle);
    i2c_master_cmd_begin(I2C_MASTER_NUM, handle, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(handle);
}

static void oled_send_data(uint8_t *data, size_t len) {
    i2c_cmd_handle_t handle = i2c_cmd_link_create();
    i2c_master_start(handle);
    i2c_master_write_byte(handle, (OLED_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(handle, OLED_DATA, true);
    i2c_master_write(handle, data, len, true);
    i2c_master_stop(handle);
    i2c_master_cmd_begin(I2C_MASTER_NUM, handle, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(handle);
}

// ============================================================================
// Display Functions
// ============================================================================

static void oled_init_sequence(void) {
    oled_send_cmd(0xAE);  // Display off
    oled_send_cmd(0xD5);  // Set display clock
    oled_send_cmd(0x80);
    oled_send_cmd(0xA8);  // Set multiplex
    oled_send_cmd(0x3F);  // 64 lines
    oled_send_cmd(0xD3);  // Set display offset
    oled_send_cmd(0x00);
    oled_send_cmd(0x40);  // Set start line
    oled_send_cmd(0x8D);  // Charge pump
    oled_send_cmd(0x14);
    oled_send_cmd(0x20);  // Memory mode
    oled_send_cmd(0x02);  // Page addressing
    oled_send_cmd(0xA1);  // Segment remap
    oled_send_cmd(0xC8);  // Com scan direction
    oled_send_cmd(0xDA);  // Set COM pins
    oled_send_cmd(0x12);
    oled_send_cmd(0x81);  // Contrast
    oled_send_cmd(0xCF);
    oled_send_cmd(0xD9);  // Set pre-charge
    oled_send_cmd(0xF1);
    oled_send_cmd(0xDB);  // VCOMH
    oled_send_cmd(0x40);
    oled_send_cmd(0xA4);  // Display on
    oled_send_cmd(0xA6);  // Normal display
    oled_send_cmd(0xAF);  // Display on
}

static void oled_set_pos(uint8_t x, uint8_t y) {
    oled_send_cmd(0xB0 + y);
    oled_send_cmd(x & 0x0F);
    oled_send_cmd(0x10 + (x >> 4));
}

static void oled_clear_buffer(void) {
    memset(s_display_buffer, 0, sizeof(s_display_buffer));
}

static void oled_refresh(void) {
    for (uint8_t page = 0; page < 8; page++) {
        oled_set_pos(0, page);
        oled_send_data(&s_display_buffer[page * WIDTH], WIDTH);
    }
}

// ============================================================================
// Draw Functions
// ============================================================================

static void draw_char(uint8_t x, uint8_t y, char c) {
    if (c < ' ' || c > '~') return;
    
    const uint8_t *glyph = font_8x16[c - ' '];
    
    for (uint8_t i = 0; i < 8; i++) {
        uint8_t col = x + i;
        if (col >= WIDTH) break;
        
        for (uint8_t j = 0; j < 2; j++) {
            uint8_t page = (y / 8) + j;
            if (page >= 8) break;
            
            uint8_t byte = glyph[i] | (j == 1 ? glyph[i + 8] : 0);
            s_display_buffer[page * WIDTH + col] |= byte;
        }
    }
}

static void draw_string(uint8_t x, uint8_t y, const char *str) {
    while (*str) {
        draw_char(x, y, *str++);
        x += 8;
        if (x >= WIDTH) break;
    }
}

static void draw_rect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, bool fill) {
    for (uint8_t i = 0; i < w; i++) {
        for (uint8_t j = 0; j < h; j++) {
            uint8_t px = x + i;
            uint8_t py = y + j;
            if (px >= WIDTH || py >= HEIGHT) continue;
            
            if (fill || i == 0 || i == w-1 || j == 0 || j == h-1) {
                uint8_t page = py / 8;
                uint8_t bit = py % 8;
                s_display_buffer[page * WIDTH + px] |= (1 << bit);
            }
        }
    }
}

static void draw_hp_bar(uint8_t x, uint8_t y, uint8_t width, uint8_t hp, uint8_t max_hp) {
    uint8_t fill_width = (hp * width) / max_hp;
    
    // Background
    draw_rect(x, y, width, 8, false);
    
    // Fill (green to red based on HP)
    if (fill_width > 0) {
        if (hp > 60) {
            // Green
            for (uint8_t i = 0; i < fill_width; i++) {
                s_display_buffer[(y/8) * WIDTH + x + i] |= 0x0C;
                if (y % 8 != 0) {
                    s_display_buffer[((y/8)+1) * WIDTH + x + i] |= 0xE0;
                }
            }
        } else if (hp > 30) {
            // Yellow
            for (uint8_t i = 0; i < fill_width; i++) {
                s_display_buffer[(y/8) * WIDTH + x + i] |= 0x1C;
            }
        } else {
            // Red (blinking handled by caller)
            for (uint8_t i = 0; i < fill_width; i++) {
                s_display_buffer[(y/8) * WIDTH + x + i] |= 0xE0;
            }
        }
    }
}

// ============================================================================
// Page Renderers
// ============================================================================

static void render_boot(void) {
    oled_clear_buffer();
    draw_string(20, 20, "TACTICAL");
    draw_string(28, 40, "ARENA");
    draw_string(40, 56, "v1.0");
    oled_refresh();
}

static void render_connecting(void) {
    oled_clear_buffer();
    draw_string(30, 20, "CONNECTING");
    draw_string(20, 40, "Please wait...");
    oled_refresh();
}

static void render_idle(void) {
    oled_clear_buffer();
    draw_string(20, 10, "TACTICAL ARENA");
    draw_rect(0, 20, 128, 30, false);
    draw_string(10, 30, "Waiting for");
    draw_string(10, 45, "game start...");
    oled_refresh();
}

static void render_waiting(void) {
    oled_clear_buffer();
    draw_string(10, 10, "GAME STARTING");
    draw_rect(0, 25, 128, 25, false);
    draw_string(10, 35, "P");
    // TODO: Add team color
    oled_refresh();
}

static void render_playing(void) {
    oled_clear_buffer();
    
    // HP Bar
    draw_string(0, 0, "HP:");
    // HP value would be passed via update_game
    
    // Ammo
    draw_string(70, 0, "AMO:");
    // Ammo value via update
    
    // Team indicator (colored square)
    draw_rect(0, 10, 10, 20, true);  // Team color
    
    // Stats area
    draw_string(15, 15, "K:");
    draw_string(55, 15, "D:");
    draw_string(95, 15, "S:");
    
    // Bottom status
    draw_string(0, 54, "PLAYING");
    
    oled_refresh();
}

static void render_hit(void) {
    // Flash red
    memset(s_display_buffer, 0xFF, sizeof(s_display_buffer));
    oled_refresh();
}

static void render_reloading(void) {
    oled_clear_buffer();
    draw_string(30, 25, "RELOADING");
    draw_string(20, 45, "Please wait...");
    oled_refresh();
}

static void render_game_over(void) {
    oled_clear_buffer();
    draw_string(30, 15, "GAME OVER");
    draw_rect(0, 30, 128, 20, false);
    draw_string(10, 38, "Score:");
    // Score via update
    oled_refresh();
}

// ============================================================================
// Public API
// ============================================================================

esp_err_t oled_ui_init(void) {
    if (s_initialized) return ESP_OK;
    
    ESP_LOGI(TAG, "Initializing OLED");
    
    ESP_ERROR_CHECK(i2c_master_init());
    
    oled_init_sequence();
    oled_clear_buffer();
    oled_refresh();
    
    s_initialized = true;
    ESP_LOGI(TAG, "OLED initialized");
    
    render_boot();
    
    return ESP_OK;
}

esp_err_t oled_ui_deinit(void) {
    if (!s_initialized) return ESP_OK;
    
    // Turn off display
    oled_send_cmd(0xAE);
    
    i2c_driver_delete(I2C_MASTER_NUM);
    
    s_initialized = false;
    return ESP_OK;
}

void oled_ui_show_page(oled_page_t page) {
    if (!s_initialized) return;
    
    s_current_page = page;
    
    switch (page) {
        case PAGE_BOOT: render_boot(); break;
        case PAGE_CONNECTING: render_connecting(); break;
        case PAGE_IDLE: render_idle(); break;
        case PAGE_WAITING: render_waiting(); break;
        case PAGE_PLAYING: render_playing(); break;
        case PAGE_HIT: render_hit(); break;
        case PAGE_RELOADING: render_reloading(); break;
        case PAGE_GAME_OVER: render_game_over(); break;
        default: break;
    }
}

void oled_ui_update_game(uint8_t hp, uint8_t lives, uint8_t ammo,
                        uint8_t team_id, uint16_t score) {
    if (!s_initialized) return;
    
    // Refresh playing display with new values
    if (s_current_page == PAGE_PLAYING) {
        render_playing();
    }
}

void oled_ui_update_connection(bool connected, int8_t rssi) {
    // TODO: Show connection status on display
}

void oled_ui_show_hit(uint8_t damage) {
    if (!s_initialized) return;
    
    render_hit();
    
    // Brief flash then return
    vTaskDelay(pdMS_TO_TICKS(100));
    
    oled_ui_show_page(PAGE_PLAYING);
}

void oled_ui_show_shoot(void) {
    // Brief recoil animation could go here
}

void oled_ui_clear(void) {
    if (!s_initialized) return;
    oled_clear_buffer();
    oled_refresh();
}
