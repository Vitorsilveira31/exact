#include "../../plan/format.h"
#include "../../plan-analysis/activity.h"
#include "snapshot-preview.inc"
#include "snapshot-watch.inc"
#include "snapshot-placements.inc"
#include "snapshot-styles.inc"

static struct slice verify_snapshot_name(const struct sources_sources *sources, enum scope_kind kind,
                                         struct slice name) {
    const struct slice *resolved = scope_kind_slice_pair_slice_map_get(
        sources->entry_names, (struct scope_kind_slice_pair){kind, name});
    return resolved ? *resolved : name;
}

static const struct ast_shape_decl *verify_snapshot_shape(const struct ast_file *file, struct slice name) {
    EACH (shape, file->shapes)
        if (slice_equal(shape->name, name))
            return shape;
    return nullptr;
}

#include "snapshot-viewport.inc"

static bool verify_snapshot_injects(const struct ast_file *file, const struct widget *entry,
                                    struct ast_component *wrapper, struct slice *error) {
    const struct syntax_ast_param *configuration = nullptr, *viewport = nullptr;
    EACH (component, file->components) {
        EACH (inject, component->injects) {
            const struct syntax_ast_param **first;
            if (slice_is(inject->name, "snapshot_configuration"))
                first = &configuration;
            else if (slice_is(inject->name, "snapshot_viewport"))
                first = &viewport;
            else
                continue;
            if (!inject->ty.some || inject->ty.value.kind != TYPE_EXPR_NAMED
                || (*first && !slice_equal((*first)->ty.value.named.name, inject->ty.value.named.name))) {
                *error = format("`{}` must name one shape across the entry's components", inject->name);
                return false;
            }
            if (!*first)
                *first = inject;
        }
    }
    if (viewport) {
        TRY(verify_snapshot_viewport(file, &viewport->ty.value, error));
        struct resource_decl resource = {.name = viewport->name, .source = VIEWPORT_SOURCE,
                                         .shape = viewport->ty.value, .span = viewport->span};
        PUSH(&wrapper->resources, resource);
        struct expr provided = {.kind = EXPR_IDENT, .ident = {viewport->name, viewport->span}};
        PUSH(&wrapper->provides, {viewport->name, provided, viewport->span});
    }
    if (!configuration && !entry->configuration.some)
        return true;
    if (!configuration || !entry->configuration.some) {
        *error = TEXT("the entry's configuration and its `snapshot_configuration` inject must agree");
        return false;
    }
    struct slice slot = configuration->name;
    struct syntax_span span = configuration->span;
    const struct ast_shape_decl *shape = verify_snapshot_shape(file, configuration->ty.value.named.name);
    struct widgets_parameter_list parameters = entry->configuration.value.parameters;
    if (!shape || shape->fields.count != parameters.count) {
        *error = format("`{}` needs a shape with one field per configuration parameter", slot);
        return false;
    }
    struct expr_list args = {};
    EACH (field, shape->fields) {
        const struct widgets_parameter *parameter = nullptr;
        EACH (item, parameters)
            if (slice_equal(item->name, field->name))
                parameter = item;
        bool fits = field->ty.kind == TYPE_EXPR_NAMED && slice_is(field->ty.named.name, "string");
        if (parameter && field->ty.kind == TYPE_EXPR_ENUM) {
            fits = field->ty.enum_.values.count == parameter->values.count;
            EACH (choice, parameter->values)
                fits &= slice_list_has(field->ty.enum_.values, choice->first);
        }
        if (!parameter || !fits) {
            *error = format("`{}`: declare `{}.{}` as `string` or an enum of the parameter's values",
                            slot, shape->name, field->name);
            return false;
        }
        struct expr value = {.kind = EXPR_STR, .str = {parameter->default_, span}};
        PUSH(&args, {.kind = EXPR_NAMED_ARG, .named_arg = {field->name, BOX(value), span}});
    }
    struct expr call = {.kind = EXPR_CALL, .call = {shape->name, args, span}};
    struct expr provided = {.kind = EXPR_IDENT, .ident = {slot, span}};
    PUSH(&wrapper->states, {slot, call, span});
    PUSH(&wrapper->provides, {slot, provided, span});
    return true;
}

