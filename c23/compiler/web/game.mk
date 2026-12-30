# game/web/build.mjs. Each worker has one simulation and one set of exports.
GAME_DIR := $(DIR)/web/plant-life
include surface/bake/assets.mk
WEB_GAME := plant-life
include surface/web/wgsl.mk
WEB_PLANT := $(GAME_DIR)/fixture.wasm
WEB_PLANT_DEV := $(GAME_DIR)/fixture-dev.wasm
WEB_MIXER := $(GAME_DIR)/mixer.wasm
WEB_CATALOGUE := $(GAME_DIR)/assets/catalogue
WEB_LOOK_BAKER := $(GAME_DIR)/bake-looks
WEB_LOOKS := $(GAME_DIR)/looks
WEB_LOOK_DIR := ../../game/fixtures/plant-life/looks
WEB_PLANT_WGSL := $(WEB_WGSL)
WEB_PLANT_FLAGS := $(WEB_WGSL_FLAGS) -DEXACT_WORLD_PLANT_LIFE=1
WEB_GAME := vector-swarm
include surface/web/wgsl.mk
WEB_VECTOR := $(DIR)/web/vector-swarm/fixture.wasm
WEB_VECTOR_DEV := $(DIR)/web/vector-swarm/fixture-dev.wasm
WEB_VECTOR_FLAGS := $(WEB_WGSL_FLAGS) -DEXACT_WORLD_VECTOR_SWARM=1
WEB_WORKER_FLAGS := $(SURFACE_FLAGS) -Isurface/web/libc -Iweb/reader -Wl,-z,stack-size=1048576
WEB_WORKER_BASE := surface/web/runtime.c web/surface/terminal-runtime.c ../engine/base.c surface/game-math.c
WEB_WORKER_COMMON := $(WEB_WORKER_BASE) surface/web/worker.c surface/web/inputs.c surface/web/frame.c \
                     surface/web/bridge.c surface/web/report.c surface/web/pending.c base/collections.c surface/hosted/lz.c surface/hosted/envelope.c
WEB_WORKER_HEADERS := $(wildcard surface/web/*.h surface/web/libc/*.h surface/*.h surface/hosted/*.h \
                      surface/render-core/*.h surface/plant-life/*.h surface/assets/*.h surface/vector-swarm/*.h \
                      surface/painter/*.h ../engine/*.h) web/game.mk web/surface.mk surface/web/wgsl.mk
WEB_VECTOR_SOURCES := $(WEB_WORKER_COMMON) surface/web/vector.c ../engine/real.c surface/render-core/frame.c \
                      surface/render-core/render.c surface/render-core/sprites.c \
                      $(filter-out surface/vector-swarm/host.c surface/painter/glyph-apple.c,\
                        $(wildcard surface/vector-swarm/*.c surface/painter/*.c))
WEB_PLANT_SOURCES := $(WEB_WORKER_COMMON) surface/hosted/plant-save.c surface/web/particle-report.c surface/web/report-plant.c \
                     $(filter-out surface/plant-life/host.c surface/plant-life/sound.c,\
                       $(wildcard surface/web/plant*.c surface/plant-life/*.c surface/assets/*.c surface/render-core/*.c))
WEB_MIXER_SOURCES := $(WEB_WORKER_BASE) $(wildcard surface/web/mixer/*.c)

$(WEB_VECTOR_DEV) $(WEB_PLANT_DEV): WEB_DEV_FLAGS := -DEXACT_WEB_DEVELOPMENT=1
$(WEB_VECTOR) $(WEB_VECTOR_DEV): $(WEB_VECTOR_SOURCES) $(WEB_WORKER_HEADERS) $(WEB_WGSL)
	$(WASMCC) $(WEB_WORKER_FLAGS) $(WEB_VECTOR_FLAGS) $(WEB_DEV_FLAGS) $(WEB_VECTOR_SOURCES) -o "$@"

$(WEB_PLANT) $(WEB_PLANT_DEV): $(WEB_PLANT_SOURCES) $(WEB_WORKER_HEADERS) $(WEB_PLANT_WGSL)
	$(WASMCC) $(WEB_WORKER_FLAGS) $(WEB_PLANT_FLAGS) $(WEB_DEV_FLAGS) $(WEB_PLANT_SOURCES) -o "$@"

$(WEB_LOOK_BAKER): surface/bake/plant-looks.c surface/plant-life/look-codec.h surface/plant-life/tuning.h \
                   surface/game-hash.h surface/hosted/codec.h web/game.mk
	@mkdir -p "$(@D)"
	$(HOST_CC) -std=c23 -ffp-contract=off -O2 "$<" -lm -o "$@"

$(WEB_LOOKS): $(WEB_LOOK_BAKER) $(WEB_LOOK_DIR) $(wildcard $(WEB_LOOK_DIR)/*.scene)
	"$<" "$(WEB_LOOK_DIR)" "$@" >/dev/null

$(WEB_MIXER): $(WEB_MIXER_SOURCES) $(WEB_WORKER_HEADERS) $(wildcard surface/web/mixer/*.h)
	@mkdir -p "$(@D)"
	$(WASMCC) $(WEB_WORKER_FLAGS) -DEXACT_WORLD_PLANT_LIFE=1 $(WEB_MIXER_SOURCES) -o "$@"

$(WEB_CATALOGUE): $(GAME_ASSET_BAKER) $(GAME_ART_INPUTS)
	$(GAME_ART_PATH) "$<" "$(abspath ../..)" --web "$(@D)"

$(DIR)/web/game.o: $(WEB_VECTOR) $(WEB_PLANT) $(WEB_MIXER) $(WEB_CATALOGUE) \
                   $(WEB_VECTOR_DEV) $(WEB_PLANT_DEV) $(WEB_LOOKS)
$(DIR)/web/game.o: EXTRA_FLAGS += -DEXACT_GAME_VECTOR_SWARM_WASM='"$(abspath $(WEB_VECTOR))"' \
                               -DEXACT_GAME_PLANT_LIFE_WASM='"$(abspath $(WEB_PLANT))"' \
                               -DEXACT_GAME_VECTOR_SWARM_WASM_DEV='"$(abspath $(WEB_VECTOR_DEV))"' \
                               -DEXACT_GAME_PLANT_LIFE_WASM_DEV='"$(abspath $(WEB_PLANT_DEV))"' \
                               -DEXACT_GAME_PLANT_LIFE_LOOKS='"$(abspath $(WEB_LOOKS))"' \
                               -DEXACT_GAME_PLANT_LIFE_MIXER='"$(abspath $(WEB_MIXER))"' \
                               -DEXACT_GAME_PLANT_LIFE_ASSETS='"$(abspath $(dir $(WEB_CATALOGUE)))"'
