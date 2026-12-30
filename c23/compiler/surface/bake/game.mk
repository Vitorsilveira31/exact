# Keep stage paths in the declaration order used by game.c.
GAME_BAKER := $(GAME_DIR)/game-baker
GAME_SHADERS := $(GAME_DIR)/world-0.shaders
GAME_STAGES := backdrop-0 backdrop-1 painter-0 painter-1 glyph-0 glyph-1 glyph-2 blur-0 blur-1 blur-2 blur-3
GAME_INPUTS := ../../gpu/painter/src/shaders.rs ../../gpu/painter/src/glyph.wgsl ../../gpu/painter/src/blur.wgsl
ifeq ($(GAME_NAME),vector-swarm)
GAME_STAGES += cull-0 mesh-0 mesh-1
GAME_INPUTS += ../../game/fixtures/vector-swarm/src/cull_swarm.wgsl ../../game/fixtures/vector-swarm/src/swarm_mesh.wgsl
else ifeq ($(GAME_NAME),plant-life)
GAME_STAGES := particles-0 particles-1 ambient-cull-0 ambient-mote-0 ambient-mote-1 \
               $(addprefix post-,0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17) \
               $(addprefix lit-,0 1 2 3 4 5 6 7 8 9 10 11 12 13)
GAME_INPUTS := $(wildcard ../../game/3d/src/*.wgsl ../../game/post/src/*.wgsl) \
               ../../game/post/src/builtins.rs ../../game/fixtures/plant-life/src/cull_ambient.wgsl \
               ../../game/fixtures/plant-life/src/ambient_mote.wgsl
else ifneq ($(GAME_NAME),chronobounce)
$(error Unsupported game shader profile $(GAME_NAME))
endif
GAME_BAKE_SOURCES := surface/bake/game.c surface/bake/writer.c surface/bake/backdrop.c base/sha256.c \
                     ../engine/base.c surface/shader-keys.c
GAME_BAKE_HEADERS := surface/bake/game.h surface/bake/plant.h surface/shader-keys.h surface/shader-reader.h
GAME_STAGE_DIR := $(GAME_DIR)/stages/$(GAME_SDK)
GAME_HEADERS := surface/render-core/sprite-shader.h surface/bake/game.mk
ifeq ($(GAME_NAME),plant-life)
GAME_HEADERS += $(wildcard surface/render-core/*-shader.h) surface/render-core/post-ao.h
GAME_BAKE_SOURCES += surface/bake/plant-sources.c surface/bake/plant-wgsl.c
GAME_BAKE_HEADERS += surface/plant-life/shader-words.h
GAME_BAKE_FLAGS := -DEXACT_BAKE_PLANT=1
endif

ifeq ($(GAME_SDK),android)
GAME_GLSLC ?= $(ANDROID_NDK)/shader-tools/$(if $(filter Darwin,$(shell uname -s)),darwin,linux)-x86_64/glslc
EXACT_SPIRV_VAL ?= $(abspath ../build/android-port/spirv/build/tools/spirv-val)
export EXACT_SPIRV_VAL
GAME_BAKE_SOURCES += surface/bake/vulkan.c surface/bake/verify.c selection/vulkan-bundle.c
GAME_BAKE_HEADERS += selection/vulkan-bundle.h
GAME_BAKE_FLAGS += -DEXACT_BAKE_VULKAN=1
GAME_BAKE_ARG := $(GAME_SHADERS).meta
GAME_SUFFIX := spv
GAME_SOURCE := android/world/game
GAME_TYPE := glsl
GAME_TOOL := "$(GAME_GLSLC)" --version
# Preserve the unused fragment input required by the sprite stage interface.
GAME_PORTS := backdrop-1 lit-3 lit-10 lit-11 post-10 post-13 post-14 post-16
$(addprefix $(GAME_STAGE_DIR)/,$(addsuffix .spv,$(GAME_PORTS))): GAME_OPT := -O0
GAME_VERTICES := backdrop-0 painter-0 glyph-0 blur-0 mesh-0 lit-0 lit-4 lit-12 lit-13 \
                 particles-0 ambient-mote-0 post-0 post-12
GAME_STAGE = $(if $(filter cull-0 ambient-cull-0,$*),compute,$(if $(filter $(GAME_VERTICES),$*),vertex,fragment))
GAME_OPT := -O
define compile_game_shader
"$(GAME_GLSLC)" --target-env=vulkan1.1 $(GAME_OPT) -Werror -fshader-stage=$(GAME_STAGE) \
    -DEXACT_ENTRY=$(lastword $(subst -, ,$*)) "$(filter %.$(GAME_TYPE),$^)" -o "$@"
endef
else
GAME_BAKE_SOURCES += surface/bake/metal.c apple/world/game/bundle.c
GAME_BAKE_HEADERS += apple/world/game/bundle.h apple/world/metal-manifest.h
GAME_BAKE_FLAGS += -DEXACT_WORLD_$(shell echo $(GAME_NAME) | tr 'a-z-' 'A-Z_')=1
ifeq ($(GAME_NAME),plant-life)
GAME_STAGES += lit36-0 lit28-4 lit36-4
endif
GAME_BAKE_ARG = $$(head -n 1 "$(GAME_STAGE_DIR)/compiler")
GAME_SUFFIX := metallib
GAME_SOURCE := apple/world/game
GAME_TYPE := metal
GAME_HEADERS += apple/world/game/quad.h
GAME_TOOL := xcrun --sdk $(GAME_SDK) metal --version
GAME_MIN := $(if $(filter iphonesimulator,$(GAME_SDK)),-mios-simulator-version-min=16.0,-mios-version-min=16.0)
define compile_game_shader
xcrun --sdk $(GAME_SDK) metal -std=ios-metal2.4 $(GAME_MIN) -fpreserve-invariance -Werror \
    -fmodules-cache-path="$(abspath $(GAME_STAGE_DIR))/cache" -DEXACT_ENTRY=$(lastword $(subst -, ,$*)) $(GAME_STRIDE) \
    -c "$(filter %.$(GAME_TYPE),$^)" -o "$(@:.metallib=.air)"
xcrun --sdk $(GAME_SDK) metallib "$(@:.metallib=.air)" -o "$@"
endef
endif

GAME_LIBS := $(addprefix $(GAME_STAGE_DIR)/,$(addsuffix .$(GAME_SUFFIX),$(GAME_STAGES)))
$(GAME_BAKER): $(GAME_BAKE_SOURCES) $(GAME_BAKE_HEADERS) surface/bake/game.mk
	@mkdir -p "$(@D)"
	$(HOST_CC) -std=c23 $(GAME_BAKE_FLAGS) $(GAME_BAKE_SOURCES) $(GC) -o "$@"

$(GAME_STAGE_DIR)/compiler: force
	@mkdir -p "$(@D)"
	@set -e; version=$$($(GAME_TOOL)); printf '%s\n' "$$version" > "$@.tmp"; \
	    if ! cmp -s "$@.tmp" "$@"; then mv "$@.tmp" "$@"; else rm -f "$@.tmp"; fi

# The same vertex function can consume different layouts. Metal pulls from the
# matching stride while Vulkan obtains it from the pipeline's vertex declaration.
$(GAME_STAGE_DIR)/lit36-0.metallib $(GAME_STAGE_DIR)/lit36-4.metallib: GAME_STRIDE := -DEXACT_STRIDE=36
$(GAME_STAGE_DIR)/lit28-4.metallib: GAME_STRIDE := -DEXACT_STRIDE=28
game_source = $(if $(filter lit28-% lit36-%,$1),lit,$(patsubst %-$(lastword $(subst -, ,$1)),%,$1))
$(foreach name,$(GAME_STAGES),$(eval $(GAME_STAGE_DIR)/$(name).$(GAME_SUFFIX): $(GAME_SOURCE)/$(call game_source,$(name)).$(GAME_TYPE)))
$(GAME_LIBS): $(GAME_STAGE_DIR)/%.$(GAME_SUFFIX): $(GAME_HEADERS) $(GAME_STAGE_DIR)/compiler
	$(compile_game_shader)

$(GAME_SHADERS): $(GAME_BAKER) $(GAME_LIBS) $(GAME_INPUTS) force
	"$(GAME_BAKER)" "$(GAME_SDK)" "$(GAME_NAME)" "$@" "$(abspath ../..)" "$(GAME_BAKE_ARG)" $(GAME_LIBS)