static bool verify_snapshot_wrapper(struct ast_file *file, const struct widget *entry,
                                    struct slice *error) {
    struct ast_component *root = nullptr;
    EACH (component, file->components)
        if (slice_equal(component->name, entry->component))
            root = component;
    const struct ast_shape_decl *shape = verify_snapshot_shape(file, entry->props);
    if (!root || !shape) {
        *error = format("declare component `{}` and shape `{}` in app.contract", entry->component, entry->props);
        return false;
    }
    if (!entry->refresh.length)
        TRY(verify_snapshot_slots(root, error));
    struct syntax_span span = root->span;
    struct slice slot = entry->refresh.length ? TEXT("snapshot_props") : TEXT("snapshot_state");
    struct type_expr type = {.kind = TYPE_EXPR_NAMED, .named = {shape->name, span}};
    struct expr preview = {};
    TRY(verify_snapshot_preview(file, &type, &entry->preview, 0, &preview, error));
    struct ast_component wrapper = {.name = format("__snapshot_{}", entry->kind), .span = span};
    PUSH(&wrapper.states, {slot, preview, span});
    struct ast_node use = {.kind = AST_NODE_USE, .use = {.name = root->name, .span = span}};
    EACH (prop, root->props) {
        bool found = false;
        EACH (field, shape->fields)
            if (prop->ty.some && slice_equal(prop->name, field->name)
                && slice_equal(type_expr_text(&prop->ty.value), type_expr_text(&field->ty)))
                found = true;
        if (!found)
            break;
        struct expr base = {.kind = EXPR_IDENT, .ident = {slot, span}};
        struct expr member = {.kind = EXPR_MEMBER, .member = {BOX(base), prop->name, span}};
        PUSH(&use.use.args, {prop->name, member, span, true});
    }
    if (use.use.args.count != root->props.count || root->props.count != shape->fields.count) {
        *error = format("`{}` props must match every field and type of `{}`", root->name, shape->name);
        return false;
    }
    PUSH(&wrapper.view, use);
    struct slice_set reached = {};
    slice_set_add(&reached, root->name);
    uint32_t before;
    do {
        before = reached.count;
        EACH (component, file->components)
            if (slice_set_has(reached, component->name))
                EACH (node, ast_node_walk(component->view))
                    if ((*node)->kind == AST_NODE_USE)
                        slice_set_add(&reached, (*node)->use.name);
    } while (before != reached.count);
    RETAIN(component, &file->components, slice_set_has(reached, component->name));
    TRY(verify_snapshot_styles(file, error));
    EACH (component, file->components) {
        if (component->persist.count || component->mutations.count || component->resources.count
            || component->tasks.count || component->sequences.count) {
            *error = format("snapshot component `{}` must be a pure render", component->name);
            return false;
        }
        component->actions.count = 0;
    }
    file->tests.count = file->launch.count = file->sounds.count = 0;
    file->keyframes.count = file->timelines.count = 0;
    struct routes_decl_option routes = TAKE(&file->routes);
    struct v_next_syntax *vn = name_spans_vnext_mut(&file->names);
    vn->previews.count = vn->asserts.count = vn->assert_scenarios.count = 0;
    vn->app.some = false;
    struct fn_decl_list functions = TAKE(&file->fns);
    struct slice_set added = {};
    do {
        before = added.count;
        struct slice_set calls = scope_calls(file);
        EACH (fn, functions)
            if (slice_set_has(calls, fn->name) && slice_set_add(&added, fn->name))
                PUSH(&file->fns, *fn);
    } while (before != added.count);
    struct ast_shape_decl_list shapes = TAKE(&file->shapes);
    added = (struct slice_set){};
    do {
        before = added.count;
        struct scope_seen used = scope_collect(file);
        EACH (decl, shapes)
            if ((slice_equal(decl->name, entry->props) || slice_set_has(used.typed, decl->name)
                 || slice_set_has(used.called, decl->name)) && slice_set_add(&added, decl->name))
                PUSH(&file->shapes, *decl);
    } while (before != added.count);
    if (routes.some && slice_set_has(scope_calls(file), TEXT("path"))) {
        if (slice_equal(routes.value.slot, slot)) {
            *error = format("rename the `{}` router; the snapshot reader reserves that binding for entry data", slot);
            return false;
        }
        file->routes = routes;
        EACH (row, file->routes.value.rows)
            row->fields.count = 0;
    }
    TRY(verify_snapshot_injects(file, entry, &wrapper, error));
    struct ast_component_list components = TAKE(&file->components);
    PUSH(&file->components, wrapper);
    EXTEND(&file->components, components);
    return true;
}

