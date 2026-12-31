// cli/governs/src/checks.rs
#include "cli-governs-internal.h"

// ---- discover.rs pieces used here ---------------------------------------------------

static struct slice_option package_name(struct slice dir) {
    struct slice_option result = {};
    struct slice text = {};
    struct file_error io = {};
    if (!file_read_text(path_join(dir, TEXT("Cargo.toml")), &text, &io))
        return result;
    struct json manifest_json = {};
    struct slice error = {};
    if (!toml_parse(text, &manifest_json, &error) || manifest_json.kind != JSON_OBJECT)
        return result;
    const struct json *package = json_get(&manifest_json, TEXT("package"));
    if (!package || package->kind != JSON_OBJECT)
        return result;
    const struct json *name = json_get(package, TEXT("name"));
    if (name && name->kind == JSON_STRING) {
        result.some = true;
        result.value = name->string;
    }
    return result;
}

enum governs_ignored : uint8_t { GOVERNS_IGNORED_EXCLUDED, GOVERNS_IGNORED_ONLY, GOVERNS_IGNORED_INCLUDED };

struct governs_named_package {
    struct slice name, dir;
};
LIST(governs_named_package_list, struct governs_named_package);

struct governs_named_kind {
    enum governs_target_kind kind;
    struct slice name;
};
LIST(governs_named_kind_list, struct governs_named_kind);

LIST(governs_kind_list, enum governs_target_kind);
LIST(governs_target_ptr_list, const struct governs_target *);

struct governs_cargo {
    struct slice sub;
    struct governs_named_package_list packages;
    struct governs_kind_list kinds;
    struct slice_list features;
    bool all_features, no_defaults;
    struct governs_named_kind_list named;
    struct slice_option runs_nothing;
    struct slice_list filters, skips;
    bool exact;
    enum governs_ignored ignored;
};

static void split_equals(struct slice word, struct slice *name, struct slice_option *value) {
    *value = (struct slice_option){};
    struct slice before, after;
    if (slice_split_once(word, TEXT("="), &before, &after)
        && (slice_starts(before, TEXT("--")) || slice_is(before, "-F"))) {
        *name = before;
        value->some = true;
        value->value = after;
        return;
    }
    if (slice_starts(word, TEXT("-F")) && word.length > 2) {
        *name = TEXT("-F");
        value->some = true;
        value->value = slice_from(word, 2);
        return;
    }
    *name = word;
}

static bool take_value(const struct slice_list *words, uint32_t *index, struct slice_option inline_value,
                       struct slice name, struct slice *out, struct slice *error) {
    if (inline_value.some) {
        *out = inline_value.value;
        return true;
    }
    if (*index < words->count) {
        *out = words->at[(*index)++];
        return true;
    }
    *error = format("`{}` has no value", name);
    return false;
}

static bool workspace_package_name(struct governs_workspace *workspace, struct slice dir,
                                   struct governs_package **out, struct slice *error) {
    uint32_t *index = slice_u32_map_get(workspace->loaded_index, dir);
    if (index) {
        *out = workspace->loaded.at[*index];
        return true;
    }
    struct governs_package *package = NEW(struct governs_package);
    if (!governs_discover_package(dir, package, error))
        return false;
    PUSH(&workspace->loaded, package);
    slice_u32_map_put(&workspace->loaded_index, dir, workspace->loaded.count - 1);
    *out = package;
    return true;
}

static bool read_workspace(struct slice root, struct governs_workspace *out, struct slice *error);
static bool kinds_has(const struct governs_kind_list *kinds, enum governs_target_kind kind);

