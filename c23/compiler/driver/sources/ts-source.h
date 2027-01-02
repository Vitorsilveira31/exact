#ifndef EXACT_TS_SOURCE_H
#define EXACT_TS_SOURCE_H
#include "../driver.h"

#if !CONTRACT_TS_IMPORTS
bool data_imported(struct slice module, struct slice app, struct fetch_grants *grants,
                   struct slice_option target, const struct loader *loader, const struct manifest *manifest,
                   struct slice_slice_pair_imported_names_map *out, struct compile_error_list *error);
#else
enum ts_kind { TS_WORD, TS_STRING, TS_TEMPLATE, TS_NUMBER, TS_REGEX, TS_PUNCT, TS_QUASI };
struct ts_token {
    enum ts_kind kind;
    struct slice text;
    uint32_t start, end;
    // The matching delimiter's index, or NONE.
    uint32_t mate;
};
LIST(ts_tokens, struct ts_token);
bool ts_lex(struct slice source, struct ts_tokens *tokens);
struct syntax_span ts_span(struct slice source, uint32_t start, uint32_t end);
bool *ts_outer_references(struct ts_tokens t, bool typed);
bool *ts_unbound_references(struct ts_tokens t);

static inline bool ts_is(struct ts_tokens tokens, uint32_t i, const char *word) {
    if (i >= tokens.count)
        return false;
    const struct ts_token *token = tokens.at + i;
    return (token->kind == TS_WORD || token->kind == TS_PUNCT) && slice_equal(token->text, slice_of(word));
}

static inline uint32_t ts_next(struct ts_tokens tokens, uint32_t i) {
    uint32_t mate = tokens.at[i].mate;
    return mate != NONE && mate > i ? mate + 1 : i + 1;
}

struct ts_module {
    struct slice file, text;
    struct ts_tokens tokens;
    struct slice_slice_map local;
    struct syntax_span_option direct;
    struct slice_set names;
    struct slice_list files;
    struct slice_slice_pair_list packages;
};
LIST(ts_modules, struct ts_module);
struct ts_import {
    struct slice spec;
    struct imported_names bindings;
    bool dynamic;
};
LIST(ts_imports, struct ts_import);
void ts_collect_imports(struct ts_module *file, struct ts_imports *imports);

struct compile_error_option ts_secret_refusal(struct ts_modules modules, struct slice_list lines,
                                               struct slice_option target, const struct loader *loader,
                                               const struct manifest *manifest);
struct compile_error_list ts_module_scripts(struct slice root);
void ts_read_grants(const struct ts_module *file, struct fetch_grants *grants, struct slice_list *secrets);
bool ts_grant_export(const struct ts_module *file, struct syntax_span *span, struct slice *value);
bool ts_constant_grants(struct ts_tokens tokens, uint32_t start, uint32_t end,
                        struct slice_slice_map constants, bool in_place, struct slice *literal);
#endif
#endif
