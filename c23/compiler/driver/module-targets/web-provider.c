// contract/cli/src/module_targets/web_provider.rs
#include "../driver.h"

static bool web_provider_with_entry(struct web_provider provider, struct slice_list *observed,
                                    struct web_provider *out, struct slice *error);
static struct web_provider_slice_result_option web_provider_select_installed_provider(
    struct slice app, const struct manifest *manifest, const struct selected_declaration *interface,
    bool (*covers)(void *context, const struct json *), void *covers_context,
    struct web_provider_option (*installed)(void *context, struct slice), void *installed_context);

// The state that `installed` reads: the app, what it records as consulted, and the interface's name
// that a provider must cover.
struct web_provider_installed_context {
    struct slice app;
    struct slice_list *observed;
    struct slice name;
};

static struct web_provider_slice_result web_provider_ok(struct web_provider provider) {
    return (struct web_provider_slice_result){.ok = true, .value = provider};
}

static struct web_provider_slice_result web_provider_err(struct slice error) {
    return (struct web_provider_slice_result){.ok = false, .error = error};
}

static struct web_provider_slice_result_option web_provider_some(struct web_provider_slice_result result) {
    return (struct web_provider_slice_result_option){.some = true, .value = result};
}

// The text of a member, when the member is text.
static bool web_provider_text_member(const struct json *json, struct slice key, struct slice *out) {
    struct json member = json_member(json, key);
    *out = (struct slice){};
    return json_is_text(&member, out);
}

static bool web_provider_is_operator(char c) {
    return c == '<' || c == '>' || c == '=' || c == '~' || c == '^';
}

// Whether every byte of `text` is a comparison operator; the empty text is.
static bool web_provider_all_operators(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++) {
        if (!web_provider_is_operator(text.at[i]))
            return false;
    }
    return true;
}

// The text without the leading `v` and `=` characters.
static struct slice web_provider_trim_version(struct slice text) {
    while (text.length && (text.at[0] == 'v' || text.at[0] == '='))
        text = slice_from(text, 1);
    return text;
}

// An npm bare version is exact, and a partial one an x-range. A `v` after
// an operator is dropped.
struct slice web_provider_partial(struct slice word) {
    uint32_t operator_length = 0;
    while (operator_length < word.length && web_provider_is_operator(word.at[operator_length]))
        operator_length++;
    struct slice operator = slice_to(word, operator_length);
    struct slice bare = slice_from(word, operator_length);
    while (bare.length && bare.at[0] == 'v')
        bare = slice_from(bare, 1);
    uint32_t core_length = 0;
    while (core_length < bare.length && bare.at[core_length] != '-' && bare.at[core_length] != '+')
        core_length++;
    struct slice core = slice_to(bare, core_length);
    bool wildcard = false;
    uint32_t dots = 0;
    for (uint32_t i = 0; i < core.length; i++) {
        wildcard |= core.at[i] == 'x' || core.at[i] == 'X' || core.at[i] == '*';
        dots += core.at[i] == '.';
    }
    if ((operator.length && !slice_is(operator, "=")) || wildcard)
        return format("{}{}", operator, bare);
    if (bare.length == 0 || !is_ascii_digit(bare.at[0]))
        return word;
    // One or two pieces before the first `-` or `+`: an x-range.
    if (dots < 2)
        return format("{}.*", core);
    return format("={}", bare);
}

// An `implements` value's interface and range: `@scope/name@range`.
struct slice_slice_pair web_provider_implemented(struct slice specifier) {
    uint32_t scoped = specifier.length > 0 && specifier.at[0] == '@' ? 1 : 0;
    uint32_t at = slice_find(specifier, TEXT("@"), scoped);
    if (at == NONE)
        return (struct slice_slice_pair){specifier, {}};
    return (struct slice_slice_pair){slice_to(specifier, at), slice_from(specifier, at + 1)};
}

