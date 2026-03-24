#pragma once

#include <stdbool.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Initialize Wi-Fi in station mode and connect to the given AP.
 */
esp_err_t wifi_mgr_init(const char *ssid, const char *password);

/*
 * Query current Wi-Fi connection state.
 */
bool wifi_mgr_is_connected(void);

/*
 * Disconnect and reconnect using new credentials.
 * This supports the assessment requirement for runtime Wi-Fi updates.
 */
esp_err_t wifi_mgr_reconnect_with_new_credentials(const char *ssid, const char *password);

#ifdef __cplusplus
}
#endif