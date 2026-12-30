// text/tables/src/lib.rs
#include "text-tables.h"

// lib.rs:104-106
enum line_break_class text_tables_line_break_class(uint32_t ch) {
    return LINE_BREAK_VALUES.at[trie_get(&LINE_BREAK, ch)];
}

// lib.rs:109-111
enum east_asian_width text_tables_east_asian_width(uint32_t ch) {
    return WIDTH_VALUES.at[trie_get(&GEN_LB_WIDTH, ch)];
}

// lib.rs:119-121
bool text_tables_is_unassigned_cn(uint32_t ch) {
    return (trie_get(&GEN_GRAPHEME_GRAPHEME, ch) >> 6) == 1;
}

// lib.rs:124-126
bool text_tables_is_pi_or_pf(uint32_t ch) {
    return (trie_get(&GEN_GRAPHEME_GRAPHEME, ch) >> 6) == 2;
}

// lib.rs:129-131
bool text_tables_is_mn_or_mc(uint32_t ch) {
    return (trie_get(&GEN_GRAPHEME_GRAPHEME, ch) >> 6) == 3;
}

// lib.rs:139-141
enum bidi_class text_tables_bidi_class(uint32_t ch) {
    return BIDI_VALUES.at[trie_get(&BIDI, ch)];
}

// lib.rs:143-146
static struct i32_option text_tables_bidi_mapping(uint32_t ch) {
    size_t glyph = trie_get(&BIDI_GLYPH, ch);
    if (!glyph)
        return (struct i32_option){};
    return (struct i32_option){true, GLYPH_DELTAS.at[glyph - 1]};
}

// lib.rs:148-150
static uint32_t text_tables_mapped_glyph(uint32_t ch, int32_t entry) {
    uint32_t glyph = ch + (uint32_t)(entry >> 2);
    if (glyph > 0x10FFFF || (glyph >= 0xD800 && glyph <= 0xDFFF))
        panic(TEXT("UCD mirroring glyph is a scalar"));
    return glyph;
}

// lib.rs:153-161
struct scalar_bidi_bracket_type_pair_option text_tables_bidi_bracket(uint32_t ch) {
    struct i32_option mapping = text_tables_bidi_mapping(ch);
    if (!mapping.some)
        return (struct scalar_bidi_bracket_type_pair_option){};
    int32_t entry = mapping.value;
    enum bidi_bracket_type kind;
    switch (entry & 0b11) {
    case 1:
        kind = BIDI_BRACKET_TYPE_OPEN;
        break;
    case 2:
        kind = BIDI_BRACKET_TYPE_CLOSE;
        break;
    default:
        return (struct scalar_bidi_bracket_type_pair_option){};
    }
    return (struct scalar_bidi_bracket_type_pair_option){true, {text_tables_mapped_glyph(ch, entry), kind}};
}

// lib.rs:174-176
enum gen_script_script text_tables_script(uint32_t ch) {
    return SCRIPT_VALUES.at[trie_get(&SCRIPT, ch)];
}

// lib.rs:179-188
struct gen_script_script_list text_tables_script_extensions(uint32_t ch) {
    size_t extension = trie_get(&SCRIPT_EXTENSIONS, ch);
    if (extension == 0) {
        size_t script = trie_get(&SCRIPT, ch);
        return (struct gen_script_script_list){&SCRIPT_VALUES.at[script], 1, 0};
    }
    size_t start = SCRIPT_EXT_OFFSETS.at[extension - 1];
    size_t end = SCRIPT_EXT_OFFSETS.at[extension];
    return (struct gen_script_script_list){&SCRIPT_EXT_SCRIPTS.at[start], (uint32_t)(end - start), 0};
}
