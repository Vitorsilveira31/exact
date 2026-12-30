// contract/lower/src/theme/packages.rs
#include "../lower.h"

LIST(package_token_lists, struct syntax_token_list);

// A package's design as it parses; an empty one when it does not parse (its check says why).
static struct design packages_parsed(struct slice text) {
    struct forma_diagnostic_list diagnostics = {};
    struct design parsed = {};
    if (!syntax_parse(text, &parsed, &diagnostics))
        return (struct design){};
    return parsed;
}

static bool packages_has(struct syntax_token_list tokens, struct slice name) {
    EACH (t, tokens)
        if (slice_equal(t->name.value, name))
            return true;
    return false;
}

static const struct syntax_token *packages_find(struct syntax_token_list tokens, struct slice name) {
    EACH (t, tokens)
        if (slice_equal(t->name.value, name))
            return t;
    return nullptr;
}

static const struct forma_check_checked *packages_checked(const struct folding *folding, struct slice name) {
    EACH (t, folding->tokens)
        if (slice_equal(t->name, name))
            return t;
    return nullptr;
}

static bool packages_sibling(struct param_token_list params, const struct param_token *p, struct slice name) {
    EACH (q, params)
        if (slice_equal(q->identity, p->identity) && slice_equal(q->token, name))
            return true;
    return false;
}

// Whether `name` is foreign to the package of `p`: not its own token or icon, not shared, not a sibling param.
static bool packages_foreign(struct syntax_token_list own_tokens, struct syntax_token_list own_icons,
                             struct param_token_list params, const struct param_token *p, struct slice name) {
    return !packages_has(own_tokens, name) && !packages_has(own_icons, name) && !packages_shared(name)
           && !packages_sibling(params, p, name);
}

static struct lower_error packages_refusal(const struct design_source *source, struct slice id, uint32_t line,
                                           uint32_t col, struct slice message) {
    return (struct lower_error){id, message, packages_at(source, line, col)};
}

static void packages_token_wrong(struct lower_error_list *refused, struct slice token,
                                 struct syntax_span span, struct slice what) {
    PUSH(refused,
         (struct lower_error){TEXT("forma-unknown-token"),
                              format("`{}` names {}: a package's token names its own tokens, roles and "
                                     "base names only, and no dial",
                                     token, what),
                              span});
}

static void packages_param_wrong(struct lower_error_list *refused, const struct param_token *p,
                                 struct slice what) {
    PUSH(refused,
         (struct lower_error){TEXT("forma-unknown-token"),
                              format("`{}`'s default names {}: a package's param names its package's own "
                                     "tokens, roles, base names and its component's params only, and no dial",
                                     p->full, what),
                              p->param.default_span});
}

