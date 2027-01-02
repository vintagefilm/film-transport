# NUCLEO-F767ZI panel-link motor control. Same sources STM32CubeIDE builds.
#   make        firmware (arm-none-eabi-gcc)
#   make test   host tests of the link, the ramp and the fault latch

TARGET  = motor-767
BUILD   = build
CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE    = arm-none-eabi-size

HAL = Drivers/STM32F7xx_HAL_Driver
DEV = Drivers/CMSIS/Device/ST/STM32F7xx

RTOS = Middlewares/Third_Party/FreeRTOS/Source

APP_SRCS = Core/Src/main.c \
           Core/Src/app_freertos.c \
           Core/Src/freertos.c \
           Core/Src/motor_hw.c \
           Core/Src/lamp_hw.c \
           Core/Src/panel_link.c \
           Core/Src/encoder_quad.c \
           Core/Src/console.c \
           Core/Src/can_bench.c \
           Core/Src/stm32f7xx_it.c \
           Core/Src/stm32f7xx_hal_msp.c \
           Core/Src/stm32f7xx_hal_timebase_tim.c \
           Core/Src/system_stm32f7xx.c \
           Core/Src/syscalls.c \
           Core/Src/sysmem.c \
           motion/link_frame.c \
           motion/panel_motor.c \
           motion/motor_pwm.c \
           motion/gate_z.c \
           motion/cubemars_mit.c \
           motion/can_cli_parse.c \
           motion/alarm_cli.c \
           motion/lamp_test.c

RTOS_SRCS = $(RTOS)/tasks.c \
            $(RTOS)/queue.c \
            $(RTOS)/list.c \
            $(RTOS)/timers.c \
            $(RTOS)/event_groups.c \
            $(RTOS)/stream_buffer.c \
            $(RTOS)/croutine.c \
            $(RTOS)/CMSIS_RTOS_V2/cmsis_os2.c \
            $(RTOS)/portable/GCC/ARM_CM7/r0p1/port.c \
            $(RTOS)/portable/MemMang/heap_4.c

HAL_SRCS = $(HAL)/Src/stm32f7xx_hal.c \
           $(HAL)/Src/stm32f7xx_hal_cortex.c \
           $(HAL)/Src/stm32f7xx_hal_dma.c \
           $(HAL)/Src/stm32f7xx_hal_dma_ex.c \
           $(HAL)/Src/stm32f7xx_hal_flash.c \
           $(HAL)/Src/stm32f7xx_hal_flash_ex.c \
           $(HAL)/Src/stm32f7xx_hal_gpio.c \
           $(HAL)/Src/stm32f7xx_hal_iwdg.c \
           $(HAL)/Src/stm32f7xx_hal_pwr.c \
           $(HAL)/Src/stm32f7xx_hal_pwr_ex.c \
           $(HAL)/Src/stm32f7xx_hal_rcc.c \
           $(HAL)/Src/stm32f7xx_hal_rcc_ex.c \
           $(HAL)/Src/stm32f7xx_hal_tim.c \
           $(HAL)/Src/stm32f7xx_hal_tim_ex.c \
           $(HAL)/Src/stm32f7xx_hal_uart.c \
           $(HAL)/Src/stm32f7xx_hal_uart_ex.c \
           $(HAL)/Src/stm32f7xx_hal_can.c

ASM_SRC  = STM32CubeIDE/Application/User/Startup/startup_stm32f767xx.s
LDSCRIPT = STM32CubeIDE/STM32F767ZITX_FLASH.ld

CPU  = -mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard
DEFS = -DSTM32F767xx -DUSE_HAL_DRIVER
INCS = -ICore/Inc -Imotion -I$(HAL)/Inc -I$(HAL)/Inc/Legacy \
       -I$(DEV)/Include -IDrivers/CMSIS/Include -IDrivers/CMSIS/RTOS2/Include \
       -I$(RTOS)/include -I$(RTOS)/portable/GCC/ARM_CM7/r0p1 \
       -I$(RTOS)/CMSIS_RTOS_V2 -I../common

CFLAGS = $(CPU) $(DEFS) $(INCS) -std=gnu11 -O2 -g3 \
         -ffunction-sections -fdata-sections -fno-common
# Application code fails the build on any warning. The ST HAL is
# compiled with the same -Wall and the warning set below so a new
# warning in our files cannot hide in the HAL noise.
CFLAGS_APP = $(CFLAGS) -Wall -Wextra -Werror -Wshadow
CFLAGS_HAL = $(CFLAGS) -Wall -Wno-unused-parameter -Wno-unused-but-set-variable

LDFLAGS = $(CPU) -T$(LDSCRIPT) --specs=nano.specs \
          -Wl,--gc-sections -Wl,-Map=$(BUILD)/$(TARGET).map \
          -Wl,--no-warn-rwx-segments

APP_OBJS = $(addprefix $(BUILD)/,$(notdir $(APP_SRCS:.c=.o)))
HAL_OBJS = $(addprefix $(BUILD)/,$(notdir $(HAL_SRCS:.c=.o)))
RTOS_OBJS = $(addprefix $(BUILD)/,$(notdir $(RTOS_SRCS:.c=.o)))
ASM_OBJ  = $(BUILD)/startup_stm32f767xx.o

vpath %.c $(sort $(dir $(APP_SRCS) $(HAL_SRCS) $(RTOS_SRCS)))

all: $(BUILD)/$(TARGET).bin $(BUILD)/$(TARGET).hex

$(BUILD)/%.o: %.c | $(BUILD)
	@case "$<" in \
	  Drivers/*|Middlewares/*) $(CC) $(CFLAGS_HAL) -c $< -o $@ ;; \
	  *) $(CC) $(CFLAGS_APP) -c $< -o $@ ;; \
	esac

$(ASM_OBJ): $(ASM_SRC) | $(BUILD)
	$(CC) -mcpu=cortex-m7 -mthumb -x assembler-with-cpp -c $< -o $@

$(BUILD)/$(TARGET).elf: $(APP_OBJS) $(HAL_OBJS) $(RTOS_OBJS) $(ASM_OBJ)
	$(CC) $(APP_OBJS) $(HAL_OBJS) $(RTOS_OBJS) $(ASM_OBJ) $(LDFLAGS) -o $@
	$(SIZE) $@

$(BUILD)/%.bin: $(BUILD)/%.elf
	$(OBJCOPY) -O binary $< $@

$(BUILD)/%.hex: $(BUILD)/%.elf
	$(OBJCOPY) -O ihex $< $@

$(BUILD):
	mkdir -p $@

test:
	$(MAKE) -C test

clean:
	rm -rf $(BUILD)
	$(MAKE) -C test clean

.PHONY: all test clean
