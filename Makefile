CPU      = -mcpu=cortex-m4 -mthumb
INCLUDES = -I. -Idrivers -Istm32l432kc -Im4 -Isetup -Iutil -Ilib/printf

OPTS     = -Os
LTOPTS   = -fdata-sections -ffunction-sections
DEPFLAGS = -MMD -MP

LINKOPTS = -nostartfiles -Wl,--gc-sections
LDSCRIPT = stm32l432kc.ld
LDFLAGS  = -T $(LDSCRIPT)
LIBS     =

CFLAGS   = -std=c99 -ffreestanding -pedantic \
           $(CPU) $(OPTS) $(INCLUDES) $(LTOPTS) -Wall

CC       = arm-none-eabi-gcc
OBJCOPY  = arm-none-eabi-objcopy
GDB      = arm-none-eabi-gdb
OPENOCD  = openocd -f interface/stlink.cfg -f target/stm32l4x.cfg

# Serial port: macOS vs. Linux/WSL
ifeq ($(shell uname -s),Darwin)
    SERIAL ?= $(firstword $(wildcard /dev/cu.usbmodem*))
else
    SERIAL ?= /dev/ttyACM0
endif

BAUD     = 115200

TARGET   = stm32l432kc
SRCS     = $(wildcard setup/*.c) lib/printf/printf.c test/usart/test_usart_dma.c \
           drivers/led.c drivers/usart.c drivers/dma.c drivers/systick.c util/cbuffer.c
OBJS     = $(SRCS:.c=.o)
DEPS     = $(OBJS:.o=.d)

.PHONY: all flash eject term gdbserver gdb clean

all: $(TARGET).elf

$(TARGET).elf: $(OBJS) $(LDSCRIPT)
	$(CC) $(CFLAGS) $(LINKOPTS) $(LDFLAGS) -o $@ $(OBJS) $(LIBS)

%.o: %.c
	$(CC) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

%.bin: %.elf
	$(OBJCOPY) -O binary $< $@

flash: $(TARGET).elf
	$(OPENOCD) -c "program $< verify reset exit"

# macOS eject target
ifeq ($(shell uname -s),Darwin)
eject:
	diskutil eject /Volumes/NODE_L432KC
endif

term:
	screen $(SERIAL) $(BAUD)

gdbserver:
	$(OPENOCD)

gdb: $(TARGET).elf
	$(GDB) $< -ex "target extended-remote :3333"

clean:
	-rm -f $(TARGET).elf $(TARGET).bin $(OBJS) $(DEPS)
	find . -name .DS_Store -type f -delete

-include $(DEPS)

