// modules/schema/src/local/provider_sources.rs
#include "../modules.h"

static bool provider_sources_tree_inputs(struct slice dir, struct slice name, struct slice_set *consulted,
                                         uint8_t depth, enum modules_target target, struct slice *error);
static bool provider_sources_source_files(struct slice root, enum modules_target target,
                                          struct slice_set *consulted, struct slice_list *out,
                                          struct slice *error);
static bool provider_sources_provider_files(struct slice root, enum modules_target target,
                                            struct slice folder, struct slice_set *consulted,
                                            struct slice_list *out, struct slice *error);
static struct slice_option provider_sources_starts_no_program(struct slice id, struct grant_spec_list grants,
                                                              enum modules_target target);
static bool provider_sources_answering(const struct module_schema *schema, const struct view_decl **view,
                                       const struct view_command_decl **command);
static const struct stream_decl *provider_sources_keyed_stream(const struct module_schema *schema);
static struct slice_option provider_sources_group(struct grant_spec_list grants, enum modules_target target);
static bool provider_sources_requested(struct modules_target_list targets, enum modules_target target);
static bool provider_sources_has_view(const struct module_schema *schema, const char *name);
static bool provider_sources_has_operation(const struct module_schema *schema, const char *name);
static bool provider_sources_has_stream(const struct module_schema *schema, const char *name);
static struct slice provider_sources_unsupported_reason(const struct module_schema *schema,
                                                        enum modules_target target);
static bool provider_sources_try_exists(struct slice path, bool *out, struct slice *error);
static bool provider_sources_has_line_break_or_backslash(struct slice name);

// provider_sources.rs:3-54
static bool provider_sources_tree_inputs(struct slice dir, struct slice name, struct slice_set *consulted,
                                         uint8_t depth, enum modules_target target, struct slice *error) {
    bool generated;
    if (target == MODULES_TARGET_ANDROID)
        generated = depth == 1 && slice_in(name, "build", ".gradle", ".kotlin");
    else if (target == MODULES_TARGET_WEB)
        generated = slice_is(name, "node_modules");
    else
        generated = slice_in(name, ".build", ".swiftpm");
    if (slice_is(name, ".git") || generated)
        return true;
    if (depth >= 64) {
        *error = format("provider input path is too deep under {}", dir);
        return false;
    }
    struct slice candidate = path_join(dir, name);
    if (target == MODULES_TARGET_MACOS && (depth == 3 || depth == 4) && path_is_link(candidate)) {
        struct slice framework = dir;
        if (depth == 4) {
            struct slice_option parent = path_parent(dir);
            if (parent.some)
                framework = parent.value;
        }
        struct slice_option outer = path_parent(framework);
        if (outer.some && path_ends_with(outer.value, TEXT("macos/Frameworks/macosx"))) {
            struct slice alias = {};
            if (!local_mac_framework_alias(candidate, &alias, error))
                return false;
            slice_set_add(consulted, candidate);
            return true;
        }
    }
    struct slice path = {};
    if (!local_child(dir, name, &path, error))
        return false;
    if (path_is_file(path)) {
        slice_set_add(consulted, path);
        return true;
    }
    struct directory_entry_list entries = {};
    struct file_error failure = {};
    if (!directory_entries(path, &entries, &failure)) {
        *error = failure.text;
        return false;
    }
    EACH (entry, entries) {
        if (!text_is_utf8(entry->name)) {
            *error = TEXT("non-UTF-8 provider file");
            return false;
        }
        if (!provider_sources_tree_inputs(path, entry->name, consulted, depth + 1, target, error))
            return false;
    }
    return true;
}

// provider_sources.rs:56-87
static bool provider_sources_source_files(struct slice root, enum modules_target target,
                                          struct slice_set *consulted, struct slice_list *out,
                                          struct slice *error) {
    if (!provider_sources_provider_files(root, target, modules_target_as_str(target), consulted, out, error))
        return false;
    if (target == MODULES_TARGET_IOS || target == MODULES_TARGET_MACOS) {
        struct slice_list apple = {};
        if (!provider_sources_provider_files(root, target, TEXT("apple"), consulted, &apple, error))
            return false;
        EXTEND(out, apple);
        struct slice_set names = {};
        EACH (source, *out) {
            if (!slice_set_add(&names, path_file_name(*source).value)) {
                *error = format("duplicate Swift filename {:?} in shared and platform sources", *source);
                return false;
            }
        }
        struct slice_option parent = path_parent(root);
        if (!parent.some) {
            *error = TEXT("missing modules directory");
            return false;
        }
        struct slice modules = parent.value;
        if (out->count && path_exists(path_join(modules, TEXT("Package.resolved")))) {
            struct slice resolved = {};
            if (!local_child(modules, TEXT("Package.resolved"), &resolved, error))
                return false;
            slice_set_add(consulted, resolved);
        }
    }
    // A provider in the host's own folder comes first, so each host can have its own language.
    if (out->count == 0 && target != MODULES_TARGET_TVOS && target != MODULES_TARGET_WEB) {
        struct slice_set library = {};
        if (!rust_inputs(root, &library, error))
            return false;
        if (library.count) {
            EACH (file, library) {
                if (path_is_file(*file))
                    slice_set_add(consulted, *file);
            }
            PUSH(out, RUST_ENTRY);
        }
    }
    SORT(out, slice_order);
    return true;
}

