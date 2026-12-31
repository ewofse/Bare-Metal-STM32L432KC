#include "spi.h"
#include "gpio.h"
#include "gpio_irq.h"
#include "interrupt.h"
#include <m4/nvic.h>
#include <stm32l432kc/syscfg.h>
#include <stm32l432kc/usart.h>
#include <stm32l432kc/rcc.h>
#include <stm32l432kc/exti.h>
#include <stm32l432kc/gpio.h>
#include <util/cbuffer.h>
#include <stdbool.h>
#include <stdint.h>

#define NUM_SPI_PERIPHERALS 2

#ifndef NUM_SPI_CALLBACKS
#define NUM_SPI_CALLBACKS 5
#endif

#define SPI1_IRQ 35
#define SPI1_IRQ_PRI 15
#define SPI3_IRQ 51
#define SPI3_IRQ_PRI 7

#define EXTI0_IRQ 6
#define EXTI1_IRQ 7
#define EXTI2_IRQ 8
#define EXTI3_IRQ 9
#define EXTI4_IRQ 10
#define EXTI9_5_IRQ 23
#define EXTI15_10_IRQ 40

#define NSS_IRQ_PRI 15

#define NUM_GPIO 16

#define NUM_MISO_PINS 4
#define NUM_MOSI_PINS 4
#define NUM_SCK_PINS 4

#define SLAVE_ACKNOWLEDGE 0xFF

#define SPI_DR8(regs) ( *(uint8_t volatile *) &(regs)->DR )

uint8_t const miso_pin_LUT[NUM_MISO_PINS] = {
	GPIO_PIN_6,
	GPIO_PIN_11,
	GPIO_PIN_4,
	GPIO_PIN_4
};

uint8_t const mosi_pin_LUT[NUM_MOSI_PINS] = {
	GPIO_PIN_7,
	GPIO_PIN_12,
	GPIO_PIN_5,
	GPIO_PIN_5
};

uint8_t const sck_pin_LUT[NUM_SCK_PINS] = {
	GPIO_PIN_1,
	GPIO_PIN_5,
	GPIO_PIN_3,
	GPIO_PIN_3
};

uint8_t const exti_irq_LUT[NUM_GPIO] = {
	EXTI0_IRQ,
	EXTI1_IRQ,
	EXTI2_IRQ,
	EXTI3_IRQ,
	EXTI4_IRQ,
	EXTI9_5_IRQ,
	EXTI9_5_IRQ,
	EXTI9_5_IRQ,
	EXTI9_5_IRQ,
	EXTI9_5_IRQ,
	EXTI15_10_IRQ,
	EXTI15_10_IRQ,
	EXTI15_10_IRQ,
	EXTI15_10_IRQ,
	EXTI15_10_IRQ,
	EXTI15_10_IRQ
};

static void ( *callback[NUM_SPI_PERIPHERALS][NUM_SPI_CALLBACKS] )(void);
static uint32_t num_callbacks[NUM_SPI_PERIPHERALS];

static cbuffer_t spi_rx_fifo[NUM_SPI_PERIPHERALS];
static cbuffer_t spi_tx_fifo[NUM_SPI_PERIPHERALS];

static uint32_t volatile num_transfers[NUM_SPI_PERIPHERALS];
static spi_device_t * active_device[NUM_SPI_PERIPHERALS];
static uint8_t * volatile active_rx_buf[NUM_SPI_PERIPHERALS];
static uint32_t volatile active_rx_idx[NUM_SPI_PERIPHERALS];

static void read_rx_data(spi_t * regs);
static void write_tx_data(spi_t * regs);

static void nss_gpio_slave_callback(void * ctxt);

/* Read incoming RX data and place into RX FIFO */

static void read_rx_data(spi_t * regs) {
	uint8_t index = regs == SPI3;
	uint8_t data = SPI_DR8(regs);

	if ( active_rx_buf[index] != NULL ) {
		active_rx_buf[index][ active_rx_idx[index]++ ] = data;
	} else {
		cbuffer_write( &spi_rx_fifo[index], data );
	}

	if ( regs->CR1 & SPI_CR1_MSTR_MASK && num_transfers[index] 
		&& --num_transfers[index] == 0 ) {

		while (regs->SR & SPI_SR_BSY_MASK);

		if ( active_device[index]->port != SPI_NSS_PIN_NONE ) {
			set_gpio( &active_device[index]->nss_handler );
		}

		active_rx_buf[index] = NULL;

		for (uint32_t i = 0; i < num_callbacks[index]; i++) {
			callback[index][i]();
		}
	}
}

