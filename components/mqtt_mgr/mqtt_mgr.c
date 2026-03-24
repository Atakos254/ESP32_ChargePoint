#include "mqtt_mgr.h"

#include <stdio.h>
#include <string.h>

#include "sdkconfig.h"
#include "esp_log.h"
#include "mqtt_client.h"

static const char *TAG = "MQTT";

static esp_mqtt_client_handle_t s_mqtt_client = NULL;
static QueueHandle_t s_cmd_queue = NULL;
static bool s_mqtt_connected = false;

static char s_device_id[32] = {0};
static char s_status_topic[96] = {0};
static char s_cmd_topic[96] = {0};

/*
 * Translate a received command string into a typed charger message.
 */
static bool parse_command(const char *cmd_payload, charger_msg_t *out_msg)
{
    if ((cmd_payload == NULL) || (out_msg == NULL)) {
        return false;
    }

    memset(out_msg, 0, sizeof(*out_msg));

    if (strcmp(cmd_payload, "START_CHARGE") == 0) {
        out_msg->type = CHARGER_MSG_START;
        return true;
    }

    if (strcmp(cmd_payload, "STOP_CHARGE") == 0) {
        out_msg->type = CHARGER_MSG_STOP;
        return true;
    }

    if (strcmp(cmd_payload, "INJECT_FAULT") == 0) {
        out_msg->type = CHARGER_MSG_FAULT;
        return true;
    }

    if (strcmp(cmd_payload, "RESET_FAULT") == 0) {
        out_msg->type = CHARGER_MSG_RESET_FAULT;
        return true;
    }

    /*
     * Basic runtime Wi-Fi update format:
     * SET_WIFI:ssid,password
     */
    const char *prefix = "SET_WIFI:";
    size_t prefix_len = strlen(prefix);

    if (strncmp(cmd_payload, prefix, prefix_len) == 0) {
        const char *params = cmd_payload + prefix_len;
        const char *comma = strchr(params, ',');

        if (comma != NULL) {
            size_t ssid_len = (size_t)(comma - params);
            size_t pass_len = strlen(comma + 1);

            if ((ssid_len < sizeof(out_msg->ssid)) && (pass_len < sizeof(out_msg->password))) {
                memcpy(out_msg->ssid, params, ssid_len);
                out_msg->ssid[ssid_len] = '\0';

                strlcpy(out_msg->password, comma + 1, sizeof(out_msg->password));
                out_msg->type = CHARGER_MSG_UPDATE_WIFI;
                return true;
            }
        }
    }

    return false;
}

/*
 * MQTT event callback.
 * Handles connection, subscription, and command reception.
 */
static void mqtt_event_handler(void *handler_args,
                               esp_event_base_t base,
                               int32_t event_id,
                               void *event_data)
{
    (void)handler_args;
    (void)base;

    esp_mqtt_event_handle_t event = event_data;

    switch ((esp_mqtt_event_id_t)event_id) {
        case MQTT_EVENT_CONNECTED:
            s_mqtt_connected = true;
            ESP_LOGI(TAG, "Connected to MQTT broker");
            esp_mqtt_client_subscribe(s_mqtt_client, s_cmd_topic, 0);
            ESP_LOGI(TAG, "Subscribed to command topic: %s", s_cmd_topic);
            break;

        case MQTT_EVENT_DISCONNECTED:
            s_mqtt_connected = false;
            ESP_LOGW(TAG, "Disconnected from MQTT broker");
            break;

        case MQTT_EVENT_DATA: {
            /*
             * Copy topic and payload into null-terminated buffers for safe parsing.
             */
            char topic_buf[128] = {0};
            char data_buf[128] = {0};

            int topic_len = event->topic_len;
            int data_len = event->data_len;

            if (topic_len >= (int)sizeof(topic_buf)) {
                topic_len = sizeof(topic_buf) - 1;
            }
            if (data_len >= (int)sizeof(data_buf)) {
                data_len = sizeof(data_buf) - 1;
            }

            memcpy(topic_buf, event->topic, topic_len);
            memcpy(data_buf, event->data, data_len);
            topic_buf[topic_len] = '\0';
            data_buf[data_len] = '\0';

            ESP_LOGI(TAG, "Received MQTT message | topic=%s payload=%s", topic_buf, data_buf);

            /*
             * Only process messages on the command topic for this device.
             */
            if (strcmp(topic_buf, s_cmd_topic) == 0) {
                charger_msg_t msg;
                if (parse_command(data_buf, &msg)) {
                    if (xQueueSend(s_cmd_queue, &msg, pdMS_TO_TICKS(100)) == pdTRUE) {
                        ESP_LOGI(TAG, "Queued command successfully");
                    } else {
                        ESP_LOGW(TAG, "Failed to queue command");
                    }
                } else {
                    ESP_LOGW(TAG, "Unknown command received: %s", data_buf);
                }
            }
            break;
        }

        default:
            break;
    }
}

