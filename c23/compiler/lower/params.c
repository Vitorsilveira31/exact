// contract/lower/src/params.rs
#include "lower.h"

static const struct slice PARAMS_KINDS_1[] = {
    TEXT("color"),      TEXT("length"),      TEXT("number"),   TEXT("type"),   TEXT("family"),
    TEXT("box-shadow"), TEXT("text-shadow"), TEXT("duration"), TEXT("easing"), TEXT("icon"),
};
const struct slice_list PARAMS_KINDS = {(void *)PARAMS_KINDS_1, 10, 0};

static struct params_shown params_shown_with_names(struct param_token_list params,
                                                   struct slice (*name)(void *context,
                                                                        const struct param_token *),
                                                   void *context);

// A file seen before, with its hash, for the collision check.
struct params_file_seen {
    struct slice hash, file;
    struct syntax_span span;
};
LIST(params_file_seen_list, struct params_file_seen);

// The declared params of a design component, and its identity, for the names its defaults read.
struct params_design_names {
    struct slice_list declared;
    struct slice identity;
};

// Longest first, for `Shown`'s lengths.
static int params_length_order(const void *a, const void *b) {
    size_t x = *(const size_t *)a, y = *(const size_t *)b;
    if (x != y)
        return x > y ? -1 : 1;
    return 0;
}

static struct slice_option params_design_named(void *context, struct slice name) {
    const struct params_design_names *names = context;
    if (!slice_list_has(names->declared, name))
        return (struct slice_option){};
    return (struct slice_option){true, params_token_name(names->identity, name)};
}

static struct syntax_span params_design_span(const struct syntax_at_slice *at, uint32_t source_id) {
    return syntax_span_at(at->line, at->col, at->col + at->value.length, source_id);
}

static struct slice params_full_name_of(void *context, const struct param_token *p) {
    (void)context;
    return p->full;
}

static struct slice params_local_name_of(void *context, const struct param_token *p) {
    (void)context;
    return format("{}{}", PARAMS_PREFIX, p->param.name);
}

// params.rs:23-28
struct slice params_file_hash(struct slice file) {
    uint32_t h = 0x811c9dc5u;
    for (uint32_t i = 0; i < file.length; i++)
        h = (h ^ (uint8_t)file.at[i]) * 0x01000193u;
    return format("f{:08x}", h);
}

// params.rs:32-35
struct slice params_token_name(struct slice identity, struct slice param) {
    struct slice file = {}, component = identity, before = {}, after = {};
    if (slice_rsplit_once(identity, TEXT("#"), &before, &after)) {
        file = before;
        component = after;
    }
    return format("{}{}.{}.{}", PARAMS_PREFIX, params_file_hash(file), component, param);
}

// params.rs:38-40
struct slice params_full_name(struct slice identity, struct slice param) {
    return format("{}.{}", identity, param);
}

// params.rs:65-87
struct param_token_list params_tokens(const struct ast_file *file) {
    struct param_token_list designed = {};
    if (file->design.some)
        EXTEND(&designed, params_design_tokens(&file->design.value).first);
    EACH (d, file->package_designs)
        EXTEND(&designed, params_design_tokens(d).first);
    struct param_token_list out = {};
    EACH (c, file->components) {
        struct slice identity = c->params.identity.some ? c->params.identity.value : c->name;
        EACH (p, c->params.list)
            PUSH(&out, {params_token_name(identity, p->name), params_full_name(identity, p->name), identity,
                        component_param_clone(p), c->params.package, c->params.root});
    }
    EXTEND(&out, designed);
    return out;
}

// params.rs:95-165
struct param_token_list_lower_error_list_pair params_design_tokens(const struct design_source *design) {
    struct design parsed = {};
    struct forma_diagnostic_list diagnostics = {};
    if (!syntax_parse(design->text, &parsed, &diagnostics))
        return (struct param_token_list_lower_error_list_pair){};
    struct param_token_list out = {};
    struct lower_error_list errors = {};
    EACH (c, parsed.components) {
        struct slice component = c->name.value;
        struct params_design_names names = {.identity = format("{}#{}", design->home, component)};
        EACH (p, c->params)
            PUSH(&names.declared, p->name.value);
        EACH (p, c->params) {
            struct slice_list bad = {};
            struct slice default_value = rewrite_plain(p->value.value, params_design_named, &names, &bad);
            EACH (name, bad)
                PUSH(&errors, {TEXT("forma-param-unknown"),
                               format("`param.{}`: `{}` declares no param `{}` (its params: {})", *name,
                                      component, *name, slice_join(names.declared, TEXT(", "))),
                               params_design_span(&p->value, design->source_id)});
            struct slice_slice_pair_list items = {};
            if (p->range.some)
                PUSH(&items, {TEXT("range"), format("{}..{}", p->range.value.first, p->range.value.second)});
            EXTEND(&items, p->meta);
            struct param_attr_list attrs = {};
            for (uint32_t i = 0; i < items.count; i++) {
                struct slice name = items.at[i].first, value = items.at[i].second;
                bool written_in = i == 0 && p->range.some;
                if (!slice_list_has(ATTRIBUTES, name) || (slice_is(name, "range") && !written_in)) {
                    PUSH(&errors,
                         {TEXT("syntax-param-attribute"),
                          format(
                              "param `{}`: `{}=` is no param attribute here ({}; a range is `in low..high`)",
                              p->name.value, name,
                              slice_join(SUBLIST(ATTRIBUTES, 1, ATTRIBUTES.count), TEXT(", "))),
                          params_design_span(&p->name, design->source_id)});
                    continue;
                }
                PUSH(&attrs, {name, (struct param_value){PARAM_VALUE_STR, .str = value},
                              params_design_span(&p->name, design->source_id)});
            }
            PUSH(&out, {params_token_name(names.identity, p->name.value),
                        params_full_name(names.identity, p->name.value),
                        names.identity,
                        {.name = p->name.value,
                         .kind = p->kind,
                         .default_ = default_value,
                         .default_span = params_design_span(&p->value, design->source_id),
                         .attrs = attrs,
                         .span = params_design_span(&p->name, design->source_id)},
                        design->package,
                        design->root});
        }
    }
    return (struct param_token_list_lower_error_list_pair){out, errors};
}

