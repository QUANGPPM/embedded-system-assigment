#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include "driver/gpio.h"


// ============================================================
// 1. CẤU HÌNH WIFI & ADAFRUIT IO
// ============================================================
#define DEFAULT_WIFI_SSID       "no_ssid"
#define DEFAULT_WIFI_PASS       "no_pass"

#define DEFAULT_AIO_USER        "no_user"
#define DEFAULT_AIO_KEY         "no_key"

// ============================================================
// 2. HARDWARE PINS - ESP32-S3
// ============================================================

// --- A. Cảm biến nhiệt độ/độ ẩm DHT20 (Giao tiếp I2C) ---
#define I2C_MASTER_SCL_IO       12          // Chân SCL
#define I2C_MASTER_SDA_IO       11          // Chân SDA
#define I2C_MASTER_NUM          I2C_NUM_0   // Port I2C
#define I2C_MASTER_FREQ_HZ      100000      // Tốc độ 100kHz
#define DHT20_ADDR              0x38        // Địa chỉ I2C của DHT20

// --- B. Light Sensor (ADC) ---
#define ADC_UNIT_ID             ADC_UNIT_1
#define ADC_CHANNEL_ID          ADC_CHANNEL_5 
// #define ADC_ATTEN               ADC_ATTEN_DB_11 // Đọc full dải 0 - 3.1V

// --- C. LED Status & Button ---
#define PIN_LED_STATUS          GPIO_NUM_48     // LED Onboard ESP32-S3
#define PIN_BUTTON_CONFIG       GPIO_NUM_0      // Nút BOOT

// Button Logic
#define BUTTON_ACTIVE_LEVEL     0               // 0: Active Low (Nhấn = 0V)
#define BUTTON_DEBOUNCE_US      20000           // 20ms Debounce


// ============================================================
// 3. CẤU HÌNH HỆ THỐNG (SYSTEM SETTINGS)
// ============================================================
#define SENSOR_QUEUE_SIZE       10      
#define DEFAULT_INTERVAL_MS     15000   
#define MIN_INTERVAL_MS         15000
#define BUTTON_LONG_PRESS_MS    1000    // Giữ 1s để vào Config Mode
#define WAITING_BUTTON_MS       3500

// Cấu hình Webserver
#define WEB_SERVER_IP           "192.168.4.1"
#define WEB_DOMAIN_NAME         "farm-setup"
#define WEB_CAPTIVE_DOMAIN      "farm-setup.com"


// ============================================================
// MQTT TOPICS MAPPING
// ============================================================
// Publisher Feeds
#define FEED_TEMP_ID        "quangppm/feeds/yolofarm.farm-temperature"
#define FEED_HUM_ID         "quangppm/feeds/yolofarm.farm-humidity"
#define FEED_LIGHT_ID       "quangppm/feeds/yolofarm.farm-light-intensity"

// Subscriber Feeds (Remote Config)
#define FEED_CFG_SSID       "quangppm/feeds/yolofarm.farm-wifi-ssid"
#define FEED_CFG_PASS       "quangppm/feeds/yolofarm.farm-wifi-password"
#define FEED_CFG_INTERVAL   "quangppm/feeds/yolofarm.farm-send-interval"


#endif // APP_CONFIG_H