/* Output TX FIFO data if there is no outgoing data */

static void write_tx_data(spi_t * regs) {
    uint8_t index = regs == SPI3;
    uint8_t data;

    if ( cbuffer_read( &spi_tx_fifo[index], &data ) ) {
		SPI_DR8(regs) = data;
    }

    if ( cbuffer_empty( &spi_tx_fifo[index] ) ) {
        regs->CR2 &= ~SPI_CR2_TXEIE_MASK;
    }
}

/* NSS interrupt callback function to prepare for SPI transfer */

static void nss_gpio_slave_callback(void * ctxt) {
	spi_device_t * device = (spi_device_t *) ctxt;

	if ( !get_irq_status_for_pin(device->pin) ) {
		return;
	}

	if ( read_gpio(&device->nss_handler) ) {
		device->bus->regs->CR1 |= SPI_CR1_SSI(1);
	} else {
		device->bus->regs->CR1 &= ~SPI_CR1_SSI_MASK;	
	}
}

/* Setup SPI peripheral */

void configure_spi(spi_handle_t * handler) {
    spi_t * spi = handler->regs;
    spi_config_t opts = handler->opts;

	spi->CR1 &= ~SPI_CR1_SPE_MASK;

    /* Clock enable, IRQ, and pin setup */

    if (spi == SPI1) {
        RCC->APB2ENR |= RCC_APB2ENR_SPI1EN(1);

        NVIC->ISER[1] = NVIC_ISER_SETENA(1, SPI1_IRQ - 32);
        NVIC->IPR[8] = ( NVIC->IPR[8] & ~NVIC_IPR8_PRI_35_MASK ) 
					   | NVIC_IPR8_PRI_35(SPI1_IRQ_PRI);
    } else {
        RCC->APB1ENR1 |= RCC_APB1ENR1_SPI3EN(1);

        NVIC->ISER[1] = NVIC_ISER_SETENA(1, SPI3_IRQ - 32);
        NVIC->IPR[12] = ( NVIC->IPR[12] & ~NVIC_IPR12_PRI_51_MASK ) 
          				| NVIC_IPR12_PRI_51(SPI3_IRQ_PRI);
    }

    /* Pin configurations */
    
    // SPI1 can be either on ports A or B, SPI3 is only B 

	_Bool spi1_port_b = \
		opts.miso_pin == SPI1_MISO_PIN_PB4 ||
		opts.mosi_pin == SPI1_MOSI_PIN_PB5 ||
		opts.sck_pin == SPI1_SCK_PIN_PB3;

	RCC->AHB2ENR |= 1 << (spi == SPI3 || spi1_port_b);

	uint8_t af = (spi == SPI1) ? GPIO_AFSEL_AF5 : GPIO_AFSEL_AF6;

	/* MISO pin selections */

	if (opts.miso_pin != SPI_MISO_PIN_NONE) {
		gpio_t * gpio = (opts.miso_pin >= SPI1_MISO_PIN_PB4) ? GPIOB : GPIOA;
		uint8_t af_index = opts.miso_pin == SPI1_MISO_PIN_PA11;
		uint8_t pin = miso_pin_LUT[opts.miso_pin];

		gpio->MODER &= ~GPIO_MODER_MODE_MASK(pin);
		gpio->MODER |= GPIO_MODER_MODE(GPIO_MODE_ALTERNATE, pin);
		gpio->AFR[af_index] &= ~GPIO_AFR_AFSEL_MASK(pin);
		gpio->AFR[af_index] |= GPIO_AFR_AFSEL(af, pin);
	}

	/* MOSI pin selections */

	if (opts.mosi_pin != SPI_MOSI_PIN_NONE) {
		gpio_t * gpio = (opts.mosi_pin >= SPI1_MOSI_PIN_PB5) ? GPIOB : GPIOA;
		uint8_t af_index = opts.mosi_pin == SPI1_MOSI_PIN_PA12;
		uint8_t pin = mosi_pin_LUT[opts.mosi_pin];

		gpio->MODER &= ~GPIO_MODER_MODE_MASK(pin);
		gpio->MODER |= GPIO_MODER_MODE(GPIO_MODE_ALTERNATE, pin);
		gpio->AFR[af_index] &= ~GPIO_AFR_AFSEL_MASK(pin);
		gpio->AFR[af_index] |= GPIO_AFR_AFSEL(af, pin);
	}

	/* SCK pin selections */

	gpio_t * sck_gpio = (opts.sck_pin >= SPI1_SCK_PIN_PB3) ? GPIOB : GPIOA;
	uint8_t sck_pin = sck_pin_LUT[opts.sck_pin];
	uint8_t sck_af_index = 0;

	sck_gpio->MODER &= ~GPIO_MODER_MODE_MASK(sck_pin);
	sck_gpio->MODER |= GPIO_MODER_MODE(GPIO_MODE_ALTERNATE, sck_pin);
	sck_gpio->AFR[sck_af_index] &= ~GPIO_AFR_AFSEL_MASK(sck_pin);
	sck_gpio->AFR[sck_af_index] |= GPIO_AFR_AFSEL(af, sck_pin);

	/* SPI options */
	
	// SPI mode and configurations
	spi->CR1 = 
		  SPI_CR1_BIDIMODE( ~(opts.dir >> 1) & (opts.dir & 1) )
		| SPI_CR1_BIDIOE(0)
		| SPI_CR1_CRCEN(0)
		| SPI_CR1_CRCNEXT(0)
		| SPI_CR1_CRCL(0)
		| SPI_CR1_RXONLY( (opts.dir >> 1) & (opts.dir & 1) )
		| SPI_CR1_SSM(1)
		| SPI_CR1_SSI(opts.device_type)
		| SPI_CR1_LSBFIRST(opts.data_dir)
		| SPI_CR1_SPE(0)
		| SPI_CR1_BR(opts.baud_rate)
		| SPI_CR1_MSTR(opts.device_type)
		| SPI_CR1_CPOL(opts.mode >> 1)
		| SPI_CR1_CPHA(opts.mode & 1);

	// IRQ and DMA enable 
	spi->CR2 = 
		  SPI_CR2_LDMA_TX(0)
		| SPI_CR2_LDMA_RX(0)
		| SPI_CR2_FRXTH(opts.data_size <= SPI_DATA_8_BIT)
		| SPI_CR2_DS(opts.data_size)
		| SPI_CR2_TXEIE(0)
		| SPI_CR2_RXNEIE(1)
		| SPI_CR2_ERRIE(0)
		| SPI_CR2_FRF(opts.frame_format)
		| SPI_CR2_NSSP(0)
		| SPI_CR2_SSOE(0)
		| SPI_CR2_TXDMAEN(opts.dma >> 1)
		| SPI_CR2_RXDMAEN(opts.dma & 1);

    // Enable peripheral
	spi->CR1 |= SPI_CR1_SPE(1);
}