// packages.rs:232-395
struct lower_error_list packages_references(const struct folding *folding, struct design_source_list packages,
                                            struct param_token_list all, struct slice_list identities) {
    struct lower_error_list refused = {};
    struct package_token_lists declared = {};
    struct package_token_lists icons = {};
    EACH (source, packages) {
        struct design parsed = packages_parsed(source->text);
        PUSH(&declared, parsed.tokens);
        PUSH(&icons, parsed.icons);
    }
    // A package's icon names only its own package's icons (stage 13), as
    // its tokens name only its tokens: one the app overrides is still its
    // own to name.
    for (uint32_t band = 0; band < packages.count; band++) {
        const struct design_source *source = &packages.at[band];
        struct slice package = source->package.some ? source->package.value : (struct slice){};
        EACH (t, icons.at[band]) {
            struct slice whole = slice_trim(t->value.value);
            if (slice_contains(whole, TEXT("(")) || packages_has(icons.at[band], whole))
                continue;
            PUSH(&refused,
                 packages_refusal(source, TEXT("forma-unknown-token"), t->name.line, t->name.col,
                                  format("`{}` names `{}`, an icon that isn't the package `{}`'s: a "
                                         "package's icon names its own icons only",
                                         t->name.value, whole, package)));
        }
    }
    struct slice_list tokens = {};
    EACH (t, folding->design.tokens)
        PUSH(&tokens, t->name.value);
    for (uint32_t i = 0; i < folding->tokens.count && i < folding->design.tokens.count; i++) {
        const struct forma_check_checked *checked = &folding->tokens.at[i];
        const struct syntax_token *token = &folding->design.tokens.at[i];
        uint32_t line = token->name.line;
        if (!(line >= PACKAGES_LINE && line < LOWER_PARAMS_LINE))
            continue;
        uint32_t band = (line - PACKAGES_LINE) / BAND;
        if (band >= packages.count)
            continue;
        const struct design_source *source = &packages.at[band];
        struct slice package = source->package.some ? source->package.value : (struct slice){};
        struct syntax_span span = packages_at(source, (line - PACKAGES_LINE) % BAND, token->name.col);
        struct slice_list named = {};
        EXTEND(&named, checked->names);
        EXTEND(&named, checked->pairs);
        EACH (name, named)
            if (!packages_has(declared.at[band], *name) && !packages_shared(*name))
                packages_token_wrong(&refused, token->name.value, span,
                                     format("`{}`, a token that isn't the package `{}`'s", *name, package));
        EACH (dial, checked->reads)
            packages_token_wrong(&refused, token->name.value, span, format("the dial `{}`", *dial));
        // A whole alias of a profile's colour, as written.
        const struct syntax_token *written = packages_find(declared.at[band], token->name.value);
        if (!written)
            continue;
        for (uint32_t v = 0; v <= written->whens.count; v++) {
            struct slice value = v == 0 ? written->value.value : written->whens.at[v - 1].value.value;
            struct slice whole = slice_trim(value);
            if (slice_list_has(tokens, whole) && !packages_has(declared.at[band], whole)
                && !packages_shared(whole) && !slice_list_has(checked->names, whole))
                packages_token_wrong(&refused, token->name.value, span,
                                     format("`{}`, a token that isn't the package `{}`'s", whole, package));
        }
    }
    // A package design's component params: a default names what the package's tokens may, and
    // its own component's params besides, said at the default in the package's file.
    struct params_resolver resolver = params_resolver_new(all, identities);
    struct slice_syntax_token_ref_map set_by_app = params_resolver_lines(&resolver, &folding->design);
    for (uint32_t band = 0; band < packages.count; band++) {
        const struct design_source *source = &packages.at[band];
        struct param_token_list params = params_design_tokens(source).first;
        struct slice package = source->package.some ? source->package.value : (struct slice){};
        EACH (p, params) {
            // The app's lines are indexed by token and resolved once. One the app sets,
            // by a name only it answers, is the app's value, which names the app's.
            if (slice_syntax_token_ref_map_has(set_by_app, p->token))
                continue;
            // What its fold read (an icon param's is on `icons`, with none).
            const struct forma_check_checked *checked = packages_checked(folding, p->token);
            struct slice_list names = {};
            if (checked) {
                EXTEND(&names, checked->names);
                EXTEND(&names, checked->pairs);
            }
            EACH (name, names)
                if (packages_foreign(declared.at[band], icons.at[band], params, p, *name)) {
                    struct slice shown = params_shown(*name, params);
                    packages_param_wrong(
                        &refused, p, format("`{}`, a token that isn't the package `{}`'s", shown, package));
                }
            if (checked) {
                EACH (dial, checked->reads)
                    packages_param_wrong(&refused, p, format("the dial `{}`", *dial));
            }
            // A whole alias as written: a profile colour's is folded as `transparent`, naming
            // none, and an icon param's names an icon; a literal (`icon(sf "…")`) names
            // nothing.
            struct slice whole = slice_trim(p->param.default_);
            bool named_whole =
                packages_has(folding->design.tokens, whole) || packages_has(folding->design.icons, whole);
            if (named_whole && packages_foreign(declared.at[band], icons.at[band], params, p, whole)
                && !slice_list_has(names, whole)) {
                struct slice shown = params_shown(whole, params);
                packages_param_wrong(
                    &refused, p,
                    format("`{}`, a token or icon that isn't the package `{}`'s", shown, package));
            }
        }
    }
    return refused;
}

