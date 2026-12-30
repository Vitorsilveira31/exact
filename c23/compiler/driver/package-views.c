// contract/cli/src/package_views.rs
#include "driver.h"

static struct slice package_views_extension_of(struct slice package);
static bool package_views_declared_view(const struct json *decl, struct slice tag, struct slice package,
                                        struct declared_view *out, struct declaration_error *error);

struct package_place {
    struct syntax_span span;
    struct slice package;
};
LIST(package_place_list, struct package_place);

struct package_place_scope {
    const struct plan *plan;
    const struct ast_file *file;
    const struct sources_sources *sources;
    struct slice_syntax_span_pair_list tags;
};

static bool json_text_is(const struct json *x, struct slice text) {
    struct slice value;
    return json_is_text(x, &value) && slice_equal(value, text);
}

static struct slice json_text_or(const struct json *x, struct slice fallback) {
    struct slice value;
    return json_is_text(x, &value) ? value : fallback;
}

static int package_place_order(const void *a, const void *b) {
    const struct syntax_span *x = &((const struct package_place *)a)->span;
    const struct syntax_span *y = &((const struct package_place *)b)->span;
    if (x->source_id != y->source_id)
        return x->source_id < y->source_id ? -1 : 1;
    if (x->line != y->line)
        return x->line < y->line ? -1 : 1;
    if (x->col != y->col)
        return x->col < y->col ? -1 : 1;
    return 0;
}

static int directory_entry_order(const void *a, const void *b) {
    const struct directory_entry *x = a;
    const struct directory_entry *y = b;
    return slice_order(&x->name, &y->name);
}

// package_views.rs:39-42
const struct package_view *sources_sources_map_view(const struct sources_sources *self) {
    EACH (entry, self->views)
        if (slice_equal(entry->value.package, MAPS_PROVIDER))
            return &entry->value;
    return nullptr;
}

// package_views.rs:45-55
void sources_sources_select_map_layers(struct sources_sources *self, const struct ast_file *file) {
    EACH (entry, self->views) {
        if (!slice_equal(entry->value.package, MAPS_PROVIDER))
            continue;
        struct package_view *map = &entry->value;
        struct level_syntax_span_option_pair layers = package_views_map_layers(file, map->tag);
        struct slice before, after;
        struct slice digest =
            slice_rsplit_once(map->extension, TEXT(":"), &before, &after) ? after : map->extension;
        map->extension = format("{}{}", level_prefix(layers.first), digest);
        map->map_user = layers.second;
        return;
    }
}

// package_views.rs:60-83
struct slice_set package_views_placed(const struct plan *plan) {
    struct slice_set out = {};
    EACH (node, plan->nodes)
        EACH (id, bindings_range_iter(node->bindings)) {
            struct bindings_row binding = plan_binding(plan, *id);
            if (binding.kind != BINDING_KIND_PROP || binding.id != GENERATED_PROP_ID_NATIVE_VIEW_MODULE_NAME)
                continue;
            struct u8_list code = plan_read_code(plan, plan_code(plan, binding.expr)).first;
            struct bytecode_instruction_bytecode_decode_error_result_list ops = bytecode_instructions(code);
            if (ops.count != 2 || !ops.at[0].ok || !ops.at[1].ok)
                continue;
            const struct bytecode_instruction *value = &ops.at[0].value;
            const struct bytecode_instruction *end = &ops.at[1].value;
            if (value->op == OPCODE_STR && end->op == OPCODE_RETURN)
                slice_set_add(&out, plan_str(plan, (struct str_id){(uint32_t)value->args.at[0]}));
        }
    return out;
}

