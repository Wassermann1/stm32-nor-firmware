# Portable Release build for STM32H723ZG. Run from the repository root.
PREFIX := arm-none-eabi-
CPU := -mcpu=cortex-m7 -mfpu=fpv5-d16 -mfloat-abi=hard -mthumb
HAL := Drivers/STM32H7xx_HAL_Driver
USB := Middlewares/ST/STM32_USB_Device_Library
DIRS := Core/Src Core/Startup $(HAL)/Src $(USB)/Class/CDC/Src $(USB)/Core/Src USB_DEVICE/App USB_DEVICE/Target
INC := Core/Inc $(HAL)/Inc $(HAL)/Inc/Legacy Drivers/CMSIS/Device/ST/STM32H7xx/Include Drivers/CMSIS/Include USB_DEVICE/App USB_DEVICE/Target $(USB)/Core/Inc $(USB)/Class/CDC/Inc
SOURCES := $(foreach dir,$(DIRS),$(sort $(wildcard $(dir)/*.c $(dir)/*.s)))
HEADERS := $(foreach dir,$(INC),$(wildcard $(dir)/*.h))
FLAGS := $(CPU) -std=gnu11 -Os -ffunction-sections -fdata-sections -Wall --specs=nano.specs
FLAGS += -DUSE_PWR_LDO_SUPPLY -DUSE_HAL_DRIVER -DSTM32H723xx $(addprefix -I,$(INC))
LD_SCRIPT := STM32H723ZGTX_FLASH.ld
OUT := build/programm

.PHONY: all
all: $(OUT).elf $(OUT).bin $(OUT).hex
	$(PREFIX)size $(OUT).elf

$(OUT).elf: $(SOURCES) $(HEADERS) $(LD_SCRIPT) Makefile | build
	$(PREFIX)gcc $(FLAGS) $(SOURCES) -T$(LD_SCRIPT) --specs=nosys.specs -static -Wl,--gc-sections,-Map=$(OUT).map -Wl,--start-group -lc -lm -Wl,--end-group -o $@

build:
	mkdir build

$(OUT).bin: $(OUT).elf
	$(PREFIX)objcopy -O binary $< $@

$(OUT).hex: $(OUT).elf
	$(PREFIX)objcopy -O ihex $< $@
