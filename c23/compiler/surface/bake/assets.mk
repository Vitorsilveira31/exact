# game/asset-bake and the Plant Life art generator.
GAME_ASSET_BAKER := $(GAME_DIR)/bake-assets
GAME_ASSETS := $(GAME_DIR)/world-0.assets
GAME_ART_DIR := ../../game/fixtures/plant-life
GAME_ART_INPUTS := $(wildcard $(GAME_ART_DIR)/art/*.mjs $(GAME_ART_DIR)/assets/art/*)
GAME_ART_INPUTS += $(GAME_ART_DIR)/art/crops.json ../../tools/browser/png.mjs \
                   $(wildcard $(GAME_ART_DIR)/assets/art/textures/*)
GAME_ASSET_SRC := $(wildcard surface/bake/assets/*.c) surface/bake/writer.c surface/assets/model.c \
                  surface/assets/bundle.c base/sha256.c base/json.c base/memory.c \
                  base/format.c base/collections.c base/text.c ../engine/base.c ../engine/number.c
GAME_BUN := $(or $(EXACT_GAME_BUN),$(IOS_WORLD_BUN),$(ANDROID_WORLD_BUN))
GAME_ART_PATH := $(if $(GAME_BUN),PATH="$(dir $(abspath $(GAME_BUN))):$$PATH")

$(GAME_ASSET_BAKER): $(GAME_ASSET_SRC) $(wildcard surface/bake/assets/*.h surface/assets/*.h) \
                     surface/bake/game.h surface/bake/assets.mk surface/plant-life/paths.h surface/game-hash.h
	@mkdir -p "$(@D)"
	$(HOST_CC) -std=c23 -ffp-contract=off -O2 -DEXACT_NATIVE=1 -ffunction-sections -fdata-sections \
	    $(GAME_ASSET_SRC) $(GC) -lz -lm -o "$@"

$(GAME_ASSETS): $(GAME_ASSET_BAKER) $(GAME_ART_INPUTS)
	$(GAME_ART_PATH) "$<" "$(abspath ../..)" "$@"