static bool read_cargo(struct governs_workspace *self, struct slice_list args, struct governs_cargo *out,
                       struct slice *error) {
    *out = (struct governs_cargo){};
    uint32_t index = 0;
    out->sub = args.count ? args.at[index++] : (struct slice){"", 0};
    struct slice_list packages = {};
    struct slice_option manifest_path = {};
    bool harness = false;
    while (index < args.count) {
        struct slice word = args.at[index++];
        struct slice name = {};
        struct slice_option inline_value = {};
        split_equals(word, &name, &inline_value);
        struct slice value = {};
        if (!harness && slice_is(name, "--")) {
            harness = true;
            continue;
        }
        if (!harness && (slice_is(name, "-p") || slice_is(name, "--package"))) {
            if (!take_value(&args, &index, inline_value, name, &value, error))
                return false;
            PUSH(&packages, value);
        } else if (!harness && slice_is(name, "--manifest-path")) {
            if (!take_value(&args, &index, inline_value, name, &value, error))
                return false;
            manifest_path.some = true;
            manifest_path.value = value;
        } else if (!harness && (slice_is(name, "-F") || slice_is(name, "--features"))) {
            if (!take_value(&args, &index, inline_value, name, &value, error))
                return false;
            struct slice_list flags = slice_split(value, TEXT(","));
            EACH (flag, flags)
                PUSH(&out->features, *flag);
        } else if (!harness && slice_is(name, "--all-features")) {
            out->all_features = true;
        } else if (!harness && slice_is(name, "--no-default-features")) {
            out->no_defaults = true;
        } else if (!harness && slice_is(name, "--test")) {
            if (!take_value(&args, &index, inline_value, name, &value, error))
                return false;
            PUSH(&out->named, ((struct governs_named_kind){GOVERNS_TARGET_TEST, value}));
        } else if (!harness && slice_is(name, "--bin")) {
            if (!take_value(&args, &index, inline_value, name, &value, error))
                return false;
            PUSH(&out->named, ((struct governs_named_kind){GOVERNS_TARGET_BIN, value}));
        } else if (!harness && slice_is(name, "--example")) {
            if (!take_value(&args, &index, inline_value, name, &value, error))
                return false;
            PUSH(&out->named, ((struct governs_named_kind){GOVERNS_TARGET_EXAMPLE, value}));
        } else if (!harness && slice_is(name, "--lib")) {
            PUSH(&out->kinds, GOVERNS_TARGET_LIB);
        } else if (!harness && slice_is(name, "--bins")) {
            PUSH(&out->kinds, GOVERNS_TARGET_BIN);
        } else if (!harness && slice_is(name, "--examples")) {
            PUSH(&out->kinds, GOVERNS_TARGET_EXAMPLE);
        } else if (!harness && slice_is(name, "--tests")) {
            PUSH(&out->kinds, GOVERNS_TARGET_TEST);
        } else if (!harness && slice_is(name, "--all-targets")) {
            PUSH(&out->kinds, GOVERNS_TARGET_LIB);
            PUSH(&out->kinds, GOVERNS_TARGET_BIN);
            PUSH(&out->kinds, GOVERNS_TARGET_TEST);
            PUSH(&out->kinds, GOVERNS_TARGET_EXAMPLE);
        } else if (harness && slice_is(name, "--exact")) {
            out->exact = true;
        } else if (harness && slice_is(name, "--ignored")) {
            out->ignored = GOVERNS_IGNORED_ONLY;
        } else if (harness && slice_is(name, "--include-ignored")) {
            out->ignored = GOVERNS_IGNORED_INCLUDED;
        } else if (harness && slice_is(name, "--skip")) {
            if (!take_value(&args, &index, inline_value, name, &value, error))
                return false;
            PUSH(&out->skips, value);
        } else if ((!harness && slice_in(name, "--no-run", "--doc", "--benches"))
                   || (harness && slice_is(name, "--list")) || slice_is(name, "--bench")) {
            if (!out->runs_nothing.some) {
                out->runs_nothing.some = true;
                out->runs_nothing.value = name;
            }
        } else if ((!harness
                    && slice_in(name, "--target-dir", "--target", "--profile", "-j", "--jobs",
                                "--message-format", "--config", "--exclude"))
                   || (harness
                       && slice_in(name, "--test-threads", "--format", "--logfile", "--shuffle-seed"))
                   || slice_in(name, "--color", "-Z")) {
            if (!take_value(&args, &index, inline_value, name, &value, error))
                return false;
        } else if (!slice_starts(name, TEXT("-"))) {
            PUSH(&out->filters, word);
        }
    }
    uint32_t kept = 0;
    for (uint32_t n = 0; n < out->named.count; n++) {
        struct governs_named_kind entry = out->named.at[n];
        if (!kinds_has(&out->kinds, entry.kind))
            out->named.at[kept++] = entry;
    }
    out->named.count = kept;
    struct governs_workspace *workspace = nullptr;
    if (manifest_path.some) {
        struct slice path = path_join(self->root, manifest_path.value);
        struct slice_option parent = path_parent(path);
        struct slice dir = parent.some ? parent.value : path;
        struct slice_option name = package_name(dir);
        if (name.some) {
            PUSH(&out->packages, ((struct governs_named_package){name.value, dir}));
        } else {
            workspace = NEW(struct governs_workspace);
            struct slice why = {};
            if (!read_workspace(dir, workspace, &why)) {
                struct slice_option stripped = path_strip_prefix(path, self->root);
                *error = format("`--manifest-path {}`: {}", stripped.some ? stripped.value : path, why);
                return false;
            }
        }
    }
    struct governs_workspace *scope = workspace ? workspace : self;
    EACH (name, packages) {
        const struct slice *dir = slice_slice_map_get(scope->packages, *name);
        if (!dir) {
            *error = format("`{}` is not a package of the workspace", *name);
            return false;
        }
        PUSH(&out->packages, ((struct governs_named_package){*name, *dir}));
    }
    return true;
}

