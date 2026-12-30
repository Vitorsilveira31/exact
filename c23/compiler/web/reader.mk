# The page and the compiler use the same Markdown parser and layout.
WASMCC ?= clang
READER_FLAGS := --target=wasm32 -std=c23 -ffp-contract=off -Oz -nostdlib -ffreestanding -Iweb/reader
READER_SOURCES := web/reader/parse.c web/reader-layout.c \
                  $(wildcard markdown/atoms*.c markdown/inline*.c markdown/offsets*.c \
                             markdown/pieces*.c markdown/style*.c) \
                  markdown/block.c markdown/block-2.c markdown/lib.c markdown/reference.c \
                  markdown/segment.c markdown/support.c markdown/wire.c base/memory.c base/text.c base/format.c \
                  base/collections.c base/support.c engine/base.c engine/number.c engine/real.c engine/unicode.c
READER_OBJECTS := $(patsubst %.c,$(DIR)/reader/%.o,$(READER_SOURCES))

$(DIR)/reader/%.o: %.c web/reader.mk
	@mkdir -p $(@D)
	$(WASMCC) $(READER_FLAGS) -MMD -MP -c $< -o $@

# The linker retains the browser entry points selected by the page.
EDITOR_SOURCES := web/reader/edit.c web/reader/tokens.c markdown/edit.c markdown/edit-2.c \
                  markdown/edit-3.c markdown/selection.c markdown/block-move.c
EDITOR_OBJECTS := $(patsubst %.c,$(DIR)/reader/%.o,$(EDITOR_SOURCES))
PLAIN_OBJECT := $(DIR)/reader/web/reader/plain.o

$(PLAIN_OBJECT): web/reader/tokens.c web/reader.mk
	@mkdir -p $(@D)
	$(WASMCC) $(READER_FLAGS) -DEXACT_PLAIN_TOKENS -MMD -MP -c $< -o $@

$(DIR)/reader.wasm: $(READER_OBJECTS)
$(DIR)/editor-plain.wasm: $(READER_OBJECTS) $(PLAIN_OBJECT)
$(DIR)/editor.wasm $(DIR)/editor-field.wasm $(DIR)/editor-atoms.wasm $(DIR)/editor-moves.wasm: $(READER_OBJECTS) $(EDITOR_OBJECTS)

$(DIR)/reader.wasm: READER_EXPORTS = -Wl,--export=parse,--export=size
$(DIR)/editor-plain.wasm $(DIR)/editor-atoms.wasm: READER_EXPORTS = -Wl,--export=tokens
$(DIR)/editor-moves.wasm: READER_EXPORTS = -Wl,--export=move_block
$(DIR)/editor.wasm: READER_EXPORTS = -Wl,--export=parse,--export=size,--export=tables,--export=tokens,--export=move_block

EDITOR_MODULES := $(addprefix $(DIR)/,editor.wasm editor-plain.wasm editor-field.wasm editor-atoms.wasm editor-moves.wasm)
$(DIR)/reader.wasm $(EDITOR_MODULES):
	$(WASMCC) $(READER_FLAGS) -Wl,--no-entry,--strip-all,-z,stack-size=1048576 $(READER_EXPORTS) $^ -o $@

$(DIR)/web/live-reader.o: $(DIR)/reader.wasm
$(DIR)/web/live-reader.o: EXTRA_FLAGS += -DEXACT_READER_WASM='"$(abspath $(DIR)/reader.wasm)"'

$(DIR)/web/editor.o: $(EDITOR_MODULES)
$(DIR)/web/editor.o: EXTRA_FLAGS += -DEXACT_EDITOR_WASM='"$(abspath $(DIR)/editor.wasm)"' \
                                   -DEXACT_EDITOR_PLAIN_WASM='"$(abspath $(DIR)/editor-plain.wasm)"' \
                                   -DEXACT_EDITOR_FIELD_WASM='"$(abspath $(DIR)/editor-field.wasm)"' \
                                   -DEXACT_EDITOR_ATOMS_WASM='"$(abspath $(DIR)/editor-atoms.wasm)"' \
                                   -DEXACT_EDITOR_MOVES_WASM='"$(abspath $(DIR)/editor-moves.wasm)"'
-include $(READER_OBJECTS:.o=.d) $(EDITOR_OBJECTS:.o=.d) $(PLAIN_OBJECT:.o=.d)
