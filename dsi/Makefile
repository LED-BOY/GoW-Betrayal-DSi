.SUFFIXES:

ifeq ($(strip $(DEVKITARM)),)
$(error Set DEVKITARM to your devkitARM installation)
endif

GAME_TITLE := Betrayal
GAME_SUBTITLE1 := Nintendo DSi port
GAME_SUBTITLE2 := Requires K800i game data
include $(DEVKITARM)/ds_rules

NANOJAVA ?= $(abspath ../../Nano-Java-2.0.0-beta2)
ARM7_ELF := $(NANOJAVA)/platform/nds/arm7/nanojava7.elf
_ARM7_ELF := -7 $(ARM7_ELF)
TARGET := betrayal-dsi
BUILD := build-dsi
ARCH := -march=armv5te -mtune=arm946e-s
CFLAGS := -O2 -std=gnu11 $(ARCH) $(INCLUDE) -DARM9 -ffunction-sections -fdata-sections
CXXFLAGS := -O2 -std=gnu++17 $(ARCH) $(INCLUDE) -DARM9 -DGOW_DSI -ffunction-sections -fdata-sections -fwrapv -fno-strict-aliasing
LDFLAGS = -specs=ds_arm9.specs $(ARCH) -Wl,--gc-sections -Wl,-Map,$(notdir $*.map)
LIBS := -lfat -lnds9 -lm

ifneq ($(BUILD),$(notdir $(CURDIR)))

export OUTPUT := $(CURDIR)/$(TARGET)
export NANOJAVA
export VPATH := $(CURDIR) $(CURDIR)/../src $(CURDIR)/../src/gen $(CURDIR)/../third_party/stb $(NANOJAVA)/platform/nds/source
export DEPSDIR := $(CURDIR)/$(BUILD)
export LD := $(CXX)
export OFILES := main.o audio.o audio_nds.o engine.o gfx.o jrt.o platform.o scene.o Game.o GOWMIDlet.o SoundPlayer.o stb_image_impl.o
export INCLUDE := -I$(CURDIR) -I$(CURDIR)/../src -I$(CURDIR)/../third_party/stb -I$(NANOJAVA)/src -I$(LIBNDS)/include
export LIBPATHS := -L$(LIBNDS)/lib

.PHONY: all arm7
all: arm7
	@mkdir -p $(BUILD)
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

arm7:
	@$(MAKE) --no-print-directory -C $(NANOJAVA)/platform/nds/arm7 TARGET=nanojava7 BUILD=build

else

$(OUTPUT).nds: $(OUTPUT).elf $(ARM7_ELF) $(GAME_ICON)
$(OUTPUT).elf: $(OFILES)

-include $(DEPSDIR)/*.d

endif
