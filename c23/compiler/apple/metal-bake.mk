# gpu/bake/src/compiler.rs. Each stage must be the sole function in its Metal library.
IOS_BUILD_FILES += apple/metal-bake.mk
IOS_METAL_BAKE := $(IOS_HOST)/metal-bake
IOS_METAL_DIR := $(IOS_HOST)/metal/$(IOS_SDK)
ifeq ($(IOS_PROFILE),surface-meter)
IOS_METAL_SOURCE := apple/world/bar.metal
IOS_METAL_WGSL := $(IOS_SOURCE)/src/bar.wgsl
IOS_METAL_ENTRIES := 0 1
else ifeq ($(IOS_PROFILE),surface-terminal)
IOS_METAL_SOURCE := apple/world/cells.metal
IOS_METAL_WGSL := ../../gpu/cells/src/cells.wgsl
IOS_METAL_ENTRIES := 0 1 2 3
else
$(error No native Metal surface for $(IOS_PROFILE))
endif
ifeq ($(IOS_SDK),iphonesimulator)
IOS_METAL_MIN := -mios-simulator-version-min=16.0
else ifeq ($(IOS_SDK),iphoneos)
IOS_METAL_MIN := -mios-version-min=16.0
else
$(error The surface Metal bake needs the iphoneos or iphonesimulator SDK)
endif
IOS_METAL_LIBS := $(addprefix $(IOS_METAL_DIR)/entry,$(addsuffix .metallib,$(IOS_METAL_ENTRIES)))

$(IOS_METAL_BAKE): apple/metal-bake.c apple/world/metal-manifest.h apple/metal-bake.mk
	@mkdir -p "$(@D)"
	$(HOST_CC) -std=c23 -DEXACT_METAL_BAKE=1 "$<" -o "$@"

# Recompile when the selected Xcode toolchain changes, including in-place Metal updates.
$(IOS_METAL_DIR)/compiler: force
	@mkdir -p "$(@D)"
	@set -e; version=$$(xcrun --sdk $(IOS_SDK) metal --version); \
	    printf '%s\n' "$$version" > "$@.tmp"; \
	    if ! cmp -s "$@.tmp" "$@"; then mv "$@.tmp" "$@"; else rm -f "$@.tmp"; fi

$(IOS_METAL_DIR)/entry%.metallib: $(IOS_METAL_SOURCE) $(IOS_METAL_DIR)/compiler apple/metal-bake.mk
	xcrun --sdk $(IOS_SDK) metal -std=ios-metal2.4 $(IOS_METAL_MIN) -fpreserve-invariance \
	    -fmodules-cache-path="$(abspath $(IOS_METAL_DIR))/cache" -DEXACT_ENTRY=$* -c "$<" -o "$(@:.metallib=.air)"
	xcrun --sdk $(IOS_SDK) metallib "$(@:.metallib=.air)" -o "$@"

# The public path is shared between device and simulator builds. Always select the current SDK's libraries.
$(IOS_HOST)/surface-0.shaders: $(IOS_METAL_BAKE) $(IOS_METAL_WGSL) $(IOS_METAL_LIBS) force
	"$(IOS_METAL_BAKE)" $(IOS_PROFILE) $(IOS_SDK) "$$(head -n 1 "$(IOS_METAL_DIR)/compiler")" \
	    "$(IOS_METAL_WGSL)" "$@" $(IOS_METAL_LIBS)
