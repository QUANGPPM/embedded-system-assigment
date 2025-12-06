#include "bsp_button.h"
#include "driver/gpio.h"
#include "app_config.h"
#include "esp_timer.h"

void bsp_button_init(void) {
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << PIN_BUTTON_CONFIG),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE, // Thông thường nút Boot có sẵn pullup, nhưng cứ config cho chắc
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&io_conf);
}

button_event_t bsp_button_check(void) {
    static bool is_pressing = false;
    static int64_t start_time = 0;
    
    int level = gpio_get_level(PIN_BUTTON_CONFIG);

    // Logic cho Active Low (Nhấn = 0)
    if (level == BUTTON_ACTIVE_LEVEL) {
        if (!is_pressing) {
            // Bắt đầu nhấn
            is_pressing = true;
            start_time = esp_timer_get_time(); // Đơn vị us
        } else {
            // Đang giữ nút -> Kiểm tra thời gian ngay lập tức
            int64_t duration_ms = (esp_timer_get_time() - start_time) / 1000;
            if (duration_ms > BUTTON_LONG_PRESS_MS) {
                // Đã giữ đủ lâu -> Reset trạng thái để không báo lại liên tục
                is_pressing = false; 
                return BUTTON_EVENT_LONG_PRESS;
            }
        }
    } else {
        // Đã nhả nút
        if (is_pressing) {
            is_pressing = false;
            int64_t duration_ms = (esp_timer_get_time() - start_time) / 1000;
            if (duration_ms < BUTTON_LONG_PRESS_MS && duration_ms > 50) { // >50ms để lọc nhiễu
                return BUTTON_EVENT_SHORT_PRESS;
            }
        }
    }
    return BUTTON_EVENT_NONE;
}