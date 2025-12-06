#include <string.h>
#include "freertos/FreeRTOS.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "app_wifi.h"

static const char *TAG = "APP_WIFI";
static bool s_is_connected = false;
static bool s_is_initialized = false; 

// [NEW] Biến cờ: Cho phép retry hay không?
// - True: Khi đang chạy bình thường (Operation Mode)
// - False: Khi đang cấu hình (Config Mode)
static bool s_allow_reconnect = false; 

// Event Handler
static void wifi_event_handler(void* arg, esp_event_base_t event_base,
                               int32_t event_id, void* event_data)
{
    if (event_base == WIFI_EVENT) {
        if (event_id == WIFI_EVENT_STA_START) {
            ESP_LOGI(TAG, "WiFi STA Started.");
            // [SỬA ĐỔI QUAN TRỌNG 1]: KHÔNG tự động connect ở đây nữa.
            // Để tránh việc APSTA tự connect khi chưa cấu hình xong.
        } 
        else if (event_id == WIFI_EVENT_STA_DISCONNECTED) {
            s_is_connected = false;
            
            // [SỬA ĐỔI QUAN TRỌNG 2]: Chỉ retry nếu được phép
            if (s_allow_reconnect) { 
                esp_wifi_connect(); 
                ESP_LOGW(TAG, "WiFi Disconnected. Retrying connection...");
            } else {
                ESP_LOGI(TAG, "WiFi STA Disconnected (Retry disabled in Config Mode).");
            }
        }
    } 
    else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "Got IP: " IPSTR, IP2STR(&event->ip_info.ip));
        s_is_connected = true;
    }
}

// Helper: Init Stack (Giữ nguyên)
static void _wifi_init_base(void) {
    if (s_is_initialized) return;

    ESP_ERROR_CHECK(esp_netif_init());
    
    esp_err_t err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_ERROR_CHECK(err); 
    }
    
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, NULL));
    
    s_is_initialized = true;
}

// Hàm 1: Init STA (Chế độ chạy thật)
void app_wifi_init_sta(const char *ssid, const char *pass) {
    _wifi_init_base();
    s_is_connected = false;
    
    // [NEW] Cho phép reconnect vì đây là chế độ chạy thật
    s_allow_reconnect = true; 

    if (esp_netif_get_handle_from_ifkey("WIFI_STA_DEF") == NULL) {
         esp_netif_create_default_wifi_sta();
    }

    wifi_config_t wifi_config = {0};
    strncpy((char *)wifi_config.sta.ssid, ssid, sizeof(wifi_config.sta.ssid));
    strncpy((char *)wifi_config.sta.password, pass, sizeof(wifi_config.sta.password));
    wifi_config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());
    
    // [NEW] Vì đã bỏ auto-connect ở event START, ta phải gọi thủ công ở đây
    ESP_ERROR_CHECK(esp_wifi_connect()); 
}

// Hàm 2: Init SoftAP (Chế độ Config)
void app_wifi_init_softap(const char *ssid, const char *pass) {
    _wifi_init_base();
    
    // [NEW] Cấm reconnect STA để tránh loop, dành radio cho việc Scan
    s_allow_reconnect = false; 

    if (esp_netif_get_handle_from_ifkey("WIFI_STA_DEF") == NULL) {
         esp_netif_create_default_wifi_sta();
    }
    if (esp_netif_get_handle_from_ifkey("WIFI_AP_DEF") == NULL) {
        esp_netif_create_default_wifi_ap();
    }

    wifi_config_t wifi_config = {0};
    strncpy((char *)wifi_config.ap.ssid, ssid, sizeof(wifi_config.ap.ssid));
    strncpy((char *)wifi_config.ap.password, pass, sizeof(wifi_config.ap.password));
    wifi_config.ap.ssid_len = strlen(ssid);
    wifi_config.ap.channel = 1;
    wifi_config.ap.max_connection = 4;
    wifi_config.ap.authmode = WIFI_AUTH_WPA_WPA2_PSK;
    if (strlen(pass) == 0) {
        wifi_config.ap.authmode = WIFI_AUTH_OPEN;
    }

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA)); 
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());
    
    // KHÔNG GỌI esp_wifi_connect() ở đây
    ESP_LOGI(TAG, "SoftAP Init (APSTA Mode): Scan ready, Auto-connect disabled.");
}

void app_wifi_stop(void) {
    s_allow_reconnect = false; // [NEW] Stop retry
    if (s_is_initialized) {
        esp_wifi_stop();
    }
}

void app_wifi_connect_sta(const char *ssid, const char *pass) {
    if (!s_is_initialized) {
        app_wifi_init_sta(ssid, pass);
        return;
    }
    
    s_allow_reconnect = true; // [NEW] Cho phép retry
    
    app_wifi_stop();
    
    wifi_config_t wifi_config = {0};
    strncpy((char *)wifi_config.sta.ssid, ssid, sizeof(wifi_config.sta.ssid));
    strncpy((char *)wifi_config.sta.password, pass, sizeof(wifi_config.sta.password));
    wifi_config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_ERROR_CHECK(esp_wifi_connect()); // Gọi thủ công
    
    ESP_LOGI(TAG, "Switching WiFi to: %s", ssid);
}

bool app_wifi_is_connected(void) {
    return s_is_connected;
}