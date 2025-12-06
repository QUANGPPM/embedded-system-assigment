idf_component_register(
    SRCS "bsp_sensors.c"
    INCLUDE_DIRS "."
    REQUIRES app_common driver esp_adc
)