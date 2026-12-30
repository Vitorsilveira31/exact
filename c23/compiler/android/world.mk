# The APK builder resolves one world per app through gen-world-table (LLP 1225.001).
# The shader bundle and the library pinned to it belong to the same staging directory.
WORLD_CACHE := $(abspath $(OUT))/world-cache
WORLD_CLANG := $(NDK_BIN)/aarch64-linux-android$(WORLD_API)-clang
ANDROID_WORLD_BUN ?= $(firstword $(wildcard $(OUT)/bun-tools/node_modules/@oven/bun-*/bin/bun))

# Keep the game's existing surface module until its producer exports product.h.
# Use the hybrid builder's lock across Cargo's artifact selection and the staged copy.
define world_module
awk '/^run_locked_cdylib_build\(\) \{/{inside=1; starts++} \
     inside {print} \
     inside && /^\}$$/{inside=0; ends++} \
     END {if (starts != 1 || ends != 1 || inside) exit 1}' \
     "$$root/android/hybrid/build.sh" > "$$stage/world-module.sh"; \
play_input=; . "$$stage/world-module.sh"; \
export CARGO_TARGET_DIR="$(WORLD_CACHE)/$(WORLD_GAME)"; \
export CARGO_TARGET_AARCH64_LINUX_ANDROID_LINKER="$(WORLD_CLANG)" CC_aarch64_linux_android="$(WORLD_CLANG)"; \
export RUSTFLAGS="--cfg exact_baked_shaders $$cfgs -C link-arg=-Wl,-z,max-page-size=16384 -C link-arg=-Wl,-z,defs"; \
run_locked_cdylib_build "$$CARGO_TARGET_DIR.lock" "$$surface" "" "" \
    cargo build --offline --manifest-path "$$stage/world-table/Cargo.toml" \
    --release --target aarch64-linux-android --message-format=json-render-diagnostics \
    --config "$$root/toolchain/device/release.toml" \
    --config 'profile.release.overflow-checks=true' --config 'profile.release.panic="unwind"'
endef

