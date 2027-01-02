# Build from c23/compiler. HOST_CC always runs on the build machine.
HOST_CC ?= cc
# Clang omits #embed inputs from line markers. Hash the preprocessed bytes.
export SCCACHE_DIRECT := false
ANDROID_GOALS := android-app android-hello android-delivery android-caltrain-lib
IOS_GOALS := ios-app ios-hello ios-caltrain-lib
PLATFORM ?= $(if $(filter $(ANDROID_GOALS),$(MAKECMDGOALS)),android,$(if $(filter $(IOS_GOALS),$(MAKECMDGOALS)),ios,compiler))
OUT ?= $(if $(filter android,$(PLATFORM)),../build/android-port,../build/ported)
DIR := $(OUT)/$(PLATFORM)
FLAGS := -std=c23 -ffp-contract=off -I$(OUT) -I../vendor/brotli/include
BASE := ../engine/base.c ../engine/number.c ../engine/real.c ../engine/unicode.c ../engine/heap.c
GENERATORS := plan/tables.c base/languages-tables.c base/zones-tables.c base/web-host-tables.c \
              base/deflate-tables-host.c base/png-write-tables-host.c base/regex-tables-host.c
PLATFORMS := catalogue selection apple macos linux windows web android delivery surface
SODIUM_PREFIX ?= ../build/delivery-sdk/$(PLATFORM)/prefix
DELIVERY_HOST := $(if $(filter ios macos,$(PLATFORM)),apple,$(PLATFORM))
DELIVERY_SOURCES := $(wildcard delivery/*.c delivery/trust/*.c delivery/$(DELIVERY_HOST)/*.c)
COMMON := $(filter-out $(GENERATORS),$(shell find $(filter-out $(addsuffix /,$(PLATFORMS)),$(wildcard */)) -type f -name '*.c'))
SOURCES := $(COMMON)
FLAGS += -DEXACT_NATIVE=1 -DEXACT_COLLECTED=1 -DCONTRACT_TS_IMPORTS=1
ifneq ($(PLATFORM),android)
FLAGS += -DEXACT_CANVAS_IMAGES=1 -DEXACT_TYPOGRAPHY=1 -DEXACT_BACKGROUND_LAYERS=1 \
         -DEXACT_HATCHES=1 -DEXACT_AUDIO=1 -DEXACT_FIELD_DECORATIONS=1 -DKERNEL_STYLE_DECORATION_STYLES=1 \
         -DEXACT_SCENE_ADMISSION=1 -DEXACT_TEXT_LANGUAGE=1
endif
ifeq ($(PLATFORM),compiler)
FLAGS += -DEXACT_IOS=1 -DCORE_ENGINE_DEVELOPMENT=1 -DCORE_ENGINE_EVENT_STREAMS=1 -DCORE_ENGINE_APP_MODULES=1 \
         -DCORE_PLAN_APP_MODULES=1 -DCORE_REGIONS_APP_MODULES=1
COMPILER_ADMISSION := $(addprefix $(DIR)/core-plan/,lib.o lib-2.o support-2.o translate.o)
$(COMPILER_ADMISSION): EXTRA_FLAGS += -DEXACT_COMPILER=1
# Draw workers and their platform endpoints are linked into the runtime.
SOURCES := $(filter-out core-engine/draw%.c,$(SOURCES))
# These verifier files are translation-unit fragments included by cli-verify.c.
# Keep independently compilable verifier modules in the wildcard; compiling a
# fragment as an object either lacks its private owner types or duplicates them.
VERIFY_FRAGMENTS := selection/verify/call_failures.c selection/verify/call_ordering.c \
                    selection/verify/facts.c selection/verify/failure_replay.c \
                    selection/verify/lib.c selection/verify/replay.c \
                    selection/verify/replay_observe.c \
                    selection/verify/verify_collection.c \
                    selection/verify/requests.c selection/verify/results.c \
                    selection/verify/scene_checks.c selection/verify/served.c \
                    selection/verify/walk.c selection/verify/walk_actions.c \
                    selection/verify/walk_drive.c selection/verify/walk.inc \
                    selection/verify/world.c selection/verify/key.c \
                    selection/verify/properties.c