// ---- workspace ------------------------------------------------------------------------

bool governs_workspace_read(struct slice root, struct governs_workspace *out, struct slice *error) {
    return read_workspace(root, out, error);
}

static bool read_workspace(struct slice root, struct governs_workspace *out, struct slice *error) {
    *out = (struct governs_workspace){.root = root};
    struct json manifest_json = {};
    struct slice parse_error = {};
    struct slice path = path_join(root, TEXT("Cargo.toml"));
    struct slice text = {};
    struct file_error io = {};
    if (!file_read_text(path, &text, &io)) {
        *error = format("`{}`: {}", path, io.text);
        return false;
    }
    if (!toml_parse(text, &manifest_json, &parse_error)) {
        *error = format("`{}`: {}", path, governs_toml_message(parse_error));
        return false;
    }
    if (manifest_json.kind != JSON_OBJECT) {
        *error = format("`{}`: expected a table", path);
        return false;
    }
    const struct json *workspace = json_get(&manifest_json, TEXT("workspace"));
    const struct json *members = workspace && workspace->kind == JSON_OBJECT
                                     ? json_get(workspace, TEXT("members"))
                                     : nullptr;
    if (!members || members->kind != JSON_ARRAY) {
        *error = TEXT("the root Cargo.toml lists no workspace members");
        return false;
    }
    EACH (member, members->array) {
        if (member->kind != JSON_STRING)
            continue;
        struct slice dir = path_join(root, member->string);
        struct slice_option name = package_name(dir);
        if (!name.some) {
            *error = format("member `{}` has no package name", member->string);
            return false;
        }
        slice_slice_map_put(&out->packages, name.value, dir);
    }
    return true;
}

struct slice_option governs_workspace_package(const struct governs_workspace *workspace, struct slice name) {
    struct slice_option result = {};
    const struct slice *dir = slice_slice_map_get(workspace->packages, name);
    if (dir) {
        result.some = true;
        result.value = *dir;
    }
    return result;
}

static bool filter_matches(const struct governs_cargo *cargo, struct slice filter,
                           const struct governs_test *test) {
    return cargo->exact ? slice_equal(test->name, filter) : slice_contains(test->name, filter);
}

static bool test_runs(const struct governs_cargo *cargo, const struct governs_test *test) {
    bool ignored_ok = cargo->ignored == GOVERNS_IGNORED_EXCLUDED ? !test->ignored
                      : cargo->ignored == GOVERNS_IGNORED_ONLY ? test->ignored
                                                               : true;
    if (!ignored_ok)
        return false;
    if (cargo->filters.count) {
        bool any = false;
        EACH (filter, cargo->filters)
            if (filter_matches(cargo, *filter, test)) {
                any = true;
                break;
            }
        if (!any)
            return false;
    }
    EACH (skip, cargo->skips)
        if (filter_matches(cargo, *skip, test))
            return false;
    return true;
}

static bool kinds_has(const struct governs_kind_list *kinds, enum governs_target_kind kind) {
    EACH (each, *kinds)
        if (*each == kind)
            return true;
    return false;
}

static const char *target_word(enum governs_target_kind kind) {
    switch (kind) {
    case GOVERNS_TARGET_BIN: return "bin";
    case GOVERNS_TARGET_TEST: return "test";
    case GOVERNS_TARGET_EXAMPLE: return "example";
    case GOVERNS_TARGET_LIB: return "library";
    }
    UNREACHABLE("target kind");
}

static bool target_enabled(const struct governs_cargo *cargo, const struct governs_target *target,
                           const struct slice_set *active) {
    if (cargo->all_features)
        return true;
    EACH (required, target->required)
        if (!slice_set_has(*active, *required))
            return false;
    return true;
}

