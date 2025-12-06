#include "wifi_manager.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include <string.h>
#include "esp_event.h"  
#include "esp_wifi.h"   
#include "esp_netif.h"  

// Include các module
#include "app_config.h"
#include "app_wifi.h"
#include "app_nvs.h"
#include "bsp_button.h"
#include "app_webserver.h"

static const char *TAG = "WIFI_MGR";

// Biến lưu trạng thái hiện tại
static wifi_mgr_mode_t s_current_mode = WIFI_MGR_MODE_OPERATION;

// Các biến quản lý việc thử kết nối mạng mới (New WiFi Update)
static bool s_retry_new_network = false;
static char s_pending_ssid[32] = {0};
static char s_pending_pass[64] = {0};

// ============================================================
// 1. LED STATUS TASK (Quản lý hiển thị đèn)
// ============================================================
static void led_mode_task(void *param) {
    gpio_reset_pin(PIN_LED_STATUS);
    gpio_set_direction(PIN_LED_STATUS, GPIO_MODE_OUTPUT);

    while (1) {
        if (s_current_mode == WIFI_MGR_MODE_OPERATION) {
            // --- OPERATION MODE ---
            // Yêu cầu: LED Sáng đứng (Solid ON) báo hiệu hệ thống đang chạy
            // [!] Lưu ý: Kiểm tra schematic board của bạn.
            // Nếu LED nối GPIO -> GND (Active High) thì set 1 là Sáng.
            // Nếu LED nối 3V3 -> GPIO (Active Low) thì set 0 là Sáng.
            // Code dưới giả định Active High (Set 1 = Sáng).
            gpio_set_level(PIN_LED_STATUS, 1); 
            vTaskDelay(pdMS_TO_TICKS(1000));
        } 
        else {
            // --- CONFIG / WEBSERVER MODE ---
            // Yêu cầu: Nháy báo hiệu đang chờ cấu hình
            gpio_set_level(PIN_LED_STATUS, 1);
            vTaskDelay(pdMS_TO_TICKS(200));
            gpio_set_level(PIN_LED_STATUS, 0);
            vTaskDelay(pdMS_TO_TICKS(200));
        }
    }
}

// ============================================================
// 2. EVENT HANDLER (Logic cập nhật Wifi mới)
// ============================================================
static void wifi_mgr_event_handler(void* arg, esp_event_base_t event_base,
                                   int32_t event_id, void* event_data) {
    // Chỉ xử lý logic lưu NVS khi đang ở Operation Mode và có yêu cầu đổi mạng
    if (s_current_mode == WIFI_MGR_MODE_OPERATION && event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        if (s_retry_new_network) {
            ESP_LOGI(TAG, ">>> CONNECTED TO NEW WIFI SUCCESSFULLY! SAVING TO NVS...");
            
            // Kết nối thành công mạng mới -> Lưu vào NVS
            app_nvs_save_wifi(s_pending_ssid, s_pending_pass);
            
            // Reset cờ
            s_retry_new_network = false;
            memset(s_pending_ssid, 0, 32);
            memset(s_pending_pass, 0, 64);
        }
    }
}