// provider_sources.rs:89-160
static bool provider_sources_provider_files(struct slice root, enum modules_target target,
                                            struct slice folder, struct slice_set *consulted,
                                            struct slice_list *out, struct slice *error) {
    bool present = false;
    if (!provider_sources_try_exists(path_join(root, folder), &present, error))
        return false;
    if (!present)
        return true;
    struct slice dir = {};
    if (!local_child(root, folder, &dir, error))
        return false;
    struct directory_entry_list entries = {};
    struct file_error failure = {};
    if (!directory_entries(dir, &entries, &failure)) {
        *error = format("{}: {}", dir, failure.text);
        return false;
    }
    EACH (entry, entries) {
        struct slice name = entry->name;
        if (!text_is_utf8(name)) {
            *error = TEXT("provider file name must be UTF-8");
            return false;
        }
        bool pick;
        if (target == MODULES_TARGET_WEB)
            pick = slice_in(name, "index.js", "index.mjs", "index.ts");
        else if (target == MODULES_TARGET_ANDROID)
            pick = slice_ends(name, TEXT(".kt"));
        else if ((target == MODULES_TARGET_LINUX || target == MODULES_TARGET_WINDOWS)
                 && slice_is(name, "lib.rs"))
            pick = true;
        else if (target == MODULES_TARGET_LINUX || target == MODULES_TARGET_WINDOWS) {
            *error = format("{}: a provider written in Rust is one lib.rs, found {:?}", dir, name);
            return false;
        } else if (target == MODULES_TARGET_TVOS)
            pick = false;
        else
            pick = slice_ends(name, TEXT(".swift"));
        if ((!slice_is(folder, "apple") && (target == MODULES_TARGET_IOS || target == MODULES_TARGET_MACOS)
             && slice_in(name, "SDK", "Frameworks", "Resources", "Package.resolved"))
            || target == MODULES_TARGET_WEB || (target == MODULES_TARGET_ANDROID && slice_is(name, "SDK"))) {
            if (!provider_sources_tree_inputs(dir, name, consulted, 0, target, error))
                return false;
        }
        if (modules_target_is_apple(target)
            && (slice_ends(name, TEXT(".metal")) || slice_ends(name, TEXT(".h")))) {
            struct slice file = {};
            if (!local_child(dir, name, &file, error))
                return false;
            if (!path_is_file(file)) {
                *error = format("invalid Metal input {:?}", name);
                return false;
            }
            slice_set_add(consulted, file);
        }
        if (target == MODULES_TARGET_ANDROID
            && (slice_is(name, "AndroidManifest.xml") || slice_ends(name, TEXT(".aar"))
                || slice_ends(name, TEXT(".jar")))) {
            struct slice file = {};
            if (!local_child(dir, name, &file, error))
                return false;
            if (!path_is_file(file)) {
                *error = format("invalid Android input {:?}", name);
                return false;
            }
            slice_set_add(consulted, file);
        }
        if (pick) {
            struct slice file = {};
            if (!local_child(dir, name, &file, error))
                return false;
            if (!path_is_file(file) || provider_sources_has_line_break_or_backslash(name)) {
                *error = format("invalid provider source {:?}", name);
                return false;
            }
            PUSH(out, format("{}/{}", folder, name));
        }
    }
    if (target == MODULES_TARGET_WEB && out->count > 1) {
        *error = format("{}: select one web entry file", dir);
        return false;
    }
    return true;
}

