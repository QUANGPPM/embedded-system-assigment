file(GLOB_RECURSE srcs "main.c" "src/*.c")

idf_component_register(
    SRCS "${srcs}"
    INCLUDE_DIRS "./inc"
    REQUIRES app_common app_nvs bsp_sensors bsp_button app_wifi app_mqtt app_webserver
    )