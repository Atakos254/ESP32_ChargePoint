#include "charger_core.h"

#include <stdlib.h>
#include <string.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "esp_random.h"
#include "esp_system.h"
#include "led_ctrl.h"
#include "config_store.h"
#include "wifi_mgr.h"

/* Task settings */
#define CHARGER_TASK_NAME        "charger_task"
#define CHARGER_TASK_STACK_SIZE  4096
#define CHARGER_TASK_PRIORITY    5
#define CHARGER_LOOP_PERIOD_MS   1000

/* Electrical simulation bounds */
#define VOLTAGE_MIN_V 220.0f
#define VOLTAGE_MAX_V 240.0f
#define CURRENT_MIN_A 4.0f
#define CURRENT_MAX_A 16.0f

static const char *TAG = "CHARGER";

/*
 * Internal module state.
 * This state is private to charger_core and not shared directly between tasks.
 */
static QueueHandle_t s_cmd_queue = NULL;
static charger_telemetry_t s_telemetry;
static bool s_initialized = false;

/*
 * Generate a small random float delta between min_delta and max_delta.
 */
static float random_delta(float min_delta, float max_delta)
{
    float r = (float)esp_random() / (float)UINT32_MAX;
    return min_delta + (r * (max_delta - min_delta));
}

/*
 * Clamp a float value into the given range.
 */
static float clampf(float value, float min_val, float max_val)
{
    if (value < min_val) {
        return min_val;
    }
    if (value > max_val) {
        return max_val;
    }
    return value;
}

/*
 * Handle state transitions in one place.
 * This keeps LED updates and logging consistent.
 */
static void set_state(charger_state_t new_state)
{
    charger_state_t old_state = s_telemetry.charge_state;

    if (old_state == new_state) {
        return;
    }

    s_telemetry.charge_state = new_state;

    ESP_LOGI(TAG, "State transition: %s -> %s",
             charger_core_state_to_string(old_state),
             charger_core_state_to_string(new_state));

    /* Map charger state to LED state explicitly. */
    switch (new_state) {
        case CHARGER_STATE_IDLE:
            led_ctrl_set_state(LED_STATE_IDLE);
            break;
        case CHARGER_STATE_CHARGING:
            led_ctrl_set_state(LED_STATE_CHARGING);
            break;
        case CHARGER_STATE_FAULT:
            led_ctrl_set_state(LED_STATE_FAULT);
            break;
        default:
            break;
    }

    if ((new_state == CHARGER_STATE_IDLE) || (new_state == CHARGER_STATE_FAULT)) {
        s_telemetry.current_A = 0.0f;
    }
}

/*
 * Simulate voltage and current once per loop.
 * Voltage always drifts slightly.
 * Current depends on state.
 */
static void update_simulated_measurements(void)
{
    /* Voltage random walk across the required range. */
    s_telemetry.voltage_V += random_delta(-0.8f, 0.8f);
    s_telemetry.voltage_V = clampf(s_telemetry.voltage_V, VOLTAGE_MIN_V, VOLTAGE_MAX_V);

    switch (s_telemetry.charge_state) {
        case CHARGER_STATE_IDLE:
            s_telemetry.current_A = 0.0f;
            break;

        case CHARGER_STATE_CHARGING:
            /*
             * Current also follows a random walk when charging.
             * If current is zero for any reason, seed it inside the valid range.
             */
            if (s_telemetry.current_A < CURRENT_MIN_A) {
                s_telemetry.current_A = 8.0f;
            }

            s_telemetry.current_A += random_delta(-1.0f, 1.0f);
            s_telemetry.current_A = clampf(s_telemetry.current_A, CURRENT_MIN_A, CURRENT_MAX_A);
            break;

        case CHARGER_STATE_FAULT:
            s_telemetry.current_A = 0.0f;
            break;

        default:
            s_telemetry.current_A = 0.0f;
            break;
    }
}

/*
 * Process one command message from the queue.
 */
