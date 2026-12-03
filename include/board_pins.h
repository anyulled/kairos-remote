#ifndef KAIROS_BOARD_PINS_H
#define KAIROS_BOARD_PINS_H

#ifndef KAIROS_BOARD_M5STACK_C152
#define KAIROS_BOARD_M5STACK_C152
#endif

/**
 * Hardware pinout and peripheral constants for M5Stack StopWatch Dev Kit (SKU: C152).
 */
#define KAIROS_BOARD_NAME          "M5Stack StopWatch C152"
#define KAIROS_HAS_M5PM1           1
#define KAIROS_HAS_M5IOE1          1
#define KAIROS_HAS_AUDIO           1
#define KAIROS_AUDIO_CODEC_ES8311  1
#define KAIROS_HAS_VIBRATION       1
#define KAIROS_HAS_SIDE_BUTTONS    1
#define KAIROS_HAS_IMU             1
#define KAIROS_HAS_RTC             1
#define KAIROS_HAS_AMOLED_GLANCE   1
#define KAIROS_HAS_DEVICE_SCREEN   1

// --- Display QSPI (CO5300, 468x468 logical AMOLED RGB565, 1.75" round) ---
#define LCD_WIDTH                  468
#define LCD_HEIGHT                 468
#define LCD_OFFSET_X               6
#define LCD_OFFSET_Y               0
#define PIN_LCD_CS                 39
#define PIN_LCD_PCLK               40
#define PIN_LCD_TE                 38
#define PIN_LCD_D0                 41
#define PIN_LCD_D1                 42
#define PIN_LCD_D2                 46
#define PIN_LCD_D3                 45
#define LCD_QSPI_FREQ_HZ           (80 * 1000 * 1000)

// --- Internal Shared I2C Bus (M5PM1, M5IOE1, Touch, ES8311, RX8130CE, BMI270) ---
#define PIN_I2C_SDA                47
#define PIN_I2C_SCL                48
#define I2C_FREQ_HZ                100000

// --- Power Management IC (M5PM1 on I2C) ---
#define M5PM1_I2C_ADDR             0x6E
#define PIN_PMIC_IRQ               12

// --- I/O Expander (M5IOE1 on I2C, 0-based pin indices) ---
#define M5IOE1_I2C_ADDR            0x4F
#define IOE1_PIN_MUX_CTR           0   // IO1: Rear USB/UART mux
#define IOE1_PIN_AU_EN             2   // IO3: ES8311 + MIC power
#define IOE1_PIN_TP_RST            3   // IO4: Touch reset (active low)
#define IOE1_PIN_OLED_RST          4   // IO5: Display reset (active low)
#define IOE1_PIN_L3B_EN            7   // IO8: 3V3_L3B AMOLED panel rail
#define IOE1_PIN_MT_PWM            8   // IO9: Vibration motor (PWM_CH1)
#define IOE1_PIN_SPK_EN            9   // IO10: AW8737A speaker amplifier enable

// --- Capacitive Touch (CST820B 0x15 or CST9217 0x5A on I2C) ---
#define TOUCH_CST820_I2C_ADDR      0x15
#define TOUCH_CST9217_I2C_ADDR     0x5A
#define PIN_TOUCH_INT              13
#define TOUCH_SCROLL_LIMIT         30
#define TOUCH_SCROLL_THROW         14

// --- Audio Codec / Speaker (ES8311 on I2C + I2S0 + AW8737A) ---
#define ES8311_I2C_ADDR            0x18
#define PIN_SPK_MCLK               18
#define PIN_SPK_BCLK               17
#define PIN_SPK_WS                 15
#define PIN_SPK_DOUT               21

// --- 6-Axis IMU (BMI270 on I2C) & Hardware RTC (RX8130CE on I2C) ---
#define BMI270_I2C_ADDR            0x68
#define RX8130_I2C_ADDR            0x32

// --- Physical Buttons and Deep Sleep Wakeup ---
#define PIN_BOOT_BTN               0   // Active LOW
#define PIN_BTN_B                  1   // Right (forefinger), active LOW, external pull-up
#define PIN_BTN_A                  2   // Left (thumb), active LOW, external pull-up
#define PIN_WAKE_BTN               PIN_BTN_A // RTC_GPIO2 for ext0 Deep Sleep wakeup

// --- Power Management Timings ---
#define DIM_TIMEOUT_MS             10000UL    // Dim AMOLED brightness to Glance after 10 s idle
#define DIM_BRIGHTNESS_PCT         15
#define FULL_BRIGHTNESS_PCT        100
#define SLEEP_TIMEOUT_MS           900000UL   // Deep sleep after 15 min idle + no BLE

#endif // KAIROS_BOARD_PINS_H
