BLOCKSDS ?= /opt/blocksds/core
NAME := sh1dsi
GAME_TITLE := Silent Hill
GAME_SUBTITLE := Nintendo DSi port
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

# Generate the same required names and formats used by the installer.
build/asset_contract.h: tools/asset_manifest.py
	@mkdir -p build
	@python3 $< --header $@.tmp
	@mv $@.tmp $@

$(BUILDDIR)/source/asset_manifest.c.o: build/asset_contract.h
$(BUILDDIR)/source/asset_manifest.c.o: CFLAGS += -Ibuild

# Refresh only the title object when HEAD changes, including worktree builds.
.PHONY: revision
build/revision.h: revision
	@mkdir -p build
	@printf '#define BUILD_ID "%s"\n' "$$(git rev-parse --short HEAD 2>/dev/null || echo local)" > $@.tmp
	@cmp -s $@.tmp $@ || mv $@.tmp $@
	@rm -f $@.tmp

$(BUILDDIR)/source/game_menu.c.o: build/revision.h
$(BUILDDIR)/source/game_menu.c.o: CFLAGS += -include build/revision.h

build/room_contract.h: tools/room_format.py
	@mkdir -p build
	@python3 $< $@.tmp
	@mv $@.tmp $@

ROOM_OBJECTS := $(addprefix $(BUILDDIR)/source/,room.c.o room_prop.c.o room_asset.c.o collision.c.o sector_index.c.o pickup.c.o \
    room_transition.c.o field_event.c.o map_discovery.c.o)
$(ROOM_OBJECTS): build/room_contract.h
$(ROOM_OBJECTS): CFLAGS += -Ibuild
