// contract/lower/src/theme/packages.rs
#include "../lower.h"

static const struct slice PACKAGES_BASE_1[] = {
    TEXT("space.xs"),  TEXT("space.sm"),  TEXT("space.md"),  TEXT("space.lg"),    TEXT("space.xl"),
    TEXT("radius.sm"), TEXT("radius.md"), TEXT("radius.lg"), TEXT("radius.full"),
};
const struct slice_list PACKAGES_BASE = {(void *)PACKAGES_BASE_1, 9, 0};

// packages.rs:46-50
struct size_u32_pair_option packages_band(uint32_t line) {
    if (!(line >= PACKAGES_LINE && line < LOWER_PARAMS_LINE))
        return (struct size_u32_pair_option){};
    return (struct size_u32_pair_option){true,
                                         {(line - PACKAGES_LINE) / BAND, (line - PACKAGES_LINE) % BAND}};
}

// packages.rs:54-62
struct syntax_span_option packages_span(struct u32_list sources, uint32_t line, uint32_t col) {
    if (!(line >= PACKAGES_LINE && line < LOWER_PARAMS_LINE))
        return (struct syntax_span_option){};
    size_t band = (line - PACKAGES_LINE) / BAND;
    if (band >= sources.count)
        return (struct syntax_span_option){};
    uint32_t source_id = sources.at[band];
    line = (line - PACKAGES_LINE) % BAND;
    return (struct syntax_span_option){true, syntax_span_at(line, col, col, source_id)};
}

// packages.rs:66-68
struct slice packages_namespace(struct slice package) {
    struct slice before, after;
    return slice_rsplit_once(package, TEXT("/"), &before, &after) ? after : package;
}

// packages.rs:72-76
bool packages_shared(struct slice word) {
    return slice_list_has(PACKAGES_BASE, word) || roles_role(word).some
           || roles_role(format("-exact-{}", word)).some;
}

// packages.rs:78-80
struct syntax_span packages_at(const struct design_source *source, uint32_t line, uint32_t col) {
    return syntax_span_at(line, col, col, source->source_id);
}

static struct lower_error packages_refuse(const struct design_source *source, struct slice id, uint32_t line,
                                          uint32_t col, struct slice message) {
    return (struct lower_error){id, message, packages_at(source, line, col)};
}

static void packages_block(struct lower_error_list *refused, const struct design_source *source,
                           struct slice package, struct syntax_at_slice name, struct slice why) {
    PUSH(refused,
         packages_refuse(source, TEXT("forma-package-block"), name.line, name.col,
                         format("`{}` in the package `{}`'s design is {}", name.value, package, why)));
}

static void packages_name_check(struct lower_error_list *refused, const struct design_source *source,
                                struct slice ns, struct syntax_token_list tokens, struct slice what,
                                bool *ok) {
    EACH (t, tokens) {
        struct slice name = t->name.value;
        if (!slice_starts(name, format("{}.", ns)) || slice_list_has(PACKAGES_BASE, name)) {
            *ok = false;
            PUSH(refused,
                 packages_refuse(
                     source, TEXT("forma-package-name"), t->name.line, t->name.col,
                     format("`{}`: a package's {} is named under its package (`{}.…`){}", name, what, ns,
                            packages_shared(name) ? TEXT("; a role or base name is the app's to set")
                                                  : TEXT(""))));
        }
    }
}

// The token's name, value and `when` lines move into the package's band.
static struct syntax_token packages_lined(struct syntax_token token, uint32_t band) {
    token.name.line += band;
    token.value.line += band;
    EACH (w, token.whens) {
        w->line += band;
        w->value.line += band;
    }
    return token;
}