// Whether `version` is in an npm range: `||` alternatives of space-separated
// comparators (an operator may stand apart from its version), a hyphen
// range, or a partial version as an x-range.
bool web_provider_satisfies(struct slice version, struct slice range, bool *out, struct slice *error) {
    struct slice text = web_provider_trim_version(slice_trim(version));
    struct semver parsed = {};
    if (!semver_parse(text, &parsed, error))
        return false;
    struct slice_list alternatives = slice_split(range, TEXT("||"));
    EACH (alternative, alternatives) {
        struct slice_list words = {};
        struct slice_list pieces = slice_split_whitespace(*alternative);
        EACH (word, pieces) {
            struct slice *last = LAST(words);
            if (last && web_provider_all_operators(*last))
                *last = format("{}{}", *last, *word);
            else
                PUSH(&words, *word);
        }
        struct slice_list comparators = {};
        if (words.count == 0) {
            PUSH(&comparators, TEXT("*"));
        } else if (words.count == 3 && slice_is(words.at[1], "-")) {
            // A partial upper bound is inclusive of its whole range, as `<=` reads it.
            PUSH(&comparators, format(">={}", web_provider_trim_version(words.at[0])));
            PUSH(&comparators, format("<={}", web_provider_trim_version(words.at[2])));
        } else {
            EACH (word, words)
                PUSH(&comparators, web_provider_partial(*word));
        }
        struct semver_range req = {};
        if (!semver_range_parse(slice_join(comparators, TEXT(", ")), &req, error))
            return false;
        if (semver_range_has(req, parsed)) {
            *out = true;
            return true;
        }
    }
    *out = false;
    return true;
}

// Whether a manifest entry is the web implementation of the interface named by `context`.
static bool web_provider_covers(void *context, const struct json *json) {
    const struct slice *name = context;
    struct slice kind = {}, implements = {};
    if (!web_provider_text_member(json, TEXT("kind"), &kind) || !slice_is(kind, "implementation"))
        return false;
    if (!web_provider_text_member(json, TEXT("implements"), &implements)
        || !slice_equal(web_provider_implemented(implements).first, *name))
        return false;
    struct json targets = json_member(json, TEXT("targets"));
    struct json_list *list = json_is_array(&targets);
    if (!list)
        return false;
    EACH (target, *list) {
        struct slice text = {};
        if (json_is_text(target, &text) && slice_is(text, "web"))
            return true;
    }
    return false;
}

// A provider declared by an installed package: its `exact.json`, read through the resolver.
static struct web_provider_option web_provider_installed(void *context, struct slice specifier) {
    struct web_provider_installed_context *c = context;
    struct slice_list discarded = {};
    struct slice_list *consulted = c->observed ? c->observed : &discarded;
    struct resolve_resolved resolved = {};
    struct slice_slice_pair resolve_error = {};
    if (!resolve_view(specifier, c->app, consulted, true, &resolved, &resolve_error))
        return (struct web_provider_option){};
    struct slice_option file_name = path_file_name(resolved.key);
    if (!file_name.some || !slice_is(file_name.value, "exact.json"))
        return (struct web_provider_option){};
    struct slice text = {};
    struct file_error read_error = {};
    if (!resolve_resolved_read(&resolved, c->app, &text, &read_error))
        return (struct web_provider_option){};
    struct json declaration = {};
    struct slice parse_error = {};
    if (!json_parse(text, &declaration, &parse_error))
        return (struct web_provider_option){};
    if (!web_provider_covers(&c->name, &declaration))
        return (struct web_provider_option){};
    return (struct web_provider_option){
        .some = true,
        .value =
            {
                .identity = {specifier, map_plan_digest(bytes_of_text(text))},
                .file = resolved.key,
                .declaration = declaration,
            },
    };
}

// The package a named implementation belongs to: the text before the `/` that follows the
// `scoped` leading part (a scope), or the whole text.
static struct slice web_provider_package_of(struct slice named, uint32_t scoped) {
    uint32_t seen = 0;
    for (uint32_t i = 0; i < named.length; i++) {
        if (named.at[i] != '/')
            continue;
        if (seen == scoped)
            return slice_to(named, i);
        seen++;
    }
    return named;
}

