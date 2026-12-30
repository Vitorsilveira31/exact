// sdui/host/src/scene_project.rs and slot_delta.rs
#include "../base/flags.h"
#if EXACT_SDUI
#include "scene.h"
#include "codec-read.h"
#include "../base/file.h"

static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__);

enum {
    PRJ1_TEXT = 1 << 0,
    PRJ1_LABEL = 1 << 1,
    PRJ1_VALUE = 1 << 2,
    PRJ1_NUMBER = 1 << 3,
    PRJ1_BOOL = 1 << 4,
    PRJ1_PLACEHOLDER = 1 << 5,
    PRJ1_ARIA = 1 << 6,
    PRJ1_BOUND_CELL = 1 << 7,
    PRJ1_RANGE = 1 << 8,
    PRJ1_ISLAND = 1 << 9,
    PRJ1_CHART = 1 << 10,
    PRJ1_LOCAL = 1 << 11,
    PRJ1_SERVER = 1 << 12,
};

static uint32_t node_flags(const struct sdui_projected *node) {
    uint32_t flags = 0;
    if (node->text.length)
        flags |= PRJ1_TEXT;
    if (node->label.at)
        flags |= PRJ1_LABEL;
    if (node->value.at)
        flags |= PRJ1_VALUE;
    if (node->number_value.some && isfinite(node->number_value.value))
        flags |= PRJ1_NUMBER;
    if (node->bool_value.some)
        flags |= PRJ1_BOOL;
    if (node->placeholder.at)
        flags |= PRJ1_PLACEHOLDER;
    if (node->aria_label.at)
        flags |= PRJ1_ARIA;
    if (node->bound_cell.some)
        flags |= PRJ1_BOUND_CELL;
    if (node->min.some || node->max.some || node->step.some)
        flags |= PRJ1_RANGE;
    if (node->component_id.at)
        flags |= PRJ1_ISLAND;
    if (node->chart)
        flags |= PRJ1_CHART;
    if (node->action == SDUI_LOCAL)
        flags |= PRJ1_LOCAL;
    if (node->action == SDUI_SERVER_ACTION)
        flags |= PRJ1_SERVER;
    return flags;
}

static bool same_topology(const struct sdui_scene *a, const struct sdui_scene *b) {
    if (a->arena_id != b->arena_id || a->sandboxed != b->sandboxed
        || a->skeleton_id != b->skeleton_id || a->nodes.count != b->nodes.count)
        return false;
    if (a->patch_base == b->revision)
        return true;
    for (uint32_t i = 0; i < a->nodes.count; i++) {
        const struct sdui_projected *x = sdui_node_at(a->nodes, i), *y = sdui_node_at(b->nodes, i);
        if (x->node_idx != y->node_idx || x->parent_idx != y->parent_idx || x->kind != y->kind)
            return false;
    }
    return true;
}

static bool equal_number(struct f64_option a, struct f64_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}

// A chart series and its format can change without changing the public PRJ1 fields.
static bool equal_node(const struct sdui_projected *a, const struct sdui_projected *b) {
    if (a == b)
        return true;
    return a->slot == b->slot && a->generation == b->generation && a->style == b->style
        && node_flags(a) == node_flags(b)
        && slice_equal(a->text, b->text) && slice_equal(a->label, b->label)
        && slice_equal(a->value, b->value) && slice_equal(a->placeholder, b->placeholder)
        && slice_equal(a->aria_label, b->aria_label)
        && equal_number(a->min, b->min) && equal_number(a->max, b->max)
        && equal_number(a->step, b->step) && equal_number(a->number_value, b->number_value)
        && a->bool_value.value == b->bool_value.value && a->bound_cell.value == b->bound_cell.value
        && slice_equal(a->component_id, b->component_id) && slice_equal(a->slot_name, b->slot_name)
        && a->assignment_count == b->assignment_count && !!a->action_name.at == !!b->action_name.at
        && slice_equal(a->action_name, b->action_name)
        && (!a->chart || (a->mark == b->mark && a->series_idx == b->series_idx && a->fmt == b->fmt
                         && a->chart_index == b->chart_index && a->series_hash == b->series_hash));
}

static void put_half(struct builder *out, uint16_t value) {
    put(out, (struct slice){(const char *)&value, sizeof value});
}

static void put_word(struct builder *out, uint32_t value) {
    put(out, (struct slice){(const char *)&value, sizeof value});
}

