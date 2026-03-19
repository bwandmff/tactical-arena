/**
 * @file protocol.c
 * @brief Tactical Arena Communication Protocol Implementation
 */

#include "protocol.h"
#include <string.h>
#include <stdlib.h>

// ============================================================================
// CRC16 Table (Modbus CRC16)
// ============================================================================

static const uint16_t crc16_table[] = {
    0x0000, 0xC0C1, 0xC181, 0x0140, 0xC301, 0x03C0, 0x0280, 0xC241,
    0xC601, 0x06C0, 0x0780, 0xC741, 0x0500, 0xC5C1, 0xC481, 0x0440,
    0xCC01, 0x0CC0, 0x0D80, 0xCD41, 0x0F00, 0xCFC1, 0xCE81, 0x0E40,
    0x0A00, 0xCAC1, 0xCB81, 0x0B40, 0xC901, 0x09C0, 0x0880, 0xC841,
    0xD801, 0x18C0, 0x1980, 0xD941, 0x1B00, 0xDBC1, 0xDA81, 0x1A40,
    0x1E00, 0xDEC1, 0xDF81, 0x1F40, 0xDD01, 0x1DC0, 0x1C80, 0xDC41,
    0x1400, 0xD4C1, 0xD581, 0x1540, 0xD701, 0x17C0, 0x1680, 0xD641,
    0xD201, 0x12C0, 0x1380, 0xD341, 0x1100, 0xD1C1, 0xD081, 0x1040,
    0xF001, 0x30C0, 0x3180, 0xF141, 0x3300, 0xF3C1, 0xF281, 0x3240,
    0x3600, 0xF6C1, 0xF781, 0x3740, 0xF501, 0x35C0, 0x3480, 0xF441,
    0x3C00, 0xFCC1, 0xFD81, 0x3D40, 0xFF01, 0x3FC0, 0x3E80, 0xFE41,
    0xFA01, 0x3AC0, 0x3B80, 0xFB41, 0x3900, 0xF9C1, 0xF881, 0x3840,
    0x2800, 0xE8C1, 0xE981, 0x2940, 0xEB01, 0x2BC0, 0x2A80, 0xEA41,
    0xEE01, 0x2EC0, 0x2F80, 0xEF41, 0x2D00, 0xEDC1, 0xEC81, 0x2C40,
    0xE401, 0x24C0, 0x2580, 0xE541, 0x2700, 0xE7C1, 0xE681, 0x2640,
    0x2200, 0xE2C1, 0xE381, 0x2340, 0xE101, 0x21C0, 0x2080, 0xE041,
    0xA001, 0x60C0, 0x6180, 0xA141, 0x6300, 0xA3C1, 0xA281, 0x6240,
    0x6600, 0xA6C1, 0xA781, 0x6740, 0xA501, 0x65C0, 0x6480, 0xA441,
    0x6C00, 0xACC1, 0xAD81, 0x6D40, 0xAF01, 0x6FC0, 0x6E80, 0xAE41,
    0xAA01, 0x6AC0, 0x6B80, 0xAB41, 0x6900, 0xA9C1, 0xA881, 0x6840,
    0x7800, 0xB8C1, 0xB981, 0x7940, 0xBB01, 0x7BC0, 0x7A80, 0xBA41,
    0xBE01, 0x7EC0, 0x7F80, 0xBF41, 0x7D00, 0xBDC1, 0xBC81, 0x7C40,
    0xB401, 0x74C0, 0x7580, 0xB541, 0x7700, 0xB7C1, 0xB681, 0x7640,
    0x7200, 0xB2C1, 0xB381, 0x7340, 0xB101, 0x71C0, 0x7080, 0xB041,
    0x5000, 0x90C1, 0x9181, 0x5140, 0x9301, 0x53C0, 0x5280, 0x9241,
    0x9601, 0x56C0, 0x5780, 0x9741, 0x5500, 0x95C1, 0x9481, 0x5440,
    0x9C01, 0x5CC0, 0x5D80, 0x9D41, 0x5F00, 0x9FC1, 0x9E81, 0x5E40,
    0x5A00, 0x9AC1, 0x9B81, 0x5B40, 0x9901, 0x59C0, 0x5880, 0x9841,
    0x8801, 0x48C0, 0x4980, 0x8941, 0x4B00, 0x8BC1, 0x8A81, 0x4A40,
    0x4E00, 0x8EC1, 0x8F81, 0x4F40, 0x8D01, 0x4DC0, 0x4C80, 0x8C41,
    0x4400, 0x84C1, 0x8581, 0x4540, 0x8701, 0x47C0, 0x4680, 0x8641,
    0x8201, 0x42C0, 0x4380, 0x8341, 0x4100, 0x81C1, 0x8081, 0x4040
};