// ============================================================
// 3. LOGIC KHỞI TẠO & CHECK NÚT BẤM
// ============================================================
void wifi_manager_init(void) {
    ESP_LOGI(TAG, "Initializing WiFi Manager...");

    // Đăng ký Event Handler để xử lý logic lưu NVS khi đổi mạng
    esp_err_t err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_ERROR_CHECK(err);
    }
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_mgr_event_handler, NULL, NULL));

    // --- BƯỚC 1: CHECK BUTTON (BOOT DELAY) ---
    ESP_LOGW(TAG, ">>> Waiting for Button Press to enter CONFIG MODE (3s)...");
    
    // Cấu hình LED tạm thời để nháy chậm báo hiệu đang chờ
    gpio_reset_pin(PIN_LED_STATUS);
    gpio_set_direction(PIN_LED_STATUS, GPIO_MODE_OUTPUT);

    const int check_window_ms = WAITING_BUTTON_MS; // Thời gian chờ check: 3s
    const int step_ms = 50;           // Chu kỳ polling
    bool enter_config_mode = false;
    int elapsed = 0;

    while (elapsed < check_window_ms) {
        // Polling nút nhấn
        button_event_t evt = bsp_button_check();

        if (evt == BUTTON_EVENT_LONG_PRESS) {
            ESP_LOGW(TAG, "!!! LONG PRESS DETECTED -> ENTERING CONFIG MODE !!!");
            enter_config_mode = true;
            break; // Thoát vòng lặp ngay
        }

        // Hiệu ứng LED "thở" nhẹ khi boot
        if ((elapsed % 200) == 0) gpio_set_level(PIN_LED_STATUS, !gpio_get_level(PIN_LED_STATUS));

        vTaskDelay(pdMS_TO_TICKS(step_ms));
        elapsed += step_ms;
    }

    // --- BƯỚC 2: XỬ LÝ THEO MODE ---
    if (enter_config_mode) {
        // >>> MODE: CONFIG (WEBSERVER) <<<
        s_current_mode = WIFI_MGR_MODE_CONFIG;
        
        // Phát Wifi SoftAP
        app_wifi_init_softap("FARM_SETUP", "12345678"); // Pass 8 số cho bảo mật hơn Open
        
        ESP_LOGI(TAG, "System is in CONFIG MODE. SoftAP Started.");
        
        // [UPDATE] Khởi động Webserver
        app_webserver_start(); 
        ESP_LOGI(TAG, "Webserver & DNS started. Connect to 'FARM_SETUP' to config.");

    } else {
        // >>> MODE: OPERATION (NORMAL) <<<
        s_current_mode = WIFI_MGR_MODE_OPERATION;
        ESP_LOGI(TAG, "System is in OPERATION MODE.");

        // Load Config từ NVS
        farm_config_t config;
        esp_err_t err = app_nvs_load_config(&config);

        // Kiểm tra xem trong NVS có SSID hợp lệ không
        if (err == ESP_OK && strlen(config.wifi_ssid) > 0) {
            ESP_LOGI(TAG, "Connecting to WiFi from NVS: %s", config.wifi_ssid);
            app_wifi_init_sta(config.wifi_ssid, config.wifi_pass);
        } else {
            ESP_LOGW(TAG, "NVS Empty/Invalid. Using DEFAULT WiFi: %s", DEFAULT_WIFI_SSID);
            app_wifi_init_sta(DEFAULT_WIFI_SSID, DEFAULT_WIFI_PASS);
        }
    }

    // --- BƯỚC 3: CHẠY TASK LED HIỂN THỊ MODE ---
    // Stack 4096 để tránh stack overflow như lỗi cũ
    xTaskCreate(led_mode_task, "led_mode_task", 4096, NULL, 5, NULL);
}

// Hàm lấy mode hiện tại
wifi_mgr_mode_t wifi_manager_get_mode(void) {
    return s_current_mode;
}

// Hàm cập nhật mạng mới (Dùng cho Data Manager gọi)
void wifi_manager_update_network(const char *ssid, const char *pass) {
    if (s_current_mode != WIFI_MGR_MODE_OPERATION) {
        ESP_LOGW(TAG, "Cannot update WiFi in Config Mode");
        return;
    }

    ESP_LOGI(TAG, "Request switching to NEW WiFi: %s", ssid);

    // Lưu tạm thông tin
    strncpy(s_pending_ssid, ssid, sizeof(s_pending_ssid) - 1);
    strncpy(s_pending_pass, pass, sizeof(s_pending_pass) - 1);
    s_retry_new_network = true;

    // Gọi hàm connect mới trong app_wifi
    app_wifi_connect_sta(ssid, pass);
}