// provider_sources.rs:164-183
// Why a module that requires `process.run` has no provider for `target`. Only the Linux host
// compares a call with the programs that the app grants.
static struct slice_option provider_sources_starts_no_program(struct slice id, struct grant_spec_list grants,
                                                              enum modules_target target) {
    bool requires = false;
    EACH (grant, grants)
        requires |= grant->kind == GRANT_SPEC_CAPABILITY && slice_equal(grant->capability.name, PROCESS_RUN);
    if (target == MODULES_TARGET_LINUX || !requires)
        return (struct slice_option){};
    struct slice instead;
    if (target == MODULES_TARGET_MACOS) {
        instead = TEXT("On macOS, start the program from Swift in a module of your own, with `Process`.");
    } else if (target == MODULES_TARGET_WINDOWS) {
        instead = TEXT("On Windows, start the program from Rust in a module of your own, with "
                       "`std::process::Command`.");
    } else {
        instead = TEXT(
            "This host cannot start a command-line tool. Run the tool on a server and request its output.");
    }
    return (struct slice_option){true, format("`{}` runs programs on Linux and not on {}. {}", id,
                                              modules_target_as_str(target), instead)};
}

// provider_sources.rs:185-314
bool provider_sources_add_sources(struct slice root, struct modules_target_list targets,
                                  struct module_schema *schema, struct slice_set *consulted,
                                  struct slice *error) {
    struct provider_decl *provider = &schema->providers.at[0];
    const struct view_decl *answering_view = nullptr;
    const struct view_command_decl *answering_command = nullptr;
    bool answers = provider_sources_answering(schema, &answering_view, &answering_command);
    EACH (listed, MODULES_TARGET_ALL) {
        enum modules_target target = *listed;
        struct slice_option refusal = {};
        struct slice_list files = {};
        // A declaration lists every host. Preserve a broken adapter's
        // diagnostic there until the corresponding target is selected.
        // The adapter of tvOS does not read them.
        const struct stream_decl *keyed =
            target == MODULES_TARGET_TVOS ? provider_sources_keyed_stream(schema) : nullptr;
        struct slice_option group = provider_sources_group(schema->slices.at[0].grants, target);
        struct slice_option no_program =
            provider_sources_starts_no_program(schema->package_id, schema->slices.at[0].grants, target);
        if (keyed) {
            refusal =
                (struct slice_option){true, format("`{}` cannot take stream arguments on tvos. Replace it "
                                                   "with a parameterless revision stream and a keyed `read`.",
                                                   keyed->name)};
        } else if (group.some) {
            refusal = (struct slice_option){
                true,
                format("{} cannot sign for App Group {}. Use the group on iOS or remove the group provider.",
                       modules_target_as_str(target), group.value)};
        } else if (no_program.some) {
            refusal = no_program;
        } else if (answers && modules_target_is_apple(target)) {
            refusal = (struct slice_option){
                true,
                format("`{}.{}` cannot answer its caller on {}. The web, Android and Linux return its value. "
                       "For this host, declare the command without `->` and send the value in an event.",
                       answering_view->name, answering_command->name, modules_target_as_str(target))};
        } else if (provider_sources_requested(targets, target)) {
            struct slice reason = {};
            bool ok = apple_check_background_requirements(schema->slices.at[0].grants, target, &reason)
                      && provider_sources_source_files(root, target, consulted, &files, &reason);
            if (!ok) {
                if (targets.count <= 1) {
                    *error = reason;
                    return false;
                }
                refusal = (struct slice_option){true, reason};
                files = (struct slice_list){};
            } else if (target != MODULES_TARGET_WINDOWS && files.count == 1
                       && slice_equal(files.at[0], RUST_ENTRY)
                       && slice_is(schema->package_id, "local/window-capture")
                       && provider_sources_has_stream(schema, "windowCapture")) {
                refusal = (struct slice_option){
                    true, format("The installed windowCapture stream needs macOS or Windows. Add a provider "
                                 "in modules/window-capture/{}/ or remove the stream on this host.",
                                 modules_target_as_str(target))};
                files = (struct slice_list){};
            }
        }
        bool supported = files.count > 0;
        struct slice_option binding = {};
        if (supported)
            binding = (struct slice_option){true, files.at[0]};
        struct slice_option refusal_reason = refusal;
        if (!refusal_reason.some && !supported)
            refusal_reason = (struct slice_option){true, provider_sources_unsupported_reason(schema, target)};
        struct target_support support = {
            .target = target,
            .supported = supported,
            .refusal_reason = refusal_reason,
            .binding = binding,
            .receipt_class = RECEIPT_CLASS_UNATTENDED,
        };
        PUSH(&provider->targets, support);
        if (supported) {
            PUSH(&provider->default_for_targets, target);
            EACH (file, files)
                slice_set_add(consulted, path_join(root, *file));
            struct bundle_contribution contribution = {
                .kind = BUNDLE_CONTRIBUTION_ADAPTER_SOURCES,
                .adapter_sources = {target, files},
            };
            PUSH(&schema->slices.at[0].contributions, contribution);
        }
    }
    return true;
}

