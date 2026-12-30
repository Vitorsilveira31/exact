// web/src/live_reader.rs. The plain field only scans prefix tokens.
#include "input.h"

const char *tokens(char *text, uint32_t split, uint32_t keys, bool markdown) {
    struct input *input = header(text);
    if (split > keys || keys > input->size)
        return nullptr;
    struct slice source = {text, split};
    struct atoms atoms = atoms_parse((struct slice){text + split, keys - split},
                                     (struct slice){text + keys, input->size - keys});
    struct atoms_atom_list rows;
#ifdef EXACT_PLAIN_TOKENS
    markdown = false;
#endif
    if (markdown)
        rows = style_with(source, (struct range_option){}, &atoms).atoms;
    else
        rows = atoms_in_plain_text(&atoms, source);
    struct builder out = {};
    put_byte(&out, '[');
    EACH (token, rows) {
        if (token != rows.at)
            put_byte(&out, ',');
        put_format(&out, "[{},{},{},", token->range.start, token->range.end, token->kind);
        wire_json_string(&out, token->label);
        put_byte(&out, ',');
        wire_json_string(&out, markdown ? token->href : TEXT(""));
        put_byte(&out, ']');
    }
    put_byte(&out, ']');
    return response(input, built(&out));
}
