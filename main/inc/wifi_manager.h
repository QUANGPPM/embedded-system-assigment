#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <stdbool.h>

// Định nghĩa 2 chế độ hoạt động
typedef enum {
    WIFI_MGR_MODE_OPERATION = 0, // Chạy bình thường: Đọc sensor, gửi MQTT
    WIFI_MGR_MODE_CONFIG         // Cấu hình: Phát Wifi, chạy Webserver
} wifi_mgr_mode_t;

// Hàm khởi tạo chính
void wifi_manager_init(void);

wifi_mgr_mode_t wifi_manager_get_mode(void);
void wifi_manager_update_network(const char *ssid, const char *pass);

#endif