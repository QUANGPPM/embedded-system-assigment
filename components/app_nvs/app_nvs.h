#ifndef APP_NVS_H
#define APP_NVS_H

#include "esp_err.h"
#include "app_config.h" // Include file này để lấy struct farm_config_t

// --- NVS KEYS ---
#define NVS_KEY_SSID            "wifi_ssid"
#define NVS_KEY_PASS            "wifi_pass"
#define NVS_KEY_AIO_USER        "aio_user"
#define NVS_KEY_AIO_KEY         "aio_key"
#define NVS_KEY_INTERVAL        "interval"

// --- DATA STRUCTURE ---
typedef struct {
    char wifi_ssid[32];
    char wifi_pass[64];
    char aio_user[32];
    char aio_key[64];
    uint32_t send_interval;
} farm_config_t;

// Khởi tạo NVS
esp_err_t app_nvs_init(void);

// 1. Lưu WiFi riêng
esp_err_t app_nvs_save_wifi(const char *ssid, const char *pass);

// 2. Lưu Adafruit IO riêng
esp_err_t app_nvs_save_aio(const char *user, const char *key);

// 3. Lưu Interval riêng (có kiểm tra < min threshold)
esp_err_t app_nvs_save_interval(uint32_t interval_ms);

// 4. Load toàn bộ cấu hình
esp_err_t app_nvs_load_config(farm_config_t *config);

#endif // APP_NVS_H