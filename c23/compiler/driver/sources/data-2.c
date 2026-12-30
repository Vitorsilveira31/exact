// contract/cli/src/sources/data.rs
#include "../driver.h"

#define WHOLE TEXT("*")

static struct compile_error data_needs_press(struct slice op, struct slice package, struct slice host,
                                             struct syntax_span span);
static struct compile_error_option data_refused_operation(struct slice host, struct slice id,
                                                          bool (*reads)(void *context, struct slice),
                                                          void *context);

// Whether `x["key"]` is the boolean `true`.
static bool data_json_is_true(const struct json *x, struct slice key) {
    struct json member = json_member(x, key);
    bool value = false;
    return json_is_bool(&member, &value) && value;
}

// `x["key"].as_str()`: the text, or none.
static struct slice_option data_json_text(const struct json *x, struct slice key) {
    struct json member = json_member(x, key);
    struct slice text = {};
    if (json_is_text(&member, &text))
        return (struct slice_option){true, text};
    return (struct slice_option){};
}

// `declaration["operations"].as_array()`, or an empty list.
static struct json_list data_declared_operations(const struct json *declaration) {
    struct json listed = json_member(declaration, TEXT("operations"));
    struct json_list *array = json_is_array(&listed);
    return array ? *array : (struct json_list){};
}

// Whether the names a `use` reads include `op`, by name or through a namespace.
static bool data_imported_reads(const struct imported_names *imported, struct slice_set names,
                                struct slice op) {
    return (imported && imported_names_reads(imported, op)) || slice_set_has(names, op);
}

static bool data_file_declares_shape(const struct ast_file *file, struct slice name) {
    EACH (shape, file->shapes) {
        if (slice_equal(shape->name, name))
            return true;
    }
    return false;
}

static bool data_file_declares_module(const struct ast_file *file, struct slice name) {
    EACH (module, file->modules) {
        if (slice_equal(module->declared, name))
            return true;
    }
    return false;
}

static bool data_file_has_source(const struct ast_file *file, struct slice name) {
    EACH (module, file->modules) {
        if (slice_equal(module->declared, name) && module->kind == MODULE_DECL_MODULE_KIND_SOURCE)
            return true;
    }
    return false;
}

// The first of `names` that the file declares as a source.
static struct slice_option data_first_source(const struct ast_file *file, struct slice_set names) {
    EACH (name, names) {
        if (data_file_has_source(file, *name))
            return (struct slice_option){true, *name};
    }
    return (struct slice_option){};
}

static bool data_refuse(struct compile_error_list *error, struct compile_error e) {
    *error = compile_error_list_from_compile_error(e);
    return false;
}

