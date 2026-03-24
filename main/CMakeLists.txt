idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    REQUIRES charger_core led_ctrl wifi_mgr mqtt_mgr config_store
)