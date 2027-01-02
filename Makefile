ifeq ($(strip $(DEVKITPRO)),)
$(error Set DEVKITPRO to your devkitPro installation)
endif
DEVKITPPC ?= $(DEVKITPRO)/devkitPPC
PPC := $(DEVKITPPC)/bin/powerpc-eabi-
MACH := -DGEKKO -DHW_RVL -mrvl -mcpu=750 -meabi -mhard-float
INC := -I$(DEVKITPRO)/libogc/include -I$(DEVKITPRO)/portlibs/ppc/include
LIB := -L$(DEVKITPRO)/libogc/lib/wii -L$(DEVKITPRO)/portlibs/ppc/lib
CFLAGS := -O2 -Wall -Wextra $(MACH) $(INC)
all: apps/savebridge_wii/boot.dol
build:
	mkdir -p build
build/main.o: source/main.cpp source/player_links.h source/snapshot_health.h source/capacity.h source/review_ui.h source/snapshot_extras.h source/game_status.h source/backup_manager.h source/cover_art.h source/gui_layout.h source/wii_gui.h source/ui_font8x8.h source/game_names.h source/mii_merge.h source/selected_miis.h source/mii_preview.h source/storage_scan.h | build
	$(PPC)g++ $(CFLAGS) -std=gnu++17 -c $< -o $@
build/libpatcher.o: source/libpatcher.c source/libpatcher.h source/patches.h source/setattr_patch.h | build
	$(PPC)gcc $(CFLAGS) -c $< -o $@
build/savebridge.elf: build/main.o build/libpatcher.o
	$(PPC)g++ $(MACH) $^ $(LIB) -lfat -lpng -lz -lwiiuse -lbte -logc -lm -o $@
apps/savebridge_wii/boot.dol: build/savebridge.elf
	$(DEVKITPRO)/tools/bin/elf2dol $< $@
clean:
	rm -rf build apps/savebridge_wii/boot.dol
.PHONY: all clean

inspector: apps/savebridge_inspector/boot.dol
build/inspector.o: source/main.cpp source/player_links.h source/snapshot_health.h source/capacity.h source/review_ui.h source/snapshot_extras.h source/game_status.h source/backup_manager.h source/cover_art.h source/gui_layout.h source/wii_gui.h source/ui_font8x8.h source/game_names.h source/mii_merge.h source/selected_miis.h source/mii_preview.h source/nand_audit.h source/storage_scan.h | build
	$(PPC)g++ $(CFLAGS) -DNAND_INSPECTOR -std=gnu++17 -ffunction-sections -fdata-sections -c $< -o $@
build/inspector.elf: build/inspector.o build/libpatcher.o
	$(PPC)g++ $(MACH) -Wl,--gc-sections $^ $(LIB) -lfat -lpng -lz -lwiiuse -lbte -logc -lm -o $@
apps/savebridge_inspector/boot.dol: build/inspector.elf
	mkdir -p apps/savebridge_inspector
	$(DEVKITPRO)/tools/bin/elf2dol $< $@
.PHONY: inspector

listing-recovery: apps/savebridge_listing_test/boot.dol
build/listing_recovery.o: source/main.cpp source/player_links.h source/snapshot_health.h source/capacity.h source/review_ui.h source/snapshot_extras.h source/game_status.h source/backup_manager.h source/cover_art.h source/gui_layout.h source/wii_gui.h source/ui_font8x8.h source/game_names.h source/mii_merge.h source/selected_miis.h source/mii_preview.h source/listing_recovery.h source/storage_scan.h | build
	$(PPC)g++ $(CFLAGS) -DLISTING_RECOVERY_APP -std=gnu++17 -ffunction-sections -fdata-sections -c $< -o $@
build/listing_recovery.elf: build/listing_recovery.o build/libpatcher.o
	$(PPC)g++ $(MACH) -Wl,--gc-sections $^ $(LIB) -lfat -lpng -lz -lwiiuse -lbte -logc -lm -o $@
apps/savebridge_listing_test/boot.dol: build/listing_recovery.elf
	mkdir -p apps/savebridge_listing_test
	$(DEVKITPRO)/tools/bin/elf2dol $< $@
.PHONY: listing-recovery
