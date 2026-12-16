# HAL blink for NUCLEO-U575ZI-Q, the version built with STM32CubeIDE's GCC and
# verified on the board. Uses the HAL/CMSIS submodules under ../hal/Drivers
# (run `git submodule update --init` first). On Windows, build.ps1 builds the
# same sources against the local STM32Cube repository instead.
TARGET  = blink-hal-cubeide
BUILD   = build
CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE    = arm-none-eabi-size

DRV     = ../hal/Drivers
HAL     = $(DRV)/STM32U5xx_HAL_Driver
DEV     = $(DRV)/CMSIS/Device/ST/STM32U5xx

C_SRCS  = $(wildcard Src/*.c) \
          $(addprefix $(HAL)/Src/stm32u5xx_, hal.c hal_cortex.c hal_dma.c hal_dma_ex.c hal_exti.c \
            hal_flash.c hal_flash_ex.c hal_gpio.c hal_icache.c hal_pwr.c hal_pwr_ex.c hal_rcc.c hal_rcc_ex.c)
ASM_SRC = startup_stm32u575zitxq.s
LDSCRIPT = STM32U575ZITXQ_FLASH.ld

CPU     = -mcpu=cortex-m33 -mthumb -mfpu=fpv5-sp-d16 -mfloat-abi=hard
DEFS    = -DSTM32U575xx -DUSE_HAL_DRIVER
INCS    = -IInc -I$(HAL)/Inc -I$(DEV)/Include -I$(DRV)/CMSIS/Core/Include
CFLAGS  = $(CPU) $(DEFS) $(INCS) -std=gnu11 -O2 -g3 -Wall -ffunction-sections -fdata-sections
LDFLAGS = $(CPU) -T$(LDSCRIPT) --specs=nano.specs --specs=nosys.specs -Wl,--gc-sections \
          -Wl,-Map=$(BUILD)/$(TARGET).map -Wl,--no-warn-rwx-segments

OBJS = $(addprefix $(BUILD)/,$(notdir $(C_SRCS:.c=.o) $(ASM_SRC:.s=.o)))
vpath %.c $(sort $(dir $(C_SRCS)))

all: $(BUILD)/$(TARGET).bin $(BUILD)/$(TARGET).hex

$(BUILD)/%.o: %.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: %.s | $(BUILD)
	$(CC) $(CPU) -x assembler-with-cpp -c $< -o $@

$(BUILD)/$(TARGET).elf: $(OBJS)
	$(CC) $(OBJS) $(LDFLAGS) -o $@
	$(SIZE) $@

$(BUILD)/%.bin: $(BUILD)/%.elf
	$(OBJCOPY) -O binary $< $@

$(BUILD)/%.hex: $(BUILD)/%.elf
	$(OBJCOPY) -O ihex $< $@

$(BUILD):
	mkdir -p $@

clean:
	rm -rf $(BUILD)

.PHONY: all clean
