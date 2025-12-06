#include "data_manager.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include "string.h"
#include <stdlib.h> // cho atoi

// Include các module
#include "app_config.h"
#include "app_nvs.h"
#include "app_mqtt.h"
#include "bsp_sensors.h"
#include "wifi_manager.h" // Để check mode và gọi update network
#include "esp_event.h"  
#include "esp_wifi.h"  
#include "esp_netif.h"

static const char *TAG = "DATA_MGR";

// --- GLOBAL VARIABLES ---
static uint32_t g_send_interval_ms = DEFAULT_INTERVAL_MS; // Mặc định 15s
static QueueHandle_t s_sensor_queue = NULL;

// Biến tạm để lưu thông tin Wifi khi nhận từ MQTT (do SSID và Pass đến lẻ tẻ)
static char s_temp_ssid[32] = {0};
static char s_temp_pass[64] = {0};

// Struct dữ liệu trong Queue
typedef struct {
    float temp;
    float hum;
    int light;
} sensor_packet_t;

// ============================================================
// 1. MQTT CALLBACK (Xử lý điều khiển từ xa)
// ============================================================
static void mqtt_data_callback(const char *topic, const char *data, int len) {
    // 1. Copy data sang buffer string để xử lý an toàn
    char value_str[64];
    if (len >= sizeof(value_str)) len = sizeof(value_str) - 1;
    memcpy(value_str, data, len);
    value_str[len] = '\0';

    ESP_LOGI(TAG, "MQTT CMD -> Topic: %s | Val: %s", topic, value_str);

    // --- CASE A: THAY ĐỔI INTERVAL ---
    if (strstr(topic, FEED_CFG_INTERVAL)) {
        int val = atoi(value_str);
        uint32_t new_interval = (uint32_t)val;

        // LOGIC VALIDATION: Không cho phép dưới 15s
        if (new_interval < MIN_INTERVAL_MS) {
            ESP_LOGW(TAG, "Interval %lu < %d. Force set to %d", new_interval, MIN_INTERVAL_MS, MIN_INTERVAL_MS);
            new_interval = MIN_INTERVAL_MS;
        }

        // Lưu vào NVS
        app_nvs_save_interval(new_interval);
        
        // Cập nhật biến toàn cục -> Task Sensor sẽ chạy theo nhịp mới ngay lập tức
        g_send_interval_ms = new_interval;
        ESP_LOGI(TAG, ">>> UPDATE INTERVAL SUCCESS: %lu ms", g_send_interval_ms);
    }
    
    // --- CASE B: NHẬN SSID MỚI ---
    else if (strstr(topic, FEED_CFG_SSID)) {
        strncpy(s_temp_ssid, value_str, sizeof(s_temp_ssid) - 1);
        ESP_LOGI(TAG, "Received SSID: %s (Waiting for Password...)", s_temp_ssid);
    }

    // --- CASE C: NHẬN PASSWORD MỚI -> KÍCH HOẠT ĐỔI MẠNG ---
    else if (strstr(topic, FEED_CFG_PASS)) {
        strncpy(s_temp_pass, value_str, sizeof(s_temp_pass) - 1);
        
        // Kiểm tra: Phải có SSID trước đó thì mới thực hiện
        if (strlen(s_temp_ssid) > 0) {
            ESP_LOGW(TAG, "Received Pass. Triggering WiFi Switch to: %s", s_temp_ssid);
            
            // Gọi Wifi Manager để thực hiện quy trình đổi mạng
            // (Wifi Manager sẽ ngắt mạng cũ -> nối mạng mới -> nếu OK thì lưu NVS)
            wifi_manager_update_network(s_temp_ssid, s_temp_pass);
            
            // Xóa buffer sau khi gửi lệnh để tránh dùng lại dữ liệu cũ
            memset(s_temp_ssid, 0, sizeof(s_temp_ssid));
            memset(s_temp_pass, 0, sizeof(s_temp_pass));
        } else {
            ESP_LOGW(TAG, "Received Pass but SSID is empty. Ignored.");
        }
    }
}

// --- HELPER: Hàm sắp xếp mảng float (Tăng dần) ---
static void sort_float_array(float *arr, int n) {
    for (int i = 0; i < n - 1; i++) {
        for (int j = 0; j < n - i - 1; j++) {
            if (arr[j] > arr[j + 1]) {
                float temp = arr[j];
                arr[j] = arr[j + 1];
                arr[j + 1] = temp;
            }
        }
    }
}

