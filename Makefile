BLOCKSDS ?= /opt/blocksds/core
NAME := sh1dsi-rooms
GAME_TITLE := Silent Hill
GAME_SUBTITLE := Room inspector
GAME_AUTHOR := sh1dsi
GAME_ICON := assets/launcher-icon.png
SPECS := $(BLOCKSDS)/sys/crts/dsi_arm9.specs
ARM7ELF := $(BLOCKSDS)/sys/arm7/main_core/arm7_minimal.elf
NDSTOOL_ARGS := -uc 3
include $(BLOCKSDS)/sys/default_makefiles/rom_arm9/Makefile

$(ROM): Makefile $(GAME_ICON)

.PHONY: sdcard
sdcard: $(ROM)
	@test -f dist/sh1dsi/camera.dat || { echo "Missing camera.dat. Run tools/prepare_assets.py with your CUE first."; exit 1; }
	@test -f dist/sh1dsi/movement.dat || { echo "Missing movement.dat. Run tools/prepare_assets.py with your CUE first."; exit 1; }
	@for data in piano room corridor east firstfloor south schoollobby schoolstreet gordonyard gordonhouse balkanchurch churchfilm dahlia dahliavoices churchitems bridgecontrol bridgepanel gordondoor jammeddoors teacherdirectory north uppernorth laboratory equipment courtyard infirmary notebook gameover tower hand basement boiler restoredboiler boilerreturn churchbell clockroom passage fartower otherworld otherworldnorth otherworldlobby otherworldside otherworldeast otherworlduppereast otherworldsouth reception cardslot otherworldwest westlatch storageroom roofstairs rooftop roofdrain roofvalve restroom otherworldupperwest otherworlduppernorth otherworlduppersouth otherworldlocker locker libraryreserve library librarylock eastclassroomsouth eastclassroomnorth eastdoor otherworldbasement basementstorage otherworldboiler splitheadarena splithead alessa mensrestroom shotgunstall shotgun westclassroomnorth westclassroomsouth teacherssouth teachersnorth phone classroomnorth classroomsouth; do \
		test -f dist/sh1dsi/$$data.dat || { echo "Missing $$data.dat. Run tools/prepare_assets.py with your CUE first."; exit 1; }; \
	done
	@mkdir -p dist
	cp $(ROM) dist/
