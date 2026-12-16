#include "gpio.h"
#include "systick.h"
#include "interrupt.h"
#include <stdbool.h>

#define GPIO_TOGGLE_PERIOD_MS 1000

void toggle_gpio_1s(void);

void main(void) {
    disable_irq();

    configure_systick();

	register_systick_callback(toggle_gpio_1s);

    gpio_config_t led_config = {
        .pin = GPIO_PIN_3,
        .mode = GPIO_MODE_OUTPUT,
        .otype = GPIO_OTYPE_PUSHPULL,
        .ospeed = GPIO_OSPEED_HIGH,
        .pupd = GPIO_PUPD_NONE,
        .afr = GPIO_AFR_AF0
    };

    gpio_handle_t led_handler = {
        .regs = GPIOB,
        .opts = led_config
    };

    configure_gpio(&led_handler);

    enable_irq();

    while (true) {
        wait_for_interrupt();
    }
}

void toggle_gpio_1s(void) {
	static uint16_t cnt;

	cnt = (cnt == GPIO_TOGGLE_PERIOD_MS - 1) ? 0 : cnt + 1;

	if (cnt == GPIO_TOGGLE_PERIOD_MS - 1) {
		toggle_gpio(&led_handler);
	}
}

