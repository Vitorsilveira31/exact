// forma/src/edit/declarations.rs
#include "edit.h"

struct slice_option forma_role_key(const struct vocab *vocab, struct slice name) {
    struct slice_option bare = forma_exact_role(name), exact = {};
    EACH (role, vocab->roles) {
        if (!slice_equal_ignore_case(role->name, bare.some ? bare.value : name))
            continue;
        if (role->system && !bare.some)
            return (struct slice_option){true, role->name};
        if (!role->system && !exact.some)
            exact = (struct slice_option){true, role->name};
    }
    return exact;
}

struct declaration_match {
    const struct syntax_at_slice *name;
    const struct dial *dial;
    struct slice_list locations;
};

static void found(struct declaration_match *matches, const struct syntax_at_slice *name,
                  const struct dial *dial) {
    struct slice kind = dial ? TEXT("dial") : TEXT("token");
    PUSH(&matches->locations, format("{} `{}:{}` at line {}", kind, kind, name->value, name->line));
    matches->name = name;
    matches->dial = dial;
}

bool forma_edit_resolve(struct slice before, struct slice name, struct slice value, const struct vocab *vocab,
                        struct slice *authored, bool *dial, uint32_t *line, struct slice *error) {
    struct design design;
    struct forma_diagnostic_list errors = {};
    if (!syntax_parse(before, &design, &errors)) {
        *error = errors.count ? errors.at[0].message : TEXT("could not parse the design");
        return false;
    }
    struct slice key = name;
    bool dial_only = slice_strip_prefix(name, TEXT("dial:"), &key);
    bool token_only = !dial_only && slice_strip_prefix(name, TEXT("token:"), &key);
    struct declaration_match matches = {};
    if (!token_only)
        EACH (d, design.dials)
            if (slice_equal(d->name.value, key))
                found(&matches, &d->name, d);
    if (!dial_only) {
        struct slice_option role = token_only ? (struct slice_option){} : forma_role_key(vocab, key);
        EACH (token, design.tokens) {
            struct slice text = token->name.value;
            if (role.some) {
                struct slice_option other = forma_role_key(vocab, text);
                if (other.some && slice_equal(role.value, other.value))
                    found(&matches, &token->name, nullptr);
            } else if (slice_equal(text, key))
                found(&matches, &token->name, nullptr);
        }
    }
    if (!matches.name) {
        *error = format("no token or dial `{}`; use its declared name", name);
        return false;
    }
    if (matches.locations.count > 1) {
        *error = format("`{}` is ambiguous between {}. Use a qualified declaration name.",
                        name, slice_join(matches.locations, TEXT(" and ")));
        return false;
    }
    const struct dial *d = matches.dial;
    if (d && !d->range.some && d->kind != DIAL_KIND_COLOR && !slice_is(value, "inherit")) {
        *error = format("`{}` needs a closed range. Declare `in low..high` in app.forma before authoring this dial.",
                        d->name.value);
        return false;
    }
    *dial = d != nullptr;
    *authored = matches.name->value;
    *line = matches.name->line;
    return true;
}