/* Register a device onto a SPI bus and configure NSS pin */

void register_spi_device(spi_device_t * device) {
	spi_config_t opts = device->bus->opts;

	_Bool output = opts.device_type == SPI_MASTER;

	/* NSS pin selection */

	if (device->port == SPI_NSS_PIN_NONE) {
		return;
	}
    
	gpio_config_t nss_config = {
		.pin = device->pin,
		.mode = output,
		.pupd = GPIO_PUPD_NONE
	};

	if (output) {
		nss_config.otype = GPIO_OTYPE_PUSHPULL;
		nss_config.ospeed = GPIO_OSPEED_HIGH;			
	} else {
		/* Setup GPIO external interrupt */

		EXTI->IMR1 |= 1 << device->pin;
		EXTI->EMR1 &= ~(1 << device->pin);
		EXTI->RTSR1 |= 1 << device->pin;
		EXTI->FTSR1 |= 1 << device->pin;
		EXTI->SWIER1 &= ~(1 << device->pin);

		RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN(1);

		/* Attach GPIO to EXTI line */

		uint32_t * exti_reg = (uint32_t *) ( (uintptr_t) &SYSCFG->EXTICR1 ) \
			+ (device->pin / 4);
		uint8_t exti_index = (device->pin % 4) * 4;
		uint8_t exti_pin = ( ( (uintptr_t) device->port ) & 0xFFF ) >> 10;

		*exti_reg &= ~(0x7 << exti_index);
		*exti_reg |= exti_pin << exti_index;

		/* Enable EXTI line interrupt in NVIC */

		uint8_t exti_irq_num = exti_irq_LUT[device->pin];
		uint8_t iser_index = exti_irq_num / 32;
		uint8_t ipr_index = exti_irq_num / 4;

		NVIC->ISER[iser_index] = NVIC_ISER_SETENA(1, exti_irq_num % 32);

		NVIC->IPR[ipr_index] = 
			( NVIC->IPR[ipr_index] & ~NVIC_IPR_PRI_MASK(exti_irq_num) ) \
			| NVIC_IPR_PRI(NSS_IRQ_PRI, exti_irq_num);

		register_gpio_callback(nss_gpio_slave_callback, device->pin, device);
	}

	gpio_handle_t nss_handler = {
		.regs = device->port,
		.opts = nss_config
	};

	device->nss_handler = nss_handler;

	configure_gpio(&nss_handler);

	if (output) {
		set_gpio(&nss_handler);
	} else {
		EXTI->PR1 = 1 << device->pin;
	}
}

