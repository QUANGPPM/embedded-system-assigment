#include "app_nvs.h"
#include "bsp_sensors.h"
#include "bsp_button.h"
#include "wifi_manager.h"
#include "data_manager.h" // <--- Include file này

void app_main(void) {
    // 1. Init Nền tảng & Phần cứng
    app_nvs_init();
    bsp_sensors_init();
    bsp_button_init(); 

    // 2. Init WiFi Manager
    // - Chờ 3s check nút nhấn
    // - Chọn Mode Config hoặc Operation
    // - Connect Wifi (nếu Operation) hoặc Phát SoftAP (nếu Config)
    wifi_manager_init();

    // 3. Init Data Manager (Core Logic)
    // - Tạo Queue, Sensor Task, MQTT Task
    // - Đăng ký xử lý lệnh từ xa
    data_manager_init(); 
}