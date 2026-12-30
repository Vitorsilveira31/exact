WEB_WGSL := $(DIR)/web/$(WEB_GAME)/wgsl.bin
WEB_WGSL_FLAGS := -DEXACT_WEB_WGSL='"$(abspath $(WEB_WGSL))"'
WEB_WGSL_TOOL := $(DIR)/web/$(WEB_GAME)/wgsl-host
WEB_WGSL_SOURCES := surface/web/wgsl.c surface/bake/backdrop.c surface/bake/plant-wgsl.c \
                    surface/bake/writer.c base/sha256.c ../engine/base.c
ifeq ($(WEB_GAME),plant-life)
WEB_WGSL_INPUTS := $(wildcard ../../game/3d/src/*.wgsl ../../game/post/src/*.wgsl) ../../game/post/src/builtins.rs
else
WEB_WGSL_INPUTS := $(wildcard ../../game/fixtures/vector-swarm/src/*.wgsl) \
                   ../../gpu/painter/src/shaders.rs ../../gpu/painter/src/blur.wgsl ../../gpu/painter/src/glyph.wgsl
endif

$(WEB_WGSL_TOOL): $(WEB_WGSL_SOURCES) surface/bake/game.h surface/bake/plant.h surface/plant-life/shader-words.h \
                  surface/web/wgsl.mk base/outside.h ../engine/base.h
	@mkdir -p "$(@D)"
	$(HOST_CC) -std=c23 -D_GNU_SOURCE -O2 -ffunction-sections -fdata-sections $(WEB_WGSL_SOURCES) $(GC) -o "$@"

$(WEB_WGSL): WEB_GAME_NAME := $(WEB_GAME)
$(WEB_WGSL): $(WEB_WGSL_TOOL) $(WEB_WGSL_INPUTS)
	"$<" "$(WEB_GAME_NAME)" ../.. "$@"
