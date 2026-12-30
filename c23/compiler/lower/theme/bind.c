// contract/lower/src/theme/bind.rs
#include "../lower.h"

// A role's id, or the text of a name that is no role.
struct profile_key {
    bool role;
    uint8_t id;
    struct slice text;
};

static struct profile_key profile_key_of(struct slice name) {
    struct u8_slice_pair_option role = theme_role_named(name);
    if (role.some)
        return (struct profile_key){true, role.value.first};
    return (struct profile_key){false, 0, name};
}

static int profile_key_order(const void *a, const void *b) {
    const struct profile_key *x = a, *y = b;
    if (x->role != y->role)
        return x->role ? 1 : -1;
    if (x->role)
        return (int)x->id - (int)y->id;
    return slice_compare(x->text, y->text);
}

MAP(profile_index_map, struct profile_key, struct u32_list, profile_key_order);
SET(profile_key_set, struct profile_key, profile_key_order);
MAP(profile_value_map, struct profile_key, struct slice, profile_key_order);

// Whether `axes` declares `name` with `value` as its first value.
static bool profile_axis_has_first(const struct forma_syntax_axis_list *axes, struct slice name,
                                   struct slice value) {
    EACH (axis, *axes)
        if (slice_equal(axis->name.value, name) && axis->values.count
            && slice_equal(axis->values.at[0], value))
            return true;
    return false;
}

// Whether a `when` holds at the default modes: each of its conditions is an axis's first value.
static bool profile_when_default(const struct forma_syntax_axis_list *axes, const struct when *w) {
    EACH (cond, w->conds)
        if (!profile_axis_has_first(axes, cond->first, cond->second))
            return false;
    return true;
}

static const struct when *profile_default_when(const struct forma_syntax_axis_list *axes,
                                               const struct when_list *whens) {
    EACH (w, *whens)
        if (profile_when_default(axes, w))
            return w;
    return nullptr;
}

// Whether a word of `text` is one of the names taken.
static bool profile_names_taken(struct profile_key_set taken, struct slice text) {
    struct slice_list words = scan_words(text);
    EACH (word, words)
        if (profile_key_set_has(taken, profile_key_of(*word)))
            return true;
    return false;
}

static bool profile_named(struct profiled_list out, struct slice name) {
    EACH (p, out)
        if (slice_equal(p->name, name))
            return true;
    return false;
}

// A refusal about a synthetic token that is not strict is dropped quietly.
static bool fold_loose(const struct forma_diagnostic *d, const struct scan_synthetic_list *synthetic) {
    return d->line >= THEME_SYNTHETIC && !synthetic->at[d->line - THEME_SYNTHETIC].strict;
}

// bind.rs:13-56
struct folding_option bind_fold(const struct design *design, struct scan_synthetic_list *synthetic,
                                void (*refuse)(void *context, const struct forma_diagnostic *,
                                               struct scan_synthetic_list),
                                void *context) {
    for (;;) {
        struct design checked = design_clone(design);
        for (uint32_t i = 0; i < synthetic->count; i++) {
            struct scan_synthetic *s = &synthetic->at[i];
            struct syntax_token token = {
                .name = {format("~{}", i), THEME_SYNTHETIC + i, 1},
                .value = {s->expr, THEME_SYNTHETIC + i, 1},
            };
            PUSH(&checked.tokens, token);
        }
        struct folding out = {};
        struct forma_diagnostic_list all = {};
        if (forma_check_design(checked, theme_vocab_ref(), &out, &all))
            return (struct folding_option){true, out};
        for (uint32_t k = 0; k < all.count; k++) {
            const struct forma_diagnostic *d = &all.at[k];
            if (!fold_loose(d, synthetic))
                refuse(context, d, *synthetic);
        }
        for (uint32_t k = 0; k < all.count; k++)
            if (all.at[k].line < THEME_SYNTHETIC)
                return (struct folding_option){};
        struct u32_set dropped = {};
        EACH (d, all)
            u32_set_add(&dropped, d->line - THEME_SYNTHETIC);
        RETAIN(item, synthetic, !u32_set_has(dropped, (uint32_t)(item - synthetic->at)));
    }
}

