.RECIPEPREFIX = >
TARGET := AkujiTheDemon3DS
DEVKITPRO ?= /opt/devkitpro
DEVKITARM ?= $(DEVKITPRO)/devkitARM
CC := $(DEVKITARM)/bin/arm-none-eabi-gcc
CFLAGS := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft -O2 -Wall -D__3DS__ -I$(DEVKITPRO)/libctru/include -I$(DEVKITPRO)/portlibs/3ds/include
LDFLAGS := -specs=3dsx.specs -L$(DEVKITPRO)/libctru/lib -L$(DEVKITPRO)/portlibs/3ds/lib
LIBS := -lcitro2d -lcitro3d -lctru -lm
all: $(TARGET).3dsx
$(TARGET).elf: source/main.c source/motor.c source/motor.h source/bgm.c source/bgm.h
> $(CC) $(CFLAGS) source/main.c source/motor.c source/bgm.c -o $@ $(LDFLAGS) $(LIBS)
$(TARGET).smdh: icon.png
> $(DEVKITPRO)/tools/bin/smdhtool --create "Akuji The Demon 3DS" "Homebrew inspirado em Akuji the Heartless" "DarknessMetal7" icon.png $@
$(TARGET).3dsx: $(TARGET).elf $(TARGET).smdh
> $(DEVKITPRO)/tools/bin/3dsxtool $< $@ --smdh=$(TARGET).smdh --romfs=romfs
clean:
> rm -f $(TARGET).elf $(TARGET).3dsx $(TARGET).smdh
.PHONY: all clean
