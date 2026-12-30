COMPILER_OUT ?= ../build/ported
include core-engine/data/events.mk
ifndef EXACT_C
EXACT_C := $(COMPILER_OUT)/compiler/exact-c
$(EXACT_C): force
	$(MAKE) PLATFORM=compiler OUT=$(COMPILER_OUT) CC="$(HOST_CC)" AR=ar all
endif

# Both hosts read scene records generated from the same tables as the engine.
SCENE_DIR := $(OUT)/$(PLATFORM)-scene
SCENE_TOOL ?= $(OUT)/scene-tool
SCENE_INPUTS := ../../scene/tables/scene.json ../../kernel/tables/schema.json
SCENE_SOURCES := $(wildcard catalogue/*.c) base/file.c base/path.c base/memory.c base/format.c \
                 base/json.c base/collections.c base/text.c ../engine/base.c ../engine/number.c ../engine/heap.c

$(OUT)/scene-tool: $(SCENE_SOURCES) catalogue/catalogue.h $(wildcard base/*.h ../engine/*.h) mobile.mk
	@mkdir -p $(@D)
	@set -e; binary="$@.tmp.$$$$"; \
	    $(HOST_CC) -std=c23 -DEXACT_NATIVE=1 -ffp-contract=off -ffunction-sections -fdata-sections \
	        $(SCENE_SOURCES) $(GC) -lm -o "$$binary"; \
	    mv "$$binary" $@

SCENE_ENV := CARGO_CFG_TARGET_OS=$(PLATFORM) CARGO_CFG_EXACT_NATIVE=1 CARGO_CFG_EXACT_SCENE_ADMISSION=1 \
             CARGO_CFG_EXACT_CANVAS_IMAGES=1 CARGO_CFG_EXACT_TYPOGRAPHY=1 CARGO_CFG_EXACT_TEXT_LANGUAGE=1
ifeq ($(PLATFORM),ios)
SCENE_ENV += CARGO_CFG_EXACT_BACKGROUND_LAYERS=1 CARGO_CFG_EXACT_HATCHES=1 CARGO_CFG_EXACT_AUDIO=1 \
             CARGO_CFG_EXACT_FIELD_DECORATIONS=1
SCENE_FILES := Scene-images-admission.h Scene-images-admission.swift
include apple/hello.mk
include apple/observation.mk
else
SCENE_ENV += CARGO_CFG_EXACT_ANDROID_CANVAS=1
SCENE_FILES := SceneGenerated.kt config.h
include android/hello.mk

ANDROID_SCHEMA_USERS := $(DIR)/android/jni.o $(DIR)/scene/snapshot.o $(DIR)/scene/producer.o
$(ANDROID_SCHEMA_USERS): $(SCENE_DIR)/config.h
$(ANDROID_SCHEMA_USERS): EXTRA_FLAGS := -include $(SCENE_DIR)/config.h
endif

SCENE_OUTPUTS := $(addprefix $(SCENE_DIR)/,$(SCENE_FILES))
ifneq ($(words $(wildcard $(SCENE_OUTPUTS))),$(words $(SCENE_OUTPUTS)))
$(SCENE_DIR)/generated: force
endif
$(SCENE_DIR)/generated: $(SCENE_INPUTS) mobile.mk $(SCENE_TOOL)
	@mkdir -p $(@D)
	@cd ../../scene && OUT_DIR="$(abspath $(@D))" $(SCENE_ENV) "$(abspath $(SCENE_TOOL))"
	@touch $@

$(SCENE_OUTPUTS): $(SCENE_DIR)/generated
	@test -s $@

$(OUT)/hello-$(PLATFORM).plan: ../../apps/hello/app.contract ../../apps/hello/app.json $(EXACT_C)
	@mkdir -p $(@D)
	$(EXACT_C) plan $(PLATFORM) $< $@
