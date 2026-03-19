/**
 * @file protocol.h
 * @brief Tactical Arena Communication Protocol
 * @version 1.0
 */

#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// Protocol Constants
// ============================================================================

#define PROTOCOL_MAGIC      0x5453  // "TS"
#define PROTOCOL_VERSION    0x01
#define PROTOCOL_MAX_PAYLOAD 256

// ============================================================================
// Message Types
// ============================================================================

typedef enum {
    MSG_HEARTBEAT     = 0x01,  // Device -> Server: Keep alive
    MSG_REGISTER      = 0x02,  // Device -> Server: Register device
    MSG_SHOT          = 0x10,  // Gun -> Server: Shot fired
    MSG_HIT           = 0x11,  // Vest -> Server: Hit detected
    MSG_RELOAD        = 0x12,  // Gun -> Server: Reload request
    MSG_GAME_START    = 0x20,  // Server -> Device: Game started
    MSG_GAME_OVER     = 0x21,  // Server -> Device: Game ended
    MSG_HP_UPDATE     = 0x22,  // Server -> Device: Health update
    MSG_GAME_STATUS   = 0x30,  // Server -> Device: Game status broadcast
    MSG_DEVICE_CTRL   = 0x40   // Server -> Device: Control command
} msg_type_t;

// ============================================================================
// Device Types
// ============================================================================

typedef enum {
    DEVICE_TYPE_GUN   = 0x01,
    DEVICE_TYPE_VEST  = 0x02,
    DEVICE_TYPE_HUB   = 0x03
} device_type_t;

// ============================================================================
// Game States
// ============================================================================

typedef enum {
    GAME_STATE_IDLE    = 0x00,
    GAME_STATE_WAITING = 0x01,
    GAME_STATE_PLAYING = 0x02,
    GAME_STATE_PAUSED  = 0x03,
    GAME_STATE_OVER    = 0x04
} game_state_t;

// ============================================================================
// Hit Zones (for vest)
// ============================================================================

typedef enum {
    HIT_ZONE_HEAD   = 0x01,
    HIT_ZONE_CHEST  = 0x02,
    HIT_ZONE_BACK   = 0x03,
    HIT_ZONE_SHOULDER = 0x04
} hit_zone_t;

// ============================================================================
// Teams
// ============================================================================

typedef enum {
    TEAM_NONE   = 0x00,
    TEAM_RED    = 0x01,
    TEAM_BLUE   = 0x02
} team_id_t;

// ============================================================================
// Weapon Types
// ============================================================================

typedef enum {
    WEAPON_RIFLE   = 0x01,
    WEAPON_SMG     = 0x02,
    WEAPON_SNIPER  = 0x03,
    WEAPON_SHOTGUN = 0x04
} weapon_type_t;

// ============================================================================
// Message Header
// ============================================================================

typedef struct __attribute__((packed)) {
    uint16_t magic;         // 0x5453
    uint8_t  version;      // Protocol version
    uint8_t  msg_type;     // Message type
    uint16_t payload_len;  // Payload length
    uint16_t seq;          // Sequence number
    uint32_t device_id;    // Device ID
    uint32_t timestamp;    // Unix timestamp
    uint16_t checksum;     // CRC16
} protocol_header_t;

// ============================================================================
// Payload Structures
// ============================================================================

// Register payload (Device -> Server)
typedef struct __attribute__((packed)) {
    uint8_t  device_type;   // Gun or Vest
    uint8_t  hardware_ver; // Hardware version
    uint16_t firmware_ver;  // Firmware version
    uint8_t  team_id;      // Assigned team
    uint8_t  player_id;    // Player ID (1-255)
    uint32_t game_id;       // Current game ID
} register_payload_t;

// Heartbeat payload (Device -> Server)
typedef struct __attribute__((packed)) {
    uint8_t  battery;      // Battery level 0-100%
    int8_t   rssi;         // WiFi signal strength
    uint16_t uptime;       // Uptime in seconds
} heartbeat_payload_t;

// Shot payload (Gun -> Server)
typedef struct __attribute__((packed)) {
    uint8_t  shooter_id;    // Shooter player ID
    uint8_t  team_id;      // Shooter team
    uint8_t  weapon_id;    // Weapon type
    uint8_t  damage;       // Damage value
    uint8_t  ammo_left;    // Remaining ammo
    uint32_t game_id;      // Game ID
} shot_payload_t;

// Hit payload (Vest -> Server)
typedef struct __attribute__((packed)) {
    uint8_t  target_id;    // Hit player ID
    uint8_t  shooter_id;    // Shooter player ID
    uint8_t  hit_zone;     // Hit zone
    uint8_t  damage;       // Damage received
    uint8_t  hp_remain;    // Remaining HP
    uint8_t  lives_left;   // Remaining lives
} hit_payload_t;

