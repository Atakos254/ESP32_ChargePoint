#pragma once

#include <stdbool.h>
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "charger_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Initialize MQTT client, subscribe to the command topic,
 * and connect to the configured broker.
 */
esp_err_t mqtt_mgr_init(QueueHandle_t cmd_queue, const char *device_id);

/*
 * Publish a charger telemetry JSON payload to the device status topic.
 */
esp_err_t mqtt_mgr_publish_status(const charger_telemetry_t *telemetry);

/*
 * Query MQTT connection state.
 */
bool mqtt_mgr_is_connected(void);

#ifdef __cplusplus
}
#endif