// packages.rs:87-207
struct design_option_lower_error_list_pair packages_merge(struct design_option design,
                                                          struct design_source_list packages) {
    if (!packages.count)
        return (struct design_option_lower_error_list_pair){design, {}};
    struct lower_error_list refused = {};
    struct design merged = design.some ? design.value : (struct design){};
    struct slice_list own = {};
    struct slice_list own_icons = {};
    EACH (t, merged.tokens)
        PUSH(&own, t->name.value);
    EACH (t, merged.icons)
        PUSH(&own_icons, t->name.value);
    for (uint32_t k = 0; k < packages.count; k++) {
        const struct design_source *source = &packages.at[k];
        struct slice package = source->package.some ? source->package.value : (struct slice){};
        struct slice ns = packages_namespace(package);
        struct forma_diagnostic_list diagnostics = {};
        struct design parsed = {};
        if (!syntax_parse(source->text, &parsed, &diagnostics)) {
            EACH (d, diagnostics) {
                PUSH(&refused, packages_refuse(source, d->id, d->line, d->col, d->message));
            }
            continue;
        }
        if (k >= (LOWER_PARAMS_LINE - PACKAGES_LINE) / BAND || slice_lines(source->text).count >= BAND) {
            PUSH(&refused,
                 packages_refuse(source, TEXT("forma-package-block"), 1, 1,
                                 format("the package `{}`'s design: an app reads at most {} package designs "
                                        "of at most {} lines each",
                                        package, (LOWER_PARAMS_LINE - PACKAGES_LINE) / BAND, BAND - 1)));
            continue;
        }
        bool ok = true;
        if (!slice_equal(parsed.name, ns)) {
            ok = false;
            PUSH(&refused,
                 packages_refuse(source, TEXT("forma-package-name"), 1, 1,
                                 format("the package `{}`'s design is `forma {}`; a package's design is "
                                        "named for its package: `forma {}`",
                                        package, parsed.name, ns)));
        }
        // What only the app may declare, and what packages don't carry yet.
        // A component's params are a package's (LLP 1121 stage 12 B1): named
        // `<package>/<file>#Name` by its design's home (`params::design_tokens`).
        EACH (a, parsed.axes) {
            ok = false;
            packages_block(
                &refused, source, package, a->name,
                TEXT("an axis: axes are the app's alone; the app declares it and the package's `when` lines "
                     "name it"));
        }
        EACH (d, parsed.dials) {
            ok = false;
            packages_block(&refused, source, package, d->name, TEXT("a dial: dials are the app's alone"));
        }
        EACH (t, parsed.params) {
            ok = false;
            packages_block(
                &refused, source, package, t->name,
                TEXT("a `params` line: a param's value is the app's to set, in the app's design; a package "
                     "declares its components' params and their defaults (`component … params`)"));
        }
        if (parsed.exports.some) {
            EACH (e, parsed.exports.value) {
                ok = false;
                packages_block(
                    &refused, source, package, *e,
                    TEXT("an `exports` line: what a build keeps of a package's tokens is D7's rule, as for "
                         "the app's"));
            }
        }
        // Its icons are named under its namespace as its tokens are (stage 13).
        packages_name_check(&refused, source, ns, parsed.tokens, TEXT("token"), &ok);
        packages_name_check(&refused, source, ns, parsed.icons, TEXT("icon"), &ok);
        if (!ok)
            continue;
        uint32_t band = PACKAGES_LINE + k * BAND;
        // The app's definition is the token, whole; and the icon (stage 13).
        EACH (t, parsed.tokens) {
            if (!slice_list_has(own, t->name.value)) {
                PUSH(&merged.tokens, packages_lined(*t, band));
            }
        }
        EACH (t, parsed.icons) {
            if (!slice_list_has(own_icons, t->name.value)) {
                PUSH(&merged.icons, packages_lined(*t, band));
            }
        }
    }
    return (struct design_option_lower_error_list_pair){{true, merged}, refused};
}

// packages.rs:211-230
struct slice packages_unband(struct slice message) {
    struct builder out = {};
    struct slice rest = message;
    uint32_t at;
    while ((at = slice_find(rest, TEXT("line "), 0)) != NONE) {
        struct slice tail = slice_from(rest, at + 5);
        put(&out, slice_to(rest, at + 5));
        uint32_t end = 0;
        while (end < tail.length && is_ascii_digit((unsigned char)tail.at[end]))
            end++;
        uint32_t n;
        if (slice_u32(slice_to(tail, end), &n) && n >= PACKAGES_LINE && n < LOWER_PARAMS_LINE)
            put_format(&out, "{}", (n - PACKAGES_LINE) % BAND);
        else
            put(&out, slice_to(tail, end));
        rest = slice_from(tail, end);
    }
    put(&out, rest);
    return built(&out);
}