// ============================================================================
// Variables
// ============================================================================

static uint16_t g_seq = 0;

// ============================================================================
// API Implementation
// ============================================================================

void protocol_init(void) {
    g_seq = 0;
}

uint16_t protocol_calc_crc16(const uint8_t *data, uint16_t len) {
    uint16_t crc = 0xFFFF;
    
    while (len--) {
        uint8_t pos = (crc ^ *data++) & 0xFF;
        crc = (crc >> 8) ^ crc16_table[pos];
    }
    
    return crc;
}

bool protocol_validate_header(const protocol_header_t *header) {
    if (header == NULL) return false;
    if (header->magic != PROTOCOL_MAGIC) return false;
    if (header->version != PROTOCOL_VERSION) return false;
    if (header->payload_len > PROTOCOL_MAX_PAYLOAD) return false;
    
    return true;
}

int protocol_pack(const protocol_message_t *msg, uint8_t *buffer, uint16_t buffer_size) {
    if (msg == NULL || buffer == NULL) return -1;
    
    uint16_t total_len = sizeof(protocol_header_t) + msg->header.payload_len;
    if (buffer_size < total_len) return -1;
    
    // Copy header
    memcpy(buffer, &msg->header, sizeof(protocol_header_t));
    
    // Copy payload
    if (msg->header.payload_len > 0) {
        memcpy(buffer + sizeof(protocol_header_t), msg->payload.raw, msg->header.payload_len);
    }
    
    // Calculate checksum over header + payload (excluding checksum field)
    uint16_t checksum = protocol_calc_crc16(buffer, total_len - 2);
    buffer[total_len - 2] = checksum & 0xFF;
    buffer[total_len - 1] = (checksum >> 8) & 0xFF;
    
    return total_len;
}

int protocol_unpack(const uint8_t *buffer, uint16_t len, protocol_message_t *msg) {
    if (buffer == NULL || msg == NULL) return -1;
    if (len < sizeof(protocol_header_t)) return -1;
    
    // Copy header
    memcpy(&msg->header, buffer, sizeof(protocol_header_t));
    
    // Validate header
    if (!protocol_validate_header(&msg->header)) return -1;
    
    // Validate total length
    uint16_t total_len = sizeof(protocol_header_t) + msg->header.payload_len;
    if (len < total_len) return -1;
    
    // Validate checksum
    uint16_t recv_checksum = msg->header.checksum;
    msg->header.checksum = 0;
    uint16_t calc_checksum = protocol_calc_crc16(buffer, total_len - 2);
    msg->header.checksum = recv_checksum;
    
    if (calc_checksum != recv_checksum) return -1;
    
    // Copy payload
    if (msg->header.payload_len > 0) {
        memcpy(msg->payload.raw, buffer + sizeof(protocol_header_t), msg->header.payload_len);
    }
    
    return 0;
}

