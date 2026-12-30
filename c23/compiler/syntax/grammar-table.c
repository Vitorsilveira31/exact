// contract/syntax/src/grammar_table.rs
#include "syntax.h"

static const struct slice GRAMMAR_TABLE_KEYWORDS_1[] = {
    TEXT("action"),     TEXT("after"),    TEXT("always"),     TEXT("api"),       TEXT("app"),
    TEXT("as"),         TEXT("assert"),   TEXT("atom"),       TEXT("bind"),      TEXT("by"),
    TEXT("case"),       TEXT("chrome"),   TEXT("collection"), TEXT("component"), TEXT("data"),
    TEXT("decoration"), TEXT("derive"),   TEXT("do"),         TEXT("elif"),      TEXT("else"),
    TEXT("empty"),      TEXT("enum"),     TEXT("event"),      TEXT("expect"),    TEXT("false"),
    TEXT("fn"),         TEXT("font"),     TEXT("for"),        TEXT("fragment"),  TEXT("from"),
    TEXT("if"),         TEXT("in"),       TEXT("inject"),     TEXT("is"),
    TEXT("keyframes"),  TEXT("let"),      TEXT("limit"),      TEXT("match"),     TEXT("more"),
    TEXT("mutation"),   TEXT("never"),    TEXT("next"),       TEXT("none"),      TEXT("order"),
    TEXT("pages"),      TEXT("parts"),    TEXT("preview"),    TEXT("props"),     TEXT("provide"),
    TEXT("query"),      TEXT("redirect"), TEXT("resource"),   TEXT("retry"),     TEXT("routes"),
    TEXT("slot"),       TEXT("some"),     TEXT("source"),     TEXT("state"),     TEXT("style"),
    TEXT("task"),       TEXT("test"),     TEXT("theme"),      TEXT("true"),      TEXT("type"),
    TEXT("use"),        TEXT("uses"),     TEXT("view"),       TEXT("when"),      TEXT("where"),
    TEXT("with"),
};
const struct slice_list GRAMMAR_TABLE_KEYWORDS = {(void *)GRAMMAR_TABLE_KEYWORDS_1, 70, 0};
static const struct slice TOP_LEVEL_KEYWORDS_1[] = {
    TEXT("after"),      TEXT("always"),    TEXT("api"),   TEXT("app"),        TEXT("assert"), TEXT("atom"),
    TEXT("collection"), TEXT("component"), TEXT("data"),  TEXT("decoration"), TEXT("enum"),   TEXT("fn"),
    TEXT("font"),       TEXT("keyframes"), TEXT("never"), TEXT("preview"),    TEXT("routes"), TEXT("source"),
    TEXT("style"),      TEXT("test"),      TEXT("theme"), TEXT("type"),       TEXT("use"),
};
static const struct slice_list TOP_LEVEL_KEYWORDS = {(void *)TOP_LEVEL_KEYWORDS_1, 23, 0};
static const struct slice_bin_op_pair WIDTH_FEATURES_1[] = {{TEXT("min-width"), BIN_OP_GE},
                                                            {TEXT("max-width"), BIN_OP_LE}};
const struct slice_bin_op_pair_list WIDTH_FEATURES = {(void *)WIDTH_FEATURES_1, 2, 0};
static const struct slice OPERATORS_1[] = {
    TEXT("==="), TEXT("!=="), TEXT("/-"), TEXT("?\?"), TEXT("?."), TEXT("::"), TEXT("=="), TEXT("!="),
    TEXT("<="),  TEXT(">="),  TEXT("&&"), TEXT("||"),  TEXT("=>"), TEXT("->"), TEXT(".."), TEXT("("),
    TEXT(")"),   TEXT("{"),   TEXT("}"),  TEXT("["),   TEXT("]"),  TEXT(","),  TEXT(":"),  TEXT(";"),
    TEXT("?"),   TEXT("."),   TEXT("="),  TEXT("+"),   TEXT("-"),  TEXT("*"),  TEXT("/"),  TEXT("%"),
    TEXT("<"),   TEXT(">"),   TEXT("!"),  TEXT("&"),   TEXT("|"),  TEXT("@"),
};
const struct slice_list OPERATORS = {(void *)OPERATORS_1, 38, 0};
static const struct slice CONTINUATION_OPERATORS_1[] = {
    TEXT("||"), TEXT("&&"), TEXT("?\?"), TEXT("+"),  TEXT("-"),  TEXT("*"),
    TEXT("/"),  TEXT("=="), TEXT("!="),  TEXT("<="), TEXT(">="),
};
const struct slice_list CONTINUATION_OPERATORS = {(void *)CONTINUATION_OPERATORS_1, 11, 0};
static const struct slice PART_PSEUDOS_1[] = {
    TEXT("placeholder"),  TEXT("selection"),   TEXT("backdrop"),     TEXT("color-swatch"),
    TEXT("slider-track"), TEXT("slider-fill"), TEXT("slider-thumb"),
};
const struct slice_list PART_PSEUDOS = {(void *)PART_PSEUDOS_1, 7, 0};

static const struct slice KNOWN_UNITS_1[] = {
    TEXT("px"), TEXT("ms"), TEXT("s"),   TEXT("deg"), TEXT("rem"), TEXT("em"),
    TEXT("vh"), TEXT("vw"), TEXT("dvh"), TEXT("dvw"), TEXT("fr"),  TEXT("ch"),
};
static const struct slice_list KNOWN_UNITS = {(void *)KNOWN_UNITS_1, 12, 0};

// grammar_table.rs:131-131
struct slice_option grammar_table_known_unit_static(struct slice word) {
    EACH (unit, KNOWN_UNITS)
        if (slice_equal(*unit, word))
            return (struct slice_option){true, *unit};
    return (struct slice_option){};
}

// grammar_table.rs:149-168
struct slice_option grammar_table_match_operator(struct slice rest) {
    // The first operator of the table, which lists longer spellings first, that `rest` starts with.
    EACH (op, OPERATORS)
        if (slice_starts(rest, *op))
            return (struct slice_option){true, *op};
    return (struct slice_option){};
}

// grammar_table.rs:198-200
bool grammar_table_is_known_unit(struct slice word) {
    return grammar_table_known_unit_static(word).some;
}

// grammar_table.rs:203-205
bool grammar_table_is_top_level_keyword(struct slice word) {
    return slice_list_has(TOP_LEVEL_KEYWORDS, word);
}