static bool verify_snapshot_finish(struct plan *plan, const struct widget *entry, struct slice *error) {
    struct slice slot = entry->refresh.length ? TEXT("snapshot_props") : TEXT("snapshot_state");
    struct u32_option props = {}, configuration = {};
    EACH (row, plan->slots) {
        if (row->owner.some)
            continue;
        struct slice name = plan_str(plan, row->name);
        if (slice_equal(name, slot))
            props = (struct u32_option){true, row->ty};
        if (slice_is(name, "snapshot_configuration"))
            configuration = (struct u32_option){true, (uint32_t)(row - plan->slots.at)};
    }
    if (!props.some || (entry->configuration.some && !configuration.some)) {
        *error = TEXT("the snapshot plan omitted a required entry binding");
        return false;
    }
    struct plan_error invalid = {};
    if (entry->configuration.some) {
        struct plan_builder builder = plan_builder_from_plan(*plan);
        struct fields_range range = plan_type(plan, plan->slots.at[configuration.value].ty)->fields;
        struct slice_u32_pair_list fields = {};
        for (uint32_t i = 0; i < range.len; i++) {
            struct slice name = plan_str(plan, plan_field(plan, range.start + i)->name);
            EACH (parameter, entry->configuration.value.parameters) {
                if (!slice_equal(parameter->name, name))
                    continue;
                struct slice_list values = {};
                PUSH(&values, parameter->default_);
                EACH (value, parameter->values)
                    if (!slice_equal(value->first, parameter->default_))
                        PUSH(&values, value->first);
                PUSH(&fields, {name, plan_builder_string_enum(&builder, values)});
                break;
            }
        }
        if (fields.count != range.len) {
            *error = TEXT("the configuration fields differ from the declared parameters");
            return false;
        }
        uint32_t ty = plan_builder_record(&builder, TEXT("SnapshotConfiguration"), fields);
        if (!plan_builder_finish(builder, plan, &invalid)) {
            *error = format("invalid configuration: {}", plan_error_text(&invalid));
            return false;
        }
        plan->slots.at[configuration.value].ty = ty;
    }
    if (entry->refresh.length) {
        struct plan_builder builder = plan_builder_from_plan(*plan);
        uint32_t number = plan_builder_primitive(&builder, TYPE_KIND_NUMBER);
        struct slice_u32_pair_list fields = {};
        PUSH(&fields, {TEXT("date"), number});
        PUSH(&fields, {TEXT("props"), props.value});
        uint32_t row = plan_builder_record(&builder, TEXT("SnapshotTimelineEntry"), fields);
        uint32_t timeline = plan_builder_list_with_maximum(&builder, row, (struct u32_option){});
        struct u32_list params = {};
        PUSH(&params, number);
        uint32_t refresh = plan_builder_source(&builder, entry->refresh, params, timeline);
        if (!plan_builder_finish(builder, plan, &invalid)) {
            *error = format("invalid refresh signature: {}", plan_error_text(&invalid));
            return false;
        }
        plan->snapshot_refresh = (struct u32_option){true, refresh};
    } else {
        TRY(verify_snapshot_placements(plan, error));
    }
    plan->snapshot_entry = entry->kind;
    if (!plan_decode_snapshot(plan_encode(plan), entry->kind, plan, &invalid)) {
        *error = format("invalid snapshot plan: {}", plan_error_text(&invalid));
        return false;
    }
    return true;
}