void protocol_create_heartbeat(protocol_message_t *msg, uint32_t device_id,
                                uint8_t battery, int8_t rssi) {
    if (msg == NULL) return;
    
    memset(msg, 0, sizeof(protocol_message_t));
    
    msg->header.magic = PROTOCOL_MAGIC;
    msg->header.version = PROTOCOL_VERSION;
    msg->header.msg_type = MSG_HEARTBEAT;
    msg->header.device_id = device_id;
    msg->header.timestamp = (uint32_t)(esp_timer_get_time() / 1000000);
    msg->header.seq = g_seq++;
    
    msg->payload.heartbeat.battery = battery;
    msg->payload.heartbeat.rssi = rssi;
    msg->payload.heartbeat.uptime = (uint16_t)(esp_timer_get_time() / 1000000);
    
    msg->header.payload_len = sizeof(heartbeat_payload_t);
}

void protocol_create_register(protocol_message_t *msg, uint32_t device_id,
                              uint8_t device_type, uint8_t team_id, uint8_t player_id) {
    if (msg == NULL) return;
    
    memset(msg, 0, sizeof(protocol_message_t));
    
    msg->header.magic = PROTOCOL_MAGIC;
    msg->header.version = PROTOCOL_VERSION;
    msg->header.msg_type = MSG_REGISTER;
    msg->header.device_id = device_id;
    msg->header.timestamp = (uint32_t)(esp_timer_get_time() / 1000000);
    msg->header.seq = g_seq++;
    
    msg->payload.reg.device_type = device_type;
    msg->payload.reg.hardware_ver = 1;
    msg->payload.reg.firmware_ver = 100;  // V1.0.0
    msg->payload.reg.team_id = team_id;
    msg->payload.reg.player_id = player_id;
    msg->payload.reg.game_id = 0;
    
    msg->header.payload_len = sizeof(register_payload_t);
}

void protocol_create_shot(protocol_message_t *msg, uint32_t device_id,
                          uint8_t shooter_id, uint8_t team_id, uint8_t weapon_id,
                          uint8_t damage, uint8_t ammo_left, uint32_t game_id) {
    if (msg == NULL) return;
    
    memset(msg, 0, sizeof(protocol_message_t));
    
    msg->header.magic = PROTOCOL_MAGIC;
    msg->header.version = PROTOCOL_VERSION;
    msg->header.msg_type = MSG_SHOT;
    msg->header.device_id = device_id;
    msg->header.timestamp = (uint32_t)(esp_timer_get_time() / 1000000);
    msg->header.seq = g_seq++;
    
    msg->payload.shot.shooter_id = shooter_id;
    msg->payload.shot.team_id = team_id;
    msg->payload.shot.weapon_id = weapon_id;
    msg->payload.shot.damage = damage;
    msg->payload.shot.ammo_left = ammo_left;
    msg->payload.shot.game_id = game_id;
    
    msg->header.payload_len = sizeof(shot_payload_t);
}

void protocol_create_hit(protocol_message_t *msg, uint32_t device_id,
                         uint8_t target_id, uint8_t shooter_id, uint8_t hit_zone,
                         uint8_t damage, uint8_t hp_remain, uint8_t lives_left) {
    if (msg == NULL) return;
    
    memset(msg, 0, sizeof(protocol_message_t));
    
    msg->header.magic = PROTOCOL_MAGIC;
    msg->header.version = PROTOCOL_VERSION;
    msg->header.msg_type = MSG_HIT;
    msg->header.device_id = device_id;
    msg->header.timestamp = (uint32_t)(esp_timer_get_time() / 1000000);
    msg->header.seq = g_seq++;
    
    msg->payload.hit.target_id = target_id;
    msg->payload.hit.shooter_id = shooter_id;
    msg->payload.hit.hit_zone = hit_zone;
    msg->payload.hit.damage = damage;
    msg->payload.hit.hp_remain = hp_remain;
    msg->payload.hit.lives_left = lives_left;
    
    msg->header.payload_len = sizeof(hit_payload_t);
}
