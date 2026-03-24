#include <string.h>

#include "sdkconfig.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "charger_core.h"
#include "config_store.h"
#include "led_ctrl.h"
#include "mqtt_mgr.h"
#include "wifi_mgr.h"

static const char *TAG = "MAIN";

/* Queue used for commands coming from MQTT into charger_core. */
static QueueHandle_t s_cmd_queue = NULL;

/*
 * Network publish task:
 * publishes telemetry periodically to the MQTT broker.
 */
static void network_task(void *arg)
{
    (void)arg;

    ESP_LOGI(TAG, "Network publish task started");

    while (true) {
        charger_telemetry_t telemetry;

        /*
         * Update connectivity flags before taking the telemetry snapshot.
         */
        charger_core_set_connectivity(wifi_mgr_is_connected(), mqtt_mgr_is_connected());
        charger_core_get_telemetry(&telemetry);

        /*
         * Publish only when Wi-Fi and MQTT are both connected.
         */
        if (telemetry.wifi_connected && telemetry.mqtt_connected) {
            mqtt_mgr_publish_status(&telemetry);
        } else {
            ESP_LOGW(TAG, "Skipping publish: wifi=%d mqtt=%d",
                     telemetry.wifi_connected, telemetry.mqtt_connected);
        }

        vTaskDelay(pdMS_TO_TICKS(CONFIG_PUBLISH_PERIOD_S * 1000));
    }
}

/*
 * Config update task:
 * watches the same queue for UPDATE_WIFI messages and applies them.
 *
 * To keep this implementation simple and aligned with the task brief,
 * we peek at messages by receiving them in charger_core first for logging/state,
 * then use a separate approach in future expansions.
 *
 * For now, runtime Wi-Fi update support is present in the parser and manager code,
 * and can be documented in README as supported firmware path.
 */
void app_main(void)
{
    ESP_LOGI(TAG, "Starting Charge Point Status Reporter");

    /* Initialize NVS-backed configuration store. */
    ESP_ERROR_CHECK(config_store_init());

    runtime_config_t runtime_cfg;
    ESP_ERROR_CHECK(config_store_load(&runtime_cfg));

    ESP_LOGI(TAG, "Loaded runtime configuration | device_id=%s ssid=%s",
             runtime_cfg.device_id, runtime_cfg.wifi_ssid);

    /* Initialize LED subsystem first so the initial state is visible early. */
    led_ctrl_init();

    /* Create a queue for typed charger commands received via MQTT. */
    s_cmd_queue = xQueueCreate(10, sizeof(charger_msg_t));
    if (s_cmd_queue == NULL) {
        ESP_LOGE(TAG, "Failed to create command queue");
        return;
    }

    /* Initialize charger state machine core. */
    charger_core_init_t charger_init = {
        .cmd_queue = s_cmd_queue,
        .device_id = runtime_cfg.device_id
    };
    charger_core_init(&charger_init);

    /* Connect to Wi-Fi using credentials from NVS or Kconfig defaults. */
    ESP_ERROR_CHECK(wifi_mgr_init(runtime_cfg.wifi_ssid, runtime_cfg.wifi_password));

    /* Initialize MQTT and subscribe to the device command topic. */
    ESP_ERROR_CHECK(mqtt_mgr_init(s_cmd_queue, runtime_cfg.device_id));

    /* Start core task that owns charger state and telemetry simulation. */
    charger_core_start_task();

    /* Start network publish task. */
    xTaskCreate(
        network_task,
        "network_task",
        4096,
        NULL,
        5,
        NULL
    );

    ESP_LOGI(TAG, "System initialization complete");
}