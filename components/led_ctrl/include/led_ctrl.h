#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Local LED state enum kept aligned with charger states.
 * We use plain int values so led_ctrl stays independent from charger_core internals.
 */
typedef enum {
    LED_STATE_IDLE = 0,
    LED_STATE_CHARGING,
    LED_STATE_FAULT
} led_state_t;

/*
 * Initialize GPIOs and timer resources needed for RGB LED control.
 */
void led_ctrl_init(void);

/*
 * Update LED indication based on state.
 */
void led_ctrl_set_state(led_state_t state);

#ifdef __cplusplus
}
#endif