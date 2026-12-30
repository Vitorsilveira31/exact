# gpu/metal/build.rs. The indirect argument clamp is shared by all indexed indirect passes.
IOS_BUILD_FILES += apple/world/game/clamp.mk
ifeq ($(IOS_SDK),iphonesimulator)
IOS_METAL_MIN := -mios-simulator-version-min=16.0
else ifeq ($(IOS_SDK),iphoneos)
IOS_METAL_MIN := -mios-version-min=16.0
else
$(error The Metal indirect argument clamp needs the iphoneos or iphonesimulator SDK)
endif

IOS_CLAMP_DIR := $(IOS_HOST)/metal/$(IOS_SDK)/clamp
IOS_CLAMP_LIB := $(IOS_CLAMP_DIR)/clamp_indirect.metallib

$(IOS_CLAMP_DIR)/compiler: force
	@mkdir -p "$(@D)"
	@set -e; version=$$(xcrun --sdk $(IOS_SDK) metal --version); \
	    printf '%s\n' "$$version" > "$@.tmp"; \
	    if ! cmp -s "$@.tmp" "$@"; then mv "$@.tmp" "$@"; else rm -f "$@.tmp"; fi

$(IOS_CLAMP_LIB): ../../gpu/metal/shim/clamp_indirect.metal $(IOS_CLAMP_DIR)/compiler apple/world/game/clamp.mk
	xcrun --sdk $(IOS_SDK) metal -std=ios-metal2.4 $(IOS_METAL_MIN) \
	    -fmodules-cache-path="$(abspath $(IOS_CLAMP_DIR))/cache" -c "$<" -o "$(@:.metallib=.air)"
	xcrun --sdk $(IOS_SDK) metallib "$(@:.metallib=.air)" -o "$@"

$(DIR)/apple/world/game/render.o: $(IOS_CLAMP_LIB)
$(DIR)/apple/world/game/render.o: EXTRA_FLAGS += -DEXACT_WORLD_CLAMP='"$(abspath $(IOS_CLAMP_LIB))"'
