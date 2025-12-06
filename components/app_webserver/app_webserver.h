#ifndef APP_WEBSERVER_H
#define APP_WEBSERVER_H

#include "esp_err.h"

// Khởi tạo Webserver & DNS Server (Cho Captive Portal)
void app_webserver_start(void);

// Dừng Webserver
void app_webserver_stop(void);

#endif