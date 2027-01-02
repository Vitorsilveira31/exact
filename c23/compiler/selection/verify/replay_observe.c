// session/verify/src/replay.rs::observe and key.rs::observe over a session client.
#include "replay_observe.h"
#include "../../base/json-reader.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

struct replay_observe_data {
    struct slice url;
    struct verify_write *writes;
    uint32_t write_count;
    struct verify_work_list work;
    struct snapshot_snapshot scene;
    struct u32_list images;
    bool shown;
    struct slice unknown;
};

static bool replay_observe_call(struct session_client *client, struct json op,
                                struct slice variant, struct json *payload,
                                struct slice *error) {
    struct json diagnostic = {};
    if (cli_session_call_variant(client, op, variant, payload, &diagnostic))
        return true;
    *error = format("independent replay {} read failed: {}", variant, json_print(diagnostic));
    return false;
}

static void replay_observe_unknown(struct replay_observe_data *data, struct slice why) {
    if (!data->unknown.length) {
        data->unknown = why;
        data->shown = false;
    }
}

static bool replay_observe_string(const struct json *value, struct slice *out) {
    if (!value || value->kind != JSON_STRING)
        return false;
    *out = value->string;
    return true;
}

static bool replay_observe_u64(const struct json *value, uint64_t *out) {
    return value && json_is_u64(value, out);
}

static bool replay_observe_writes(struct replay_observe_data *data, const struct json *turns,
                                  struct slice *error) {
    if (!turns || turns->kind != JSON_ARRAY) {
        *error = TEXT("independent replay turns did not return a turn array");
        return false;
    }
    for (uint32_t i = 0; i < turns->array.count; i++) {
        const struct json *writes = json_get(&turns->array.at[i], TEXT("writes"));
        if (!writes || writes->kind != JSON_ARRAY) {
            *error = TEXT("an independent replay turn omitted its writes array");
            return false;
        }
        for (uint32_t j = 0; j < writes->array.count; j++) {
            const struct json *row = &writes->array.at[j];
            struct slice slot = {}, value = {};
            if (!replay_observe_string(json_get(row, TEXT("slot")), &slot)
                || !replay_observe_string(json_get(row, TEXT("value")), &value)) {
                *error = TEXT("an independent replay write omitted its string slot or value");
                return false;
            }
            uint32_t at = 0;
            while (at < data->write_count && !slice_equal(data->writes[at].slot, slot))
                at++;
            if (at < data->write_count) {
                data->writes[at].value = value;
                continue;
            }
            struct verify_write *next =
                allocate((size_t)(data->write_count + 1) * sizeof *next);
            if (data->write_count)
                memcpy(next, data->writes, (size_t)data->write_count * sizeof *next);
            next[data->write_count++] = (struct verify_write){slot, value};
            data->writes = next;
        }
    }
    if (data->write_count > 1)
        qsort(data->writes, data->write_count, sizeof *data->writes, verify_write_order);
    return true;
}

static bool replay_observe_work(struct replay_observe_data *data, const struct json *items,
                               struct slice *error) {
    if (!items || items->kind != JSON_ARRAY) {
        *error = TEXT("independent replay outstanding did not return a work array");
        return false;
    }
    for (uint32_t i = 0; i < items->array.count; i++) {
        const struct json *item = &items->array.at[i];
        const struct json *capability = json_get(item, TEXT("capability"));
        const struct json *body = json_get(item, TEXT("body"));
        struct verify_work work = {};
        uint64_t ticket = 0;
        if (!replay_observe_u64(json_get(capability, TEXT("ticket")), &ticket)
            || !replay_observe_string(json_get(item, TEXT("method")), &work.method)
            || !replay_observe_string(json_get(item, TEXT("url")), &work.url)
            || !replay_observe_string(json_get(item, TEXT("target")), &work.target)
            || !body || body->kind != JSON_ARRAY) {
            *error = TEXT("independent replay work omitted ticket, method, URL, target or body");
            return false;
        }
        work.ticket = ticket;
        work.body_bytes.count = body->array.count;
        work.body_bytes.room = body->array.count;
        if (body->array.count)
            work.body_bytes.at = allocate((size_t)body->array.count);
        for (uint32_t j = 0; j < body->array.count; j++) {
            uint64_t byte = 0;
            if (!replay_observe_u64(&body->array.at[j], &byte) || byte > UINT8_MAX) {
                *error = TEXT("independent replay work body contains a non-byte value");
                return false;
            }
            work.body_bytes.at[j] = (uint8_t)byte;
        }
        PUSH(&data->work, work);
    }
    return true;
}

