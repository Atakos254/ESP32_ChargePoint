#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Core charger states required by the assessment.
 */
typedef enum {
    CHARGER_STATE_IDLE = 0,
    CHARGER_STATE_CHARGING,
    CHARGER_STATE_FAULT
} charger_state_t;

/*
 * Queue message types used to communicate commands safely between tasks.
 */
typedef enum {
    CHARGER_MSG_NONE = 0,
    CHARGER_MSG_START,
    CHARGER_MSG_STOP,
    CHARGER_MSG_FAULT,
    CHARGER_MSG_RESET_FAULT,
    CHARGER_MSG_UPDATE_WIFI
} charger_msg_type_t;

/*
 * Command message sent through the FreeRTOS queue.
 * UPDATE_WIFI uses the SSID/password fields.
 * Other message types ignore them.
 */
typedef struct {
    charger_msg_type_t type;
    char ssid[32];
    char password[64];
} charger_msg_t;

/*
 * Telemetry snapshot published over MQTT.
 */
typedef struct {
    char device_id[32];
    uint32_t uptime_s;
    float voltage_V;
    float current_A;
    charger_state_t charge_state;
    bool wifi_connected;
    bool mqtt_connected;
} charger_telemetry_t;

/*
 * Initialization parameters for charger_core.
 */
typedef struct {
    QueueHandle_t cmd_queue;
    const char *device_id;
} charger_core_init_t;

/*
 * Initialize charger core module.
 * This should be called once before the task is started.
 */
void charger_core_init(const charger_core_init_t *init);

/*
 * Start the charger FreeRTOS task.
 */
void charger_core_start_task(void);

/*
 * Copy the latest telemetry snapshot into the caller-provided structure.
 */
void charger_core_get_telemetry(charger_telemetry_t *out);

/*
 * Update connectivity flags so telemetry can report live status.
 */
void charger_core_set_connectivity(bool wifi_ok, bool mqtt_ok);

/*
 * Convert charger state enum to a user-friendly string.
 */
const char *charger_core_state_to_string(charger_state_t state);

#ifdef __cplusplus
}
#endif