static bool verify_snapshot_render(const struct verify_app *app, struct widget entry,
                                   struct plan *plan, struct source_map *map, struct slice *error) {
    const struct sources_sources *sources = app->map->sources;
    entry.component = verify_snapshot_name(sources, SCOPE_KIND_COMPONENT, entry.component);
    entry.props = verify_snapshot_name(sources, SCOPE_KIND_CALL, entry.props);
    const struct ast_file *input = app->map->snapshot_input ? &app->map->snapshot_input->second : app->file;
    if (!input) {
        *error = TEXT("the snapshot entry has no source file");
        return false;
    }
    struct ast_file file = ast_file_clone(input);
    TRY(verify_snapshot_wrapper(&file, &entry, error));
    struct strings_strings *strings = nullptr;
    const struct manifest *manifest = &sources->manifest.value;
    struct compile_error_list errors = {};
    struct compile_cx cx = {.hostless = true};
    struct lowered_plan_sites_option_pair result = {};
    struct capture_sites_profile_bool_component_tier_tuple target = {
        {.kind = CAPTURE_SITES_VERIFICATION}, PROFILE_WEB, false, COMPONENT_TIER_DEFS};
    struct slice_option_json_ref_pair assets = {{true, app->app}, &manifest->json};
    if (!strings_load_with_manifest(app->app, manifest, &strings, &errors)
        || !lowered_compile_file_lowered_with_holes(
            &cx, &file, assets, strings, target, nullptr, nullptr, nullptr, nullptr,
            (struct slice_option_bool_pair){}, (struct slice_declared_view_map){}, &result, &errors)) {
        EACH (finding, errors)
            *finding = sources_sources_resolve(sources, *finding);
        *error = compile_errors_text(errors);
        return false;
    }
    if (result.first.kind != LOWERED_PLAN_ORDINARY) {
        *error = TEXT("a snapshot entry cannot own a collection");
        return false;
    }
    *plan = result.first.ordinary;
    TRY(verify_snapshot_finish(plan, &entry, error));
    plan->app_id = manifest->id;
    map->sources = app->map->sources;
    if (result.second.some)
        map->sites = BOX(result.second.value);
    return true;
}

static void verify_snapshot_entries(const struct verify_app *app, struct verify_report *report) {
    if (!app->map || !app->map->sources || !app->map->sources->manifest.some)
        return;
    const struct manifest *manifest = &app->map->sources->manifest.value;
    struct widget_list widgets = {};
    struct activity_list activities = {};
    struct watch_entry_option watch = {};
    struct slice error = {};
    if (!manifest_widgets(manifest, &widgets, &error)
        || !manifest_live_activities(manifest, &activities, &error)
        || !manifest_watch(manifest, &watch, &error)) {
        PUSH(&report->refused, error);
        return;
    }
    EACH (activity, activities)
        PUSH(&widgets, {.kind = activity->kind, .component = activity->component,
                        .props = activity->state, .preview = activity->preview});
    EACH (entry, widgets) {
        struct plan plan = {};
        struct source_map map = {};
        struct slice kind = entry->refresh.length ? TEXT("widget") : TEXT("activity");
        if (!verify_snapshot_render(app, *entry, &plan, &map, &error)) {
            PUSH(&report->refused, format("{} `{}`: {}", kind, entry->kind, error));
            continue;
        }
        if (!entry->refresh.length) {
            struct slice digest = slice_repeat(TEXT("0"), 64);
            uint64_t bytes = activity_payload_bytes(entry->kind, digest, digest, &entry->preview);
            if (bytes > ACTIVITY_PAYLOAD_LIMIT) {
                PUSH(&report->refused,
                     format("{}:0:0 [snapshot-activity-size] activity {} preview: attributes and state "
                            "budget {} bytes (conservative JSON bound); the limit is {} bytes; shorten the state",
                            path_join(app->app, TEXT("app.contract")), entry->kind, bytes,
                            ACTIVITY_PAYLOAD_LIMIT));
                continue;
            }
        }
        verify_termination_entry(report, app, kind, entry->kind, TEXT("app.contract"), &plan, &map);
    }
    if (watch.some) {
        struct plan plan = {};
        struct source_map map = {};
        if (verify_snapshot_watch(app, &watch.value, &plan, &map, &error))
            verify_termination_entry(report, app, WATCH_KIND, WATCH_KIND, watch.value.source, &plan, &map);
        else
            PUSH(&report->refused, error);
    }
}
