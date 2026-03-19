/**
 * @file wifi_manager.h
 * @brief WiFi Connection Manager for ESP32
 */

#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// Configuration
// ============================================================================

#define WIFI_MANAGER_MAX_RETRY        10
#define WIFI_MANAGER_RETRY_INTERVAL_MS  1000
#define WIFI_MANAGER_RECV_TIMEOUT_MS    5000
#define WIFI_MANAGER_HEARTBEAT_INTERVAL_S 1

// ============================================================================
// Callbacks
// ============================================================================

typedef void (*wifi_connected_cb_t)(void);
typedef void (*wifi_disconnected_cb_t)(void);
typedef void (*wifi_message_cb_t)(const protocol_message_t *msg, void *arg);

// ============================================================================
// Public API
// ============================================================================

/**
 * @brief Initialize WiFi manager
 * @param ssid WiFi SSID
 * @param password WiFi password
 * @param server_ip Game server IP address
 * @param server_port Game server port
 */
void wifi_manager_init(const char *ssid, const char *password, 
                      const char *server_ip, uint16_t server_port);

/**
 * @brief Start WiFi connection
 */
esp_err_t wifi_manager_start(void);

/**
 * @brief Stop WiFi connection
 */
esp_err_t wifi_manager_stop(void);

/**
 * @brief Check if WiFi is connected
 */
bool wifi_manager_is_connected(void);

/**
 * @brief Get current RSSI
 */
int8_t wifi_manager_get_rssi(void);

/**
 * @brief Send message to server
 * @param msg Message to send
 * @return ESP_OK on success
 */
esp_err_t wifi_manager_send(const protocol_message_t *msg);

/**
 * @brief Send raw data to server
 * @param data Data to send
 * @param len Length of data
 * @return ESP_OK on success
 */
esp_err_t wifi_manager_send_raw(const uint8_t *data, uint16_t len);

/**
 * @brief Register connection callback
 */
void wifi_manager_on_connected(wifi_connected_cb_t cb);

/**
 * @brief Register disconnection callback
 */
void wifi_manager_on_disconnected(wifi_disconnected_cb_t cb);

/**
 * @brief Register message received callback
 */
void wifi_manager_on_message(wifi_message_cb_t cb, void *arg);

/**
 * @brief Get device address as uint32
 */
uint32_t wifi_manager_get_device_id(void);

#ifdef __cplusplus
}
#endif

#endif /* WIFI_MANAGER_H */