static bool replay_observe_member_u32(const struct json *object, struct slice name,
                                      uint32_t *out) {
    uint64_t value = 0;
    if (!replay_observe_u64(json_get(object, name), &value) || value > UINT32_MAX)
        return false;
    *out = (uint32_t)value;
    return true;
}

static bool replay_observe_member_f32(const struct json *object, struct slice name, float *out) {
    double value = 0;
    const struct json *field = json_get(object, name);
    if (!field || !json_is_f64(field, &value) || !isfinite(value) || value < -FLT_MAX
        || value > FLT_MAX)
        return false;
    *out = (float)value;
    return true;
}

static bool replay_observe_member_slice(const struct json *object, struct slice name,
                                        struct slice *out) {
    return replay_observe_string(json_get(object, name), out);
}

static bool replay_observe_revision_text(struct scene_revision *revision, struct slice text,
                                         uint32_t *offset, uint32_t *count) {
    struct slice bytes = {(const char *)revision->utf8.at, revision->utf8.count};
    uint32_t found = slice_find(bytes, text, 0);
    if (found == NONE || text.length > UINT32_MAX)
        return false;
    *offset = found;
    *count = (uint32_t)text.length;
    return true;
}

// The server's replay_scene projection follows the serde Revision spelling and carries the
// exact rows needed by Snapshot::project: header, nodes/children, texts, labels, roles, entries,
// removals, utf8 and replaces. Strings retain their Rust wire values and are re-offset into the
// revision's utf8 table; a missing or malformed field is an unknown observation.
static bool replay_observe_decode_revision(const struct json *wire, struct scene_revision *out,
                                           struct slice *error) {
    *out = (struct scene_revision){};
    const struct json *header = json_get(wire, TEXT("header"));
    uint64_t wide = 0;
    if (!header || !replay_observe_u64(json_get(header, TEXT("session")), &out->header.session)
        || !replay_observe_u64(json_get(header, TEXT("revision")), &out->header.revision)
        || !replay_observe_u64(json_get(header, TEXT("base")), &out->header.base)
        || !replay_observe_u64(json_get(header, TEXT("tables")), &out->header.tables)
        || !replay_observe_member_u32(header, TEXT("schema"), &out->header.schema)
        || !replay_observe_member_u32(header, TEXT("generation"), &out->header.generation)
        || !replay_observe_member_u32(header, TEXT("whole"), &out->header.whole)
        || !replay_observe_member_u32(header, TEXT("roots"), &out->header.roots)) {
        *error = TEXT("take_revision omitted a required serde Revision header field");
        return false;
    }
    const struct json *utf8 = json_get(wire, TEXT("utf8"));
    const struct json *children = json_get(wire, TEXT("children"));
    const struct json *nodes = json_get(wire, TEXT("nodes"));
    const struct json *texts = json_get(wire, TEXT("texts"));
    const struct json *labels = json_get(wire, TEXT("labels"));
    const struct json *roles = json_get(wire, TEXT("roles"));
    const struct json *entries = json_get(wire, TEXT("entries"));
    const struct json *removals = json_get(wire, TEXT("removals"));
    const struct json *replaces = json_get(wire, TEXT("replaces"));
    const struct json *arrays[] = {utf8, children, nodes, texts, labels, roles,
                                   entries, removals, replaces};
    for (uint32_t i = 0; i < sizeof arrays / sizeof arrays[0]; i++)
        if (!arrays[i] || arrays[i]->kind != JSON_ARRAY) {
            *error = TEXT("take_revision omitted a required serde Revision row array");
            return false;
        }
    for (uint32_t i = 0; i < utf8->array.count; i++) {
        if (!replay_observe_u64(&utf8->array.at[i], &wide) || wide > UINT8_MAX) {
            *error = TEXT("take_revision utf8 table contains a non-byte value");
            return false;
        }
        PUSH(&out->utf8, (uint8_t)wide);
    }
    for (uint32_t i = 0; i < children->array.count; i++) {
        if (!replay_observe_u64(&children->array.at[i], &wide) || wide > UINT32_MAX) {
            *error = TEXT("take_revision children table contains an invalid node id");
            return false;
        }
        PUSH(&out->children, (uint32_t)wide);
    }
    if (out->header.roots > out->children.count) {
        *error = TEXT("take_revision roots exceed the children table");
        return false;
    }

    uint32_t child_at = out->header.roots;
    for (uint32_t i = 0; i < nodes->array.count; i++) {
        const struct json *row = &nodes->array.at[i];
        const struct json *row_children = json_get(row, TEXT("children"));
        struct scene_node node = {};
        if (!row_children || row_children->kind != JSON_ARRAY
            || !replay_observe_member_u32(row, TEXT("node"), &node.node)
            || !replay_observe_member_u32(row, TEXT("generation"), &node.generation)
            || !replay_observe_member_u32(row, TEXT("kind"), &node.kind)
            || !replay_observe_member_u32(row, TEXT("flags"), &node.flags)
            || !replay_observe_member_f32(row, TEXT("x"), &node.x)
            || !replay_observe_member_f32(row, TEXT("y"), &node.y)
            || !replay_observe_member_f32(row, TEXT("width"), &node.width)
            || !replay_observe_member_f32(row, TEXT("height"), &node.height)
            || row_children->array.count > UINT32_MAX - child_at
            || child_at + row_children->array.count > out->children.count) {
            *error = TEXT("take_revision contained an invalid node row");
            return false;
        }
        node.children_offset = child_at;
        node.children_count = row_children->array.count;
        for (uint32_t j = 0; j < row_children->array.count; j++) {
            uint64_t child = 0;
            if (!replay_observe_u64(&row_children->array.at[j], &child)
                || child > UINT32_MAX || child != out->children.at[child_at + j]) {
                *error = TEXT("take_revision node children disagree with its children table");
                return false;
            }
        }
        child_at += node.children_count;
        PUSH(&out->nodes, node);
    }
    if (child_at != out->children.count) {
        *error = TEXT("take_revision children table has unclaimed node children");
        return false;
    }

    for (uint32_t i = 0; i < texts->array.count; i++) {
        const struct json *row = &texts->array.at[i];
        struct scene_text text = {};
        struct slice value = {};
        if (!replay_observe_member_u32(row, TEXT("node"), &text.node)
            || !replay_observe_member_slice(row, TEXT("text"), &value)
            || !replay_observe_revision_text(out, value, &text.text_offset, &text.text_count)) {
            *error = TEXT("take_revision contained an invalid text row or utf8 reference");
            return false;
        }
#if EXACT_NATIVE
        if (!replay_observe_member_u32(row, TEXT("selectable"), &text.selectable)) {
            *error = TEXT("take_revision text row omitted selectable");
            return false;
        }
#endif
        PUSH(&out->texts, text);
    }
    for (uint32_t i = 0; i < labels->array.count; i++) {
        const struct json *row = &labels->array.at[i];
        struct scene_label label = {};
        struct slice value = {};
        if (!replay_observe_member_u32(row, TEXT("node"), &label.node)
            || !replay_observe_member_slice(row, TEXT("label"), &value)
            || !replay_observe_revision_text(out, value, &label.label_offset, &label.label_count)) {
            *error = TEXT("take_revision contained an invalid label row or utf8 reference");
            return false;
        }
        PUSH(&out->labels, label);
    }
    for (uint32_t i = 0; i < roles->array.count; i++) {
        const struct json *row = &roles->array.at[i];
        struct scene_authored role = {};
        if (!replay_observe_member_u32(row, TEXT("node"), &role.node)
            || !replay_observe_member_u32(row, TEXT("role"), &role.role)
            || !replay_observe_member_u32(row, TEXT("state"), &role.state)
            || !replay_observe_member_u32(row, TEXT("value"), &role.value)) {
            *error = TEXT("take_revision contained an invalid authored role row");
            return false;
        }
        PUSH(&out->roles, role);
    }
    for (uint32_t i = 0; i < entries->array.count; i++) {
        const struct json *row = &entries->array.at[i];
        struct scene_entry entry = {};
        struct slice url = {};
        if (!replay_observe_u64(json_get(row, TEXT("visit")), &entry.visit)
            || !replay_observe_member_u32(row, TEXT("node"), &entry.node)
            || !replay_observe_member_u32(row, TEXT("outlet"), &entry.outlet)
            || !replay_observe_member_u32(row, TEXT("order"), &entry.order)
            || !replay_observe_member_u32(row, TEXT("presentation"), &entry.presentation)
            || !replay_observe_member_slice(row, TEXT("url"), &url)
            || !replay_observe_revision_text(out, url, &entry.url_offset, &entry.url_count)
            || !replay_observe_member_u32(row, TEXT("route"), &entry.route)
            || !replay_observe_member_u32(row, TEXT("modal_group"), &entry.modal_group)
            || !replay_observe_member_u32(row, TEXT("column"), &entry.column)
            || !replay_observe_member_u32(row, TEXT("presented_stack"), &entry.presented_stack)) {
            *error = TEXT("take_revision contained an invalid route entry row");
            return false;
        }
#if EXACT_NATIVE
        if (!replay_observe_member_u32(row, TEXT("back_withheld"), &entry.back_withheld)) {
            *error = TEXT("take_revision entry row omitted back_withheld");
            return false;
        }
#endif
        PUSH(&out->entries, entry);
    }
    for (uint32_t i = 0; i < removals->array.count; i++) {
        const struct json *row = &removals->array.at[i];
        struct removal removal = {};
        if (!replay_observe_u64(json_get(row, TEXT("key")), &removal.key)
            || !replay_observe_member_u32(row, TEXT("table"), &removal.table)) {
            *error = TEXT("take_revision contained an invalid removal row");
            return false;
        }
        PUSH(&out->removals, removal);
    }
    for (uint32_t i = 0; i < replaces->array.count; i++) {
        const struct json *row = &replaces->array.at[i];
        struct replace replace = {};
        if (!replay_observe_member_u32(row, TEXT("node"), &replace.node)
            || !replay_observe_member_u32(row, TEXT("from"), &replace.from)) {
            *error = TEXT("take_revision contained an invalid replace row");
            return false;
        }
        PUSH(&out->replaces, replace);
    }
#if EXACT_NATIVE
    const struct json *positions = json_get(wire, TEXT("positions"));
    if (positions) {
        if (positions->kind != JSON_ARRAY) {
            *error = TEXT("take_revision positions is not an array");
            return false;
        }
        for (uint32_t i = 0; i < positions->array.count; i++) {
            const struct json *row = &positions->array.at[i];
            struct scene_position position = {};
            if (!replay_observe_member_u32(row, TEXT("node"), &position.node)
                || !replay_observe_member_f32(row, TEXT("tx"), &position.tx)
                || !replay_observe_member_f32(row, TEXT("ty"), &position.ty)) {
                *error = TEXT("take_revision contained an invalid position row");
                return false;
            }
            PUSH(&out->positions, position);
        }
    }
#endif
    return true;
}

