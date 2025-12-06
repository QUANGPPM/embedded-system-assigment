#include "bsp_sensors.h"
#include "app_config.h"
#include "driver/i2c.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "BSP_SENSORS";
static adc_oneshot_unit_handle_t adc1_handle;

// --- Helper: Init I2C cho DHT20 ---
static void i2c_master_init(void) {
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = I2C_MASTER_SDA_IO,
        .scl_io_num = I2C_MASTER_SCL_IO,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_MASTER_FREQ_HZ,
    };
    i2c_param_config(I2C_MASTER_NUM, &conf);
    i2c_driver_install(I2C_MASTER_NUM, conf.mode, 0, 0, 0);
}

// --- Helper: Init ADC Oneshot ---
static void adc_init(void) {
    adc_oneshot_unit_init_cfg_t init_config1 = {
        .unit_id = ADC_UNIT_ID,
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_config1, &adc1_handle));

    adc_oneshot_chan_cfg_t config = {
        .bitwidth = ADC_BITWIDTH_DEFAULT,
        // SỬA LỖI: Thay ADC_ATTEN_DB_11 bằng ADC_ATTEN_DB_12 cho ESP-IDF v5.x
        .atten = ADC_ATTEN_DB_12, 
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc1_handle, ADC_CHANNEL_ID, &config));
}

esp_err_t bsp_sensors_init(void) {
    ESP_LOGI(TAG, "Initializing Sensors...");
    i2c_master_init();
    adc_init();
    return ESP_OK;
}

// --- Logic đọc DHT20 ---
static esp_err_t read_dht20(float *temp, float *hum) {
    uint8_t data[7];
    uint8_t cmd[] = {0xAC, 0x33, 0x00};
    i2c_master_write_to_device(I2C_MASTER_NUM, DHT20_ADDR, cmd, sizeof(cmd), pdMS_TO_TICKS(100));
    vTaskDelay(pdMS_TO_TICKS(80));

    esp_err_t err = i2c_master_read_from_device(I2C_MASTER_NUM, DHT20_ADDR, data, 7, pdMS_TO_TICKS(100));
    if (err != ESP_OK) {
        return err;
    }

    if (data[0] & 0x80) {
        return ESP_ERR_TIMEOUT;
    }

    uint32_t raw_hum = ((uint32_t)data[1] << 12) | ((uint32_t)data[2] << 4) | ((uint32_t)data[3] >> 4);
    uint32_t raw_temp = (((uint32_t)data[3] & 0x0F) << 16) | ((uint32_t)data[4] << 8) | data[5];

    *hum = raw_hum * 100.0 / 1048576.0;
    *temp = (raw_temp * 200.0 / 1048576.0) - 50.0;

    return ESP_OK;
}

esp_err_t bsp_sensors_read(float *temp, float *hum, int *light_raw) {
    ESP_ERROR_CHECK(adc_oneshot_read(adc1_handle, ADC_CHANNEL_ID, light_raw));
    esp_err_t err = read_dht20(temp, hum);
    return err;
}