// A selected provider's declared JavaScript entry, beside its declaration,
// is a file: every selection is refused without it, whether or not the plan
// reaches an extension the bundle would load it for.
static bool web_provider_with_entry(struct web_provider provider, struct slice_list *observed,
                                    struct web_provider *out, struct slice *error) {
    struct json sources = json_member(&provider.declaration, TEXT("sources"));
    struct json javascript = json_member(&sources, TEXT("javascript"));
    struct json *first = json_at(&javascript, 0);
    struct slice file = {};
    if (!first || !json_is_text(first, &file)) {
        *out = provider;
        return true;
    }
    struct slice_option parent = path_parent(provider.file);
    struct slice entry = path_join(parent.some ? parent.value : (struct slice){}, file);
    if (observed)
        PUSH(observed, entry);
    if (path_is_file(entry)) {
        *out = provider;
        return true;
    }
    struct slice name = provider.identity.name;
    *error =
        format("bake-implementation-missing: {} declares {} as its web JavaScript, and {} is not a file; "
               "restore it or reinstall {}",
               name, file, entry, name);
    return false;
}

static struct web_provider_slice_result_option web_provider_select_installed_provider(
    struct slice app, const struct manifest *manifest, const struct selected_declaration *interface,
    bool (*covers)(void *context, const struct json *), void *covers_context,
    struct web_provider_option (*installed)(void *context, struct slice), void *installed_context) {
    struct slice name = interface->name;
    struct json_option package_views = package_views_read(path_join(app, TEXT("package.json")));
    struct json dependencies = package_views.some ? package_views.value : (struct json){};

    struct json implementations = json_member(&manifest->json, TEXT("implementations"));
    struct json implementation = json_member(&implementations, name);
    struct json web = json_member(&implementation, TEXT("web"));
    struct slice named = {};
    if (json_is_text(&web, &named)) {
        // A workspace member selects only what its own manifest declares,
        // before any installation, local or hoisted, is read.
        uint32_t scoped = named.length > 0 && named.at[0] == '@' ? 1 : 0;
        struct slice package = web_provider_package_of(named, scoped);
        if (!resolve_member_declares(app, package)) {
            return web_provider_some(web_provider_err(format(
                "bake-implementation-missing: app.json names {} for {} on web, and {} does not declare `{}`; "
                "add it to dependencies",
                named, name, path_join(app, TEXT("package.json")), package)));
        }
        struct web_provider_option found = installed(installed_context, named);
        if (found.some)
            return web_provider_some(web_provider_ok(found.value));
        return web_provider_some(
            web_provider_err(format("bake-implementation-missing: app.json names {} for {} on web; "
                                    "install a provider that implements it for web",
                                    named, name)));
    }

    struct json direct_member = json_member(&dependencies, TEXT("dependencies"));
    struct slice_json_map *direct_map = json_is_object(&direct_member);
    struct web_provider_option direct = {};
    if (direct_map) {
        EACH (entry, *direct_map) {
            if (slice_equal(entry->key, name))
                continue;
            struct web_provider_option found = installed(installed_context, entry->key);
            if (!found.some)
                continue;
            if (!direct.some) {
                direct = found;
                continue;
            }
            return web_provider_some(
                web_provider_err(format("bake-implementation-ambiguous: {} and {} each implement {} for web; "
                                        "name one in app.json implementations",
                                        direct.value.identity.name, found.value.identity.name, name)));
        }
    }
    if (direct.some)
        return web_provider_some(web_provider_ok(direct.value));

    // An interface that carries no implementation of itself is answered by
    // its substitutes; one that carries some, none for web, has no web provider.
    const struct endorsed *selected = nullptr;
    EACH (row, interface->endorsed) {
        if (!covers(covers_context, &row->json))
            continue;
        if (!selected) {
            selected = row;
            continue;
        }
        return web_provider_some(web_provider_err(
            format("bake-implementation-ambiguous: {}/{} and {}/{} each implement {} for web; "
                   "name one in app.json implementations",
                   name, selected->subpath, name, row->subpath, name)));
    }
    if (!selected) {
        struct slice_list targets = {};
        EACH (row, interface->endorsed) {
            struct slice implements = {};
            if (!web_provider_text_member(&row->json, TEXT("implements"), &implements)
                || !slice_equal(web_provider_implemented(implements).first, name))
                continue;
            struct json row_targets = json_member(&row->json, TEXT("targets"));
            struct json_list *list = json_is_array(&row_targets);
            if (!list)
                continue;
            EACH (target, *list) {
                struct slice text = {};
                if (json_is_text(target, &text))
                    PUSH(&targets, text);
            }
        }
        SORT(&targets, slice_order);
        DEDUP(&targets, slice_order);
        if (!targets.count)
            return (struct web_provider_slice_result_option){};
        return web_provider_some(web_provider_err(
            format("bake-implementation-missing: {} carries implementations for {}, none for web; "
                   "install a provider that implements {} for web and name it in app.json implementations",
                   name, slice_join(targets, TEXT(", ")), name)));
    }
    return web_provider_some(web_provider_ok((struct web_provider){
        .identity = {format("{}/{}", name, selected->subpath), selected->digest},
        .file = selected->file,
        .declaration = selected->json,
    }));
}