// data.rs:332-466
bool loader_load_package(struct loader *self, struct resolve_resolved resolved, struct slice name,
                         const struct imported_names *imported, struct package_step step,
                         struct compile_error_list *error) {
    struct syntax_span span = syntax_span_at(1, 0, 0, 0);
    struct slice_option file_name = path_file_name(resolved.key);
    bool exact_json = file_name.some && slice_equal(file_name.value, TEXT("exact.json"));
    if (resolved.origin.kind == RESOLVE_ORIGIN_PACKAGE && exact_json) {
        struct sources_package package = {
            .name = name,
            .version = resolved.origin.package.version,
            .root = resolved.origin.package.root,
            .manifest = resolved.origin.package.manifest,
        };
        bool known = false;
        EACH (known_package, self->sources.packages) {
            known = known || sources_package_equal(known_package, &package);
        }
        if (!known)
            PUSH(&self->sources.packages, package);
    } else if (!(resolved.origin.kind == RESOLVE_ORIGIN_PINNED && imported)) {
        return true;
    }
    struct slice described;
    if (slice_set_has(self->sources.linked_locals, name))
        described = format("`{}`, which app.json links ahead of use", name);
    else if (imported)
        described = format("`{}`, which the app's data code imports", name);
    else
        described = format("`{}`, which serves a view the app places", name);
    bool view_only = !imported && !slice_size_map_has(self->cache, resolved.key);
    size_t unit = 0;
    if (!loader_load_resolved(self, resolved, step, described, span, &unit, error))
        return false;
    // An imported group reaches each member it names. Without an import the declaration is null.
    struct json declaration = {};
    if (imported) {
        struct slice parse_error = {};
        if (!json_parse(self->sources.texts.at[unit], &declaration, &parse_error))
            declaration = (struct json){};
    }
    struct slice_set names = {};
    if (imported) {
        EACH (member_name, imported->names) {
            slice_set_add(&names, *member_name);
            struct slice_list members = implementation_group_members(&declaration, *member_name);
            EACH (member, members)
                slice_set_add(&names, *member);
        }
    }
    bool starts_local = slice_starts(name, TEXT("local/"));
    if (starts_local) {
        const struct ast_file *file = &self->units.at[unit].file;
        if (imported) {
            EACH (missing, imported->types) {
                if (!data_file_declares_shape(file, *missing))
                    return data_refuse(error, helpers_name_error(TEXT("contract-use-unknown"),
                                                                 format("{}, exports no type named `{}`",
                                                                        described, *missing),
                                                                 span));
            }
        }
        EACH (missing, names) {
            if (!data_file_declares_module(file, *missing))
                return data_refuse(
                    error,
                    helpers_name_error(TEXT("contract-use-unknown"),
                                       format("{}, exports no value named `{}`", described, *missing), span));
        }
        struct slice_option member = data_first_source(file, names);
        if (imported && !member.some)
            member = data_first_source(file, imported->members);
        if (member.some)
            return data_refuse(
                error,
                helpers_name_error(
                    TEXT("contract-module-kind"),
                    format("Use `{}` from `{}` as a Contract resource. TypeScript can call only `async` and "
                           "`present` operations.",
                           member.value, name),
                    span));
    }
    // A press reaches a Contract call. It is spent before TypeScript runs.
    struct json_list operations = data_declared_operations(&declaration);
    struct slice_set presses = {};
    EACH (op, operations) {
        if (data_json_is_true(op, TEXT("activation"))) {
            struct slice_option op_name = data_json_text(op, TEXT("name"));
            if (op_name.some)
                slice_set_add(&presses, op_name.value);
        }
    }
    EACH (press, presses) {
        if (data_imported_reads(imported, names, *press))
            return data_refuse(error, data_needs_press(*press, name, TEXT(""), span));
    }
    bool all = imported && imported->all;
    // Some host refuses these calls, so a whole-module import brings in only those it reads.
    struct slice_set unread = {};
    EACH (op, operations) {
        struct json slices = json_member(&declaration, TEXT("slices"));
        struct json entry = json_member(&slices, data_json_text(op, TEXT("slice")).value);
        if (json_member(&entry, TEXT("targetRefusals")).kind == JSON_NULL)
            continue;
        struct slice_option op_name = data_json_text(op, TEXT("name"));
        if (!op_name.some)
            continue;
        struct slice group = op_name.value;
        uint32_t dot = slice_find(op_name.value, TEXT("."), 0);
        if (dot != NONE)
            group = slice_to(op_name.value, dot);
        if (data_imported_reads(imported, names, WHOLE) || data_imported_reads(imported, names, group)
            || data_imported_reads(imported, names, op_name.value))
            continue;
        slice_set_add(&unread, op_name.value);
    }
    bool linked = slice_set_has(self->sources.linked_locals, name);
    EACH (module, self->units.at[unit].file.modules) {
        if (linked || !starts_local || slice_find(module->declared, TEXT("."), 0) == NONE) {
            struct json streams = json_member(&declaration, TEXT("streams"));
            bool stream = json_member(&streams, module->declared).kind != JSON_NULL;
            bool callable = linked
                            || (!stream && !slice_set_has(unread, module->declared)
                                && !slice_set_has(presses, module->declared)
                                && (!starts_local || module->kind != MODULE_DECL_MODULE_KIND_SOURCE));
            module->imported =
                module->imported || (all && callable) || slice_set_has(names, module->declared);
        }
        module->view_only = module->view_only || view_only;
    }
    return true;
}

// data.rs:469-475
static struct compile_error data_needs_press(struct slice op, struct slice package, struct slice host,
                                             struct syntax_span span) {
    return helpers_name_error(
        TEXT("contract-ts-press"),
        format("{}`{}` from `{}` must run directly from a press, so TypeScript cannot call it. "
               "Remove the import and use `{}` in an action in Contract.",
               host, op, package, op),
        span);
}

