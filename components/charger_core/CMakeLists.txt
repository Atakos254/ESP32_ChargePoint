idf_component_register(
    SRCS "charger_core.c"
    INCLUDE_DIRS "include"
    REQUIRES freertos esp_timer esp_system log led_ctrl config_store wifi_mgr
)