// Helpers of the functions above.

static bool provider_sources_answering(const struct module_schema *schema, const struct view_decl **view,
                                       const struct view_command_decl **command) {
    EACH (v, schema->views)
        EACH (c, v->commands)
            if (view_command_decl_answers(c)) {
                *view = v;
                *command = c;
                return true;
            }
    return false;
}

static const struct stream_decl *provider_sources_keyed_stream(const struct module_schema *schema) {
    EACH (stream, schema->streams)
        if (stream->args.count)
            return stream;
    return nullptr;
}

static struct slice_option provider_sources_group(struct grant_spec_list grants, enum modules_target target) {
    EACH (grant, grants)
        if (grant->kind == GRANT_SPEC_CAPABILITY && target != MODULES_TARGET_IOS) {
            struct slice_option group = install_group_id(grant->capability.name);
            if (group.some)
                return group;
        }
    return (struct slice_option){};
}

static bool provider_sources_requested(struct modules_target_list targets, enum modules_target target) {
    EACH (listed, targets)
        if (*listed == target)
            return true;
    return false;
}

static bool provider_sources_has_view(const struct module_schema *schema, const char *name) {
    EACH (view, schema->views)
        if (slice_is(view->name, name))
            return true;
    return false;
}

static bool provider_sources_has_operation(const struct module_schema *schema, const char *name) {
    EACH (op, schema->operations)
        if (slice_is(op->name, name))
            return true;
    return false;
}

static bool provider_sources_has_stream(const struct module_schema *schema, const char *name) {
    EACH (stream, schema->streams)
        if (slice_is(stream->name, name))
            return true;
    return false;
}

// The closure of `add_sources` that gives the reason for a target without a provider.
static struct slice provider_sources_unsupported_reason(const struct module_schema *schema,
                                                        enum modules_target target) {
    struct slice slug = slice_from(schema->package_id, 6);
    bool places = provider_sources_has_operation(schema, "setBounds");
    if (slice_is(slug, "desktop-window") && places && target == MODULES_TARGET_LINUX)
        return TEXT("Wayland does not let an app place its window.");
    struct slice file = {};
    if (target == MODULES_TARGET_TVOS || target == MODULES_TARGET_WEB) {
        file = TEXT("");
    } else if (target == MODULES_TARGET_LINUX || target == MODULES_TARGET_WINDOWS) {
        file = format("lib.rs or modules/{}/{}", slug, RUST_ENTRY);
    } else {
        file = format(" or modules/{}/{}", slug, RUST_ENTRY);
    }
    struct slice reason = format("{} needs a {} implementation under modules/{}/{}/{}", schema->package_id,
                                 modules_target_as_str(target), slug, modules_target_as_str(target), file);
    bool reads = provider_sources_has_view(schema, "reading-text");
    if (slice_is(slug, "reading-text") && reads && target != MODULES_TARGET_WEB)
        reason = format(
            "{}. `exact module install` has one for the web. On this host, show the sentence in a `text` "
            "without its readings.",
            reason);
    bool taps = provider_sources_has_operation(schema, "readMicrophone");
    if (slice_is(slug, "microphone") && taps && target != MODULES_TARGET_WEB
        && target != MODULES_TARGET_ANDROID) {
        struct slice instead;
        if (target == MODULES_TARGET_IOS)
            instead =
                TEXT("On iOS, `local/midi` hears a keyboard on the clock of the sounds, and `@exact/media` "
                     "records a finished clip.");
        else if (target == MODULES_TARGET_MACOS)
            instead = TEXT("On macOS, `@exact/media` records a finished clip.");
        else
            instead = TEXT("This host has no microphone input.");
        reason = format("{}. `exact module install` has one for Android and the web. {}", reason, instead);
    }
    return reason;
}

static bool provider_sources_try_exists(struct slice path, bool *out, struct slice *error) {
    struct file_information info = {};
    struct file_error failure = {};
    if (file_status(path, &info, &failure)) {
        *out = true;
        return true;
    }
    if (failure.kind == FILE_NOT_FOUND) {
        *out = false;
        return true;
    }
    *error = failure.text;
    return false;
}

static bool provider_sources_has_line_break_or_backslash(struct slice name) {
    for (uint32_t i = 0; i < name.length; i++) {
        if (name.at[i] == '\n' || name.at[i] == '\r' || name.at[i] == '\\')
            return true;
    }
    return false;
}
