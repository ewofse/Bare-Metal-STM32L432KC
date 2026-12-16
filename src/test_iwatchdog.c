#include "watchdog.h"
#include "led.h"
#include "interrupt.h"
#include <stdint.h>
#include <stdbool.h>

#define LED_FLASH_PERIOD_MS 3200000
#define LED_ON_DURATION_MS 800000
#define IWDG_LOOP_LIMIT 5

void flash_led_blocking(void);

void main(void) {
    disable_irq();

    configure_led();
    configure_independent_watchdog();

    enable_irq();

    while (true) {
        flash_led_blocking();

        feed_the_independent_watchdog();
    }
}

void flash_led_blocking(void) {
    static enum {
        ON,
        OFF
    } state;

    static uint32_t cntr;
    static uint8_t num_loops;

    cntr = (cntr == LED_FLASH_PERIOD_MS - 1) ? 0 : cntr + 1;

    switch (state) {
        case (ON):
            if (cntr >= LED_ON_DURATION_MS) {
                state = OFF;
                turn_off_led();
            }

            break;

        case (OFF):
            if (cntr >= LED_FLASH_PERIOD_MS - 1) {
                state = ON;
                turn_on_led();

                num_loops++;
            }

            break;

        default:
            state = OFF;
            break;
    };

    if (num_loops >= IWDG_LOOP_LIMIT) {
        while (true);
    }
}