// data.rs:479-508
// The refusal of the package `id` on this host, if its TypeScript `reads` an operation that
// TypeScript can call only on other hosts.
static struct compile_error_option data_refused_operation(struct slice host, struct slice id,
                                                          bool (*reads)(void *context, struct slice),
                                                          void *context) {
    // Contract compiles this statement to a host command, so no provider is linked for TypeScript to call.
    if (slice_is(id, "@exact/clipboard") && !slice_is(host, "web") && reads(context, TEXT("writeText"))) {
        struct compile_error e = helpers_name_error(TEXT("contract-module-target-unsupported"),
                                                    format("On {}, `writeText` from `@exact/clipboard` runs "
                                                           "only as a Contract statement. Remove it from "
                                                           "the TypeScript import and call it in an action.",
                                                           host),
                                                    (struct syntax_span){});
        return (struct compile_error_option){true, e};
    }
    // The Apple provider starts from the screen that holds the press.
    if (slice_is(id, "@exact/media") && (slice_is(host, "ios") || slice_is(host, "macos"))
        && reads(context, TEXT("startAudioRecording"))) {
        struct slice on = format("On {}, ", host);
        return (struct compile_error_option){
            true, data_needs_press(TEXT("startAudioRecording"), id, on, (struct syntax_span){})};
    }
    // The Linux worker for app.ts sends no calls to a provider.
    if (slice_is(id, "@exact/notifications") && slice_is(host, "linux")) {
        struct slice name = TEXT("scheduleLocal");
        if (!reads(context, name)) {
            name = TEXT("cancelLocal");
            if (!reads(context, name))
                return (struct compile_error_option){};
        }
        struct compile_error e =
            helpers_name_error(TEXT("contract-module-target-unsupported"),
                               format("On {}, `{}` from `@exact/notifications` runs only from Contract. "
                                      "Remove it from the TypeScript "
                                      "import and call it in an action.",
                                      host, name),
                               (struct syntax_span){});
        return (struct compile_error_option){true, e};
    }
    return (struct compile_error_option){};
}

static bool data_reads_name(void *context, struct slice name) {
    return imported_names_reads(context, name);
}

static bool data_reads_whole(void *context, struct slice name) {
    (void)name;
    return imported_names_reads(context, WHOLE);
}

// data.rs:510-523
struct compile_error_option data_refused_on(struct slice host,
                                            struct slice_slice_pair_imported_names_map names) {
    EACH (entry, names) {
        struct imported_names *used = &entry->value;
        struct compile_error_option refusal =
            data_refused_operation(host, entry->key.second, data_reads_name, used);
        if (!refusal.some) {
            refusal = data_refused_operation(host, entry->key.second, data_reads_whole, used);
            if (!refusal.some)
                continue;
            refusal.value.message =
                format("{}{}", refusal.value.message,
                       TEXT(" This code uses the whole package as a value. Import the operations "
                            "it calls by name."));
        }
        return refusal;
    }
    return (struct compile_error_option){};
}

#if !CONTRACT_TS_IMPORTS
// data.rs:797-815
bool data_imported(struct slice module, struct slice app, struct fetch_grants *grants,
                   struct slice_option target, const struct loader *loader, const struct manifest *manifest,
                   struct slice_slice_pair_imported_names_map *out, struct compile_error_list *error) {
    (void)app;
    (void)grants;
    (void)target;
    (void)loader;
    (void)manifest;
    struct file_information info = {};
    struct file_error failure = {};
    if (!file_status(module, &info, &failure) && failure.kind == FILE_NOT_FOUND) {
        *out = (struct slice_slice_pair_imported_names_map){};
        return true;
    }
    struct compile_error failed = helpers_name_error(
        TEXT("contract-ts-imports-disabled"),
        format("{}: cannot inspect TypeScript data module imports without `contract`'s `ts-imports` feature; "
               "rebuild `contract` with default features",
               module),
        (struct syntax_span){});
    failed.file = (struct slice_option){true, module};
    return data_refuse(error, failed);
}
#endif

// data.rs:825-852
struct slice_option data_ts_file(struct slice base) {
    static const struct slice SUFFIXES[] = {TEXT(""),    TEXT(".ts"),  TEXT(".tsx"),      TEXT(".mts"),
                                            TEXT(".js"), TEXT(".mjs"), TEXT("/index.ts"), TEXT("/index.js")};
    struct slice_list candidates = {};
    for (size_t i = 0; i < sizeof SUFFIXES / sizeof SUFFIXES[0]; i++)
        PUSH(&candidates, format("{}{}", base, SUFFIXES[i]));
    struct slice stem = {};
    if (slice_strip_suffix(base, TEXT(".mjs"), &stem)) {
        PUSH(&candidates, format("{}.mts", stem));
        PUSH(&candidates, format("{}.ts", stem));
        PUSH(&candidates, format("{}.tsx", stem));
    }
    if (slice_strip_suffix(base, TEXT(".js"), &stem)) {
        PUSH(&candidates, format("{}.ts", stem));
        PUSH(&candidates, format("{}.tsx", stem));
    }
    EACH (candidate, candidates) {
        if (path_is_file(*candidate))
            return (struct slice_option){true, *candidate};
    }
    return (struct slice_option){};
}

// data.rs:872-874
bool imported_names_reads(const struct imported_names *self, struct slice name) {
    return slice_set_has(self->names, name) || slice_set_has(self->members, name);
}
