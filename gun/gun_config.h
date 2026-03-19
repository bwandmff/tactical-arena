/**
 * @file gun_config.h
 * @brief T-Pro Gun Hardware Configuration
 */

#ifndef GUN_CONFIG_H
#define GUN_CONFIG_H

// ============================================================================
// ESP32-S3 Pin Definitions
// ============================================================================

// IR Emitter (LED array)
#define GPIO_IR_EMIT_1       GPIO_NUM_2
#define GPIO_IR_EMIT_2       GPIO_NUM_3
#define GPIO_IR_EMIT_3       GPIO_NUM_4
#define GPIO_IR_EMIT_4       GPIO_NUM_5
#define GPIO_IR_EMIT_5       GPIO_NUM_6

// Trigger
#define GPIO_TRIGGER          GPIO_NUM_7
#define GPIO_TRIGGER_ADC      ADC1_CHANNEL_0  // GPIO 1 if using ADC

// OLED Display (I2C)
#define GPIO_OLED_SCL        GPIO_NUM_8
#define GPIO_OLED_SDA        GPIO_NUM_9
#define OLED_I2C_ADDR        0x3C

// Speaker/Audio
#define GPIO_SPEAKER         GPIO_NUM_10

// Status LED
#define GPIO_LED_STATUS      GPIO_NUM_11

// Vibration Motor
#define GPIO_VIBRATE         GPIO_NUM_12

// Battery ADC
#define GPIO_BAT_ADC         ADC1_CHANNEL_1  // GPIO 2 if using ADC

// Power Control
#define GPIO_POWER_EN        GPIO_NUM_13

// ============================================================================
// Hardware Parameters
// ============================================================================

// IR Emission
#define IR_CARRIER_FREQ_HZ   38000       // 38kHz carrier for IR modulation
#define IR_EMIT_DUTY         50          // PWM duty cycle %
#define IR_TX_DELAY_US       1000         // Transmission delay between bits

// Shooting
#define SHOT_COOLDOWN_MS     333         // 3 shots per second max
#define RELOAD_TIME_MS       2000        // 2 seconds reload time

// Battery
#define BAT_ADC_MAX          4095        // 12-bit ADC
#define BAT_VOLTAGE_MAX      4.2f        // Full battery voltage
#define BAT_VOLTAGE_MIN      3.0f        // Empty battery voltage
#define BAT_WARNING_LEVEL    20          // Warning at 20%

// Display
#define OLED_WIDTH           128
#define OLED_HEIGHT          64
#define OLED_I2C_FREQ       400000       // 400kHz I2C

// ============================================================================
// Task Priorities and Stack Sizes
// ============================================================================

#define TASK_PRIORITY_IR_EMIT     5
#define TASK_PRIORITY_TRIGGER     6
#define TASK_PRIORITY_DISPLAY     3
#define TASK_PRIORITY_SOUND       3
#define TASK_PRIORITY_VIBRATION   3
#define TASK_PRIORITY_BATTERY    2

#define TASK_STACK_IR_EMIT    2048
#define TASK_STACK_TRIGGER    2048
#define TASK_STACK_DISPLAY    4096
#define TASK_STACK_SOUND      2048
#define TASK_STACK_VIBRATION  1024
#define TASK_STACK_BATTERY    1024

#endif /* GUN_CONFIG_H */