// Reload payload (Gun -> Server)
typedef struct __attribute__((packed)) {
    uint8_t  player_id;     // Player requesting reload
    uint8_t  ammo_before;  // Ammo before reload
    uint8_t  ammo_after;   // Ammo after reload
} reload_payload_t;

// Game start payload (Server -> Device)
typedef struct __attribute__((packed)) {
    uint32_t game_id;      // Game ID
    uint8_t  game_mode;   // Game mode
    uint8_t  team_id;    // Assigned team
    uint8_t  player_id;   // Player ID
    uint16_t duration;    // Game duration in seconds
    uint8_t  init_hp;     // Initial HP
    uint8_t  init_lives;  // Initial lives
} game_start_payload_t;

// Game over payload (Server -> Device)
typedef struct __attribute__((packed)) {
    uint32_t game_id;      // Game ID
    uint8_t  winner_team; // Winning team (0=draw)
    uint8_t  player_rank; // Player rank
    uint16_t score;      // Final score
} game_over_payload_t;

// HP Update payload (Server -> Device)
typedef struct __attribute__((packed)) {
    uint8_t  player_id;    // Player ID
    uint8_t  hp;          // Current HP
    uint8_t  lives;       // Remaining lives
    uint8_t  status;      // Status (alive/dead)
} hp_update_payload_t;

// Device control payload (Server -> Device)
typedef struct __attribute__((packed)) {
    uint8_t  command;     // Command code
    uint8_t  param;       // Command parameter
    uint16_t value;       // Additional value
} device_ctrl_payload_t;

// ============================================================================
// Full Message Structure
// ============================================================================

typedef struct {
    protocol_header_t header;
    union {
        register_payload_t   reg;
        heartbeat_payload_t  heartbeat;
        shot_payload_t       shot;
        hit_payload_t        hit;
        reload_payload_t     reload;
        game_start_payload_t game_start;
        game_over_payload_t  game_over;
        hp_update_payload_t  hp_update;
        device_ctrl_payload_t ctrl;
        uint8_t raw[PROTOCOL_MAX_PAYLOAD];
    } payload;
} protocol_message_t;

// ============================================================================
// Protocol API Functions
// ============================================================================

/**
 * @brief Initialize protocol module
 */
void protocol_init(void);

/**
 * @brief Calculate CRC16 checksum
 * @param data Data buffer
 * @param len Length of data
 * @return CRC16 checksum
 */
uint16_t protocol_calc_crc16(const uint8_t *data, uint16_t len);

/**
 * @brief Pack a message into buffer
 * @param msg Message to pack
 * @param buffer Output buffer
 * @param buffer_size Buffer size
 * @return Encoded length, or -1 on error
 */
int protocol_pack(const protocol_message_t *msg, uint8_t *buffer, uint16_t buffer_size);

/**
 * @brief Unpack a message from buffer
 * @param buffer Input buffer
 * @param len Buffer length
 * @param msg Output message
 * @return 0 on success, -1 on error
 */
int protocol_unpack(const uint8_t *buffer, uint16_t len, protocol_message_t *msg);

/**
 * @brief Validate message header
 * @param header Header to validate
 * @return true if valid, false otherwise
 */
bool protocol_validate_header(const protocol_header_t *header);

/**
 * @brief Create heartbeat message
 * @param msg Output message
 * @param device_id Device ID
 * @param battery Battery level
 * @param rssi RSSI
 */
void protocol_create_heartbeat(protocol_message_t *msg, uint32_t device_id, 
                                uint8_t battery, int8_t rssi);

/**
 * @brief Create register message
 * @param msg Output message
 * @param device_id Device ID
 * @param device_type Device type
 * @param team_id Team ID
 * @param player_id Player ID
 */
void protocol_create_register(protocol_message_t *msg, uint32_t device_id,
                              uint8_t device_type, uint8_t team_id, uint8_t player_id);

/**
 * @brief Create shot message
 * @param msg Output message
 * @param device_id Device ID
 * @param shooter_id Shooter player ID
 * @param team_id Team ID
 * @param weapon_id Weapon type
 * @param damage Damage value
 * @param ammo_left Remaining ammo
 * @param game_id Game ID
 */
void protocol_create_shot(protocol_message_t *msg, uint32_t device_id,
                          uint8_t shooter_id, uint8_t team_id, uint8_t weapon_id,
                          uint8_t damage, uint8_t ammo_left, uint32_t game_id);

/**
 * @brief Create hit message
 * @param msg Output message
 * @param device_id Device ID
 * @param target_id Target player ID
 * @param shooter_id Shooter player ID
 * @param hit_zone Hit zone
 * @param damage Damage value
 * @param hp_remain Remaining HP
 * @param lives_left Remaining lives
 */
void protocol_create_hit(protocol_message_t *msg, uint32_t device_id,
                         uint8_t target_id, uint8_t shooter_id, uint8_t hit_zone,
                         uint8_t damage, uint8_t hp_remain, uint8_t lives_left);

#ifdef __cplusplus
}
#endif

#endif /* PROTOCOL_H */
