// engine/core-engine/src/development/views.rs
#include "development-views.h"

#if EXACT_ENGINE_DEVELOPMENT
#include "../base/file.h"
#include "../driver/driver.h"
#include "../modules/modules.h"

static bool view_binding(const struct declared_view *declared, struct json input,
                         struct binding_option *out, struct slice *error) {
    if (input.kind == JSON_NULL)
        return true;
    struct json event = json_member(&input, TEXT("event"));
    struct json args = json_member(&input, TEXT("args"));
    if (input.kind != JSON_OBJECT || input.object.count != 2 || event.kind != JSON_STRING
        || args.kind != JSON_ARRAY) {
        *error = TEXT("supply a binding with a string event and an array of args");
        return false;
    }
    const struct slice_list *types = declared->events
        ? slice_slice_list_map_get(*declared->events, event.string) : nullptr;
    if (!types) {
        *error = format("use a declared event, found {}", json_print(event));
        return false;
    }
    if (args.array.count != types->count) {
        *error = format("{} argument count must be {}, got {}", event.string, types->count, args.array.count);
        return false;
    }
    *out = (struct binding_option){true, {event.string, args.array}};
    return true;
}

static bool parse_fixture(const struct declared_view *declared, struct json input,
                          struct views_view *view, struct slice *error) {
    if (input.kind != JSON_OBJECT) {
        *error = TEXT("supply a view object");
        return false;
    }
    EACH (field, input.object) {
        if (!slice_in(field->key, "name", "tap", "down", "move", "up")) {
            *error = format("unknown field `{}`", field->key);
            return false;
        }
    }
    struct json name = json_member(&input, TEXT("name"));
    if (name.kind != JSON_NULL) {
        const struct slice *type = name.kind == JSON_STRING
            ? slice_slice_map_get(declared->props, name.string) : nullptr;
        if (!type || !slice_in(*type, "string", "option<string>")) {
            *error = format("name needs a declared string prop, found {}", json_print(name));
            return false;
        }
        view->name = (struct slice_option){true, name.string};
    }
    const struct json down = json_member(&input, TEXT("down"));
    const struct json move = json_member(&input, TEXT("move"));
    const struct json up = json_member(&input, TEXT("up"));
    if ((down.kind == JSON_NULL) != (move.kind == JSON_NULL)
        || (down.kind == JSON_NULL) != (up.kind == JSON_NULL)) {
        *error = TEXT("supply down, move and up together for a drag");
        return false;
    }
    return view_binding(declared, json_member(&input, TEXT("tap")), &view->tap, error)
        && view_binding(declared, down, &view->down, error)
        && view_binding(declared, move, &view->movement, error)
        && view_binding(declared, up, &view->up, error);
}

static bool load_package(const struct source_map *map, struct slice package, struct slice slug,
                         struct slice_views_view_map *out, struct slice *error) {
    if (!map || !map->graph_base || !map->sources) {
        *error = TEXT("a view fixture needs the compiled source map");
        return false;
    }
    struct slice folder, canonical;
    TRY(linked_module(map->graph_base->app_root, slug, (struct slice_option){}, &folder, error));
    struct directory directory;
    struct u8_list bytes = {};
    struct file_error failure = {};
    // A module can link to a shared package. The fixture itself must be a regular file.
    if (!path_canonical(folder, &canonical, &failure)
        || !directory_root(canonical, false, &directory, &failure)
        || !directory_read_bounded(&directory, TEXT("views.test.json"), 64 * 1024, &bytes, &failure)) {
        if (failure.kind == FILE_NOT_FOUND)
            return true;
        *error = format("use a regular file of at most 64 KiB without symlinks ({})", failure.text);
        return false;
    }
    struct slice text = text_of_bytes(bytes);
    if (!text_is_utf8(text)) {
        *error = TEXT("use UTF-8 text");
        return false;
    }
    struct json file;
    TRY(json_parse(text, &file, error));
    if (file.kind != JSON_OBJECT) {
        *error = TEXT("supply an object keyed by declared view name");
        return false;
    }
    EACH (entry, file.object) {
        struct slice tag = local_view_tag(package, entry->key);
        const struct package_view *view = slice_package_view_map_get(map->sources->views, tag);
        if (!view || !slice_equal(view->package, package)) {
            *error = format("use a view declared in {}, found {}", package, json_print(json_text(entry->key)));
            return false;
        }
        struct views_view fixture = {};
        if (!parse_fixture(&view->declared, entry->value, &fixture, error)) {
            *error = format("{}: {}", entry->key, *error);
            return false;
        }
        slice_views_view_map_put(out, view->tag, fixture);
    }
    return true;
}