static void put_double(struct builder *out, double value) {
    put(out, (struct slice){(const char *)&value, sizeof value});
}

static void put_string(struct builder *out, struct slice value) {
    uint32_t len = value.length < UINT16_MAX ? value.length : UINT16_MAX;
    while (len && !slice_is_boundary(value, len))
        len--;
    put_half(out, len);
    if (len)
        put(out, slice_to(value, len));
}

static void encode_node(struct builder *out, const struct sdui_projected *n) {
    uint32_t flags = node_flags(n);
    put_half(out, n->node_idx);
    put_half(out, n->parent_idx);
    put_word(out, n->slot);
    put_byte(out, (char)n->kind);
    put_word(out, n->style);
    put_word(out, flags);
    if (flags & PRJ1_TEXT)
        put_string(out, n->text);
    if (flags & PRJ1_LABEL)
        put_string(out, n->label);
    if (flags & PRJ1_VALUE)
        put_string(out, n->value);
    if (flags & PRJ1_NUMBER)
        put_double(out, n->number_value.value);
    if (flags & PRJ1_BOOL)
        put_byte(out, n->bool_value.value);
    if (flags & PRJ1_PLACEHOLDER)
        put_string(out, n->placeholder);
    if (flags & PRJ1_ARIA)
        put_string(out, n->aria_label);
    if (flags & PRJ1_BOUND_CELL)
        put_half(out, n->bound_cell.value);
    if (flags & PRJ1_RANGE) {
        put_double(out, n->min.some ? n->min.value : 0);
        put_double(out, n->max.some ? n->max.value : 100);
        put_double(out, n->step.some ? n->step.value : 1);
    }
    if (flags & PRJ1_ISLAND) {
        put_string(out, n->component_id);
        put_string(out, n->slot_name);
    }
    if (flags & PRJ1_CHART) {
        put_byte(out, (char)n->mark);
        put_half(out, n->series_idx);
        put_word(out, n->chart_index);
    }
    if (flags & PRJ1_LOCAL)
        put_half(out, n->assignment_count);
    if (flags & (PRJ1_LOCAL | PRJ1_SERVER))
        put_string(out, n->action_name);
}

int32_t sdui_prj1(const struct sdui_recorded *rec, uint32_t since, struct u8_list *out) {
    if (!rec || !rec->cur || !out)
        return EXACT_SDUI_ERR_INVALID_ARG;
    const struct sdui_scene *cur = rec->cur, *prev = rec->prev;
    if (cur->nodes.count > (cur->sandboxed ? SDUI_WIDGET_LIMIT : SDUI_REMOTE_LIMIT))
        return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
    bool current = since && since == cur->revision;
    bool delta = current || (since && prev && since == prev->revision && same_topology(cur, prev));
    bool sparse = delta && since == cur->patch_base;
    struct builder data = {};
    put(&data, TEXT("PRJ1"));
    put_byte(&data, 1);
    put_byte(&data, delta ? 2 : 1);
    put_byte(&data, cur->sandboxed ? SDUI_SANDBOXED : SDUI_FIRST_PARTY);
    put_word(&data, cur->arena_id);
    put(&data, (struct slice){(const char *)&cur->skeleton_id, sizeof cur->skeleton_id});
    put_word(&data, cur->revision);
    uint32_t count_offset = data.length;
    uint16_t count = 0;
    put_half(&data, count);
    uint32_t candidates = sparse ? cur->changed.count : cur->nodes.count;
    for (uint32_t i = 0; !current && i < candidates; i++) {
        uint32_t pos = sparse ? cur->changed.at[i] : i;
        const struct sdui_projected *node = sdui_node_at(cur->nodes, pos);
        if (delta && equal_node(node, sdui_node_at(prev->nodes, pos)))
            continue;
        encode_node(&data, node);
        count++;
    }
    memcpy(data.at + count_offset, &count, sizeof count);
    *out = bytes_of_text(built(&data));
    return EXACT_SDUI_OK;
}

static struct slice read_string(struct sdui_reader *r) {
    uint16_t length = half(r);
    struct slice s = take(r, length);
    if (r->error || !valid_utf8(s.at, s.length)) {
        refuse(r, EXACT_SDUI_ERR_INVALID_DATA);
        return (struct slice){};
    }
    return length ? slice_copy(s) : TEXT("");
}

static struct f64_option read_number(struct sdui_reader *r) {
    return (struct f64_option){true, bits_double(little(r, 8))};
}

