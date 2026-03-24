idf_component_register(
    SRCS "mqtt_mgr.c"
    INCLUDE_DIRS "include"
    REQUIRES mqtt freertos log esp_event charger_core
)