static void packages_library_push(struct lower_lowerer *self, struct slice package, struct slice name,
                                  struct syntax_span span) {
    lower_lowerer_own_push(
        self,
        (struct lower_error){TEXT("forma-package-unknown"),
                             format("`{}` is under the library package `{}`'s namespace, which defines no "
                                    "`{}`: a library's names are its API, so a renamed or removed one fails "
                                    "the build",
                                    name, package, name),
                             span});
}

// A name under the library package's namespace, which the package's design doesn't declare.
static bool packages_unknown(struct slice ns, struct slice_list declared, struct slice name) {
    return slice_starts(name, format("{}.", ns)) && !slice_list_has(declared, name) && !scale_is_base(name);
}

// packages.rs:400-413
bool lower_lowerer_package_references(struct lower_lowerer *self, const struct folding *folding,
                                      const struct ast_file *file) {
    struct param_token_list all = params_tokens(file);
    struct slice_list identities = params_identities(file);
    struct lower_error_list wrong = packages_references(folding, file->package_designs, all, identities);
    bool any = wrong.count > 0;
    EACH (e, wrong)
        lower_lowerer_own_push(self, *e);
    return any;
}

// packages.rs:419-491
struct design_theme_origin_pair_option lower_lowerer_design(struct lower_lowerer *self,
                                                            const struct ast_file *file) {
    struct design_option app = {};
    struct theme_origin origin = {.kind = THEME_ORIGIN_INLINE};
    struct design_theme_origin_pair_option found = lower_lowerer_app_design(self, file);
    if (found.some) {
        app = (struct design_option){true, found.value.first};
        origin = found.value.second;
    } else if (file->design.some) {
        // The app's design was refused: its packages' are not folded.
        return (struct design_theme_origin_pair_option){};
    }
    // A name under a library package's namespace that the package
    // doesn't define (LLP 1139 D8): its names are its API. An app design
    // line setting one, and a Contract row naming one.
    EACH (source, file->package_designs) {
        if (!(source->package.some && slice_list_has(file->library_packages, source->package.value)))
            continue;
        struct slice package = source->package.value;
        struct slice ns = packages_namespace(package);
        // The nine base names are no package's (`space.md` under a
        // package `space` is the app's base override).
        struct slice_list declared = {};
        struct design parsed = packages_parsed(source->text);
        EACH (t, parsed.tokens)
            PUSH(&declared, t->name.value);
        EACH (t, parsed.icons)
            PUSH(&declared, t->name.value);
        if (app.some) {
            // Its icons too (stage 13): an icon override is a line of the app's.
            EACH (t, app.value.tokens)
                if (packages_unknown(ns, declared, t->name.value))
                    packages_library_push(self, package, t->name.value,
                                          lower_lowerer_token_span(self, &origin, t->name.line, t->name.col));
            EACH (t, app.value.icons)
                if (packages_unknown(ns, declared, t->name.value))
                    packages_library_push(self, package, t->name.value,
                                          lower_lowerer_token_span(self, &origin, t->name.line, t->name.col));
        }
        EACH (row, library_rows_naming(file, ns))
            if (packages_unknown(ns, declared, row->first))
                packages_library_push(self, package, row->first, row->second);
    }
    self->cx.package_sources = (struct u32_list){};
    EACH (p, file->package_designs)
        PUSH(&self->cx.package_sources, p->source_id);
    struct design_option_lower_error_list_pair merged = packages_merge(app, file->package_designs);
    EACH (e, merged.second)
        lower_lowerer_own_push(self, *e);
    if (!merged.first.some)
        return (struct design_theme_origin_pair_option){};
    return (struct design_theme_origin_pair_option){true, {merged.first.value, origin}};
}
