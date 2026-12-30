# One freestanding instance owns the motion engine of one document.
WASMCC ?= clang
MOTION_FLAGS := --target=wasm32 -std=c23 -ffp-contract=off -Oz -nostdlib -ffreestanding \
                -Iweb/motion -DEXACT_COLLECTED=1
MOTION_SOURCES := $(wildcard web/motion/*.c motion/*.c motion/*/*.c motion/*/*/*.c \
                             color/*.c num/*.c svg/*.c) \
                  base/memory.c base/text.c base/format.c base/collections.c base/support.c \
                  engine/base.c engine/heap.c engine/number.c engine/real.c engine/unicode.c
MOTION_OBJECTS := $(patsubst %.c,$(DIR)/wasm-motion/%.o,$(MOTION_SOURCES))
MOTION_TAP_OBJECTS := $(filter-out $(DIR)/wasm-motion/web/motion/abi.o,$(MOTION_OBJECTS)) \
                       $(DIR)/wasm-motion/tap-abi.o

$(DIR)/wasm-motion/%.o: %.c web/motion.mk
	@mkdir -p $(@D)
	$(WASMCC) $(MOTION_FLAGS) -MMD -MP -c $< -o $@

$(DIR)/wasm-motion/tap-abi.o: web/motion/abi.c web/motion.mk
	@mkdir -p $(@D)
	$(WASMCC) $(MOTION_FLAGS) -DEXACT_MOTION_TAP=1 -MMD -MP -c $< -o $@

$(DIR)/motion.wasm: $(MOTION_OBJECTS)
$(DIR)/motion-tap.wasm: $(MOTION_TAP_OBJECTS)
$(DIR)/motion.wasm $(DIR)/motion-tap.wasm:
	$(WASMCC) $(MOTION_FLAGS) -Wl,--no-entry,--strip-all,-z,stack-size=1048576 $^ -o $@

$(DIR)/web/gestures.o: $(DIR)/motion.wasm $(DIR)/motion-tap.wasm
$(DIR)/web/gestures.o: EXTRA_FLAGS += -DEXACT_MOTION_WASM='"$(abspath $(DIR)/motion.wasm)"' \
                                      -DEXACT_MOTION_TAP_WASM='"$(abspath $(DIR)/motion-tap.wasm)"'
-include $(MOTION_OBJECTS:.o=.d) $(DIR)/wasm-motion/tap-abi.d