// web_provider.rs:11-28
struct size_web_provider_slice_result_map web_provider_source_web_providers(
    struct slice app, const struct manifest *manifest, const struct sources_sources *sources,
    struct size_list indices, struct slice_list *observed) {
    struct size_web_provider_slice_result_map map = {};
    EACH (index, indices) {
        struct slice_selected_declaration_pair_option found =
            module_targets_source_interface(sources, *index);
        if (!found.some)
            continue;
        struct web_provider_slice_result_option selected =
            web_provider_select_web_provider(app, manifest, &found.value.second, observed);
        if (!selected.some)
            continue;
        size_web_provider_slice_result_map_put(&map, *index, selected.value);
    }
    return map;
}

// web_provider.rs:31-33
struct provider_identity web_provider_identity(const struct web_provider *self) {
    return self->identity;
}

// web_provider.rs:35-37
bool web_provider_requirements(const struct web_provider *self, struct package_requirements *out,
                               struct slice *error) {
    return package_requirements_provider(&self->declaration, out, error);
}

// web_provider.rs:40-100
struct web_provider_slice_result_option web_provider_select_web_provider(
    struct slice app, const struct manifest *manifest, const struct selected_declaration *interface,
    struct slice_list *observed) {
    struct slice name = interface->name;
    struct web_provider_installed_context installed_context = {app, observed, name};
    struct web_provider_slice_result_option selected = web_provider_select_installed_provider(
        app, manifest, interface, web_provider_covers, &name, web_provider_installed, &installed_context);
    if (!selected.some)
        return (struct web_provider_slice_result_option){};
    struct web_provider_slice_result result = selected.value;
    if (!result.ok)
        return selected;
    struct web_provider provider = {};
    struct slice error = {};
    if (!web_provider_with_entry(result.value, observed, &provider, &error))
        return web_provider_some(web_provider_err(error));

    struct slice implements = {};
    web_provider_text_member(&provider.declaration, TEXT("implements"), &implements);
    struct slice range = slice_trim(web_provider_implemented(implements).second);
    if (!range.length) {
        return web_provider_some(web_provider_err(
            format("bake-implementation-mismatch: {} implements `{}`, which names no version range of {}; "
                   "write `{}@<range>`",
                   provider.identity.name, implements, name, name)));
    }
    if (!interface->version.length)
        return web_provider_some(web_provider_ok(provider));
    bool matches = false;
    if (!web_provider_satisfies(interface->version, range, &matches, &error)) {
        return web_provider_some(web_provider_err(
            format("bake-implementation-mismatch: {} implements {}, which is not a version range of {} ({})",
                   provider.identity.name, implements, name, error)));
    }
    if (!matches) {
        return web_provider_some(web_provider_err(
            format("bake-implementation-mismatch: {} implements {}, and the installed {} is {}",
                   provider.identity.name, implements, name, interface->version)));
    }
    return web_provider_some(web_provider_ok(provider));
}