bool dev_load_views(const struct source_map *map, const struct plan *plan, struct slice_views_view_map *out,
                    struct slice *error) {
    struct slice_set packages = {};
    EACH (view, plan->views) {
        struct slice package = plan_str(plan, view->package);
        if (slice_starts(package, TEXT("local/")) && slice_starts(local_provider_interface(package), TEXT("local/")))
            slice_set_add(&packages, package);
    }
    *out = (struct slice_views_view_map){};
    EACH (package, packages) {
        struct slice slug = slice_from(*package, TEXT("local/").length);
        if (!load_package(map, *package, slug, out, error)) {
            *error = format("modules/{}/views.test.json: {}", slug, *error);
            return false;
        }
    }
    return true;
}

static const struct scene_delta_text *view_column(struct core_engine_core_engine *self,
                                                   struct slot_id id, enum generated_prop_id column) {
    if (!self->session.some)
        return nullptr;
    struct reader_projection reader = state_session_reader(&self->session.value);
    struct text_node_option node = reader_projection_get(&reader, id);
    struct set *set = node.some ? properties_properties_carried(&node.value.properties) : nullptr;
    return set ? carried_column_text(set, column) : nullptr;
}

static const struct views_view *view_fixture(struct core_engine_core_engine *self, struct slot_id id) {
    const struct dev_state *dev = self->inspect.dev;
    if (!dev || !dev->views)
        return nullptr;
    const struct scene_delta_text *tag = view_column(self, id, GENERATED_PROP_ID_NATIVE_VIEW_MODULE_NAME);
    return tag ? slice_views_view_map_get(*dev->views, tag->value) : nullptr;
}

struct slice_option dev_view_name(struct core_engine_core_engine *self, struct slot_id id,
                                  const struct snapshot_snapshot *scene, uint32_t node) {
    const struct views_view *view = view_fixture(self, id);
    if (!view || !view->name.some)
        return (struct slice_option){};
    const struct scene_label_slice_pair *label = u64_scene_label_slice_pair_map_get(scene->sides.labels, node);
    if (label)
        return (struct slice_option){true, label->second};
    const struct scene_delta_text *props = view_column(self, id, GENERATED_PROP_ID_NATIVE_VIEW_PROPS);
    struct json values;
    struct slice error;
    if (!props || !json_parse(props->value, &values, &error))
        return (struct slice_option){};
    struct json name = json_member(&values, view->name.value);
    return name.kind == JSON_STRING ? (struct slice_option){true, name.string} : (struct slice_option){};
}

const struct binding *dev_view_binding(struct core_engine_core_engine *self, struct slot_id id,
                                       enum event_kind kind) {
    const struct views_view *view = view_fixture(self, id);
    if (!view)
        return nullptr;
    switch (kind) {
    case EVENT_KIND_PRESS:
        return view->tap.some && !state_session_handler(&self->session.value, id, kind).some
            ? &view->tap.value : nullptr;
    case EVENT_KIND_POINTERDOWN:
        return view->down.some ? &view->down.value : nullptr;
    case EVENT_KIND_POINTERMOVE:
        return view->movement.some ? &view->movement.value : nullptr;
    case EVENT_KIND_POINTERUP:
        return view->up.some ? &view->up.value : nullptr;
    default:
        return nullptr;
    }
}

