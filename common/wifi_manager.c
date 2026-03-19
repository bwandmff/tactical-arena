/**
 * @file wifi_manager.c
 * @brief WiFi Connection Manager Implementation
 */

#include "wifi_manager.h"
#include "protocol.h"
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_netif.h"
#include <lwip/sockets.h>
#include <lwip/netdb.h>

static const char *TAG = "wifi_manager";

// ============================================================================
// Constants
// ============================================================================

#define WIFI_CONNECTED_BIT  (BIT0)
#define WIFI_FAIL_BIT       (BIT1)

// ============================================================================
// Variables
// ============================================================================

static const char *s_ssid = "";
static const char *s_password = "";
static const char *s_server_ip = "";
static uint16_t s_server_port = 0;

static EventGroupHandle_t s_wifi_event_group = NULL;
static int s_retry_count = 0;
static bool s_is_connected = false;

static int s_socket = -1;
static struct sockaddr_in s_server_addr;

static wifi_connected_cb_t s_connected_cb = NULL;
static wifi_disconnected_cb_t s_disconnected_cb = NULL;
static wifi_message_cb_t s_message_cb = NULL;
static void *s_message_cb_arg = NULL;

static TaskHandle_t s_heartbeat_task_handle = NULL;
static TaskHandle_t s_recv_task_handle = NULL;

// ============================================================================
// Event Handlers
// ============================================================================

static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data) {
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        if (s_retry_count < WIFI_MANAGER_MAX_RETRY) {
            esp_wifi_connect();
            s_retry_count++;
            ESP_LOGI(TAG, "Retrying WiFi connection... (%d/%d)", 
                     s_retry_count, WIFI_MANAGER_MAX_RETRY);
        } else {
            xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
        }
        s_is_connected = false;
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        ESP_LOGI(TAG, "Got IP: " IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_count = 0;
        s_is_connected = true;
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
        
        if (s_connected_cb) {
            s_connected_cb();
        }
    }
}

// ============================================================================
// Network Tasks
// ============================================================================

static void heartbeat_task(void *pvParameters) {
    protocol_message_t msg;
    uint32_t device_id = wifi_manager_get_device_id();
    
    ESP_LOGI(TAG, "Heartbeat task started");
    
    while (s_is_connected) {
        // Create heartbeat
        uint8_t battery = 85;  // TODO: Read from ADC
        int8_t rssi = wifi_manager_get_rssi();
        protocol_create_heartbeat(&msg, device_id, battery, rssi);
        
        // Send
        uint8_t buffer[sizeof(protocol_header_t) + sizeof(heartbeat_payload_t)];
        int len = protocol_pack(&msg, buffer, sizeof(buffer));
        if (len > 0) {
            send(s_socket, buffer, len, 0);
        }
        
        vTaskDelay(pdMS_TO_TICKS(WIFI_MANAGER_HEARTBEAT_INTERVAL_S * 1000));
    }
    
    vTaskDelete(NULL);
}

