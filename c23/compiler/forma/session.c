// forma/src/session.rs
#include "forma.h"

LIST(session_token_refs, struct syntax_token *);
MAP(session_tokens_by_lower, struct slice, struct session_token_refs, slice_order);

static void session_index_tokens(struct session_tokens_by_lower *by_lower, struct syntax_token_list tokens);
static void session_push_words(struct slice_list *out, struct slice text);

// session.rs:127-167
struct slice_set retention_retain_native_params(struct retention *self, const struct design *design) {
    struct slice_set roots = {};
    if (!self->native_params.count)
        return roots;
    // Index once and expand each folded spelling once, even when many spellings reach the same role
    // (LLP 1121 stage 12 B1).
    struct session_tokens_by_lower by_lower = {};
    session_index_tokens(&by_lower, design->tokens);
    session_index_tokens(&by_lower, design->icons);
    struct slice_list kept = {};
    EACH (native, self->native_params)
        PUSH(&kept, *native);
    struct slice_set expanded = {};
    struct slice *popped;
    while ((popped = POP(&kept))) {
        struct slice name = *popped;
        if (!slice_set_add(&roots, name))
            continue;
        slice_set_add(&self->words, name);
        struct slice lower = slice_ascii_lower(name);
        if (!slice_set_add(&expanded, lower))
            continue;
        struct session_token_refs *refs = session_tokens_by_lower_get(by_lower, lower);
        if (!refs)
            continue;
        EACH (t, *refs) {
            session_push_words(&kept, (*t)->value.value);
            EACH (w, (*t)->whens)
                session_push_words(&kept, w->value.value);
        }
    }
    return roots;
}

static void session_index_tokens(struct session_tokens_by_lower *by_lower, struct syntax_token_list tokens) {
    EACH (t, tokens)
        PUSH(session_tokens_by_lower_entry(by_lower, slice_ascii_lower(t->name.value), nullptr), t);
}

// The words of a value: the runs of letters, digits, `-`, `_` and `.`.
static void session_push_words(struct slice_list *out, struct slice text) {
    uint32_t start = 0;
    for (uint32_t i = 0; i <= text.length; i++) {
        if (i < text.length) {
            uint32_t c = (unsigned char)text.at[i];
            if (is_ascii_alphanumeric(c) || c == '-' || c == '_' || c == '.')
                continue;
        }
        if (i > start)
            PUSH(out, slice_range(text, start, i));
        start = i + 1;
    }
}

// session.rs:175-194
bool retention_keeps(const struct retention *self, const struct design *design, struct slice name,
                     struct slice_option role, enum measure_kind kind) {
    bool computed = kind == MEASURE_KIND_COLOR ? self->computed : self->computed_measure;
    if (role.some || computed || slice_set_has(self->words, name))
        return true;
    if (!self->bindable)
        return false;
    if (!design->exports.some)
        return true;
    EACH (x, design->exports.value)
        if (forma_exports_names(x->value, name, role))
            return true;
    return false;
}
