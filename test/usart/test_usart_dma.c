#include "led.h"
#include "dma.h"
#include "usart.h"
#include "systick.h"
#include "interrupt.h"
#include <stdbool.h>

#define USART_BAUD_RATE 115200
#define USART2_RX_CHSEL 2
#define USART2_TX_CHSEL 2
#define BUF_SIZE 8
#define TX_TRANSFER_PERIOD_MS 500

void begin_tx_transfer(void);

char tx_data[BUF_SIZE] = "Send..\r\n";
char rx_data[BUF_SIZE];
_Bool volatile begin_tx_dma;

void main(void) {

	disable_irq();

	configure_systick();
	register_systick_callback(begin_tx_transfer);

	configure_led();

    usart_config_t usart2_config = {
        .baud_rate = USART_BAUD_RATE,
        .rx_pin = USART2_RX_PIN_PA15,
        .tx_pin = USART2_TX_PIN_PA2,
        .mode = USART_MODE_RXTX,
        .word = USART_WORD_8N1,
        .stop = USART_STOP_ONE,
        .dma = USART_DMA_RXTX 
    };

    usart_handle_t usart2_handle = {
        .regs = USART2,
        .opts = usart2_config 
    };

    configure_usart(&usart2_handle);

	dma_config_t dma_usart_rx_config = {
		.mode = DMA_MODE_P2M,
		.p_size = DMA_SIZE_8,
		.m_size = DMA_SIZE_8,
		.prio = DMA_PRIORITY_MEDIUM,
		.ch = DMA_CHANNEL_6,
		.p_addr = (uint32_t) &(USART2->RDR),
		.m_addr = (uint32_t) &rx_data,
		.num_transfers = BUF_SIZE,
		.p_inc = false,
		.m_inc = true,
		.circular = true,
		.ch_sel = USART2_RX_CHSEL
	};

	dma_handle_t dma_usart_rx_handle = {
		.regs = DMA1,
		.opts = dma_usart_rx_config
	};

	configure_dma(&dma_usart_rx_handle);
	register_dma_callback(&dma_usart_rx_handle, toggle_led);

	dma_config_t dma_usart_tx_config = {
		.mode = DMA_MODE_M2P,
		.p_size = DMA_SIZE_8,
		.m_size = DMA_SIZE_8,
		.prio = DMA_PRIORITY_MEDIUM,
		.ch = DMA_CHANNEL_7,
		.p_addr = (uint32_t) &(USART2->TDR),
		.m_addr = (uint32_t) &tx_data,
		.num_transfers = BUF_SIZE,
		.p_inc = false,
		.m_inc = true,
		.circular = false,
		.ch_sel = USART2_TX_CHSEL
	};

	dma_handle_t dma_usart_tx_handle = {
		.regs = DMA1,
		.opts = dma_usart_tx_config
	};

	configure_dma(&dma_usart_tx_handle);

	enable_irq();

	dma_start(&dma_usart_rx_handle);

	while (true) {
		wait_for_interrupt();

		if (!begin_tx_dma) {
			continue;
		}

		dma_start(&dma_usart_tx_handle);
		begin_tx_dma = false;
	}
}

void begin_tx_transfer(void) {
	static uint16_t cnt;

	cnt = (cnt == TX_TRANSFER_PERIOD_MS - 1) ? 0 : cnt + 1;

	if (cnt == TX_TRANSFER_PERIOD_MS - 1) {
		begin_tx_dma = true;
	}
}

