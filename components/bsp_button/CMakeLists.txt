idf_component_register(
    SRCS "bsp_button.c"
    INCLUDE_DIRS "."
    REQUIRES app_common driver esp_timer
)