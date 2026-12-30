// android/tool/src/native_views.rs and android/tool/src/main.rs
#include "android.h"
#include "../base/file.h"
#include "../base/outside.h"
#include "../driver/manifest/minimum.h"

bool android_window_extensions(const struct plan *plan) {
    if (plan->route_splits.count)
        return true;
    EACH (resource, plan->resources) {
        if (!slice_is(plan_str(plan, resource->source), "exactViewport"))
            continue;
        const struct types_row *type = plan_type(plan, resource->ty);
        for (uint32_t i = 0; i < type->fields.len; i++) {
            const struct fields_row *field = plan_field(plan, type->fields.start + i);
            if (slice_in(plan_str(plan, field->name), "devicePosture", "horizontalViewportSegments",
                         "verticalViewportSegments", "segments"))
                return true;
        }
    }
    // A label may contain the name of a segment unit. Only styles read its length.
    struct plan_code_list pending = {};
    EACH (binding, plan->bindings)
        if (binding->kind == BINDING_KIND_STYLE)
            PUSH(&pending, binding->expr);
    struct u64_set seen = {};
    while (pending.count) {
        struct plan_code code = pending.at[--pending.count];
        if (!u64_set_add(&seen, ((uint64_t)code.offset << 32) | code.len))
            continue;
        EACH (op, bytecode_instructions(plan_code(plan, code))) {
            if (!op->ok)
                continue;
            uint32_t id = (uint32_t)op->value.args.at[0];
            if (op->value.op == OPCODE_STR && slice_contains(plan_str(plan, (struct str_id){id}), TEXT("viewport-segment-")))
                return true;
            if (op->value.op == OPCODE_LOAD_DERIVE)
                PUSH(&pending, plan->derives.at[id].body);
            if (op->value.op == OPCODE_LOAD_SLOT)
                PUSH(&pending, plan->slots.at[id].init);
        }
    }
    return false;
}

static bool activity_command(void *context, struct slice name, uint64_t argc) {
    (void)context;
    return slice_is(name, "share") || (slice_is(name, "openURL") && (argc == 1 || argc == 2));
}

// Native providers need the SDK's module and Activity source generator.
static bool stage_providers(const struct plan *plan, const struct json *config) {
    if (plan->modules.count || plan->views.count || plan_account_call(plan).some
        || json_get(config, TEXT("orientation")) || json_get(config, TEXT("protocol_handlers"))
        || select_frame_tabs(plan) || select_video_picture(plan)
        || queries_any_command(plan, activity_command, nullptr) || android_window_extensions(plan))
        return true;
    EACH (node, plan->nodes)
        if (node->node_type == GENERATED_NODE_TYPE_NATIVE_VIEW)
            return true;
    return false;
}

struct u32_option android_ndk_limit(const struct json *config) {
    struct json host = json_member(config, TEXT("host"));
    struct json android = json_member(&host, TEXT("android"));
    if (!json_get(&android, TEXT("minSdkVersion")))
        return (struct u32_option){};
    struct slice_option ndk = environment(TEXT("ANDROID_NDK"));
    struct slice content, error;
    struct json versions;
    uint64_t limit;
    if (ndk.some && file_read_text(path_join(ndk.value, TEXT("meta/platforms.json")), &content, nullptr)
        && json_parse(content, &versions, &error)) {
        struct json maximum = json_member(&versions, TEXT("max"));
        if (json_is_u64(&maximum, &limit) && limit <= UINT32_MAX)
            return (struct u32_option){true, (uint32_t)limit};
    }
    return (struct u32_option){};
}

bool android_profile(const struct plan *plan, struct slice app, struct slice *out, struct slice *error) {
    struct manifest manifest;
    TRY(android_manifest(app, &manifest, error));
    struct json worlds = json_member(&manifest.json, TEXT("worlds"));
    bool world = worlds.kind == JSON_OBJECT && worlds.object.count;
    uint32_t minimum;
    TRY(manifest_android_minimum(&manifest.json, world, android_ndk_limit(&manifest.json), &minimum, error));
    struct builder metadata = {};
    if (stage_providers(plan, &manifest.json))
        put(&metadata, TEXT("stage_providers=1\n"));
    else
        put_format(&metadata, "staged_native_views=0\nmin_sdk={}\n", minimum);
    android_stage_flags(plan, &metadata);
    *out = built(&metadata);
    return true;
}

void android_stage_flags(const struct plan *plan, struct builder *out) {
    static const struct {
        const char *name;
        bool (*used)(const struct plan *);
    } flags[] = {
        {"single_line_inputs", android_single_line_inputs},
        {"field_length", android_field_length},
        {"keyboard", android_keyboard},
        {"child_order", android_child_order},
        {"image_data", android_image_data},
        {"material_backdrop", android_material_backdrop},
        {"gestures", android_gestures},
        {"bound_shapes", android_bound_shapes},
        {"bound_dashes", android_bound_dashes},
        {"bound_outlines", android_bound_outlines},
        {"tap_positions", android_tap_positions},
        {"text_root", android_fixed_text},
        {"viewport_scheme", android_viewport_scheme},
        {"offset_wake", android_offset_wake},
        {"shared_streams", android_shared_streams},
    };
    for (size_t i = 0; i < sizeof flags / sizeof *flags; i++)
        put_format(out, "{}={}\n", flags[i].name, (unsigned)flags[i].used(plan));
}
