# One WebAssembly instance per surface worker.
WASMCC ?= clang
SURFACE_FLAGS := --target=wasm32 -std=c23 -ffp-contract=off -Oz -nostdlib -ffreestanding \
                 -Wl,--no-entry,--strip-all
SURFACE_METER := web/surface/abi.c web/surface/frame.c
$(DIR)/surface-meter.wasm: $(SURFACE_METER) web/surface/frame.h surface/meter.h \
                           ../../apps/surface-meter/src/bar.wgsl web/surface.mk
	@mkdir -p $(@D)
	$(WASMCC) $(SURFACE_FLAGS) $(SURFACE_METER) -o $@

SURFACE_TERMINAL := web/surface/terminal-abi.c web/surface/terminal-frame.c web/surface/terminal-atlas.c \
                    web/surface/terminal-runtime.c web/surface/terminal-source.c \
                    surface/terminal.c surface/grid.c surface/atlas.c surface/source.c \
                    ../engine/base.c base/collections.c
$(DIR)/surface-terminal.wasm: $(SURFACE_TERMINAL) $(wildcard web/surface/terminal-*.h) \
                              surface/terminal.h surface/grid.h surface/atlas.h surface/source.h \
                              ../engine/base.h base/base.h web/motion/math.h web/reader/math.h \
                              ../../gpu/cells/src/cells.wgsl web/surface.mk
	@mkdir -p $(@D)
	$(WASMCC) $(SURFACE_FLAGS) -DEXACT_WORLD_TERMINAL=1 -Iweb/reader $(SURFACE_TERMINAL) -o $@

$(DIR)/web/world-module.o: $(DIR)/surface-meter.wasm $(DIR)/surface-terminal.wasm
$(DIR)/web/world-module.o: EXTRA_FLAGS += -DEXACT_SURFACE_METER_WASM='"$(abspath $(DIR)/surface-meter.wasm)"' \
                                         -DEXACT_SURFACE_TERMINAL_WASM='"$(abspath $(DIR)/surface-terminal.wasm)"'

# Game publication also builds the asset catalogue with Bun.
ifeq ($(WEB_GAMES),1)
include web/game.mk
endif
$(DIR)/web/game-options: force
	@mkdir -p "$(@D)"
	@echo "$(WEB_GAMES)" > "$@.new"
	@cmp -s "$@.new" "$@" || mv "$@.new" "$@"
$(DIR)/web/game.o: $(DIR)/web/game-options