ifeq ($(WORLD_C),1)
ifeq ($(filter chronobounce vector-swarm plant-life,$(WORLD_GAME)),)
$(error No native C product for $(WORLD_GAME))
endif
ifneq ($(strip $(WORLD_ARCHIVE)),)
$(error Select either WORLD_ARCHIVE or WORLD_C)
endif
WORLD_C_SOURCES := $(wildcard android/world/game/*.c surface/$(WORLD_GAME)/*.c) \
                   surface/game-math.c surface/hosted/envelope.c surface/hosted/lz.c
ifeq ($(WORLD_GAME),chronobounce)
WORLD_C_SOURCES += surface/hosted/save.c
endif
ifeq ($(WORLD_GAME),plant-life)
WORLD_C_FLAGS := -DEXACT_WORLD_PLANT_LIFE=1
WORLD_C_SOURCES += $(wildcard surface/assets/*.c surface/render-core/*.c) surface/hosted/plant-save.c
else
WORLD_C_FLAGS := $(if $(filter chronobounce,$(WORLD_GAME)),-DEXACT_WORLD_CHRONOBOUNCE=1,-DEXACT_WORLD_VECTOR_SWARM=1)
WORLD_C_SOURCES += $(wildcard surface/painter/*.c) surface/render-core/frame.c surface/render-core/render.c \
                   surface/render-core/sprites.c
endif
WORLD_C_BAKER := 1
endif

ifeq ($(WORLD_C_BAKER),1)
GAME_NAME := $(WORLD_GAME)
GAME_DIR := $(WORLD_STAGE)
GAME_SDK := android
GAME_SHADERS := $(GAME_DIR)/world-0.shaders
include surface/bake/game.mk
ifeq ($(WORLD_GAME),plant-life)
include surface/bake/assets.mk
endif

define world_bake
"$(GAME_BAKER)" --verify "$(GAME_NAME)" "$(GAME_SHADERS)" "$$root"; \
printf '%s' "$$world_game" > "$$stage/assets/world.name"; \
cp "$(GAME_SHADERS)" "$$stage/assets/$$world_game.shaders"; \
$(if $(GAME_ASSETS),cp "$(GAME_ASSETS)" "$$stage/assets/$$world_game.assets";) \
cp "$(GAME_SHADERS).meta" "$$stage/bake.meta"; \
bundle_sha=$$(sed -n 's/^bundle_sha256=//p' "$$stage/bake.meta"); \
manifest_sha=$$(sed -n 's/^manifest_sha256=//p' "$$stage/bake.meta"); \
for pin in "$$bundle_sha" "$$manifest_sha"; do \
    case "$$pin" in *[!a-f0-9]*) exit 1 ;; esac; test "$${#pin}" = 64 || exit 1; \
done
endef
WORLD_BAKE_INPUTS := $(GAME_SHADERS) $(GAME_ASSETS)
else
define world_bake
export CARGO_TARGET_DIR="$(WORLD_CACHE)" CARGO_BUILD_JOBS="$${CARGO_BUILD_JOBS:-$(ANDROID_JOBS)}"; \
$(if $(ANDROID_WORLD_BUN),export PATH="$(dir $(abspath $(ANDROID_WORLD_BUN))):$$PATH";) \
. "$$root/android/hybrid/bake-world.sh"
endef
WORLD_BAKE_INPUTS := $(ANDROID_HYBRID)/bake-world.sh
endif

# Only the C host owns JNI. The game's archive can also supply its own device.
define world_product
printf '%s\n' '{ global: JNI_OnLoad; local: *; };' > "$$stage/world.map"; \
"$(WORLD_CLANG)" -std=c23 -ffp-contract=off -O2 -fPIC -fvisibility=hidden -fdata-sections -ffunction-sections \
    -DEXACT_WORLD_NAME='"$(WORLD_GAME)"' "-DEXACT_VULKAN_BUNDLE_SHA256=\"$$bundle_sha\"" \
    "-DEXACT_VULKAN_MANIFEST_SHA256=\"$$manifest_sha\"" \
    -DEXACT_GAME_MULTI_TOUCH=$(WORLD_MULTI_TOUCH) -shared -Wl,--gc-sections,-z,max-page-size=16384,-z,defs \
    -Wl,-soname,libexact_surface.so -Wl,--version-script="$$stage/world.map" \
    $(WORLD_C_FLAGS) $(WORLD_C_SOURCES) android/world/*.c selection/vulkan-bundle.c surface/shader-keys.c \
    base/sha256.c ../engine/base.c $(if $(WORLD_ARCHIVE),"$(WORLD_ARCHIVE)") \
    -landroid -ldl -lm -llog -laaudio -lvulkan -o "$$surface"
endef

$(DIR)/libexact_surface.so: force $(WORLD_ARCHIVE) android/world.mk $(WORLD_BAKE_INPUTS)
	@set -eu; root="$(abspath ../..)"; stage="$(WORLD_STAGE)"; \
	world_game="$(WORLD_GAME)" world_crate="$(WORLD_CRATE)"; \
	case "$(WORLD_MULTI_TOUCH)" in \
		0) cfgs= ;; \
		1) cfgs="--cfg exact_game_two_contacts --cfg exact_game_multi_touch" ;; \
		*) echo "Missing world touch policy" >&2; exit 1 ;; \
	esac; \
	test -f "$$stage/world-table.meta" && test -n "$$world_crate" || exit 1; \
	test -x "$(WORLD_CLANG)" || { echo "Missing $(WORLD_CLANG)" >&2; exit 1; }; \
	mkdir -p "$(@D)" "$$stage/unstripped"; surface="$$stage/unstripped/libexact_surface.so"; \
	unset MAKEFLAGS MFLAGS; \
	$(world_bake); \
	$(if $(or $(WORLD_ARCHIVE),$(WORLD_C_SOURCES)),$(world_product),$(world_module)); \
	cp "$$surface" "$@.tmp.$$$$"; mv "$@.tmp.$$$$" "$@"