// package_views.rs:111-121 (the place of a clashing package's first use)
static struct syntax_span package_place_of(const struct package_place_scope *scope, struct slice package) {
    // Only a `use` or a view has a place in Contract. A package of `app.ts` alone has none.
    EACH (m, scope->file->modules) {
        if (!slice_equal(local_provider_interface(m->package), package))
            continue;
        EACH (import, scope->sources->imports)
            if (slice_equal(import->name, m->name))
                return import->span;
    }
    EACH (v, scope->plan->views) {
        if (!slice_equal(local_provider_interface(plan_str(scope->plan, v->package)), package))
            continue;
        EACH (t, scope->tags)
            if (slice_equal(t->first, plan_str(scope->plan, v->tag)))
                return t->second;
    }
    return (struct syntax_span){};
}

// package_views.rs:87-132
bool package_views_check_names(const struct plan *plan, const struct ast_file *file,
                               const struct sources_sources *sources, struct lower_error *error) {
    struct slice_set linked = {};
    EACH (m, plan->modules)
        slice_set_add(&linked, local_provider_interface(plan_str(plan, m->package)));
    EACH (e, plan->module_events)
        slice_set_add(&linked, local_provider_interface(plan_str(plan, e->package)));
    EACH (v, plan->views)
        slice_set_add(&linked, local_provider_interface(plan_str(plan, v->package)));
    // An app's own module keeps its `local/` id.
    struct slice_slice_list_map named = {};
    EACH (package, linked) {
        struct slice name =
            slice_starts(*package, TEXT("local/")) ? *package : package_views_extension_of(*package);
        PUSH(slice_slice_list_map_entry(&named, name, nullptr), *package);
    }
    struct slice_slice_list_map_entry *clash = nullptr;
    EACH (entry, named)
        if (entry->value.count > 1) {
            clash = entry;
            break;
        }
    if (!clash)
        return true;
    struct package_place_scope scope = {plan, file, sources, native_module_tags(file)};
    struct package_place_list uses = {};
    EACH (p, clash->value)
        PUSH(&uses, ((struct package_place){package_place_of(&scope, *p), *p}));
    SORT(&uses, package_place_order);
    struct package_place first = uses.at[0];
    struct package_place second = uses.at[1];
    *error = (struct lower_error){
        TEXT("bake-package-twice"),
        format("`{}` and `{}` share the short name `{}`: a host finds a package by this name, so the app "
               "uses one "
               "of them",
               first.package, second.package, clash->key),
        second.span,
    };
    return false;
}

// package_views.rs:141-217
bool package_views_declared_with(struct slice_list names,
                                 struct slice_json_pair_option (*selected)(void *context, struct slice),
                                 void *context, struct slice_package_view_map *out,
                                 struct declaration_error *error) {
    EACH (name, names) {
        struct slice_json_pair_option chosen = selected(context, *name);
        if (!chosen.some)
            continue;
        struct slice root = chosen.value.first;
        struct json json = chosen.value.second;
        struct package_view_list found = {};
        struct json kind = json_member(&json, TEXT("kind"));
        if (json_text_is(&kind, TEXT("interface"))) {
            struct json json_name = json_member(&json, TEXT("name"));
            struct slice package = json_text_or(&json_name, *name);
            struct slice extension = package_views_extension_of(package);
            struct json agent = json_member(&json, TEXT("agent"));
            if (!package_views_views(&json, extension, package, &agent, &found, error))
                return false;
            struct json_list implementations = package_views_carried(root);
            EACH (implementation, implementations)
                if (!package_views_views(implementation, extension, package, &agent, &found, error))
                    return false;
        } else if (json_text_is(&kind, TEXT("implementation"))) {
            struct json implements_value = json_member(&json, TEXT("implements"));
            struct slice implements = json_text_or(&implements_value, (struct slice){});
            struct slice interface = implements;
            struct slice before, after;
            if (slice_rsplit_once(implements, TEXT("@"), &before, &after))
                interface = before;
            if (!interface.length)
                interface = implements;
            struct slice_json_pair_option declared = selected(context, interface);
            struct json declaration = declared.some ? declared.value.second : (struct json){};
            struct json agent = json_member(&declaration, TEXT("agent"));
            struct slice extension = package_views_extension_of(interface);
            struct package_view_list shared = {};
            if (!package_views_views(&declaration, extension, interface, &agent, &shared, error))
                return false;
            struct package_view_list own = {};
            if (!package_views_views(&json, extension, interface, &agent, &own, error))
                return false;
            EACH (view, own) {
                // A served tag takes its interface's declaration regardless of which dependency is read first.
                struct package_view *decl = nullptr;
                EACH (candidate, shared)
                    if (slice_equal(candidate->tag, view->tag)) {
                        decl = candidate;
                        break;
                    }
                PUSH(&found, decl ? package_view_clone(decl) : *view);
            }
        }
        EACH (view, found) {
            struct package_view *seen = slice_package_view_map_get(*out, view->tag);
            if (!seen) {
                slice_package_view_map_put(out, view->tag, *view);
                continue;
            }
            // An interface's tag its implementation lists is the one view.
            if (slice_equal(seen->package, view->package))
                continue;
            *error = (struct declaration_error){
                TEXT("bake-view-twice"),
                format("`{}` is declared by {} and by {}: a tag is one per document, so the app depends on "
                       "one of them",
                       view->tag, seen->package, view->package),
            };
            return false;
        }
    }
    return true;
}

