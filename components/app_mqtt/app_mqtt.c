#include <stdio.h>
#include <string.h>
#include "mqtt_client.h"
#include "esp_log.h"
#include "app_config.h"
#include "app_mqtt.h"

static const char *TAG = "APP_MQTT";
static esp_mqtt_client_handle_t client = NULL;
static mqtt_data_callback_t s_data_cb = NULL; // Biến lưu hàm callback

// [FILE: app_mqtt.c]
static bool s_mqtt_connected = false; // Biến static quản lý trạng thái

// Thêm hàm public này:
bool app_mqtt_is_connected(void) {
    return s_mqtt_connected;
}
// Hàm đăng ký (Gọi từ data_manager)
void app_mqtt_set_data_callback(mqtt_data_callback_t cb) {
    s_data_cb = cb;
}

// Callback xử lý sự kiện MQTT
static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data) {
    esp_mqtt_event_handle_t event = event_data;
    
    switch ((esp_mqtt_event_id_t)event_id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "MQTT Connected");
        s_mqtt_connected = true;
        // Subscribe các topic cấu hình ngay khi kết nối
        app_mqtt_subscribe(FEED_CFG_SSID);
        app_mqtt_subscribe(FEED_CFG_PASS);
        app_mqtt_subscribe(FEED_CFG_INTERVAL);
        break;

    case MQTT_EVENT_DATA:
        // Khi có dữ liệu, gọi hàm callback đã đăng ký (đẩy về data_manager)
        ESP_LOGI(TAG, "MQTT Message Received:");
        ESP_LOGI(TAG, "TOPIC: %.*s", event->topic_len, event->topic);
        ESP_LOGI(TAG, "DATA: %.*s", event->data_len, event->data);
        if (s_data_cb != NULL) {
            s_data_cb(event->topic, event->data, event->data_len);
        }
        break;

    case MQTT_EVENT_ERROR:
        ESP_LOGE(TAG, "MQTT Error");
        break;
        
    default:
        break;
    }
}

void app_mqtt_init(const char *user, const char *key) {
    // Cấu hình MQTT Broker với thông tin động từ NVS
    const esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = "mqtt://io.adafruit.com",
        .broker.address.port = 1883,
        .credentials.username = user, // Dùng biến truyền vào
        .credentials.authentication.password = key, // Dùng biến truyền vào
        .session.keepalive = 60,
    };

    client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, mqtt_event_handler, client);
    esp_mqtt_client_start(client);
}

int app_mqtt_publish(const char *topic, const char *data) {
    if (client == NULL) return -1;
    // QoS 1 đảm bảo tin đến ít nhất 1 lần
    int msg_id = esp_mqtt_client_publish(client, topic, data, 0, 1, 0);
    ESP_LOGI(TAG, "Sent publish to %s, msg_id=%d", topic, msg_id);
    return msg_id;
}

int app_mqtt_subscribe(const char *topic) {
    if (client == NULL) return -1;
    int msg_id = esp_mqtt_client_subscribe(client, topic, 1);
    ESP_LOGI(TAG, "Subscribed to %s, msg_id=%d", topic, msg_id);
    return msg_id;
}