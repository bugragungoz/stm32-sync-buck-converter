# make FW=closed-loop CMSIS_DEVICE=<cmsis-device-f1> CMSIS_CORE=<cmsis-core>
FW           ?= closed-loop
CMSIS_DEVICE ?= ../../cmsis-device-f1
CMSIS_CORE   ?= ../../cmsis-core

GCC_DIR := $(CMSIS_DEVICE)/Source/Templates/gcc
CFLAGS  := -mcpu=cortex-m3 -mthumb -Os -Wall -Wextra -ffunction-sections -fdata-sections \
           -I$(CMSIS_DEVICE)/Include -I$(CMSIS_CORE)/Include -I$(CMSIS_CORE)/CMSIS/Core/Include
LDFLAGS := -T$(GCC_DIR)/linker/STM32F103X6_FLASH.ld --specs=nano.specs --specs=nosys.specs \
           -Wl,--gc-sections

build/$(FW).elf: $(FW)/main.c
	mkdir -p build
	arm-none-eabi-gcc $(CFLAGS) $(GCC_DIR)/startup_stm32f103x6.s $< $(LDFLAGS) -o $@
	arm-none-eabi-objcopy -O binary $@ build/$(FW).bin
	arm-none-eabi-size $@

clean:
	rm -rf build
.PHONY: clean
