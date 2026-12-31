#ifndef SPI_H
#define SPI_H

#include "gpio.h"
#include <stm32l432kc/spi.h>
#include <stdbool.h>
#include <stdint.h>

#define SPI_NSS_PIN_NONE NULL 

typedef enum {
    SPI1_MISO_PIN_PA6,
    SPI1_MISO_PIN_PA11,
    SPI1_MISO_PIN_PB4,
    SPI3_MISO_PIN_PB4,
	SPI_MISO_PIN_NONE
} spi_miso_pin;

typedef enum {
	SPI1_MOSI_PIN_PA7,
	SPI1_MOSI_PIN_PA12,
	SPI1_MOSI_PIN_PB5,
	SPI3_MOSI_PIN_PB5,
	SPI_MOSI_PIN_NONE
} spi_mosi_pin;

typedef enum {
	SPI1_SCK_PIN_PA1,
	SPI1_SCK_PIN_PA5,
	SPI1_SCK_PIN_PB3,
	SPI3_SCK_PIN_PB3
} spi_sck_pin;

typedef enum {
    SPI_DIR_FULL_DUPLEX,
    SPI_DIR_HALF_DUPLEX,
    SPI_DIR_TX_ONLY,
	SPI_DIR_RX_ONLY	
} spi_dir;

typedef enum {
    SPI_SLAVE,
    SPI_MASTER
} spi_device_type;

typedef enum {
    SPI_MODE_0,
    SPI_MODE_1,
    SPI_MODE_2,
    SPI_MODE_3
} spi_mode;

typedef enum {
    SPI_MOTOROLA,
    SPI_TI
} spi_frame_format;

typedef enum {
    SPI_DATA_4_BIT = 3, // Values 0 - 2 will default to size 8-bit
    SPI_DATA_5_BIT,
    SPI_DATA_6_BIT,
    SPI_DATA_7_BIT,
    SPI_DATA_8_BIT,
    SPI_DATA_9_BIT,
    SPI_DATA_10_BIT,
    SPI_DATA_11_BIT,
    SPI_DATA_12_BIT,
    SPI_DATA_13_BIT,
    SPI_DATA_14_BIT,
    SPI_DATA_15_BIT,
    SPI_DATA_16_BIT
} spi_data_size;

typedef enum {
    SPI_BAUD_FCLK_2,
    SPI_BAUD_FCLK_4,
    SPI_BAUD_FCLK_8,
    SPI_BAUD_FCLK_16,
    SPI_BAUD_FCLK_32,
    SPI_BAUD_FCLK_64,
    SPI_BAUD_FCLK_128,
    SPI_BAUD_FCLK_256
} spi_baud_rate;

typedef enum {
    SPI_MSB_FIRST,
    SPI_LSB_FIRST
} spi_data_dir;

typedef enum {
    SPI_DMA_NONE,
    SPI_DMA_RX,
    SPI_DMA_TX,
    SPI_DMA_RXTX
} spi_dma;

typedef SPI_REG_BLOCKS volatile spi_t;

typedef struct {
    spi_miso_pin miso_pin;
    spi_mosi_pin mosi_pin;
    spi_sck_pin sck_pin;
    spi_device_type device_type;
    spi_dir dir;
    spi_mode mode;
    spi_frame_format frame_format;
    spi_data_size data_size;
    spi_baud_rate baud_rate;
    spi_data_dir data_dir;
    spi_dma dma;
} spi_config_t;

typedef struct {
    spi_t * regs;
    spi_config_t opts;
} spi_handle_t;

typedef struct {
	gpio_handle_t nss_handler;
	spi_handle_t * bus;
	gpio_t * port;
	gpio_pin pin;
} spi_device_t;

void configure_spi(spi_handle_t * handler);
void register_spi_device(spi_device_t * device);
_Bool spi_read(spi_device_t * device, uint8_t * buf, uint32_t len);
_Bool spi_write(spi_device_t * device, uint8_t const * buf, uint32_t len);
_Bool spi_transfer(spi_device_t * device, uint8_t const * tx, uint8_t * rx, 
	uint32_t len);
_Bool register_spi_callback( spi_handle_t * handler, void (*cb)(void) );

#endif