static bool named_has(const struct governs_named_kind_list *named, enum governs_target_kind kind,
                      struct slice name) {
    EACH (entry, *named)
        if (entry->kind == kind && slice_equal(entry->name, name))
            return true;
    return false;
}

static bool selected(const struct governs_cargo *cargo, struct slice package_name, struct governs_package *package,
                     struct governs_target_ptr_list *out, struct slice *error) {
    struct slice_set active = {};
    bool needs_features = false;
    EACH (target, package->targets)
        if (target->required.count) {
            needs_features = true;
            break;
        }
    if (!cargo->all_features && needs_features) {
        struct slice_list pending = COPY(cargo->features);
        if (!cargo->no_defaults)
            PUSH(&pending, TEXT("default"));
        while (pending.count) {
            struct slice flag = *POP(&pending);
            struct slice rest;
            if (slice_strip_prefix(flag, package_name, &rest) && rest.length && rest.at[0] == '/')
                flag = slice_from(rest, 1);
            if (slice_set_add(&active, flag)) {
                struct slice_list *more = slice_slice_list_map_get(package->features, flag);
                if (more)
                    EXTEND(&pending, *more);
            }
        }
    }
    EACH (named, cargo->named) {
        const struct governs_target *found = nullptr;
        EACH (target, package->targets)
            if (target->kind == named->kind && slice_equal(target->name, named->name)) {
                found = target;
                break;
            }
        const char *word = target_word(named->kind);
        if (!found) {
            *error = format("{} has no {} target `{}`", package_name, slice_of(word), named->name);
            return false;
        }
        if (!target_enabled(cargo, found, &active)) {
            *error = format("{}'s {} target `{}` requires `--features {}`", package_name, slice_of(word),
                            named->name, slice_join(found->required, TEXT(",")));
            return false;
        }
        if (!found->harness) {
            *error = format("{}'s {} target `{}` sets `harness = false`; what it runs is not read",
                            package_name, slice_of(word), named->name);
            return false;
        }
    }
    bool defaults = kinds_has(&cargo->kinds, GOVERNS_TARGET_TEST)
                    || (!cargo->kinds.count && !cargo->named.count);
    EACH (target, package->targets) {
        if (!target->harness || !target_enabled(cargo, target, &active))
            continue;
        bool chosen = (defaults && target->by_default)
                      || (target->kind != GOVERNS_TARGET_TEST && kinds_has(&cargo->kinds, target->kind))
                      || named_has(&cargo->named, target->kind, target->name);
        if (chosen)
            PUSH(out, target);
    }
    return true;
}

static struct slice last_segment(struct slice name) {
    uint32_t at = slice_rfind(name, TEXT("::"));
    return at == NONE ? name : slice_from(name, at + 2);
}

static void near(struct slice filter, const struct governs_test_list *tests, struct slice_list *out) {
    struct slice last = last_segment(filter);
    struct slice_set candidates = {};
    EACH (test, *tests) {
        struct slice segment = last_segment(test->name);
        if (slice_equal(segment, last) || slice_ends(test->name, filter))
            slice_set_add(&candidates, test->name);
    }
    uint32_t shown = 0;
    EACH (name, candidates) {
        if (shown++ == 3)
            break;
        PUSH(out, *name);
    }
}

