#include "led.h"
#include <stdbool.h>

#define LED_DELAY 200000

void main(void) {
    configure_led();

    while (true) {
        toggle_led();

        for (unsigned volatile i = 0; i < LED_DELAY; i++);
    }
}

