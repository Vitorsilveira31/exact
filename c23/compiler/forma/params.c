// forma/src/params.rs
#include "forma.h"

const struct forma_params_params PARAMS_NONE = {
    .list = {}, .components = {}, .joined = {}, .joined_icons = {}};

MAP(params_defaults, struct slice, const struct syntax_at_slice *, slice_order);
MAP(params_first, struct slice, const struct syntax_token *, slice_order);

// params.rs:31-35
struct slice forma_params_param_short(const struct forma_params_param *self) {
    struct slice after;
    return slice_rsplit_once(self->full, TEXT("#"), nullptr, &after) ? after : self->full;
}

// params.rs:86-88
struct slice params_component(struct slice identity) {
    struct slice name;
    return slice_rsplit_once(identity, TEXT("#"), nullptr, &name) ? name : identity;
}

// params.rs:91-102
struct slice_list params_called(const struct forma_params_params *params, struct slice name) {
    struct slice_list out = {};
    EACH (p, params->list) {
        struct slice identity;
        if (slice_rsplit_once(p->full, TEXT("."), &identity, nullptr)
            && slice_equal(params_component(identity), name))
            PUSH(&out, identity);
    }
    EACH (component_id, params->components)
        if (slice_equal(params_component(*component_id), name))
            PUSH(&out, *component_id);
    SORT(&out, slice_order);
    DEDUP(&out, slice_order);
    return out;
}

// params.rs:118-139
struct params_index params_index_new(const struct forma_params_params *params) {
    struct params_index out = {};
    for (size_t i = 0; i < params->list.count; i++) {
        const struct forma_params_param *p = &params->list.at[i];
        bool fresh;
        size_t *full = slice_size_map_entry(&out.full, p->full, &fresh);
        if (fresh)
            *full = i;
        size_t *short_ = slice_size_map_entry(&out.short_, forma_params_param_short(p), &fresh);
        if (fresh)
            *short_ = i;
    }
    struct slice_set identities = {};
    EACH (p, params->list) {
        struct slice identity;
        if (slice_rsplit_once(p->full, TEXT("."), &identity, nullptr))
            slice_set_add(&identities, identity);
    }
    EACH (component_id, params->components)
        slice_set_add(&identities, *component_id);
    EACH (identity, identities) {
        size_t *count = slice_size_map_entry(&out.sharing, params_component(*identity), nullptr);
        (*count)++;
    }
    return out;
}

// params.rs:142-155
bool params_index_named(const struct params_index *self, const struct forma_params_params *params,
                        struct slice name, const struct forma_params_param **out,
                        enum params_unnamed *error) {
    size_t *found = slice_size_map_get(self->full, name);
    if (found) {
        *out = &params->list.at[*found];
        return true;
    }
    found = slice_size_map_get(self->short_, name);
    if (!found) {
        *error = PARAMS_UNNAMED_UNKNOWN;
        return false;
    }
    const struct forma_params_param *p = &params->list.at[*found];
    struct slice before;
    bool dotted = slice_rsplit_once(forma_params_param_short(p), TEXT("."), &before, nullptr);
    struct slice owner = dotted ? before : (struct slice){};
    size_t *sharing = slice_size_map_get(self->sharing, owner);
    if (sharing && *sharing == 1) {
        *out = p;
        return true;
    }
    *error = PARAMS_UNNAMED_AMBIGUOUS;
    return false;
}

// params.rs:174-180
static struct slice_option params_scoped_name(void *context, struct slice name) {
    struct slice rest;
    if (!slice_strip_prefix(name, TEXT("param."), &rest) || !lex_is_ident(rest))
        return (struct slice_option){};
    return (struct slice_option){true, format("{}.{}", *(struct slice *)context, rest)};
}

// params.rs:174-180
struct slice params_scoped(struct slice value, struct slice prefix) {
    return lex_rewrite_names(value, params_scoped_name, &prefix);
}

// The place a param's token is said to be written at: past any design's own lines.
static struct syntax_at_slice params_at(struct slice value, uint32_t index) {
    return (struct syntax_at_slice){value, FORMA_PARAMS_LINE + index, 1};
}

// params.rs:219-289
struct design params_laid(const struct design *design, const struct forma_params_params *params) {
    struct design out = design_clone(design);
    struct slice_set own = {};
    EACH (t, design->tokens)
        slice_set_add(&own, t->name.value);
    EACH (j, params->joined)
        if (!slice_set_has(own, j->name.value))
            PUSH(&out.tokens, syntax_token_clone(j));
    own = (struct slice_set){};
    EACH (t, design->icons)
        slice_set_add(&own, t->name.value);
    EACH (j, params->joined_icons)
        if (!slice_set_has(own, j->name.value))
            PUSH(&out.icons, syntax_token_clone(j));

    // Each param's first `params` line, by its token, found in one pass.
    struct params_index index = params_index_new(params);
    struct params_defaults defaults = {};
    EACH (c, design->components)
        EACH (p, c->params)
            params_defaults_put(&defaults, format("{}.{}", c->name.value, p->name.value), &p->value);
    struct params_first first = {};
    EACH (e, design->params) {
        const struct forma_params_param *q;
        enum params_unnamed error;
        if (params_index_named(&index, params, e->name.value, &q, &error)) {
            bool fresh;
            const struct syntax_token **slot = params_first_entry(&first, q->token, &fresh);
            if (fresh)
                *slot = e;
        }
    }
    for (size_t i = 0; i < params->list.count; i++) {
        const struct forma_params_param *p = &params->list.at[i];
        uint32_t line_index = (uint32_t)i;
        bool icon = slice_is(p->kind, "icon");
        struct syntax_token token = {
            .name = params_at(p->token, line_index),
            .kind = icon ? (struct slice_option){} : (struct slice_option){true, p->kind},
            .value = params_at(p->default_, line_index),
        };
        if (p->from_design) {
            const struct syntax_at_slice **found = params_defaults_get(defaults, forma_params_param_short(p));
            if (found) {
                struct slice prefix;
                if (!slice_rsplit_once(p->token, TEXT("."), &prefix, nullptr))
                    UNREACHABLE("called `Option::unwrap()` on a `None` value");
                token.value.value = params_scoped((*found)->value, prefix);
            }
        }
        const struct syntax_token **entry = params_first_get(first, p->token);
        if (entry) {
            token.name.line = (*entry)->name.line;
            token.name.col = (*entry)->name.col;
            token.value = (*entry)->value;
            token.whens = when_list_clone((*entry)->whens);
        }
        if (icon)
            PUSH(&out.icons, token);
        else
            PUSH(&out.tokens, token);
    }
    icon_aliased(&out.icons);
    return out;
}