// package_views.rs:221-231
struct slice_option package_views_standard_with(struct slice tag) {
    struct file_error error;
    struct directory_entry_list entries = {};
    if (!directory_entries(path_join(root_sdk_root(), TEXT("packages")), &entries, &error))
        return (struct slice_option){};
    SORT(&entries, directory_entry_order);
    EACH (entry, entries) {
        struct slice text;
        if (!file_read_text(path_join(entry->path, TEXT("exact.json")), &text, &error))
            continue;
        struct json json = {};
        struct slice parse_error;
        if (!json_parse(text, &json, &parse_error))
            continue;
        struct json kind = json_member(&json, TEXT("kind"));
        struct json views = json_member(&json, TEXT("views"));
        if (json_text_is(&kind, TEXT("interface")) && json_get(&views, tag))
            return (struct slice_option){true, entry->name};
    }
    return (struct slice_option){};
}

// package_views.rs:233-235
static struct slice package_views_extension_of(struct slice package) {
    struct slice before, after;
    return slice_rsplit_once(package, TEXT("/"), &before, &after) ? after : package;
}

// package_views.rs:239-290
static bool package_views_made(struct slice tag, const struct json *decl, struct slice extension,
                               struct slice package, struct slice agent, struct package_view_list *out,
                               struct declaration_error *error) {
    struct package_view view = {.tag = tag, .extension = extension, .package = package, .agent = agent};
    // A view with no declaration has the empty events and defaults of Rust's `Default`.
    view.declared.events = NEW(struct slice_slice_list_map);
    view.declared.defaults = json_object();
    if (decl) {
        struct json shown = json_member(decl, TEXT("displayed"));
        bool flag = false;
        view.displayed = json_is_bool(&shown, &flag) && flag;
        struct json props = json_member(decl, TEXT("props"));
        struct slice_json_map *object = json_is_object(&props);
        if (object)
            EACH (entry, *object) {
                struct json binds = json_member(&entry->value, TEXT("binds"));
                bool yes = false;
                if (json_is_bool(&binds, &yes) && yes)
                    PUSH(&view.binds, entry->key);
            }
        if (!package_views_declared_view(decl, tag, package, &view.declared, error))
            return false;
    }
    view.declared.extension = extension;
    view.declared.package = package;
    PUSH(out, view);
    return true;
}

