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

# TEST is required to build. MODULES lists the driver/util objects it needs:
#   make flash TEST=test/<dir>/<file>.c MODULES="drivers/a.o util/b.o"
TEST    ?=
MODULES ?=

# These goals work without TEST; everything else (including plain "make") needs it
NO_TEST_GOALS = clean term gdbserver eject

ifneq ($(if $(MAKECMDGOALS),$(filter-out $(NO_TEST_GOALS),$(MAKECMDGOALS)),all),)
    ifeq ($(strip $(TEST)),)
        $(error No test program given. Usage: make flash TEST=test/<dir>/<file>.c MODULES="drivers/a.o util/b.o")
    endif
    ifeq ($(wildcard $(TEST)),)
        $(error Test program '$(TEST)' not found)
    endif
endif

# Always linked in
COMMON_SRCS = $(wildcard setup/*.c) lib/printf/printf.c

# Each test gets its own output, e.g. test_usart_dma.elf
TARGET  = $(basename $(notdir $(TEST)))
OBJS    = $(COMMON_SRCS:.c=.o) $(TEST:.c=.o) $(MODULES)
DEPS    = $(OBJS:.o=.d)

CLEAN_DIRS = setup lib/printf drivers util $(wildcard test test/*)

.PHONY: all bin flash term gdbserver gdb clean FORCE

all: $(TARGET).elf

# FORCE: always relink, so a changed MODULES list takes effect
$(TARGET).elf: $(OBJS) $(LDSCRIPT) FORCE
	$(CC) $(CFLAGS) $(LINKOPTS) $(LDFLAGS) -o $@ $(OBJS) $(LIBS)

FORCE:

%.o: %.c
	$(CC) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

%.bin: %.elf
	$(OBJCOPY) -O binary $< $@

bin: $(TARGET).bin

flash: $(TARGET).elf
	$(OPENOCD) -c "program $< verify reset exit"

term:
	screen $(SERIAL) $(BAUD)

gdbserver:
	$(OPENOCD)

gdb: $(TARGET).elf
	$(GDB) $< -ex "target extended-remote :3333"

clean:
	rm -f *.elf *.bin $(foreach d,$(CLEAN_DIRS),$(d)/*.o $(d)/*.d)
	find . -name .DS_Store -type f -delete

# macOS only: eject the Nucleo USB drive
ifeq ($(shell uname -s),Darwin)
.PHONY: eject
eject:
	diskutil eject /Volumes/NODE_L432KC
endif

-include $(DEPS)

