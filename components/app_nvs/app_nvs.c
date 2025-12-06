#include "app_nvs.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_log.h"
#include <string.h>

static const char *TAG = "APP_NVS";
#define NVS_NAMESPACE "farm_config" // Tên namespace trong NVS partition

// --- 1. Hàm khởi tạo ---
esp_err_t app_nvs_init(void) {
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    return ret;
}

// --- Helper: Mở NVS handle ---
static esp_err_t _nvs_open_handle(nvs_handle_t *handle, nvs_open_mode_t mode) {
    return nvs_open(NVS_NAMESPACE, mode, handle);
}

// --- 2. Lưu Wifi (SSID & Pass) ---
esp_err_t app_nvs_save_wifi(const char *ssid, const char *pass) {
    nvs_handle_t handle;
    esp_err_t err = _nvs_open_handle(&handle, NVS_READWRITE);
    if (err != ESP_OK) return err;

    err |= nvs_set_str(handle, NVS_KEY_SSID, ssid);
    err |= nvs_set_str(handle, NVS_KEY_PASS, pass);
    err |= nvs_commit(handle);
    
    nvs_close(handle);
    ESP_LOGI(TAG, "Saved WiFi: SSID=%s", ssid);
    return err;
}

// --- 3. Lưu Adafruit IO (User & Key) ---
esp_err_t app_nvs_save_aio(const char *user, const char *key) {
    nvs_handle_t handle;
    esp_err_t err = _nvs_open_handle(&handle, NVS_READWRITE);
    if (err != ESP_OK) return err;

    err |= nvs_set_str(handle, NVS_KEY_AIO_USER, user);
    err |= nvs_set_str(handle, NVS_KEY_AIO_KEY, key);
    err |= nvs_commit(handle);

    nvs_close(handle);
    ESP_LOGI(TAG, "Saved AIO: User=%s", user);
    return err;
}

// --- 4. Lưu Interval (RAW - Không kiểm tra Logic) ---
esp_err_t app_nvs_save_interval(uint32_t interval_ms) {
    // UPDATED: Đã xóa logic kiểm tra MIN_INTERVAL_MS.
    // Layer trên (Web/MQTT) chịu trách nhiệm validate trước khi gọi hàm này.
    
    nvs_handle_t handle;
    esp_err_t err = _nvs_open_handle(&handle, NVS_READWRITE);
    if (err != ESP_OK) return err;

    err = nvs_set_u32(handle, NVS_KEY_INTERVAL, interval_ms);
    err |= nvs_commit(handle);

    nvs_close(handle);
    ESP_LOGI(TAG, "Saved Interval: %lu ms", interval_ms);
    return err;
}

// --- 5. Load toàn bộ cấu hình ---
esp_err_t app_nvs_load_config(farm_config_t *config) {
    nvs_handle_t handle;
    esp_err_t err = _nvs_open_handle(&handle, NVS_READONLY);

    // Macro load string an toàn
    #define LOAD_STR(key, dest, def) do { \
        size_t len = sizeof(dest); \
        if(nvs_get_str(handle, key, dest, &len) != ESP_OK) { \
            strcpy(dest, def); \
        } \
    } while(0)

    if (err != ESP_OK) {
        ESP_LOGW(TAG, "NVS empty. Loading Defaults.");
        strcpy(config->wifi_ssid, DEFAULT_WIFI_SSID);
        strcpy(config->wifi_pass, DEFAULT_WIFI_PASS);
        strcpy(config->aio_user, DEFAULT_AIO_USER);
        strcpy(config->aio_key, DEFAULT_AIO_KEY);
        config->send_interval = DEFAULT_INTERVAL_MS;
        return ESP_OK; 
    }

    // Load dữ liệu
    LOAD_STR(NVS_KEY_SSID, config->wifi_ssid, DEFAULT_WIFI_SSID);
    LOAD_STR(NVS_KEY_PASS, config->wifi_pass, DEFAULT_WIFI_PASS);
    LOAD_STR(NVS_KEY_AIO_USER, config->aio_user, DEFAULT_AIO_USER);
    LOAD_STR(NVS_KEY_AIO_KEY, config->aio_key, DEFAULT_AIO_KEY);

    if(nvs_get_u32(handle, NVS_KEY_INTERVAL, &config->send_interval) != ESP_OK) {
        config->send_interval = DEFAULT_INTERVAL_MS;
    }

    nvs_close(handle);
    ESP_LOGI(TAG, "Config Loaded Successfully");
    return ESP_OK;
}