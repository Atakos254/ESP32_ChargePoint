#include "led_ctrl.h"

#include <stdbool.h>

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"

/*
 * Wokwi-friendly RGB LED pin mapping.
 * These can be changed later if your diagram.json uses different GPIOs.
 */
#define LED_PIN_RED    GPIO_NUM_21
#define LED_PIN_GREEN  GPIO_NUM_19
#define LED_PIN_BLUE   GPIO_NUM_18

/*
 * Blink interval for 2 Hz blink.
 * Toggle every 250 ms -> full ON/OFF cycle every 500 ms -> 2 Hz.
 */
#define FAULT_BLINK_INTERVAL_US 250000

static const char *TAG = "LED";

static esp_timer_handle_t s_fault_blink_timer = NULL;
static bool s_red_led_on = false;

/*
 * Drive the three LED GPIOs directly.
 * Assumes a common cathode RGB LED:
 *   GPIO high = channel ON
 *   GPIO low  = channel OFF
 */
static void write_rgb(bool red_on, bool green_on, bool blue_on)
{
    gpio_set_level(LED_PIN_RED, red_on ? 1 : 0);
    gpio_set_level(LED_PIN_GREEN, green_on ? 1 : 0);
    gpio_set_level(LED_PIN_BLUE, blue_on ? 1 : 0);
}

/*
 * Timer callback used to blink red in FAULT state.
 */
static void fault_blink_timer_cb(void *arg)
{
    (void)arg;

    s_red_led_on = !s_red_led_on;
    write_rgb(s_red_led_on, false, false);
}

/*
 * Stop blink timer safely if it exists.
 */
static void stop_fault_blink(void)
{
    if (s_fault_blink_timer != NULL) {
        esp_timer_stop(s_fault_blink_timer);
    }
    s_red_led_on = false;
}

/*
 * Start blink timer safely.
 */
static void start_fault_blink(void)
{
    if (s_fault_blink_timer != NULL) {
        esp_timer_start_periodic(s_fault_blink_timer, FAULT_BLINK_INTERVAL_US);
    }
}

void led_ctrl_init(void)
{
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << LED_PIN_RED) | (1ULL << LED_PIN_GREEN) | (1ULL << LED_PIN_BLUE),
        .mode = GPIO_MODE_OUTPUT,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&io_conf);

    write_rgb(false, false, false);

    const esp_timer_create_args_t timer_args = {
        .callback = &fault_blink_timer_cb,
        .arg = NULL,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "fault_blink_timer"
    };

    ESP_ERROR_CHECK(esp_timer_create(&timer_args, &s_fault_blink_timer));

    ESP_LOGI(TAG, "LED controller initialized");
}

void led_ctrl_set_state(led_state_t state)
{
    stop_fault_blink();

    switch (state) {
        case LED_STATE_IDLE:
            write_rgb(false, false, true);
            ESP_LOGI(TAG, "LED state set to IDLE (Blue)");
            break;

        case LED_STATE_CHARGING:
            write_rgb(false, true, false);
            ESP_LOGI(TAG, "LED state set to CHARGING (Green)");
            break;

        case LED_STATE_FAULT:
            write_rgb(true, false, false);
            s_red_led_on = true;
            start_fault_blink();
            ESP_LOGI(TAG, "LED state set to FAULT (Red blink)");
            break;

        default:
            write_rgb(false, false, false);
            ESP_LOGW(TAG, "LED state set to UNKNOWN (all off)");
            break;
    }
}