static bool replay_observe_revision(struct session_client *client,
                                    verify_replay_revision_decode_fn decode_revision,
                                    struct replay_observe_data *data, struct slice *error) {
    struct json response = {};
    struct slice why = {};
    if (!replay_observe_call(client, json_text(TEXT("take_revision")), TEXT("revision"),
                             &response, &why)) {
        replay_observe_unknown(data, why);
        return true;
    }
    const struct json *ok = json_get(&response, TEXT("Ok"));
    if (!ok) {
        const struct json *refusal = json_get(&response, TEXT("Err"));
        replay_observe_unknown(data, refusal && refusal->kind == JSON_STRING
                                        ? refusal->string
                                        : TEXT("take_revision returned no Result variant"));
        return true;
    }
    if (ok->kind == JSON_NULL) {
        struct json resized = {};
        struct json viewport = OBJECT({TEXT("width"), json_f64(390)},
                                      {TEXT("height"), json_f64(844)},
                                      {TEXT("font"), json_f64(17)});
        if (!replay_observe_call(client, OBJECT({TEXT("resize"), viewport}),
                                 TEXT("verdict"), &resized, &why)) {
            replay_observe_unknown(data, why);
            return true;
        }
        struct slice verdict = cli_session_member_text(&resized, TEXT("verdict"));
        if (!slice_is(verdict, "Accepted") && !slice_is(verdict, "Idle")) {
            replay_observe_unknown(data, format("default viewport resize was {}", verdict));
            return true;
        }
        if (!replay_observe_call(client, json_text(TEXT("take_revision")), TEXT("revision"),
                                 &response, &why)) {
            replay_observe_unknown(data, why);
            return true;
        }
        ok = json_get(&response, TEXT("Ok"));
        if (!ok || ok->kind == JSON_NULL) {
            replay_observe_unknown(data, TEXT("resize produced no scene revision"));
            return true;
        }
    }
    if (!decode_revision) {
        replay_observe_unknown(data, TEXT("no decoder for the full scene revision payload"));
        return true;
    }
    struct scene_revision revision = {};
    if (!decode_revision(ok, &revision, &why)) {
        replay_observe_unknown(data, why.length ? why
                                                : TEXT("the full scene revision could not be decoded"));
        return true;
    }
    if (!snapshot_snapshot_apply(&data->scene, &revision, &why)) {
        replay_observe_unknown(data, why.length ? why
                                                : TEXT("the scene revision could not be applied"));
        return true;
    }
    data->shown = true;
    return true;
}