SOURCES += $(filter-out $(VERIFY_FRAGMENTS),$(wildcard selection/*.c selection/verify/*.c \
           selection/verify/api/*.c)) \
           $(wildcard web/*.c ../vendor/brotli/common/*.c ../vendor/brotli/enc/*.c)
SOURCES += core-engine/verify-engine-image-nodes.c
SOURCES += apple/inset-readers.c surface/shader-keys.c surface/assets/bundle.c surface/assets/model.c
SOURCES += $(wildcard macos/*.c)
ifeq ($(shell uname -s),Darwin)
LDLIBS += -framework ImageIO -framework CoreGraphics -framework CoreFoundation -framework JavaScriptCore -lobjc -lcompression
endif
APK_DELIVERY := delivery/manifest.c delivery/record.c delivery/delivery.c delivery/evolution.c $(wildcard delivery/trust/*.c)
SOURCES += $(APK_DELIVERY)
$(addprefix $(DIR)/,$(APK_DELIVERY:.c=.o)): EXTRA_FLAGS += -DEXACT_DELIVERY=1
ifeq ($(MACOS_STAGE),1)
$(DIR)/main.o: CPPFLAGS += -DEXACT_MACOS_STAGE=1
endif
else ifeq ($(PLATFORM),macos)
FLAGS += -DEXACT_MACOS=1 -DEXACT_HOST_APPKIT=1
SOURCES += $(shell find apple macos -name '*.c' ! -path 'apple/world/*' ! -name 'metal-bake*.c')
else ifeq ($(PLATFORM),ios)
IOS_SDK ?= iphonesimulator
IOS_TARGET ?= arm64-apple-ios17.0-simulator
FLAGS += -DEXACT_IOS=1 -isysroot $(shell xcrun --sdk $(IOS_SDK) --show-sdk-path) -target $(IOS_TARGET)
SOURCES := $(filter-out driver/% lower/% modules/packages-maps-schema.c base/requests.c,$(SOURCES))
SOURCES += $(shell find apple -name '*.c' ! -name 'mac-*' ! -path 'apple/mac-calls/*' ! -path 'apple/world/*' ! -name 'metal-bake*.c')
IOS_SURFACE := $(if $(strip $(IOS_WORLD_OBJECT)),,$(filter surface-meter surface-terminal,$(or $(IOS_PROFILE),$(APP))))
IOS_GAME := $(if $(strip $(IOS_WORLD_OBJECT)),,$(filter chronobounce vector-swarm plant-life,$(or $(IOS_PROFILE),$(APP))))
ifneq ($(IOS_SURFACE)$(IOS_GAME),)
SOURCES += $(wildcard apple/world/*.c)
ifneq ($(IOS_GAME),)
SOURCES += $(wildcard apple/world/game/*.c surface/$(IOS_GAME)/*.c) \
           surface/game-math.c surface/shader-keys.c surface/hosted/envelope.c surface/hosted/lz.c
ifeq ($(IOS_GAME),plant-life)
SOURCES += $(wildcard surface/assets/*.c surface/render-core/*.c) surface/hosted/plant-save.c
else
SOURCES += $(wildcard surface/painter/*.c) surface/render-core/frame.c surface/render-core/render.c \
           surface/render-core/sprites.c
endif
ifeq ($(IOS_GAME),chronobounce)
SOURCES += surface/hosted/save.c
endif
endif
ifeq ($(IOS_SURFACE),surface-terminal)
SOURCES += surface/source.c surface/grid.c surface/terminal.c surface/atlas.c
endif
endif
ifeq ($(EXACT_DELIVERY),1)
SOURCES += $(DELIVERY_SOURCES)
FLAGS += -DEXACT_DELIVERY=1 -I$(SODIUM_PREFIX)/include
endif
else ifeq ($(PLATFORM),android)
DIR := $(OUT)/android-canvas
ifneq ($(filter android-delivery,$(MAKECMDGOALS)),)
EXACT_DELIVERY ?= 1
endif
ANDROID_SDK ?= $(or $(ANDROID_HOME),$(ANDROID_SDK_ROOT),$(HOME)/$(if $(filter Darwin,$(shell uname -s)),Library/Android/sdk,Android/Sdk))
ANDROID_NDK ?= $(or $(ANDROID_NDK_HOME),$(lastword $(sort $(wildcard $(ANDROID_SDK)/ndk/*))))
NDK_BIN ?= $(ANDROID_NDK)/toolchains/llvm/prebuilt/$(if $(filter Darwin,$(shell uname -s)),darwin,linux)-x86_64/bin
CC := $(NDK_BIN)/aarch64-linux-android29-clang
AR := $(NDK_BIN)/llvm-ar
FLAGS += -DEXACT_ANDROID=1 -DEXACT_CANVAS_IMAGES=1 -DEXACT_TYPOGRAPHY=1 \
         -DEXACT_SCENE_ADMISSION=1 -DEXACT_TEXT_LANGUAGE=1 \
         -fPIC -ffunction-sections -fdata-sections -fvisibility=hidden
override CPPFLAGS += -DEXACT_ANDROID_CANVAS=1 -DKERNEL_STYLE_DECORATION_STYLES=1
SOURCES := $(filter-out driver/% lower/% modules/packages-maps-schema.c base/requests.c,$(SOURCES))
SOURCES += $(wildcard android/*.c)
ifeq ($(EXACT_DELIVERY),1)
SOURCES += $(DELIVERY_SOURCES)
FLAGS += -DEXACT_DELIVERY=1 -I$(SODIUM_PREFIX)/include
ifeq ($(filter -DEXACT_ANDROID_DELIVERY=%,$(CPPFLAGS)),)
FLAGS += -DEXACT_ANDROID_DELIVERY=1
endif
endif
else ifeq ($(PLATFORM),linux)
FLAGS += -DEXACT_LINUX=1
SOURCES += $(filter-out linux/main.c,$(wildcard linux/*.c))
else ifeq ($(PLATFORM),windows)
FLAGS += -DEXACT_WINDOWS=1 -D_USE_MATH_DEFINES -ffunction-sections -fdata-sections
$(DIR)/driver/%.o: CPPFLAGS += -include filesystem/directory.h
SOURCES += $(filter-out linux/main.c,$(wildcard linux/*.c)) $(filter-out windows/main.c,$(wildcard windows/*.c))
else ifeq ($(PLATFORM),web)
SOURCES += $(wildcard web/*.c)
else
$(error Unknown PLATFORM $(PLATFORM))
endif
OBJECTS := $(patsubst %.c,$(DIR)/%.o,$(subst ../,,$(SOURCES) $(BASE)))
LIB := $(DIR)/libexact.a

ifeq ($(shell uname -s),Darwin)
GC := -Wl,-dead_strip
else
GC := -Wl,--gc-sections
FLAGS += -ffunction-sections -fdata-sections
endif
.PHONY: all
all: $(LIB)
ifeq ($(PLATFORM),compiler)
all: $(DIR)/exact-c
include web/reader.mk web/motion.mk web/surface.mk
# Keep the revision out of the shared flags so a commit only invalidates its readers.
SOURCE_REVISION := $(shell git -C ../.. rev-parse --verify HEAD 2>/dev/null)
REVISION_OBJECTS := $(addprefix $(DIR)/,selection/cli-feedback.o selection/cli-why.o web/receipt.o)
$(REVISION_OBJECTS): $(DIR)/source-revision
ifneq ($(SOURCE_REVISION),)
$(REVISION_OBJECTS): EXTRA_FLAGS += -DEXACT_SOURCE_REVISION="\"$(SOURCE_REVISION)\""
endif
$(DIR)/source-revision: force
	@mkdir -p $(@D)
	@printf '%s\n' '$(SOURCE_REVISION)' > $@.new
	@cmp -s $@.new $@ && rm $@.new || mv $@.new $@

$(DIR)/exact-c: $(DIR)/main.o $(LIB)
	@set -e; binary="$@.tmp.$$$$"; \
	    $(CC) $(LDFLAGS) $^ $(GC) $(LDLIBS) -lcurl -lm -o "$$binary"; \
	    mv "$$binary" $@

.PHONY: verify-mutations
verify-mutations:
	@test -n "$(OVERLAY)" -a -f "$(OVERLAY)/mutation.h"
	@test -f "$(DIR)/main.o" -a -f "$(LIB)"
	$(CC) $(FLAGS) $(CPPFLAGS) $(CFLAGS) -c "$(OVERLAY)/selection/cli-verify.c" -o "$(OVERLAY)/cli-verify.o"
	$(CC) $(FLAGS) $(CPPFLAGS) $(CFLAGS) -c "$(OVERLAY)/selection/verify/urls-check.c" -o "$(OVERLAY)/urls-check.o"
	$(CC) $(LDFLAGS) $(DIR)/main.o "$(OVERLAY)/cli-verify.o" "$(OVERLAY)/urls-check.o" \
	    $(LIB) $(GC) $(LDLIBS) -lcurl -lm -o "$(OVERLAY)/exact-c"
else ifeq ($(PLATFORM),android)
ANDROID_JNI := $(filter $(DIR)/android/hybrid%.o,$(OBJECTS))
ifneq ($(ANDROID_GESTURES),1)
ANDROID_JNI := $(filter-out $(DIR)/android/hybrid-gestures%.o,$(ANDROID_JNI))
endif
all: $(DIR)/libexact_android.so
$(DIR)/jni-inputs: force
	@mkdir -p $(@D)
	@echo '$(ANDROID_JNI) $(LDFLAGS)' > $@.new
	@cmp -s $@.new $@ || mv $@.new $@
$(DIR)/libexact_android.so: $(ANDROID_JNI) $(LIB) $(DIR)/jni-inputs
	$(CC) -shared $(LDFLAGS) -Wl,--gc-sections,--no-undefined,-z,max-page-size=16384 \
	    -Wl,-soname,libexact_android.so $(ANDROID_JNI) $(LIB) -lm \
	    $(if $(filter -DEXACT_SOUNDS=1,$(CPPFLAGS)),-llog) -o $@
else ifeq ($(PLATFORM),linux)
all: $(DIR)/exact-linux
$(DIR)/exact-linux: $(DIR)/linux/main.o $(LIB)
	$(CC) $(LDFLAGS) $^ $(GC) -lm -lpthread -o $@
else ifeq ($(PLATFORM),windows)
all: $(DIR)/exact-windows.exe
$(DIR)/exact-windows.exe: $(DIR)/windows/main.o $(LIB)
	$(CC) $(LDFLAGS) $^ -municode -Wl,--gc-sections -luser32 -lgdi32 -lole32 -lntdll -lbcrypt -lws2_32 -o $@
endif

$(OUT)/tables: plan/tables.c
	@mkdir -p $(@D)
	$(HOST_CC) -std=c23 $< -o $@

$(OUT)/plan-tables.h: $(OUT)/tables ../../plan/tables/format.json ../../plan/tables/collection.json
	$^ > $@.tmp && mv $@.tmp $@

$(DIR)/scene/exgl-magic.o: $(OUT)/exgl-magic.inc
$(DIR)/selection/ios-bridge.o: ../../scene/tables/exgl.json
# Native parsers accept the motion crate's swipe options. The freestanding
# browser engine receives the distance and events from its page.
SWIPE_PARSERS := $(addprefix $(DIR)/motion/gesture/,dsl.o dsl-2.o)
$(SWIPE_PARSERS): Makefile
$(SWIPE_PARSERS): EXTRA_FLAGS += -DMOTION_PERCENT_KNEE=1 -DMOTION_CANCEL_PRESS=1 -DMOTION_SWIPE_HAPTIC=1

$(OUT)/exgl-magic.inc: ../../scene/tables/exgl.json
	@mkdir -p $(@D)
	@sed -n 's/.*"magic_bytes": *\[\([0-9, ]*\)\].*/\1/p' $< > $@.tmp && test -s $@.tmp && mv $@.tmp $@

$(OUT)/glyphs.h: linux/glyphs.awk ../../host/linux/fonts/born2bsportyv2-16.bdf
	@mkdir -p $(@D)
	awk -f $^ > $@.tmp && mv $@.tmp $@

# NDK Clang 19 predates C23 #embed. Use the same packed data for both compilers.
ifeq ($(PLATFORM),android)
$(DIR)/base/zones.o: $(OUT)/zones.inc
$(DIR)/base/web-host.o: $(OUT)/web-host-data.inc
$(OUT)/%.inc: base/%.bin
	@mkdir -p $(@D)
	od -An -v -tu1 $< | awk '{for (i=1; i<=NF; i++) printf "%s,", $$i; print ""}' > $@.tmp && mv $@.tmp $@
endif
$(DIR)/linux/font.o: $(OUT)/glyphs.h
$(DIR)/flags: force
	@mkdir -p $(@D)
	@echo '$(CC) $(FLAGS) $(CPPFLAGS) $(CFLAGS)' > $@.new
	@cmp -s $@.new $@ || mv $@.new $@
.PHONY: force
$(OBJECTS) $(DIR)/main.o $(DIR)/linux/main.o $(DIR)/windows/main.o: $(OUT)/plan-tables.h $(DIR)/flags
vpath engine/%.c ..
vpath vendor/%.c ..
$(DIR)/%.o: %.c
	@mkdir -p $(@D)
	$(CC_LAUNCHER) $(CC) $(FLAGS) $(CPPFLAGS) $(CFLAGS) $(EXTRA_FLAGS) -MMD -MP -c $< -o $@

$(LIB): $(OBJECTS) Makefile
	@set -e; archive="$@.tmp.$$$$"; \
	    $(AR) rcs "$$archive" $(OBJECTS); \
	    mv "$$archive" $@

-include $(OBJECTS:.o=.d) $(DIR)/main.d $(DIR)/linux/main.d $(DIR)/windows/main.d

ifneq ($(filter ios android,$(PLATFORM)),)
include mobile.mk
endif
