#ifndef APP_MQTT_H
#define APP_MQTT_H

#include "esp_err.h"
#include "stdbool.h"

// Định nghĩa kiểu hàm callback để xử lý dữ liệu nhận về
typedef void (*mqtt_data_callback_t)(const char *topic, const char *data, int len);

int app_mqtt_publish(const char *topic, const char *data);
int app_mqtt_subscribe(const char *topic);

//Hàm init giờ nhận User và Key
void app_mqtt_init(const char *user, const char *key);

// Hàm mới: Đăng ký callback xử lý dữ liệu
void app_mqtt_set_data_callback(mqtt_data_callback_t cb);

bool app_mqtt_is_connected(void);

#endif