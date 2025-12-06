#ifndef APP_WIFI_H
#define APP_WIFI_H

#include <stdbool.h>
#include "esp_err.h"

// Khởi tạo WiFi ở chế độ Station (Kết nối Router)
void app_wifi_init_sta(const char *ssid, const char *pass);

// Khởi tạo WiFi ở chế độ Access Point (Phát Wifi)
void app_wifi_init_softap(const char *ssid, const char *pass);

// [NEW] Hàm dừng/ngắt kết nối Wifi (Dùng khi đổi mạng hoặc đổi mode)
void app_wifi_stop(void);

// [NEW] Hàm kết nối lại vào mạng mới (Runtime update)
void app_wifi_connect_sta(const char *ssid, const char *pass);

// Kiểm tra trạng thái kết nối
bool app_wifi_is_connected(void);

#endif