static bool replay_observe_images(struct session_client *client, struct replay_observe_data *data,
                                  struct slice *error) {
    struct json response = {};
    if (!replay_observe_call(client, json_text(TEXT("image_nodes")), TEXT("image_nodes"),
                              &response, error))
        return false;
    if (response.kind != JSON_ARRAY) {
        *error = TEXT("independent replay image_nodes did not return an array");
        return false;
    }
    for (uint32_t i = 0; i < response.array.count; i++) {
        uint64_t node = 0;
        if (!replay_observe_u64(&response.array.at[i], &node) || node > UINT32_MAX) {
            *error = TEXT("independent replay image_nodes contained an invalid node id");
            return false;
        }
        PUSH(&data->images, (uint32_t)node);
    }
    return true;
}

static void replay_observe_project(const struct plan *plan, struct replay_observe_data *data,
                                   struct verify_observed *out) {
    out->url = data->url;
    struct slice router = plan->router.some
                              ? plan_str(plan, plan->slots.at[plan->router.value].name)
                              : (struct slice){};
    struct builder text = {};
    put_format(&text, "url {}\n", data->url);
    if (!data->shown) {
        out->unread = true;
        out->unread_why = data->unknown.length ? data->unknown
                                              : TEXT("the independent session returned no scene");
        put(&text, TEXT("unread true\n"));
        verify_writes_text(&text, data->writes, data->write_count, router);
        verify_work_text(&text, &data->work);
        out->key_text = built(&text);
        out->key = session_digest(0, out->key_text);
        return;
    }

    put(&text, TEXT("unread false\n"));
    struct snapshot_snapshot *scene = &data->scene;
    struct scene_entry_slice_pair_ref_list entries = snapshot_snapshot_entries(scene);
    for (uint32_t i = 0; i < entries.count; i++) {
        const struct scene_entry_slice_pair *pair = entries.at[i];
        const struct scene_entry *entry = &pair->first;
        put_format(&text, "entry {} {} {} {}\n", (uint64_t)entry->order,
                   (uint64_t)entry->presentation, pair->second, (uint64_t)entry->route);
        struct slice at = data->url;
        uint32_t hash = slice_find(at, TEXT("#"), 0);
        if (hash != NONE)
            at = slice_to(at, hash);
        if (slice_equal(pair->second, at) && entry->route) {
            out->has_route = true;
            out->route = entry->route;
        }
    }
    verify_writes_text(&text, data->writes, data->write_count, router);
    verify_work_text(&text, &data->work);

    struct u32_list order = snapshot_snapshot_all_reading_order(scene);
    for (uint32_t i = 0; i < order.count; i++) {
        uint32_t node = order.at[i];
        const struct scene_item *item = snapshot_snapshot_item(scene, node);
        if (!item)
            continue;
        uint32_t depth = 0, ancestor = node;
        for (;;) {
            struct u32_option parent = snapshot_snapshot_parent(scene, ancestor);
            if (!parent.some)
                break;
            depth++;
            ancestor = parent.value;
        }
        struct scene_role_option role = snapshot_snapshot_role(scene, node);
        bool image = verify_key_image_node(&data->images, node);
        struct slice role_text = verify_key_role_text(role, item->node.kind, image);
        const struct scene_label_slice_pair *label =
            u64_scene_label_slice_pair_map_get(scene->sides.labels, node);
        const struct scene_text_slice_pair *shows =
            u64_scene_text_slice_pair_map_get(scene->sides.texts, node);
        bool inert = snapshot_snapshot_inert(scene, node);
        put_format(&text, "node {} {} {} {} ", (uint64_t)depth, (uint64_t)item->node.kind,
                   (uint64_t)item->node.flags, role_text);
        if (label)
            put_format(&text, "Some({:?}) ", label->second);
        else
            put(&text, TEXT("None "));
        if (shows)
            put_format(&text, "Some({:?}) ", shows->second);
        else
            put(&text, TEXT("None "));
        put_format(&text, "{}\n", inert ? TEXT("true") : TEXT("false"));
        verify_key_append_image_box(&text, image, item->node.x, item->node.y,
                                    item->node.width, item->node.height);
        if (!(item->node.flags & (PRESSABLE | EDITABLE)) || inert)
            continue;
        struct slice_option name = snapshot_snapshot_name(scene, node);
        PUSH(&out->controls, ((struct verify_control){
                                 .node = node,
                                 .role = role_text,
                                 .name = name.some ? name.value : (struct slice){}}));
        if ((item->node.flags & PRESSABLE) && snapshot_snapshot_takes_input(scene, node))
            PUSH(&out->presses, node);
    }
    out->key_text = built(&text);
    out->key = session_digest(0, out->key_text);
}

