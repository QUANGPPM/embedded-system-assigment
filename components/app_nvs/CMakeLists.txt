# File: components/app_nvs/CMakeLists.txt

idf_component_register(
    SRCS "app_nvs.c"
    INCLUDE_DIRS "."
    REQUIRES nvs_flash app_common
)