BLOCKSDS ?= /opt/blocksds/core
NAME := sh1dsi-rooms
GAME_TITLE := Silent Hill
GAME_SUBTITLE := Room inspector
GAME_AUTHOR := sh1dsi
GAME_ICON := assets/launcher-icon.png
SPECS := $(BLOCKSDS)/sys/crts/dsi_arm9.specs
ARM7ELF := build/arm7.elf
NDSTOOL_ARGS := -uc 3
include $(BLOCKSDS)/sys/default_makefiles/rom_arm9/Makefile

$(ROM): Makefile $(GAME_ICON) $(ARM7ELF)

$(ARM7ELF): arm7/source/main.c Makefile
	$(MAKE) --no-print-directory -f $(BLOCKSDS)/sys/default_makefiles/rom_arm9arm7/Makefile.arm7

.PHONY: sdcard
sdcard: $(ROM)
	@python3 tools/asset_manifest.py dist/sh1dsi
	@mkdir -p dist
	cp $(ROM) dist/
