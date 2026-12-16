TARGET  = blink
CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE    = arm-none-eabi-size
CFLAGS  = -mcpu=cortex-m33 -mthumb -Os -g -Wall -Wextra -ffunction-sections -fdata-sections -ffreestanding
LDFLAGS = -T linker.ld -nostdlib -Wl,--gc-sections -Wl,-Map=build/$(TARGET).map
SRCS    = src/startup.c src/main.c

all: build/$(TARGET).bin build/$(TARGET).hex

build/$(TARGET).elf: $(SRCS) linker.ld
	@mkdir -p build
	$(CC) $(CFLAGS) $(SRCS) $(LDFLAGS) -o $@
	$(SIZE) $@

build/%.bin: build/%.elf
	$(OBJCOPY) -O binary $< $@

build/%.hex: build/%.elf
	$(OBJCOPY) -O ihex $< $@

clean:
	rm -rf build

.PHONY: all clean