static void recv_task(void *pvParameters) {
    uint8_t buffer[512];
    
    ESP_LOGI(TAG, "Receive task started");
    
    while (s_is_connected) {
        struct timeval tv;
        tv.tv_sec = 1;
        tv.tv_usec = 0;
        setsockopt(s_socket, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        
        int len = recv(s_socket, buffer, sizeof(buffer), 0);
        if (len > 0) {
            protocol_message_t msg;
            if (protocol_unpack(buffer, len, &msg) == 0) {
                if (s_message_cb) {
                    s_message_cb(&msg, s_message_cb_arg);
                }
            }
        } else if (len < 0) {
            // Error or timeout
            if (errno != EAGAIN && errno != EWOULDBLOCK) {
                ESP_LOGE(TAG, "Receive error: %d", errno);
                break;
            }
        }
    }
    
    vTaskDelete(NULL);
}

// ============================================================================
// TCP Connection
// ============================================================================

static esp_err_t start_tcp_connection(void) {
    // Create socket
    s_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (s_socket < 0) {
        ESP_LOGE(TAG, "Failed to create socket");
        return ESP_FAIL;
    }
    
    // Setup server address
    memset(&s_server_addr, 0, sizeof(s_server_addr));
    s_server_addr.sin_family = AF_INET;
    s_server_addr.sin_port = htons(s_server_port);
    
    if (inet_aton(s_server_ip, &s_server_addr.sin_addr) == 0) {
        // Try hostname resolution
        struct hostent *he = gethostbyname(s_server_ip);
        if (he == NULL) {
            ESP_LOGE(TAG, "Failed to resolve host: %s", s_server_ip);
            close(s_socket);
            s_socket = -1;
            return ESP_FAIL;
        }
        memcpy(&s_server_addr.sin_addr, he->h_addr_list[0], he->h_length);
    }
    
    // Connect
    ESP_LOGI(TAG, "Connecting to %s:%d...", s_server_ip, s_server_port);
    int err = connect(s_socket, (struct sockaddr *)&s_server_addr, sizeof(s_server_addr));
    if (err != 0) {
        ESP_LOGE(TAG, "Socket connect failed");
        close(s_socket);
        s_socket = -1;
        return ESP_FAIL;
    }
    
    // Set socket options
    int keepalive = 1;
    setsockopt(s_socket, SOL_SOCKET, SO_KEEPALIVE, &keepalive, sizeof(int));
    
    int keepidle = 5;
    setsockopt(s_socket, IPPROTO_TCP, TCP_KEEPIDLE, &keepidle, sizeof(int));
    
    ESP_LOGI(TAG, "TCP connected!");
    
    // Start tasks
    xTaskCreatePinnedToCore(heartbeat_task, "heartbeat", 4096, NULL, 5, &s_heartbeat_task_handle, 0);
    xTaskCreatePinnedToCore(recv_task, "recv", 4096, NULL, 5, &s_recv_task_handle, 0);
    
    return ESP_OK;
}

// ============================================================================
// Public API Implementation
// ============================================================================

void wifi_manager_init(const char *ssid, const char *password,
                      const char *server_ip, uint16_t server_port) {
    s_ssid = ssid;
    s_password = password;
    s_server_ip = server_ip;
    s_server_port = server_port;
    
    s_wifi_event_group = xEventGroupCreate();
    
    ESP_LOGI(TAG, "WiFi manager initialized");
}

esp_err_t wifi_manager_start(void) {
    // Initialize network
    ESP_ERROR_CHECK(esp_netif_init());
    
    // Create default event loop
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    
    // Create WiFi station
    esp_netif_t *sta_netif = esp_netif_create_default_wifi_sta();
    assert(sta_netif);
    
    // Initialize WiFi
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    
    // Register event handler
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, 
                                               &wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, 
                                               &wifi_event_handler, NULL));
    
    // Configure WiFi
    wifi_config_t wifi_config = {
        .sta = {
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
            .pmf_cfg = {
                .capable = true,
                .required = false
            },
        },
    };
    
    strncpy((char *)wifi_config.sta.ssid, s_ssid, sizeof(wifi_config.sta.ssid));
    strncpy((char *)wifi_config.sta.password, s_password, sizeof(wifi_config.sta.password));
    
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());
    
    ESP_LOGI(TAG, "WiFi started, connecting to %s...", s_ssid);
    
    // Wait for connection
    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
                                           WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
                                           pdFALSE, pdFALSE, portMAX_DELAY);
    
    if (bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI(TAG, "Connected to WiFi");
        
        // Start TCP connection
        if (start_tcp_connection() == ESP_OK) {
            return ESP_OK;
        }
    } else if (bits & WIFI_FAIL_BIT) {
        ESP_LOGE(TAG, "WiFi connection failed");
    }
    
    return ESP_FAIL;
}

esp_err_t wifi_manager_stop(void) {
    s_is_connected = false;
    
    // Delete tasks
    if (s_heartbeat_task_handle) {
        vTaskDelete(s_heartbeat_task_handle);
        s_heartbeat_task_handle = NULL;
    }
    if (s_recv_task_handle) {
        vTaskDelete(s_recv_task_handle);
        s_recv_task_handle = NULL;
    }
    
    // Close socket
    if (s_socket >= 0) {
        close(s_socket);
        s_socket = -1;
    }
    
    // Disconnect WiFi
    esp_wifi_disconnect();
    esp_wifi_stop();
    
    return ESP_OK;
}

bool wifi_manager_is_connected(void) {
    return s_is_connected;
}

int8_t wifi_manager_get_rssi(void) {
    wifi_ap_record_t ap_info;
    if (esp_wifi_sta_get_ap_info(&ap_info) == ESP_OK) {
        return ap_info.rssi;
    }
    return -100;
}

esp_err_t wifi_manager_send(const protocol_message_t *msg) {
    if (!s_is_connected || s_socket < 0) {
        return ESP_FAIL;
    }
    
    uint8_t buffer[512];
    int len = protocol_pack(msg, buffer, sizeof(buffer));
    if (len <= 0) {
        return ESP_FAIL;
    }
    
    int sent = send(s_socket, buffer, len, 0);
    if (sent != len) {
        return ESP_FAIL;
    }
    
    return ESP_OK;
}

esp_err_t wifi_manager_send_raw(const uint8_t *data, uint16_t len) {
    if (!s_is_connected || s_socket < 0) {
        return ESP_FAIL;
    }
    
    int sent = send(s_socket, data, len, 0);
    if (sent != len) {
        return ESP_FAIL;
    }
    
    return ESP_OK;
}

void wifi_manager_on_connected(wifi_connected_cb_t cb) {
    s_connected_cb = cb;
}

void wifi_manager_on_disconnected(wifi_disconnected_cb_t cb) {
    s_disconnected_cb = cb;
}

void wifi_manager_on_message(wifi_message_cb_t cb, void *arg) {
    s_message_cb = cb;
    s_message_cb_arg = arg;
}

uint32_t wifi_manager_get_device_id(void) {
    uint8_t mac[6];
    esp_wifi_get_mac(WIFI_IF_STA, mac);
    return (mac[3] << 24) | (mac[4] << 16) | (mac[5] << 8) | mac[0];
}