bool package_views_views(const struct json *json, struct slice extension, struct slice package,
                         const struct json *agent, struct package_view_list *out,
                         struct declaration_error *error) {
    struct slice words;
    struct slice message;
    if (!declaration_agent_words(agent, &words, &message)) {
        *error =
            (struct declaration_error){TEXT("contract-use-declaration"), format("{}: {}", package, message)};
        return false;
    }
    struct json views = json_member(json, TEXT("views"));
    struct slice_json_map *map = json_is_object(&views);
    struct json_list *tags = json_is_array(&views);
    if (map) {
        EACH (entry, *map) {
            if (!native_is_module_tag(entry->key))
                continue;
            const struct json *decl = json_is_object(&entry->value) ? &entry->value : nullptr;
            if (!package_views_made(entry->key, decl, extension, package, words, out, error))
                return false;
        }
    } else if (tags) {
        EACH (item, *tags) {
            struct slice tag;
            if (!json_is_text(item, &tag) || !native_is_module_tag(tag))
                continue;
            if (!package_views_made(tag, nullptr, extension, package, words, out, error))
                return false;
        }
    }
    return true;
}

// package_views.rs:294-351
// A view declaration's props, each `"type"` or `{"type": …}`, and its events written `{"event":
// name, "args": [types]}`.
static bool package_views_declared_view(const struct json *decl, struct slice tag, struct slice package,
                                        struct declared_view *out, struct declaration_error *error) {
    struct slice_slice_map props = {};
    const struct json *props_json = json_get(decl, TEXT("props"));
    struct slice_json_map *object = props_json ? json_is_object(props_json) : nullptr;
    if (object)
        EACH (entry, *object) {
            struct slice name = entry->key;
            // Resolve shorthands through the attribute table; layout membership comes from the schema's
            // generated StyleIds. A string selects CSS where an attribute name can also name a handler (`resize`).
            struct ast_attr attr = {
                .name = name, .value = (struct expr){EXPR_STR, .str = {TEXT(""), {}}}, .written = true};
            // On a map the authored zoom controls the camera. Style rules still scale the box.
            bool camera = slice_equal(package, MAPS_PROVIDER) && slice_is(name, "zoom");
            if (!camera) {
                struct generated_style_id_list rows = valued_rows(&attr);
                EACH (row, rows)
                    if (generated_style_id_affects_layout(*row)) {
                        *error = (struct declaration_error){
                            TEXT("bake-view-prop-layout"),
                            format("{} declares prop `{}` for view `{}`, but `{}` is a layout attribute of "
                                   "the box; give "
                                   "the view prop another name",
                                   package, name, tag, name),
                        };
                        return false;
                    }
            }
            struct slice ty;
            bool typed = json_is_text(&entry->value, &ty);
            if (!typed) {
                struct json type_value = json_member(&entry->value, TEXT("type"));
                typed = json_is_text(&type_value, &ty);
            }
            if (typed)
                slice_slice_map_put(&props, name, ty);
        }
    struct slice_slice_list_map *events = NEW(struct slice_slice_list_map);
    const struct json *events_json = json_get(decl, TEXT("events"));
    struct json_list *array = events_json ? json_is_array(events_json) : nullptr;
    if (array)
        EACH (e, *array) {
            struct json event = json_member(e, TEXT("event"));
            struct slice event_name;
            if (!json_is_text(&event, &event_name))
                continue;
            struct slice_list args = {};
            struct json args_value = json_member(e, TEXT("args"));
            struct json_list *args_array = json_is_array(&args_value);
            if (args_array)
                EACH (arg, *args_array) {
                    struct slice text;
                    if (json_is_text(arg, &text))
                        PUSH(&args, text);
                }
            slice_slice_list_map_put(events, event_name, args);
        }
    out->props = props;
    out->events = events;
    return true;
}