bool verify_replay_client_observe(struct session_client *client, const struct plan *plan,
                                  verify_replay_revision_decode_fn decode_revision,
                                  struct verify_observed *out, struct slice *error) {
    *out = (struct verify_observed){};
    struct replay_observe_data data = {};
    struct json response = {};
    struct slice why = {};
    if (replay_observe_call(client, json_text(TEXT("url")), TEXT("url"), &response, &why)) {
        if (!replay_observe_string(&response, &data.url))
            replay_observe_unknown(&data, TEXT("independent replay URL answer omitted its string"));
    } else {
        replay_observe_unknown(&data, why);
    }

    response = (struct json){};
    if (replay_observe_call(client, OBJECT({TEXT("turns"), json_u64(0)}), TEXT("turns"),
                            &response, &why)) {
        if (!replay_observe_writes(&data, &response, &why))
            replay_observe_unknown(&data, why);
    } else {
        replay_observe_unknown(&data, why);
    }
    response = (struct json){};
    if (replay_observe_call(client, json_text(TEXT("outstanding")), TEXT("work"),
                            &response, &why)) {
        if (!replay_observe_work(&data, &response, &why))
            replay_observe_unknown(&data, why);
    } else {
        replay_observe_unknown(&data, why);
    }

    (void)replay_observe_revision(client, decode_revision, &data, &why);
    if (!replay_observe_images(client, &data, &why))
        replay_observe_unknown(&data, why);
    replay_observe_project(plan, &data, out);
    if (data.unknown.length && !out->unread) {
        out->unread = true;
        out->unread_why = data.unknown;
    }
    if (error)
        *error = data.unknown;
    return true;
}

bool verify_url_session_observe(struct session_client *client, struct verify_app *app,
                                struct verify_url_session_observation *out,
                                struct slice *error) {
    *out = (struct verify_url_session_observation){};
    struct verify_observed observed = {};
    struct slice why = {};
    if (!verify_replay_client_observe(client, app->plan, replay_observe_decode_revision,
                                      &observed, &why)) {
        *error = why.length ? why : TEXT("independent session observation failed");
        return false;
    }
    if (observed.unread) {
        *error = observed.unread_why.length
                     ? format("independent session observation is unknown: {}", observed.unread_why)
                     : TEXT("independent session observation has no shown scene");
        return false;
    }
    if (!observed.url.length) {
        *error = TEXT("independent session observation returned no URL");
        return false;
    }
    *out = (struct verify_url_session_observation){observed.url, observed.key};
    return true;
}
