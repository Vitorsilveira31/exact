// contract/lower/src/editor_grammar.rs
#include "lower.h"

// editor_grammar.rs:15-15
// The list is the one of KEYWORDS (contract/syntax/src/grammar_table.rs), which the Rust reads through
// SYNTAX_KEYWORDS. A file-scope initializer cannot name another object, so the entries are written here again.
static const struct slice EDITOR_GRAMMAR_KEYWORDS_1[] = {
    TEXT("action"),     TEXT("after"),    TEXT("always"),     TEXT("api"),       TEXT("app"),
    TEXT("as"),         TEXT("assert"),   TEXT("atom"),       TEXT("bind"),      TEXT("by"),
    TEXT("case"),       TEXT("chrome"),   TEXT("collection"), TEXT("component"), TEXT("data"),
    TEXT("decoration"), TEXT("derive"),   TEXT("do"),         TEXT("elif"),      TEXT("else"),
    TEXT("empty"),      TEXT("enum"),     TEXT("event"),      TEXT("expect"),    TEXT("false"),
    TEXT("fn"),         TEXT("font"),     TEXT("for"),        TEXT("fragment"),  TEXT("from"),
    TEXT("if"),         TEXT("in"),       TEXT("inject"),     TEXT("is"),        TEXT("keyframes"),
    TEXT("let"),        TEXT("limit"),    TEXT("match"),      TEXT("more"),      TEXT("mutation"),
    TEXT("never"),      TEXT("next"),     TEXT("none"),       TEXT("order"),     TEXT("pages"),
    TEXT("parts"),      TEXT("preview"),  TEXT("props"),      TEXT("provide"),   TEXT("query"),
    TEXT("redirect"),   TEXT("resource"), TEXT("retry"),      TEXT("routes"),    TEXT("slot"),
    TEXT("some"),       TEXT("source"),   TEXT("state"),      TEXT("style"),     TEXT("task"),
    TEXT("test"),       TEXT("theme"),    TEXT("true"),       TEXT("type"),      TEXT("use"),
    TEXT("uses"),       TEXT("view"),     TEXT("when"),       TEXT("where"),     TEXT("with"),
};
const struct slice_list EDITOR_GRAMMAR_KEYWORDS = {(void *)EDITOR_GRAMMAR_KEYWORDS_1, 70, 0};
