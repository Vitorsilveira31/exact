# apple/tool/src/build/world.rs. The game's archive owns exact_world_*.
IOS_BUILD_FILES += apple/world.mk
CPPFLAGS += -DEXACT_APPLE_WORLD=1
IOS_SOURCES += world/swift/WorldView world/swift/WorldAudio world/swift/WorldGamepads \
               swift/NativeInput haptics/HapticFeedback
IOS_FLAGS += CAPTURED_SHOWN NATIVE_HINTS
IOS_FRAMEWORKS += -framework Metal -framework MetalPerformanceShaders -framework GameController \
                  -framework AVFoundation -framework CoreText -framework CoreGraphics -framework CoreFoundation
ifneq ($(filter surface-meter surface-terminal,$(IOS_PROFILE)),)
IOS_SOURCES += $(filter-out swift/Style,$(IOS_UI_SOURCES)) \
               surface/swift/SurfaceView surface/swift/TouchInput surface/swift/TouchReader
IOS_FLAGS += $(filter-out APPEARANCE,$(IOS_UI_FLAGS))
else
IOS_SOURCES += $(filter-out glass/ButtonConfiguration swift/ButtonCaption swift/Button,$(IOS_UI_SOURCES)) \
               swift/NativeAppearance
IOS_FLAGS += $(filter-out BUTTON,$(IOS_UI_FLAGS)) VISUAL_STYLE
endif
ifeq ($(IOS_PROFILE),plant-life)
IOS_SOURCES += swift/ScrollTouch haptics/PatternPlayback swift/Field keyboard/LeavingField keyboard/KeyboardHost \
               $(IOS_IMAGE_SOURCES) accessibility/Accessibility tool/tests/images/MixedChecks
IOS_FLAGS += SCROLL FIELD FIELD_INPUT IMAGES ACCESSIBILITY ACCEPTANCE
# The game's asset compiler invokes Bun by name. Prefer a project-local installation.
IOS_WORLD_BUN ?= $(firstword $(wildcard $(OUT)/bun-tools/node_modules/@oven/bun-darwin-*/bin/bun))
ifneq ($(IOS_WORLD_BUN),)
IOS_WORLD_PATH := PATH="$(dir $(abspath $(IOS_WORLD_BUN))):$$PATH"
endif
else
IOS_SOURCES += swift/Viewport
IOS_FLAGS += VIEWPORT
endif

ifneq ($(IOS_GAME),)
CPPFLAGS += -DEXACT_WORLD_$(shell echo $(IOS_GAME) | tr 'a-z-' 'A-Z_')=1
GAME_NAME := $(IOS_GAME)
GAME_DIR := $(IOS_HOST)
GAME_SDK := $(IOS_SDK)
include surface/bake/game.mk
IOS_BUILD_FILES += surface/bake/game.mk
ifeq ($(IOS_GAME),plant-life)
include surface/bake/assets.mk
$(DIR)/apple/world/game/host.o: $(GAME_ASSETS)
$(DIR)/apple/world/game/host.o: EXTRA_FLAGS += -DEXACT_WORLD_ASSETS='"$(abspath $(GAME_ASSETS))"'
endif
ifneq ($(filter vector-swarm plant-life,$(IOS_GAME)),)
include apple/world/game/clamp.mk
endif
$(DIR)/apple/world/game/metal.o: $(GAME_SHADERS)
$(DIR)/apple/world/game/metal.o: EXTRA_FLAGS += -DEXACT_WORLD_SHADERS='"$(abspath $(GAME_SHADERS))"'
else ifneq ($(IOS_SURFACE),)
CPPFLAGS += $(if $(filter surface-meter,$(IOS_SURFACE)),-DEXACT_WORLD_METER=1,-DEXACT_WORLD_TERMINAL=1)
include apple/metal-bake.mk
$(DIR)/apple/world/metal.o: $(IOS_HOST)/surface-0.shaders
$(DIR)/apple/world/metal.o: EXTRA_FLAGS += -DEXACT_WORLD_SHADERS='"$(abspath $(IOS_HOST)/surface-0.shaders)"'
else
# Use the host compiler's plan types. The iOS library contains the runtime only.
IOS_WORLD_BUILDER := $(OUT)/world-builder
IOS_WORLD_CACHE ?= $(OUT)/world-cache
IOS_WORLD_LIB := $(COMPILER_OUT)/compiler/libexact.a
$(IOS_WORLD_LIB): | $(EXACT_C)
	$(MAKE) PLATFORM=compiler OUT=$(COMPILER_OUT) CC="$(HOST_CC)" AR=ar all

$(IOS_WORLD_BUILDER): apple/world-build.c apple/world-audit.h web/world-module.c web/world-module.h $(IOS_WORLD_LIB)
	@mkdir -p $(@D)
	$$(cat $(COMPILER_OUT)/compiler/flags) -DEXACT_WORLD_BUILD=1 apple/world-build.c web/world-module.c \
	    $(IOS_WORLD_LIB) -Wl,-dead_strip -lcurl -lm -o $@

ifndef IOS_WORLD_OBJECT
IOS_WORLD_OBJECT := $(IOS_HOST)/world-table-isolated.o
# Cargo owns the game's transitive sources and shader inputs.
$(IOS_WORLD_OBJECT): $(IOS_WORLD_BUILDER) $(IOS_MANIFEST) $(IOS_SOURCE)/app.contract force
	@mkdir -p $(@D)
	$(IOS_WORLD_PATH) CARGO_BUILD_JOBS=$(or $(CARGO_BUILD_JOBS),2) $(IOS_WORLD_BUILDER) \
	    "$(IOS_SOURCE)" "$(IOS_HOST)" $(IOS_SDK) "$(IOS_WORLD_CACHE)"
endif
IOS_WORLD_INPUT := $(IOS_WORLD_OBJECT)
endif
