/**
 * @file vest_config.h
 * @brief V-Pro Vest Hardware Configuration
 */

#ifndef VEST_CONFIG_H
#define VEST_CONFIG_H

// ============================================================================
// ESP32-C3 Pin Definitions
// ============================================================================

// IR Receivers (8 sensors - front 4, back 4)
#define GPIO_IR_SENSOR_0   GPIO_NUM_0  // Head front
#define GPIO_IR_SENSOR_1   GPIO_NUM_1  // Chest front
#define GPIO_IR_SENSOR_2   GPIO_NUM_2  // Chest front
#define GPIO_IR_SENSOR_3   GPIO_NUM_3  // Head front
#define GPIO_IR_SENSOR_4   GPIO_NUM_4  // Head back
#define GPIO_IR_SENSOR_5   GPIO_NUM_5  // Back
#define GPIO_IR_SENSOR_6   GPIO_NUM_6  // Back
#define GPIO_IR_SENSOR_7   GPIO_NUM_7  // Head back

// RGB LED Strip (WS2812B)
#define GPIO_LED_STRIP     GPIO_NUM_8

// Vibration Motors (4 zones)
#define GPIO_VIB_ZONE_HEAD    GPIO_NUM_9
#define GPIO_VIB_ZONE_CHEST   GPIO_NUM_10
#define GPIO_VIB_ZONE_BACK    GPIO_NUM_11
#define GPIO_VIB_ZONE_SHOULDER GPIO_NUM_12

// Status LED
#define GPIO_LED_STATUS    GPIO_NUM_13

// Battery ADC
#define GPIO_BAT_ADC       ADC1_CHANNEL_0

// Button (for pairing/config)
#define GPIO_BTN_CONFIG    GPIO_NUM_18

// Power Control
#define GPIO_POWER_EN      GPIO_NUM_19

// ============================================================================
// Hardware Parameters
// ============================================================================

// IR Detection
#define IR_RECEIVER_THRESHOLD  1000  // ADC threshold for detection
#define IR_DEBOUNCE_MS        50

// LED Strip
#define LED_COUNT             16
#define LED_UPDATE_HZ         30

// Vibration
#define VIB_DEFAULT_DURATION_MS  200

// Battery
#define BAT_ADC_MAX          4095
#define BAT_VOLTAGE_MAX      4.2f
#define BAT_VOLTAGE_MIN      3.0f
#define BAT_WARNING_LEVEL    20

// ============================================================================
// Task Priorities
// ============================================================================

#define TASK_PRIORITY_IR       6
#define TASK_PRIORITY_LED      3
#define TASK_PRIORITY_VIB      3
#define TASK_PRIORITY_BATTERY  2

#define TASK_STACK_IR        2048
#define TASK_STACK_LED      4096
#define TASK_STACK_VIB      1024
#define TASK_STACK_BATTERY  1024

#endif /* VEST_CONFIG_H */