/* Read a payload from SPI RX FIFO */

_Bool spi_read(spi_device_t * device, uint8_t * buf, uint32_t len) {
    spi_t * spi = device->bus->regs;

    uint8_t index = spi == SPI3;

    if ( cbuffer_empty( &spi_rx_fifo[index] ) ) {
        return false;
    }

    uint32_t primask;

    get_primask(&primask);
    disable_irq();

    for (uint32_t i = 0; i < len; i++) {
		cbuffer_read( &spi_rx_fifo[index], buf++ );
    }

    set_primask(primask);

    return true;
}

/* Write a payload to SPI TX FIFO */

_Bool spi_write(spi_device_t * device, uint8_t const * data, uint32_t len) {
    spi_t * spi = device->bus->regs;

    uint8_t index = spi == SPI3;

    if ( cbuffer_full( &spi_tx_fifo[index] ) ) {
        return false;
    }

	if (spi->CR1 & SPI_CR1_MSTR_MASK) {
		// Prevent a new transfer until the active one completes
		if ( num_transfers[index] ) {
			return false;
		}

		num_transfers[index] = len;
		active_device[index] = device;

		if (device->port != SPI_NSS_PIN_NONE) {
			reset_gpio(&device->nss_handler);
		}
	}

    uint32_t primask;

    get_primask(&primask);
    disable_irq();

    for (uint32_t i = 0; i < len; i++) {
        cbuffer_write( &spi_tx_fifo[index], *(data++) );
    }

    set_primask(primask);

    spi->CR2 |= SPI_CR2_TXEIE(1);

    return true;
}

/* Complete one continous transfer */

_Bool spi_transfer(spi_device_t * device, uint8_t const * tx, uint8_t * rx, 
	uint32_t len) {
	uint8_t index = device->bus->regs == SPI3;

	if ( num_transfers[index] || !len ) {
		return false;
	}

	active_rx_buf[index] = rx;
    active_rx_idx[index] = 0;

    if ( !spi_write(device, tx, len) ) {
        active_rx_buf[index] = NULL;
        return false;
    }

    return true;
}

/* Add a callback function to IRQ */

_Bool register_spi_callback( spi_handle_t * handler, void (*cb)(void) ) {
    spi_t * spi = handler->regs;

    uint8_t index = spi == SPI3;

    if ( num_callbacks[index] == NUM_SPI_CALLBACKS ) {
        return false;
    }

    callback[index][ num_callbacks[index]++ ] = cb;

    return true;
}

/* SPI1 ISR */

void __attribute__( (interrupt) ) SPI1_Handler(void) {
    if (SPI1->SR & SPI_SR_RXNE_MASK) {
        read_rx_data(SPI1);
    }
    
    if (SPI1->SR & SPI_SR_TXE_MASK && SPI1->CR2 & SPI_CR2_TXEIE_MASK) {
        write_tx_data(SPI1);
    }
}

/* SPI3 ISR */

void __attribute__( (interrupt) ) SPI3_Handler(void) {
    if (SPI3->SR & SPI_SR_RXNE_MASK) {
        read_rx_data(SPI3);
    }
    
    if (SPI3->SR & SPI_SR_TXE_MASK && SPI3->CR2 & SPI_CR2_TXEIE_MASK) {
        write_tx_data(SPI3);
    }
}