static void process_command(const charger_msg_t *msg)
{
    if (msg == NULL) {
        return;
    }

    switch (msg->type) {
        case CHARGER_MSG_START:
            ESP_LOGI(TAG, "Processing command: START_CHARGE");
            if (s_telemetry.charge_state != CHARGER_STATE_FAULT) {
                set_state(CHARGER_STATE_CHARGING);
            } else {
                ESP_LOGW(TAG, "Cannot start charging while in FAULT state");
            }
            break;

        case CHARGER_MSG_STOP:
            ESP_LOGI(TAG, "Processing command: STOP_CHARGE");
            if (s_telemetry.charge_state == CHARGER_STATE_CHARGING) {
                set_state(CHARGER_STATE_IDLE);
            }
            break;

        case CHARGER_MSG_FAULT:
            ESP_LOGI(TAG, "Processing command: INJECT_FAULT");
            set_state(CHARGER_STATE_FAULT);
            break;

        case CHARGER_MSG_RESET_FAULT:
            ESP_LOGI(TAG, "Processing command: RESET_FAULT");
            if (s_telemetry.charge_state == CHARGER_STATE_FAULT) {
                set_state(CHARGER_STATE_IDLE);
            }
            break;

        case CHARGER_MSG_UPDATE_WIFI:
            ESP_LOGI(TAG, "Processing command: UPDATE_WIFI | new_ssid=%s", msg->ssid);

            /*
             * Save new credentials to NVS first so they persist across reboot.
             */
            if (config_store_save_wifi(msg->ssid, msg->password) == ESP_OK) {
                ESP_LOGI(TAG, "Saved updated Wi-Fi credentials to NVS");

                /*
                 * Reconnect immediately using the new credentials.
                 */
                if (wifi_mgr_reconnect_with_new_credentials(msg->ssid, msg->password) == ESP_OK) {
                    ESP_LOGI(TAG, "Triggered Wi-Fi reconnect with updated credentials");
                } else {
                    ESP_LOGW(TAG, "Failed to reconnect Wi-Fi with updated credentials");
                }
            } else {
                ESP_LOGW(TAG, "Failed to save updated Wi-Fi credentials");
            }
            break;

        case CHARGER_MSG_NONE:
        default:
            ESP_LOGW(TAG, "Received unknown or empty charger message");
            break;
    }
}

/*
 * Main charger task.
 * This owns charger behavior, state transitions, and measurement simulation.
 */
static void charger_task(void *arg)
{
    (void)arg;

    ESP_LOGI(TAG, "Charger task started");

    TickType_t last_wake_time = xTaskGetTickCount();
    const TickType_t loop_period_ticks = pdMS_TO_TICKS(CHARGER_LOOP_PERIOD_MS);

    while (true) {
        charger_msg_t msg;

        /*
         * Drain pending commands quickly each cycle.
         * Non-blocking receive keeps loop timing predictable.
         */
        while (xQueueReceive(s_cmd_queue, &msg, 0) == pdTRUE) {
            process_command(&msg);
        }

        /* Refresh simulated sensor values once per cycle. */
        update_simulated_measurements();

        /* Compute uptime in seconds from system time. */
        s_telemetry.uptime_s = (uint32_t)(esp_timer_get_time() / 1000000ULL);

        ESP_LOGI(TAG,
                 "Telemetry update | state=%s voltage=%.2f V current=%.2f A uptime=%lu s",
                 charger_core_state_to_string(s_telemetry.charge_state),
                 s_telemetry.voltage_V,
                 s_telemetry.current_A,
                 (unsigned long)s_telemetry.uptime_s);

        vTaskDelayUntil(&last_wake_time, loop_period_ticks);
    }
}

void charger_core_init(const charger_core_init_t *init)
{
    if ((init == NULL) || (init->cmd_queue == NULL) || (init->device_id == NULL)) {
        ESP_LOGE(TAG, "charger_core_init called with invalid arguments");
        return;
    }

    memset(&s_telemetry, 0, sizeof(s_telemetry));
    s_cmd_queue = init->cmd_queue;

    /* Start in IDLE as required by the task brief. */
    s_telemetry.charge_state = CHARGER_STATE_IDLE;
    s_telemetry.voltage_V = 230.0f;
    s_telemetry.current_A = 0.0f;
    s_telemetry.wifi_connected = false;
    s_telemetry.mqtt_connected = false;

    strlcpy(s_telemetry.device_id, init->device_id, sizeof(s_telemetry.device_id));

    /* Apply initial LED state immediately. */
    led_ctrl_set_state(LED_STATE_IDLE);

    s_initialized = true;

    ESP_LOGI(TAG, "charger_core initialized for device_id=%s", s_telemetry.device_id);
}

void charger_core_start_task(void)
{
    if (!s_initialized) {
        ESP_LOGE(TAG, "charger_core_start_task called before init");
        return;
    }

    xTaskCreate(
        charger_task,
        CHARGER_TASK_NAME,
        CHARGER_TASK_STACK_SIZE,
        NULL,
        CHARGER_TASK_PRIORITY,
        NULL
    );
}

void charger_core_get_telemetry(charger_telemetry_t *out)
{
    if (out == NULL) {
        return;
    }

    /*
     * This project is small, so a direct struct copy is enough here.
     * In a more complex system, a mutex could be added around shared snapshots.
     */
    *out = s_telemetry;
}

void charger_core_set_connectivity(bool wifi_ok, bool mqtt_ok)
{
    s_telemetry.wifi_connected = wifi_ok;
    s_telemetry.mqtt_connected = mqtt_ok;
}

const char *charger_core_state_to_string(charger_state_t state)
{
    switch (state) {
        case CHARGER_STATE_IDLE:
            return "IDLE";
        case CHARGER_STATE_CHARGING:
            return "CHARGING";
        case CHARGER_STATE_FAULT:
            return "FAULT";
        default:
            return "UNKNOWN";
    }
}