// package_views.rs:355-391
struct slice_list package_views_own_dependencies(struct slice app_root, struct active_policy *policy,
                                                 bool bounded) {
    struct file_error error;
    struct slice path = path_join(app_root, TEXT("package.json"));
    struct slice text;
    if (bounded || policy) {
        struct slice bound;
        if (!path_canonical(app_root, &bound, &error))
            return (struct slice_list){};
        if (policy && !path_starts_with(bound, policy->root))
            return (struct slice_list){};
        struct slice canonical;
        if (!path_canonical(path, &canonical, &error))
            return (struct slice_list){};
        if (!path_starts_with(canonical, bound))
            return (struct slice_list){};
        if (!resolve_read_under_in(policy, bound, canonical, &text, &error))
            return (struct slice_list){};
    } else if (!file_read_text(path, &text, &error)) {
        return (struct slice_list){};
    }
    struct json parsed = {};
    struct slice parse_error;
    struct json json = json_parse(text, &parsed, &parse_error) ? parsed : (struct json){};
    struct slice_list out = {};
    struct json deps = json_member(&json, TEXT("dependencies"));
    struct slice_json_map *object = json_is_object(&deps);
    if (object)
        EACH (entry, *object)
            PUSH(&out, entry->key);
    return out;
}

// package_views.rs:394-405
struct slice_list package_views_dependencies(struct slice app_root) {
    struct file_error error;
    struct slice text = {};
    bool found = false;
    EACH (dir, path_ancestors(app_root)) {
        if (file_read_text(path_join(*dir, TEXT("package.json")), &text, &error)) {
            found = true;
            break;
        }
    }
    struct slice_list out = {};
    if (!found)
        return out;
    struct json parsed = {};
    struct slice parse_error;
    struct json json = json_parse(text, &parsed, &parse_error) ? parsed : (struct json){};
    struct json deps = json_member(&json, TEXT("dependencies"));
    struct slice_json_map *object = json_is_object(&deps);
    if (object)
        EACH (entry, *object)
            PUSH(&out, entry->key);
    return out;
}

// package_views.rs:410-421
struct slice_json_pair_option package_views_located(struct slice app_root, struct slice name) {
    struct slice root = {};
    bool found = false;
    EACH (ancestor, path_ancestors(app_root)) {
        struct slice candidate = path_join(path_join(*ancestor, TEXT("node_modules")), name);
        if (path_is_file(path_join(candidate, TEXT("package.json")))) {
            root = candidate;
            found = true;
            break;
        }
    }
    if (!found)
        return (struct slice_json_pair_option){};
    struct json_option manifest = package_views_read(path_join(root, TEXT("package.json")));
    if (!manifest.some)
        return (struct slice_json_pair_option){};
    struct json exports = json_member(&manifest.value, TEXT("exports"));
    struct slice_option main = resolve_export(&exports, TEXT("."));
    if (!main.some || !slice_ends(main.value, TEXT("exact.json")))
        return (struct slice_json_pair_option){};
    struct json_option json = package_views_read(path_join(root, main.value));
    if (!json.some)
        return (struct slice_json_pair_option){};
    return (struct slice_json_pair_option){true, {root, json.value}};
}

// package_views.rs:425-439
struct json_list package_views_carried(struct slice root) {
    struct json_list out = {};
    struct json_option manifest = package_views_read(path_join(root, TEXT("package.json")));
    if (!manifest.some)
        return out;
    struct json exports = json_member(&manifest.value, TEXT("exports"));
    struct slice_json_map *object = json_is_object(&exports);
    if (!object)
        return out;
    EACH (entry, *object) {
        if (slice_equal(entry->key, TEXT(".")))
            continue;
        struct slice_option at = resolve_export(&exports, entry->key);
        if (!at.some || !slice_ends(at.value, TEXT("/exact.json")))
            continue;
        struct json_option json = package_views_read(path_join(root, at.value));
        if (!json.some)
            continue;
        struct json kind = json_member(&json.value, TEXT("kind"));
        if (json_text_is(&kind, TEXT("implementation")))
            PUSH(&out, json.value);
    }
    return out;
}

// package_views.rs:441-443
struct json_option package_views_read(struct slice path) {
    struct file_error error;
    struct slice text;
    if (!file_read_text(path, &text, &error))
        return (struct json_option){};
    struct json json = {};
    struct slice parse_error;
    if (!json_parse(text, &json, &parse_error))
        return (struct json_option){};
    return (struct json_option){true, json};
}
