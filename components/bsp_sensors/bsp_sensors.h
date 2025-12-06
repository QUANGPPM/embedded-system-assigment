#ifndef BSP_SENSORS_H
#define BSP_SENSORS_H

#include "esp_err.h"

// Khởi tạo I2C và ADC
esp_err_t bsp_sensors_init(void);

// Đọc giá trị (Temp, Hum, Light)
// Trả về ESP_OK nếu đọc thành công
esp_err_t bsp_sensors_read(float *temp, float *hum, int *light_mv);

#endif // BSP_SENSORS_H