static bool resolve_test(struct governs_workspace *workspace, const struct governs_cargo *cargo,
                         struct slice *error) {
    if (cargo->runs_nothing.some) {
        *error = format("`{}` runs no `#[test]` function this record can read; name tests the harness runs",
                        cargo->runs_nothing.value);
        return false;
    }
    if (!cargo->packages.count) {
        *error = TEXT("a test check names its packages with `-p`");
        return false;
    }
    struct slice_list idle = COPY(cargo->filters);
    for (uint32_t p = 0; p < cargo->packages.count; p++) {
        struct slice name = cargo->packages.at[p].name;
        struct slice dir = cargo->packages.at[p].dir;
        struct governs_package *package = nullptr;
        if (!workspace_package_name(workspace, dir, &package, error))
            return false;
        struct governs_target_ptr_list picked = {};
        if (!selected(cargo, name, package, &picked, error))
            return false;
        if (!cargo->filters.count) {
            bool any = false;
            EACH (target, picked)
                EACH (test, (*target)->tests)
                    if (test_runs(cargo, test)) {
                        any = true;
                        break;
                    }
            if (!any) {
                *error = format("the command runs no `#[test]` function of {}", name);
                return false;
            }
        } else {
            EACH (target, picked)
                EACH (test, (*target)->tests) {
                    if (!test_runs(cargo, test))
                        continue;
                    RETAIN (filter, &idle, !filter_matches(cargo, *filter, test));
                }
        }
    }
    if (!idle.count)
        return true;
    struct governs_test_list all = {};
    for (uint32_t p = 0; p < cargo->packages.count; p++) {
        uint32_t *index = slice_u32_map_get(workspace->loaded_index, cargo->packages.at[p].dir);
        if (!index)
            continue;
        struct governs_target_ptr_list picked = {};
        struct slice ignored = {};
        if (!selected(cargo, cargo->packages.at[p].name, workspace->loaded.at[*index], &picked, &ignored))
            continue;
        EACH (target, picked)
            EACH (test, (*target)->tests)
                PUSH(&all, *test);
    }
    struct slice filters = slice_join(idle, TEXT("`, `"));
    struct slice message = format("no `#[test]` function the command builds is selected by `{}`", filters);
    if (cargo->exact)
        message = format("{} under `--exact`, which compares the whole name", message);
    struct slice_list candidates = {};
    EACH (filter, idle)
        near(*filter, &all, &candidates);
    if (candidates.count)
        message = format("{}; the harness names it `{}`", message, slice_join(candidates, TEXT("` or `")));
    *error = message;
    return false;
}

bool governs_workspace_resolve(struct governs_workspace *workspace, struct slice check, struct slice *error) {
    struct slice_list commands = slice_split(check, TEXT("&&"));
    EACH (command, commands) {
        struct slice_list words = slice_split_whitespace(*command);
        uint32_t cargo_index = NONE;
        for (uint32_t i = 0; i < words.count; i++)
            if (slice_is(words.at[i], "cargo")) {
                cargo_index = i;
                break;
            }
        if (cargo_index == NONE)
            continue;
        struct governs_cargo cargo = {};
        if (!read_cargo(workspace, SUBLIST(words, cargo_index + 1, words.count), &cargo, error))
            return false;
        if (slice_is(cargo.sub, "test") && !resolve_test(workspace, &cargo, error))
            return false;
    }
    return true;
}

bool governs_workspace_resolve_piece(struct governs_workspace *workspace, struct slice command, struct slice *error) {
    if (slice_contains(command, TEXT("&")) || slice_contains(command, TEXT("|"))
        || slice_contains(command, TEXT(";")) || slice_contains(command, TEXT("\n"))) {
        *error = TEXT("write one `cargo test -p <package>` or `cargo run -p <package>` command");
        return false;
    }
    struct slice_list words = slice_split_whitespace(command);
    if (!words.count || !slice_is(words.at[0], "cargo")) {
        *error = TEXT("write one `cargo test -p <package>` or `cargo run -p <package>` command");
        return false;
    }
    struct governs_cargo cargo = {};
    if (!read_cargo(workspace, SUBLIST(words, 1, words.count), &cargo, error))
        return false;
    if (slice_is(cargo.sub, "test"))
        return resolve_test(workspace, &cargo, error);
    if (slice_is(cargo.sub, "run") && cargo.packages.count == 1) {
        struct slice name = cargo.packages.at[0].name;
        struct slice dir = cargo.packages.at[0].dir;
        struct governs_package *package = nullptr;
        if (!workspace_package_name(workspace, dir, &package, error))
            return false;
        struct slice_option wanted = {};
        if (!cargo.named.count) {
            wanted = package->default_run;
        } else if (cargo.named.count == 1 && cargo.named.at[0].kind == GOVERNS_TARGET_BIN) {
            wanted.some = true;
            wanted.value = cargo.named.at[0].name;
        } else {
            *error = format("{}: expected one binary target", name);
            return false;
        }
        uint32_t bins = 0;
        bool found = false;
        EACH (target, package->targets) {
            if (target->kind != GOVERNS_TARGET_BIN)
                continue;
            bins++;
            if (wanted.some && slice_equal(target->name, wanted.value))
                found = true;
        }
        if (!wanted.some)
            found = bins == 1;
        if (!found) {
            *error = format("{}: name an existing binary target with `--bin <name>`", name);
            return false;
        }
        return true;
    }
    *error = TEXT("write `cargo test -p <package>` or `cargo run -p <package> --bin <name>`");
    return false;
}
