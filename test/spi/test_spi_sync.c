#include "spi.h"
#include "gpio.h"
#include "usart.h"
#include "systick.h"
#include "interrupt.h"
#include <printf.h>
#include <stdbool.h>
#include <stdint.h>

#define USART_BAUD_RATE 115200
#define SPI_TRANSFER_PERIOD_MS 1000
#define SPI_DUMMY_WRITE 0x00
#define SPI_MSG_CMD 0xEE
#define SPI_MSG_LEN 3

int (* _stdout_putchar)(char c) = usart_putchar_stdout;

void set_spi_transfer_flags(void);
void on_spi1_transfer_done(void);

_Bool volatile begin_spi_transfer;
_Bool volatile transfer_complete;

void main(void) {
	disable_irq();

	configure_systick();	
	register_systick_callback(set_spi_transfer_flags);

    usart_config_t usart2_config = {
        .baud_rate = USART_BAUD_RATE,
        .rx_pin = USART2_RX_PIN_PA15,
        .tx_pin = USART2_TX_PIN_PA2,
        .mode = USART_MODE_RXTX,
        .word = USART_WORD_8N1,
        .stop = USART_STOP_ONE,
        .dma = USART_DMA_NONE
    };

    usart_handle_t usart2_handle = {
        .regs = USART2,
        .opts = usart2_config 
    };

    configure_usart(&usart2_handle);

	spi_config_t spi3_config = {
		.miso_pin = SPI3_MISO_PIN_PB4,
		.mosi_pin = SPI3_MOSI_PIN_PB5,
		.sck_pin = SPI3_SCK_PIN_PB3,
		.device_type = SPI_SLAVE,
		.dir = SPI_DIR_FULL_DUPLEX,
		.mode = SPI_MODE_0,
		.frame_format = SPI_MOTOROLA,
		.data_size = SPI_DATA_8_BIT,
		.baud_rate = SPI_BAUD_FCLK_64,
		.data_dir = SPI_MSB_FIRST,
		.dma = SPI_DMA_NONE
	};

	spi_handle_t spi3_handler = {
		.regs = SPI3,
		.opts = spi3_config
	};
	
	spi_device_t spi3_device = {
		.bus = &spi3_handler,
		.port = GPIOB,
		.pin = GPIO_PIN_0
	};

	configure_spi(&spi3_handler);
	
	spi_config_t spi1_config = {
		.miso_pin = SPI1_MISO_PIN_PA6,
		.mosi_pin = SPI1_MOSI_PIN_PA7,
		.sck_pin = SPI1_SCK_PIN_PA1,
		.device_type = SPI_MASTER,
		.dir = SPI_DIR_FULL_DUPLEX,
		.mode = SPI_MODE_0,
		.frame_format = SPI_MOTOROLA,
		.data_size = SPI_DATA_8_BIT,
		.baud_rate = SPI_BAUD_FCLK_64,
		.data_dir = SPI_MSB_FIRST,
		.dma = SPI_DMA_NONE
	};

	spi_handle_t spi1_handler = {
		.regs = SPI1,
		.opts = spi1_config	
	};

	spi_device_t spi1_device = {
		.bus = &spi1_handler,
		.port = GPIOB,
		.pin = GPIO_PIN_1
	};

	configure_spi(&spi1_handler);

	register_spi_device(&spi1_device);
	register_spi_device(&spi3_device);
	register_spi_callback(&spi1_handler, on_spi1_transfer_done);

	enable_irq();

	uint8_t mstr_rx_bytes[SPI_MSG_LEN];
	uint8_t const mstr_tx_bytes[SPI_MSG_LEN] = {SPI_MSG_CMD, SPI_DUMMY_WRITE, SPI_DUMMY_WRITE};
	uint8_t slv_rx_bytes[SPI_MSG_LEN];
	uint8_t const slv_tx_bytes[SPI_MSG_LEN] = {0xEE, 0xB3, 0xB9};

	spi_write(&spi3_device, slv_tx_bytes, SPI_MSG_LEN); // preload

	while (true) {
		wait_for_interrupt();

		if (begin_spi_transfer) {
			begin_spi_transfer = false;

			spi_transfer(&spi1_device, mstr_tx_bytes, mstr_rx_bytes, 
				SPI_MSG_LEN);
			printf("TRANSFER INITIATED\r\n\r\n");
		}

		if (transfer_complete) {
			transfer_complete = false;

			printf("TRANSFER COMPLETE\r\n\r\n");

			spi_read(&spi3_device, slv_rx_bytes, SPI_MSG_LEN);
			spi_write(&spi3_device, slv_tx_bytes, SPI_MSG_LEN); // reload

			for (uint8_t i = 0; i < SPI_MSG_LEN; i++) {
				printf( "MASTER RX BYTE %d: %x\r\n", i, mstr_rx_bytes[i] );
				mstr_rx_bytes[i] = 0;
			}

			printf("\r\n");
		}
	}

}

void set_spi_transfer_flags(void) {
	static uint16_t cnt;

	cnt = (cnt == SPI_TRANSFER_PERIOD_MS - 1) ? 0 : cnt + 1;

	if (cnt == 0) {
		begin_spi_transfer = true;		
	}
}

void on_spi1_transfer_done(void) {
	transfer_complete = true;
}

