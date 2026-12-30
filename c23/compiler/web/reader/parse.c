// A page owns one WebAssembly instance. Each parse borrows a fresh arena until
// the page copies the rendered bytes and calls release.
#include "input.h"

// The live reader API parses the last prepared input. No caller keeps its
// reply across another call, even when decoding a table one cell at a time.
static struct input *pending;

__attribute__((export_name("prepare"))) char *prepare(uint32_t size) {
    if (size > 131072)
        return nullptr;
    struct arena *arena = arena_begin();
    struct input *input = allocate(sizeof *input + size);
    input->arena = arena;
    input->size = size;
    pending = input;
    return input->text;
}

uint32_t size(void) {
    return pending ? pending->length : 0;
}

const char *parse(uint32_t mode, uint32_t split, uint32_t keys, int32_t press) {
    struct input *input = pending;
    if (!input)
        return nullptr;
    input->length = 0;
    char *text = input->text;
    if (!keys && !split)
        keys = split = input->size;
    if (split > 65536 || split > keys || keys > input->size)
        return nullptr;
    struct slice source = {text, split};
    struct atoms atoms = atoms_parse((struct slice){text + split, keys - split},
                                     (struct slice){text + keys, input->size - keys});
    // Preview pages split references in every reader, but only selected
    // paragraphs need offsets in the reply.
    bool mapped = mode & 8, split_references = mapped || (mode & 16), cell = mode & 4;
    mode &= 3;
    struct styled styled = style_with(source, (struct range_option){}, &atoms);
    if (!mode && styled.links.count)
        return nullptr;
    struct style_analysis analysis = style_analyze_for_pieces(source, &atoms, cell);
    struct markdown_pieces_piece_list runs = pieces_flatten(source, &atoms, &analysis, split_references);
    if (!mode)
        EACH (run, runs)
            if (!run->atom && (run->role == PIECES_ROLE_LINK || run->href.length))
                return nullptr;
    struct reader_wire wire = {.mapped = mapped, .links = mode >= 2, .press = press};
    struct slice bytes = web_reader_stream(&wire, runs, styled.paragraphs, mode % 2 == 0);
    if (!bytes.length)
        bytes.at = text;
    return response(input, bytes);
}

__attribute__((export_name("length"))) uint32_t length(char *text) {
    return header(text)->length;
}

__attribute__((export_name("release"))) void reader_release(char *text) {
    pending = nullptr;
    arena_end(header(text)->arena);
}