esp_err_t mqtt_mgr_init(QueueHandle_t cmd_queue, const char *device_id)
{
    if ((cmd_queue == NULL) || (device_id == NULL)) {
        return ESP_ERR_INVALID_ARG;
    }

    s_cmd_queue = cmd_queue;
    strlcpy(s_device_id, device_id, sizeof(s_device_id));

    snprintf(s_status_topic, sizeof(s_status_topic),
             "charger/%s/status", s_device_id);

    snprintf(s_cmd_topic, sizeof(s_cmd_topic),
             "charger/%s/cmd", s_device_id);

    ESP_LOGI(TAG, "MQTT status topic: %s", s_status_topic);
    ESP_LOGI(TAG, "MQTT command topic: %s", s_cmd_topic);

    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = CONFIG_MQTT_BROKER_URI,
    };

    s_mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    if (s_mqtt_client == NULL) {
        ESP_LOGE(TAG, "Failed to create MQTT client");
        return ESP_FAIL;
    }

    ESP_ERROR_CHECK(
        esp_mqtt_client_register_event(
            s_mqtt_client,
            ESP_EVENT_ANY_ID,
            mqtt_event_handler,
            NULL));

    ESP_ERROR_CHECK(esp_mqtt_client_start(s_mqtt_client));

    return ESP_OK;
}

esp_err_t mqtt_mgr_publish_status(const charger_telemetry_t *telemetry)
{
    if ((telemetry == NULL) || (s_mqtt_client == NULL)) {
        return ESP_ERR_INVALID_ARG;
    }

    /*
     * Build a compact JSON payload manually.
     * This is enough for the assessment and avoids extra JSON dependencies.
     */
    char payload[256];

    snprintf(payload, sizeof(payload),
             "{"
             "\"device_id\":\"%s\","
             "\"uptime_s\":%lu,"
             "\"voltage_V\":%.2f,"
             "\"current_A\":%.2f,"
             "\"charge_state\":\"%s\","
             "\"wifi_connected\":%s,"
             "\"mqtt_connected\":%s"
             "}",
             telemetry->device_id,
             (unsigned long)telemetry->uptime_s,
             telemetry->voltage_V,
             telemetry->current_A,
             charger_core_state_to_string(telemetry->charge_state),
             telemetry->wifi_connected ? "true" : "false",
             telemetry->mqtt_connected ? "true" : "false");

    int msg_id = esp_mqtt_client_publish(s_mqtt_client, s_status_topic, payload, 0, 0, 0);

    if (msg_id < 0) {
        ESP_LOGW(TAG, "Failed to publish telemetry");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Published telemetry to %s | msg_id=%d | payload=%s",
             s_status_topic, msg_id, payload);

    return ESP_OK;
}

bool mqtt_mgr_is_connected(void)
{
    return s_mqtt_connected;
}