#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Maximum sizes chosen to comfortably hold typical Wi-Fi and device strings. */
#define CONFIG_STORE_MAX_SSID_LEN      32
#define CONFIG_STORE_MAX_PASSWORD_LEN  64
#define CONFIG_STORE_MAX_DEVICE_ID_LEN 32

/*
 * Runtime configuration loaded from NVS if available.
 * If an item is not present in NVS, the code falls back to Kconfig defaults.
 */
typedef struct {
    char wifi_ssid[CONFIG_STORE_MAX_SSID_LEN];
    char wifi_password[CONFIG_STORE_MAX_PASSWORD_LEN];
    char device_id[CONFIG_STORE_MAX_DEVICE_ID_LEN];
} runtime_config_t;

/*
 * Initialize the configuration storage module.
 * This also initializes the NVS flash subsystem if needed.
 */
esp_err_t config_store_init(void);

/*
 * Load runtime configuration.
 * Priority:
 *   1. Saved values from NVS
 *   2. Kconfig defaults
 */
esp_err_t config_store_load(runtime_config_t *cfg);

/*
 * Save Wi-Fi credentials into NVS so they persist across reboots.
 */
esp_err_t config_store_save_wifi(const char *ssid, const char *password);

#ifdef __cplusplus
}
#endif