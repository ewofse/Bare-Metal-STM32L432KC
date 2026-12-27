#include "led.h"
#include "usart.h"
#include "systick.h"
#include "interrupt.h"
#include <stdbool.h>

#define USART_BAUD_RATE 115200
#define SEND_CHAR_PERIOD_MS 1000

void set_flag_1hz(void);

_Bool send_char;

void main(void) {
	disable_irq();

	configure_led();
	configure_systick();

	register_systick_callback(set_flag_1hz);

    usart_config_t usart2_config = {
        .baud_rate = USART_BAUD_RATE,
        .rx_pin = USART_RX_PIN_NONE,
        .tx_pin = USART2_TX_PIN_PA2,
        .mode = USART_MODE_TX,
        .word = USART_WORD_8N1,
        .stop = USART_STOP_ONE,
        .dma = USART_DMA_NONE
    };

    usart_handle_t usart2_handle = {
        .regs = USART2,
        .opts = usart2_config 
    };

	configure_usart(&usart2_handle);

    usart_config_t usart1_config = {
        .baud_rate = USART_BAUD_RATE,
        .rx_pin = USART1_RX_PIN_PA10,
        .tx_pin = USART_TX_PIN_NONE,
        .mode = USART_MODE_RX,
        .word = USART_WORD_8N1,
        .stop = USART_STOP_ONE,
        .dma = USART_DMA_NONE
    };

    usart_handle_t usart1_handle = {
        .regs = USART1,
        .opts = usart1_config 
    };

	configure_usart(&usart1_handle);

	enable_irq();

	while (true) {
		wait_for_interrupt();

		char sent_data = 'a';
		char received_data;

		if (!send_char) {
			continue;
		}

		send_char = false;

		usart_putchar(&usart2_handle, ++sent_data);
		usart_getchar(&usart1_handle, &received_data);

		if (received_data == sent_data) {
			toggle_led();
			received_data = 0;
		}

		if (sent_data == 'z') {
			sent_data = 'a';
		
		}
	}
}

void set_flag_1hz(void) {
	static uint16_t cnt;

	cnt = (cnt == SEND_CHAR_PERIOD_MS - 1) ? 0 : cnt + 1;

	if (cnt == SEND_CHAR_PERIOD_MS - 1) {
		send_char = true;
	}	
}