static int32_t decode_node(struct sdui_reader *r, struct sdui_projected *n) {
    n->node_idx = half(r);
    n->parent_idx = half(r);
    n->slot = word(r);
    n->kind = byte(r);
    if (n->kind > SDUI_PREVIEW_CARD && n->kind != SDUI_COMPONENT_ISLAND
        && n->kind != SDUI_DEFERRED_SLOT)
        return EXACT_SDUI_ERR_INVALID_DATA;
    bool sandboxed = r->profile == SDUI_SANDBOXED;
    if (sandboxed && n->kind >= SDUI_COMPONENT_ISLAND)
        return EXACT_SDUI_ERR_PROFILE_MISMATCH;
    n->style = word(r);
    uint32_t flags = word(r);
    if (r->error || flags >= 1u << 13)
        return EXACT_SDUI_ERR_INVALID_DATA;
    if (flags & PRJ1_TEXT)
        n->text = read_string(r);
    if (flags & PRJ1_LABEL)
        n->label = read_string(r);
    if (flags & PRJ1_VALUE)
        n->value = read_string(r);
    if (flags & PRJ1_NUMBER)
        n->number_value = read_number(r);
    if (flags & PRJ1_BOOL)
        n->bool_value = (struct bool_option){true, byte(r) != 0};
    if (flags & PRJ1_PLACEHOLDER)
        n->placeholder = read_string(r);
    if (flags & PRJ1_ARIA)
        n->aria_label = read_string(r);
    if (flags & PRJ1_BOUND_CELL)
        n->bound_cell = (struct u16_option){true, half(r)};
    if (flags & PRJ1_RANGE) {
        n->min = read_number(r);
        n->max = read_number(r);
        n->step = read_number(r);
    }
    if (flags & PRJ1_ISLAND) {
        if (sandboxed)
            refuse(r, EXACT_SDUI_ERR_PROFILE_MISMATCH);
        n->component_id = read_string(r);
        n->slot_name = read_string(r);
    }
    if (flags & PRJ1_CHART) {
        n->chart = true;
        n->mark = byte(r);
        n->series_idx = half(r);
        n->chart_index = word(r);
    }
    if (flags & PRJ1_LOCAL) {
        n->action = SDUI_LOCAL;
        n->assignment_count = half(r);
        struct slice emit = read_string(r);
        if (emit.length)
            n->action_name = emit;
    } else if (flags & PRJ1_SERVER) {
        if (sandboxed)
            refuse(r, EXACT_SDUI_ERR_PROFILE_MISMATCH);
        n->action = SDUI_SERVER_ACTION;
        n->action_name = read_string(r);
    }
    return r->error;
}

int32_t sdui_read_prj1(struct u8_list bytes, bool *delta, struct sdui_scene *out) {
    if (!delta || !out || (!bytes.at && bytes.count))
        return EXACT_SDUI_ERR_INVALID_ARG;
    struct sdui_reader r = {.input = text_of_bytes(bytes)};
    if (bytes.count < 25 || !slice_is(take(&r, 4), "PRJ1") || byte(&r) != 1)
        return EXACT_SDUI_ERR_INVALID_DATA;
    uint8_t kind = byte(&r);
    if (kind != 1 && kind != 2)
        return EXACT_SDUI_ERR_INVALID_DATA;
    r.profile = byte(&r);
    if (r.profile != SDUI_FIRST_PARTY && r.profile != SDUI_SANDBOXED)
        return EXACT_SDUI_ERR_PROFILE_MISMATCH;
    struct sdui_scene scene = {.sandboxed = r.profile == SDUI_SANDBOXED};
    scene.arena_id = word(&r);
    scene.skeleton_id = little(&r, 8);
    scene.revision = word(&r);
    uint16_t count = half(&r);
    if (count > (scene.sandboxed ? SDUI_WIDGET_LIMIT : SDUI_REMOTE_LIMIT))
        return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
    for (uint16_t i = 0; i < count; i++) {
        struct sdui_projected *node = NEW(struct sdui_projected);
        int32_t error = decode_node(&r, node);
        if (error)
            return error;
        if (!sdui_append_projected(&scene.nodes, node))
            return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
    }
    if (r.input.length)
        return EXACT_SDUI_ERR_INVALID_DATA;
    *delta = kind == 2;
    *out = scene;
    return EXACT_SDUI_OK;
}
#endif