// bind.rs:63-147
struct profiled_list bind_profiles(struct refusals *sink, struct design *design,
                                   const struct theme_origin *origin) {
    struct profiled_list out = {};
    // The tokens with no `when` naming a name whole, by its identity: each is a profile's once the name is.
    // Values past the checker's bounds stay as written, so the check refuses them as the design server does.
    struct profile_index_map naming = {};
    for (uint32_t i = 0; i < design->tokens.count; i++) {
        const struct syntax_token *t = &design->tokens.at[i];
        if (forma_within_bounds(t->value.value) && !t->whens.count) {
            struct profile_key key = profile_key_of(slice_trim(t->value.value));
            struct u32_list *named = profile_index_map_entry(&naming, key, nullptr);
            PUSH(named, i);
        }
    }
    // A profile's colour is the default app tuple's, which is all the plan carries until it
    // carries the axes (stage 2, commit 3). Taken first in the design's order among those
    // that are a profile's so far, a name taken once.
    struct u32_set ready = {};
    for (uint32_t i = 0; i < design->tokens.count; i++)
        if (theme_profile_color(design->tokens.at[i].value.value))
            u32_set_add(&ready, i);
    struct profile_key_set taken = {};
    struct profile_value_map values = {};
    while (ready.count) {
        uint32_t i = ready.at[0];
        REMOVE(&ready, 0, 1);
        struct syntax_token *token = &design->tokens.at[i];
        struct profile_key name = profile_key_of(token->name.value);
        if (profile_key_set_has(taken, name))
            continue;
        // A `when` that holds at the default modes would be the default's.
        const struct when *hit = profile_default_when(&design->axes, &token->whens);
        if (hit) {
            struct syntax_span span = sink->span(sink->self, origin, hit->line, hit->col);
            sink->push(
                sink->self,
                (struct lower_error){
                    TEXT("lower-theme-value"),
                    format(
                        "`{}`: this `when` holds at the default modes, where the token is a profile's colour "
                        "(`color(--…)`): the plan carries the default modes' value, which a profile's colour "
                        "must be",
                        token->name.value),
                    span,
                });
        }
        struct slice text = slice_trim(token->value.value);
        struct slice *known = profile_value_map_get(values, profile_key_of(text));
        struct slice value = known ? *known : text;
        bool fresh;
        struct slice *slot = profile_value_map_entry(&values, name, &fresh);
        if (fresh)
            *slot = value;
        PUSH(&out, ((struct profiled){token->name.value, value}));
        token->value.value = TEXT("transparent");
        struct u32_list *named_by = profile_index_map_get(naming, name);
        if (named_by) {
            EACH (index, *named_by)
                u32_set_add(&ready, *index);
        }
        profile_key_set_add(&taken, name);
    }
    for (uint32_t i = 0; i < design->tokens.count; i++) {
        const struct syntax_token *t = &design->tokens.at[i];
        // A profile token's default is taken; its `when` values are read.
        bool named = !profile_named(out, t->name.value) && profile_names_taken(taken, t->value.value);
        for (uint32_t k = 0; k < t->whens.count && !named; k++)
            named = profile_names_taken(taken, t->whens.at[k].value.value);
        if (named) {
            struct syntax_span span = sink->span(sink->self, origin, t->name.line, t->name.col);
            sink->push(sink->self, (struct lower_error){
                                       TEXT("lower-theme-value"),
                                       format("`{}`: a profile's colour (`color(--…)`) is named whole by "
                                              "another token, not inside an "
                                              "expression or under `when`",
                                              t->name.value),
                                       span,
                                   });
        }
    }
    return out;
}

// bind.rs:156-158
void lower_lowerer_refusals_push(struct lower_lowerer *self, struct lower_error e) {
    lower_lowerer_own_push(self, e);
}

// bind.rs:159-161
struct syntax_span lower_lowerer_span(struct lower_lowerer *self, const struct theme_origin *origin,
                                      uint32_t line, uint32_t col) {
    return lower_lowerer_token_span(self, origin, line, col);
}