// params.rs:168-173
struct slice_list params_identities(const struct ast_file *file) {
    struct slice_list out = {};
    EACH (c, file->components)
        PUSH(&out, c->params.identity.some ? c->params.identity.value : c->name);
    return out;
}

// params.rs:177-193
struct lower_error_list params_collisions(struct param_token_list params) {
    struct params_file_seen_list seen = {};
    struct lower_error_list errors = {};
    EACH (p, params) {
        struct slice before = {}, after = {}, file = {};
        if (slice_rsplit_once(p->identity, TEXT("#"), &before, &after))
            file = before;
        struct slice hash = params_file_hash(file);
        const struct params_file_seen *other = nullptr;
        EACH (s, seen) {
            if (slice_equal(s->hash, hash) && !slice_equal(s->file, file)) {
                other = s;
                break;
            }
        }
        if (other)
            PUSH(&errors,
                 {TEXT("forma-param-collision"),
                  format(
                      "`{}` and `{}` would give their params one token name below the IR: rename either file",
                      file, other->file),
                  p->param.span});
        else
            PUSH(&seen, {hash, file, p->param.span});
    }
    return errors;
}

// params.rs:203-226
struct forma_params_params params_folds(struct param_token_list params, struct slice_list components,
                                        struct slice_option file) {
    struct forma_params_param_list list = {};
    EACH (p, params) {
        struct slice owner = {}, component = {};
        bool from_design = !p->package.some && slice_rsplit_once(p->identity, TEXT("#"), &owner, &component)
                           && file.some && slice_equal(owner, file.value)
                           && slice_ends(owner, TEXT(".forma"));
        PUSH(&list, {p->token, p->full, p->param.kind, p->param.default_, from_design});
    }
    return (struct forma_params_params){.list = list, .components = slice_list_clone(components)};
}

// params.rs:232-234
void params_add_to(struct design *design, struct param_token_list params, struct slice_list components) {
    struct forma_params_params folded = params_folds(params, components, (struct slice_option){});
    *design = params_laid(design, &folded);
}

// params.rs:238-244
struct slice params_shown(struct slice message, struct param_token_list params) {
    if (!slice_contains(message, PARAMS_PREFIX))
        return message;
    struct params_shown shown = params_shown_new(params);
    return params_shown_text(&shown, message);
}

// params.rs:258-260
struct params_shown params_shown_new(struct param_token_list params) {
    return params_shown_with_names(params, params_full_name_of, nullptr);
}

// params.rs:263-265
struct params_shown params_shown_local(struct param_token_list params) {
    return params_shown_with_names(params, params_local_name_of, nullptr);
}

// params.rs:267-276
static struct params_shown params_shown_with_names(struct param_token_list params,
                                                   struct slice (*name)(void *context,
                                                                        const struct param_token *),
                                                   void *context) {
    struct params_shown out = {};
    EACH_BACK (p, params)
        slice_slice_map_put(&out.names, p->token, name(context, p));
    EACH (entry, out.names)
        PUSH(&out.lengths, entry->key.length);
    SORT(&out.lengths, params_length_order);
    DEDUP(&out.lengths, params_length_order);
    return out;
}

// params.rs:279-309
struct slice params_shown_text(const struct params_shown *self, struct slice message) {
    if (!slice_contains(message, PARAMS_PREFIX))
        return message;
    struct builder out = {};
    uint32_t at = 0, start;
    while ((start = slice_find(message, PARAMS_PREFIX, at)) != NONE) {
        put(&out, slice_range(message, at, start));
        bool hit = false;
        uint32_t end = 0;
        struct slice full = {};
        EACH (length, self->lengths) {
            if (start + *length > message.length)
                continue;
            const struct slice *found =
                slice_slice_map_get(self->names, slice_range(message, start, start + *length));
            if (found) {
                hit = true;
                end = start + *length;
                full = *found;
                break;
            }
        }
        if (hit) {
            put(&out, full);
            at = end;
        } else {
            put(&out, PARAMS_PREFIX);
            at = start + PARAMS_PREFIX.length;
        }
    }
    put(&out, slice_range(message, at, message.length));
    return built(&out);
}

// params.rs:327-335
struct slice_list params_controls(struct slice kind) {
    if (slice_is(kind, "color"))
        return LIST_OF(struct slice_list, TEXT("color"), TEXT("token"), TEXT("select"), TEXT("none"));
    if (slice_is(kind, "length"))
        return LIST_OF(struct slice_list, TEXT("slider"), TEXT("stepper"), TEXT("token"), TEXT("select"),
                       TEXT("none"));
    if (slice_is(kind, "number"))
        return LIST_OF(struct slice_list, TEXT("slider"), TEXT("stepper"), TEXT("select"), TEXT("none"));
    if (slice_in(kind, "duration", "easing"))
        return LIST_OF(struct slice_list, TEXT("slider"), TEXT("token"), TEXT("select"), TEXT("none"));
    return LIST_OF(struct slice_list, TEXT("token"), TEXT("select"), TEXT("none"));
}