struct u32_option dev_view_handler(struct core_engine_core_engine *self, struct slot_id id, struct slice event) {
    if (!self->session.some)
        return (struct u32_option){};
    struct u32_option site = state_session_node_site(&self->session.value, id);
    if (!site.some)
        return (struct u32_option){};
    struct nodes_row node = plan_node(self->plan, site.value);
    EACH (index, handlers_range_iter(node.handlers)) {
        const struct handlers_row *handler = plan_handler(self->plan, *index);
        struct slice_option name = plan_view_event_name(self->plan, handler);
        if (name.some && slice_equal(name.value, event))
            return (struct u32_option){true, handler->action};
    }
    return (struct u32_option){};
}

static void coordinates(struct json *value, struct f64_x2 point) {
    if (value->kind == JSON_STRING) {
        if (slice_is(value->string, "$x"))
            *value = json_f64(point.at[0]);
        else if (slice_is(value->string, "$y"))
            *value = json_f64(point.at[1]);
    } else if (value->kind == JSON_ARRAY) {
        EACH (item, value->array)
            coordinates(item, point);
    } else if (value->kind == JSON_OBJECT) {
        EACH (field, value->object)
            coordinates(&field->value, point);
    }
}

static enum verdict send_view_event(struct core_engine_core_engine *self, struct slot_id id, struct slice event,
                                    struct json args, struct api_write_list *writes) {
    struct u32_option action = dev_view_handler(self, id, event);
    if (!action.some) {
        struct refusal_reason reason = {.kind = REFUSAL_REASON_NAMED,
            .named = TEXT("Bind the declared view event to a typed action.")};
        PUSH(&self->log.refused, {turn_log_next_index(&self->log), reason});
        return VERDICT_COMMIT_REFUSED;
    }
    struct json wire = OBJECT({TEXT("exact:event"), json_text(event)}, {TEXT("args"), args});
    struct plan_value_option payload = {true, plan_value_str(json_print(wire))};
    struct f64_option sample = core_engine_core_engine_prepare_input(self);
    struct u32_list_action_fault_u32_event_error_trap_result result = {};
    result.ok = state_session_dispatch_at(&self->session.value, id, EVENT_KIND_MESSAGE, payload, sample,
                                          &result.value, &result.error);
    return core_engine_core_engine_finish_input(self, id, EVENT_KIND_MESSAGE, action, result, writes);
}

struct verdict_option dev_deliver_view_message(struct core_engine_core_engine *self, struct slot_id id,
                                              enum event_kind kind, struct f64_x2_option offset,
                                              struct api_write_list *writes) {
    const struct binding *binding = dev_view_binding(self, id, kind);
    if (!binding)
        return (struct verdict_option){};
    struct json args = json_array(binding->args);
    if (offset.some) {
        args = json_clone(args);
        coordinates(&args, offset.value);
    }
    return (struct verdict_option){true, send_view_event(self, id, binding->event, args, writes)};
}

bool dev_view_mount(struct core_engine_core_engine *self, uint32_t node, struct slice event,
                    uint32_t *out, struct slice *error) {
    struct state_session_ref_slot_id_pair_option mounted = core_engine_core_engine_mounted_node(self, node);
    if (mounted.some && core_engine_core_engine_authored_test(self)
        && dev_view_handler(self, mounted.value.second, event).some) {
        struct u32_option generation = core_engine_core_engine_slot_generation(self, mounted.value.second);
        if (generation.some) {
            *out = generation.value;
            return true;
        }
    }
    *error = format("the mounted node listens for no view event {}", json_print(json_text(event)));
    return false;
}

enum verdict dev_authored_view_event(struct core_engine_core_engine *self, const struct view_event *sent,
                                     struct api_write_list *writes) {
    if (!core_engine_core_engine_authored_test(self))
        return VERDICT_APP_REFUSED;
    struct json_list args = {};
    if (sent->payload.some) {
        struct json value;
        struct slice error;
        if (!json_parse(sent->payload.value, &value, &error))
            return VERDICT_APP_REFUSED;
        PUSH(&args, value);
    }
    struct scene_target target = {0, sent->node, sent->generation};
    struct slot_id_option id = core_engine_core_engine_live_native_slot(self, target, true);
    if (!id.some)
        return VERDICT_DROPPED;
    return send_view_event(self, id.value, sent->event, json_array(args), writes);
}
#endif
