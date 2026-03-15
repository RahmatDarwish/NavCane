#include "vibration.h"

#include <stdbool.h>
#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"

static gpio_num_t s_vib_gpio = GPIO_NUM_NC;
static TickType_t s_last_toggle = 0;
static bool s_state = false;

static inline void vib_set(bool on)
{
    // Active-high output: GPIO=1 => transistor ON => motor ON
    gpio_set_level(s_vib_gpio, on ? 1 : 0);
}

void vibration_init(gpio_num_t gpio)
{
    s_vib_gpio = gpio;

    gpio_reset_pin(s_vib_gpio);
    gpio_set_direction(s_vib_gpio, GPIO_MODE_OUTPUT);
    gpio_set_level(s_vib_gpio, 0); // motor OFF

    s_last_toggle = xTaskGetTickCount();
    s_state = false;
}

void vibration_off(void)
{
    if (s_vib_gpio == GPIO_NUM_NC) return;
    s_state = false;
    vib_set(false);
}

void vibration_update_mm(uint16_t distance_mm)
{
    if (s_vib_gpio == GPIO_NUM_NC) return;

    TickType_t now = xTaskGetTickCount();

    // thresholds (mm)
    // Hysteresis around the "continuous ON" zone to avoid flicker near 200mm
    const uint16_t CONT_ON_TH  = 200;  // continuous ON at/below this
    const uint16_t CONT_OFF_TH = 230;  // continuous OFF only after above this

    const uint16_t FAST_TH     = 500;
    const uint16_t SLOW_TH     = 1000;

    // pulse timing
    // Short ON pulse gives clean "ticks" instead of harsh buzzing
    const uint32_t PULSE_ON_MS = 35;

    // Off-time between ticks controls tick frequency
    uint32_t off_ms = 0;

    static bool s_continuous = false;
    static bool s_pulse_on = false;

    // Decide continuous mode with hysteresis
    if (distance_mm > 0 && distance_mm <= CONT_ON_TH) {
        s_continuous = true;
    } else if (s_continuous && distance_mm > CONT_OFF_TH) {
        s_continuous = false;
    }

    if (s_continuous) {
        s_state = true;
        s_pulse_on = false;
        vib_set(true);
        return;
    }

    // >1000mm or invalid => OFF
    if (!(distance_mm > 0 && distance_mm <= SLOW_TH)) {
        s_state = false;
        s_pulse_on = false;
        vib_set(false);
        return;
    }

    // 200..500mm: fast ticks
    // 500..1000mm: slow ticks
    if (distance_mm <= FAST_TH) {
        off_ms = 90;
    } else {
        off_ms = 260;
    }

    // Pulse generator: ON for PULSE_ON_MS, OFF for off_ms
    TickType_t elapsed = now - s_last_toggle;

    if (!s_pulse_on) {
        // OFF state: wait off_ms then start a pulse
        if (elapsed >= pdMS_TO_TICKS(off_ms)) {
            s_last_toggle = now;
            s_pulse_on = true;
            s_state = true;
            vib_set(true);
        }
    } else {
        // ON state: keep ON briefly then turn OFF
        if (elapsed >= pdMS_TO_TICKS(PULSE_ON_MS)) {
            s_last_toggle = now;
            s_pulse_on = false;
            s_state = false;
            vib_set(false);
        }
    }
}