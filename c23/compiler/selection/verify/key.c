// Port of session/verify/src/key.rs: Schema::read, Snapshot::project, and observe.
// Include in walk.inc after verify_observed, verify_role_text, and the verify-key helpers.

#include "../queries.h"

static bool verify_key_observe(struct core_engine_core_engine *engine, const struct plan *plan,
                               struct slice url, struct verify_world *world,
                               struct verify_release *released, struct verify_observed *out) {
    *out = (struct verify_observed){.url = url,
                                    .actions = verify_last_action_provenance(engine)};
    struct deadline_option deadline = core_engine_core_engine_deadline(engine);
    if (deadline.some) {
        out->has_deadline = true;
        out->deadline_at = deadline.value.at_ms;
        out->deadline_now = deadline.value.now_ms;
    }

    struct slice router = {};
    if (plan->router.some)
        router = plan_str(plan, plan->slots.at[plan->router.value].name);
    struct verify_write *writes = nullptr;
    uint32_t write_count = 0;
    verify_engine_writes(engine, &writes, &write_count);
    struct u32_list scrollable = dev_scrollable(engine);
    struct verify_work_list keyed_work = {};
    for (uint32_t i = 0; i < released->pending.count; i++)
        PUSH(&keyed_work, released->pending.at[i]);
    for (uint32_t i = 0; i < released->calls.withheld.count; i++) {
        uint64_t ticket = released->calls.withheld.at[i];
        struct verify_call *call = verify_call_find(&released->calls, ticket);
        if (call)
            PUSH(&keyed_work, ((struct verify_work){.ticket = ticket, .method = TEXT("call"),
                                                    .url = call->source, .target = call->target,
                                                    .body_bytes = call->args}));
    }

    struct u8_list provider_bytes = {};
    bool provider_present = verify_world_state_key(world, &provider_bytes);
    struct builder provider_text = {};
    if (provider_present) {
        put_byte(&provider_text, '[');
        for (uint32_t i = 0; i < provider_bytes.count; i++) {
            if (i)
                put(&provider_text, TEXT(", "));
            put_format(&provider_text, "{}", (uint64_t)provider_bytes.at[i]);
        }
        put_byte(&provider_text, ']');
    }

    struct builder text = {};
    put_format(&text, "url {}\n", url);
    struct slice at = url;
    uint32_t hash = slice_find(url, TEXT("#"), 0);
    if (hash != NONE)
        at = slice_to(url, hash);
    struct snapshot_snapshot scene = {};
    struct slice error = {};
    if (!dev_read_scene_raw(engine, &scene, &error)) {
        out->unread = true;
        out->unread_why = error;
        put(&text, TEXT("unread true\n"));
        verify_writes_text(&text, writes, write_count, router);
        verify_work_text(&text, &keyed_work);
        if (provider_present)
            put_format(&text, "provider {}\n", built(&provider_text));
        out->scrolls = scrollable;
        out->key_text = built(&text);
        out->key = session_digest(0, out->key_text);
        return true;
    }

    put(&text, TEXT("unread false\n"));
    bool images = select_images(plan);
    if (!images) {
        struct verify_reachability_report reachability =
            verify_check_pointer_reachability(&scene, nullptr, nullptr);
        out->occluded = verify_scene_live_occlusions(&reachability);
    }
    struct scene_entry_slice_pair_ref_list entries = snapshot_snapshot_entries(&scene);
    for (uint32_t i = 0; i < entries.count; i++) {
        const struct scene_entry_slice_pair *pair = entries.at[i];
        const struct scene_entry *entry = &pair->first;
        put_format(&text, "entry {} {} {} {}\n", (uint64_t)entry->order,
                   (uint64_t)entry->presentation, pair->second, (uint64_t)entry->route);
        if (slice_equal(pair->second, at) && entry->route != 0) {
            out->has_route = true;
            out->route = entry->route;
        }
    }
    verify_writes_text(&text, writes, write_count, router);
    verify_work_text(&text, &keyed_work);
    if (provider_present)
        put_format(&text, "provider {}\n", built(&provider_text));

    // Image identity comes only from the engine's observable node-ID set.
    struct u32_list image_nodes = images ? verify_engine_image_nodes(engine) : (struct u32_list){};
    struct u32_list order = snapshot_snapshot_all_reading_order(&scene);
    EACH (node, order) {
        const struct scene_item *item = snapshot_snapshot_item(&scene, *node);
        if (!item)
            continue;
        uint32_t depth = 0, ancestor = *node;
        for (;;) {
            struct u32_option parent = snapshot_snapshot_parent(&scene, ancestor);
            if (!parent.some)
                break;
            depth++;
            ancestor = parent.value;
        }
        struct scene_role_option role = snapshot_snapshot_role(&scene, *node);
        bool image = verify_key_image_node(&image_nodes, *node);
        struct slice role_text = verify_key_role_text(role, item->node.kind, image);
        const struct scene_label_slice_pair *label =
            u64_scene_label_slice_pair_map_get(scene.sides.labels, *node);
        const struct scene_text_slice_pair *shows =
            u64_scene_text_slice_pair_map_get(scene.sides.texts, *node);
        bool inert = snapshot_snapshot_inert(&scene, *node);
        struct slice label_text = label ? label->second : (struct slice){};
        struct slice shows_text = shows ? shows->second : (struct slice){};
        put_format(&text, "node {} {} {} {} ", (uint64_t)depth, (uint64_t)item->node.kind,
                   (uint64_t)item->node.flags, role_text);
        if (label)
            put_format(&text, "Some({:?}) ", label_text);
        else
            put(&text, TEXT("None "));
        if (shows)
            put_format(&text, "Some({:?}) ", shows_text);
        else
            put(&text, TEXT("None "));
        put_format(&text, "{}\n", inert ? TEXT("true") : TEXT("false"));
        verify_key_append_image_box(&text, image, item->node.x, item->node.y,
                                    item->node.width, item->node.height);
        if ((item->node.flags & (PRESSABLE | EDITABLE)) == 0 || inert)
            continue;
        struct slice_option name = snapshot_snapshot_name(&scene, *node);
        PUSH(&out->controls, ((struct verify_control){
                                 .node = *node,
                                 .role = role_text,
                                 .name = name.some ? name.value : (struct slice){}}));
        if ((item->node.flags & PRESSABLE) != 0 && snapshot_snapshot_takes_input(&scene, *node))
            PUSH(&out->presses, *node);
    }
    EACH (node, scrollable)
        if (!snapshot_snapshot_inert(&scene, *node))
            PUSH(&out->scrolls, *node);
    out->key_text = built(&text);
    out->key = session_digest(0, out->key_text);
    return true;
}