// --- HELPER: Hàm sắp xếp mảng int (Tăng dần) ---
static void sort_int_array(int *arr, int n) {
    for (int i = 0; i < n - 1; i++) {
        for (int j = 0; j < n - i - 1; j++) {
            if (arr[j] > arr[j + 1]) {
                int temp = arr[j];
                arr[j] = arr[j + 1];
                arr[j + 1] = temp;
            }
        }
    }
}

// ============================================================
// 2. SENSOR TASK (PRODUCER) - UPDATED
// ============================================================
static void sensor_task(void *param) {
    // Các mảng lưu trữ mẫu
    float samples_temp[SAMPLE_COUNT];
    float samples_hum[SAMPLE_COUNT];
    int   samples_light[SAMPLE_COUNT];

    while (1) {
        // Chỉ chạy logic khi ở Operation Mode
        if (wifi_manager_get_mode() == WIFI_MGR_MODE_OPERATION) {
            
            // 1. Tính toán thời gian delay giữa các mẫu
            // Ví dụ: Interval 15s -> Mỗi mẫu cách nhau 1.5s
            uint32_t sample_interval = g_send_interval_ms / SAMPLE_COUNT;
            
            ESP_LOGI(TAG, "Start Sampling %d times (Delay/Sample: %lu ms)...", SAMPLE_COUNT, sample_interval);

            // 2. Vòng lặp lấy mẫu (Sampling Loop)
            for (int i = 0; i < SAMPLE_COUNT; i++) {
                // Kiểm tra lại Mode trong lúc lấy mẫu (để thoát nhanh nếu user đổi mode)
                if (wifi_manager_get_mode() != WIFI_MGR_MODE_OPERATION) break;

                float t = 0, h = 0;
                int l = 0;
                
                // Đọc cảm biến
                esp_err_t err = bsp_sensors_read(&t, &h, &l);
                
                if (err == ESP_OK) {
                    samples_temp[i] = t;
                    samples_hum[i]  = h;
                    samples_light[i]= l;
                    // ESP_LOGD(TAG, "Sample [%d]: T=%.1f H=%.1f L=%d", i, t, h, l);
                } else {
                    // Nếu lỗi, dùng lại giá trị trước đó hoặc gán 0 (ở đây tạm gán 0)
                    // Thực tế nên xử lý kỹ hơn, nhưng để đơn giản ta gán giá trị hợp lệ gần nhất hoặc 0
                    samples_temp[i] = (i > 0) ? samples_temp[i-1] : 0;
                    samples_hum[i]  = (i > 0) ? samples_hum[i-1] : 0;
                    samples_light[i]= (i > 0) ? samples_light[i-1] : 0;
                    ESP_LOGW(TAG, "Sample [%d] Failed, using backup value", i);
                }

                // Delay chờ mẫu tiếp theo
                vTaskDelay(pdMS_TO_TICKS(sample_interval));
            }

            // Nếu bị ngắt giữa chừng do đổi mode, bỏ qua bước tính toán
            if (wifi_manager_get_mode() != WIFI_MGR_MODE_OPERATION) {
                vTaskDelay(pdMS_TO_TICKS(1000));
                continue;
            }

            // 3. Sắp xếp mảng (Sorting)
            sort_float_array(samples_temp, SAMPLE_COUNT);
            sort_float_array(samples_hum, SAMPLE_COUNT);
            sort_int_array(samples_light, SAMPLE_COUNT);

            // 4. Tính trung bình cắt bỏ (Trimmed Mean)
            // Bỏ phần tử đầu (Min) và cuối (Max), cộng dồn phần tử index 1 đến 8
            float sum_temp = 0;
            float sum_hum = 0;
            long  sum_light = 0;
            int   valid_count = SAMPLE_COUNT - IGNORE_COUNT; // 10 - 2 = 8

            for (int i = 1; i < SAMPLE_COUNT - 1; i++) {
                sum_temp += samples_temp[i];
                sum_hum  += samples_hum[i];
                sum_light+= samples_light[i];
            }

            // 5. Đóng gói dữ liệu trung bình
            sensor_packet_t packet;
            packet.temp = sum_temp / valid_count;
            packet.hum  = sum_hum / valid_count;
            packet.light= (int)(sum_light / valid_count);

            ESP_LOGI(TAG, ">>> PROCESSED DATA: T=%.2f H=%.2f L=%d", packet.temp, packet.hum, packet.light);

            // 6. Đẩy vào Queue
            if (xQueueSend(s_sensor_queue, &packet, 0) != pdTRUE) {
                ESP_LOGW(TAG, "Queue Full! Dropping processed data.");
            }

        } else {
            // Nếu không phải Operation Mode, ngủ 1s rồi check lại
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }
}
// ============================================================
// 3. MQTT TASK (CONSUMER)
// ============================================================
static void mqtt_task(void *param) {
    sensor_packet_t rx_data;
    char payload[32];

    while (1) {
        // Chờ dữ liệu từ Queue (Block vô hạn cho đến khi có tin)
        if (xQueueReceive(s_sensor_queue, &rx_data, portMAX_DELAY) == pdTRUE) {
            
            // Chỉ gửi khi ở Mode Operation
            if (wifi_manager_get_mode() == WIFI_MGR_MODE_OPERATION) {
                
                if (app_mqtt_is_connected()) { 
                    // 1. Publish Nhiệt độ
                    snprintf(payload, sizeof(payload), "%.2f", rx_data.temp);
                    app_mqtt_publish(FEED_TEMP_ID, payload);

                    // 2. Publish Độ ẩm
                    snprintf(payload, sizeof(payload), "%.2f", rx_data.hum);
                    app_mqtt_publish(FEED_HUM_ID, payload);

                    // 3. Publish Ánh sáng
                    snprintf(payload, sizeof(payload), "%d", rx_data.light);
                    app_mqtt_publish(FEED_LIGHT_ID, payload);

                    ESP_LOGI(TAG, "SENT MQTT: T=%.2f H=%.2f L=%d", rx_data.temp, rx_data.hum, rx_data.light);
                } else {
                    ESP_LOGW(TAG, "Skipping MQTT Publish (MQTT not connected)");
                }

            }
        }
    }
}

// Biến cờ check trạng thái MQTT (cần thêm vào đầu file static bool s_mqtt_started = false;)
static bool s_mqtt_started = false;

static void data_mgr_event_handler(void* arg, esp_event_base_t event_base,
                                   int32_t event_id, void* event_data) {
    if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ESP_LOGI(TAG, ">>> WIFI GOT IP.");
        
        // CHỈ KHỞI TẠO NẾU CHƯA TỪNG KHỞI TẠO
        if (!s_mqtt_started) {
            ESP_LOGI(TAG, ">>> Starting MQTT Client for the first time...");
            farm_config_t config;
            app_nvs_load_config(&config);
            
            app_mqtt_init(config.aio_user, config.aio_key);
            s_mqtt_started = true; 
        } else {
            // Nếu đã start rồi, MQTT Client tự động kết nối lại khi thấy có mạng.
            // Không cần làm gì cả, hoặc chỉ in log báo.
            ESP_LOGI(TAG, ">>> MQTT Client already running, waiting for auto-reconnect...");
        }
    } 
}
// ============================================================
// 4. INIT FUNCTION
// ============================================================
void data_manager_init(void) {
    ESP_LOGI(TAG, "Initializing Data Manager...");

    // 1. Đăng ký lắng nghe sự kiện IP
    // (Lưu ý: Cần đảm bảo esp_event_loop_create_default() đã được gọi ở main hoặc wifi_manager trước đó)
    esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, 
                                        data_mgr_event_handler, NULL, NULL);
    esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, 
                                        data_mgr_event_handler, NULL, NULL);

    // 2. Load Cấu hình Interval (Giữ nguyên)
    farm_config_t config;
    app_nvs_load_config(&config);
    if (config.send_interval >= MIN_INTERVAL_MS) {
        g_send_interval_ms = config.send_interval;
    }


    // 3. Tạo Queue & Task (Giữ nguyên)
    s_sensor_queue = xQueueCreate(SENSOR_QUEUE_SIZE, sizeof(sensor_packet_t));
    app_mqtt_set_data_callback(mqtt_data_callback);
    xTaskCreate(sensor_task, "sensor_task", 4096, NULL, 5, NULL);
    xTaskCreate(mqtt_task, "mqtt_task", 4096, NULL, 5, NULL);
}