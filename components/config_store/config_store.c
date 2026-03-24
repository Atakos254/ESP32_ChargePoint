#include "config_store.h"

#include <string.h>

#include "sdkconfig.h"
#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"

/* Namespace used inside NVS for this project. */
#define CONFIG_NAMESPACE "chargepoint_cfg"

/* NVS keys for stored values. */
#define KEY_WIFI_SSID     "wifi_ssid"
#define KEY_WIFI_PASSWORD "wifi_pass"

static const char *TAG = "CONFIG";

/*
 * Helper function:
 * safely copy a C string into a fixed-size destination buffer.
 */
static void safe_copy(char *dst, size_t dst_size, const char *src)
{
    if ((dst == NULL) || (dst_size == 0)) {
        return;
    }

    if (src == NULL) {
        dst[0] = '\0';
        return;
    }

    strlcpy(dst, src, dst_size);
}

esp_err_t config_store_init(void)
{
    /*
     * Initialize NVS flash.
     * If there is no free page or the version changed, erase and re-init.
     */
    esp_err_t err = nvs_flash_init();

    if ((err == ESP_ERR_NVS_NO_FREE_PAGES) || (err == ESP_ERR_NVS_NEW_VERSION_FOUND)) {
        ESP_LOGW(TAG, "NVS required erase before init");
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }

    if (err == ESP_OK) {
        ESP_LOGI(TAG, "NVS initialized successfully");
    } else {
        ESP_LOGE(TAG, "Failed to initialize NVS: %s", esp_err_to_name(err));
    }

    return err;
}

esp_err_t config_store_load(runtime_config_t *cfg)
{
    if (cfg == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    memset(cfg, 0, sizeof(*cfg));

    /*
     * Start with Kconfig defaults.
     * These are used if NVS does not yet contain saved Wi-Fi credentials.
     */
    safe_copy(cfg->wifi_ssid, sizeof(cfg->wifi_ssid), CONFIG_WIFI_SSID);
    safe_copy(cfg->wifi_password, sizeof(cfg->wifi_password), CONFIG_WIFI_PASSWORD);
    safe_copy(cfg->device_id, sizeof(cfg->device_id), CONFIG_DEVICE_ID);

    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open(CONFIG_NAMESPACE, NVS_READONLY, &nvs_handle);

    if (err != ESP_OK) {
        /*
         * If NVS namespace does not exist yet, that is fine.
         * We simply use defaults.
         */
        ESP_LOGW(TAG, "No saved config found in NVS. Using Kconfig defaults");
        return ESP_OK;
    }

    size_t required_size = 0;

    /* Load SSID if present in NVS. */
    required_size = sizeof(cfg->wifi_ssid);
    err = nvs_get_str(nvs_handle, KEY_WIFI_SSID, cfg->wifi_ssid, &required_size);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Loaded Wi-Fi SSID from NVS");
    } else {
        ESP_LOGW(TAG, "Wi-Fi SSID not found in NVS. Using default");
        safe_copy(cfg->wifi_ssid, sizeof(cfg->wifi_ssid), CONFIG_WIFI_SSID);
    }

    /* Load password if present in NVS. */
    required_size = sizeof(cfg->wifi_password);
    err = nvs_get_str(nvs_handle, KEY_WIFI_PASSWORD, cfg->wifi_password, &required_size);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Loaded Wi-Fi password from NVS");
    } else {
        ESP_LOGW(TAG, "Wi-Fi password not found in NVS. Using default");
        safe_copy(cfg->wifi_password, sizeof(cfg->wifi_password), CONFIG_WIFI_PASSWORD);
    }

    nvs_close(nvs_handle);

    ESP_LOGI(TAG, "Runtime config ready. Device ID: %s, SSID: %s",
             cfg->device_id, cfg->wifi_ssid);

    return ESP_OK;
}

esp_err_t config_store_save_wifi(const char *ssid, const char *password)
{
    if ((ssid == NULL) || (password == NULL)) {
        return ESP_ERR_INVALID_ARG;
    }

    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open(CONFIG_NAMESPACE, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to open NVS for write: %s", esp_err_to_name(err));
        return err;
    }

    /* Save both SSID and password before committing. */
    err = nvs_set_str(nvs_handle, KEY_WIFI_SSID, ssid);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to save SSID: %s", esp_err_to_name(err));
        nvs_close(nvs_handle);
        return err;
    }

    err = nvs_set_str(nvs_handle, KEY_WIFI_PASSWORD, password);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to save password: %s", esp_err_to_name(err));
        nvs_close(nvs_handle);
        return err;
    }

    err = nvs_commit(nvs_handle);
    nvs_close(nvs_handle);

    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Wi-Fi credentials saved to NVS successfully");
    } else {
        ESP_LOGE(TAG, "Failed to commit Wi-Fi credentials: %s", esp_err_to_name(err));
    }

    return err;
}