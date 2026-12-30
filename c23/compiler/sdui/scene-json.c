// sdui/host/src/scene_project.rs
#include "../base/flags.h"
#if EXACT_SDUI
#include "scene.h"
#include "../base/file.h"
#include "../base/json-reader.h"

static void visible(struct builder *b, struct slice text) {
    if (!text.length)
        return;
    if (b->length > 1)
        put_byte(b, ',');
    json_put_string(b, text);
}

struct u8_list sdui_texts_json(const struct sdui_scene *scene) {
    struct builder out = {};
    put_byte(&out, '[');
    if (scene) {
        for (uint32_t i = 0; i < scene->nodes.count; i++) {
            const struct sdui_projected *node = sdui_node_at(scene->nodes, i);
            visible(&out, node->text);
            if (!slice_equal(node->label, node->text))
                visible(&out, node->label);
            if (!slice_equal(node->value, node->text) && !slice_equal(node->value, node->label))
                visible(&out, node->value);
        }
    }
    put_byte(&out, ']');
    return bytes_of_text(built(&out));
}

static void key(struct builder *out, const char *name) {
    if (out->at[out->length - 1] != '{')
        put_byte(out, ',');
    put_byte(out, '"');
    put_text(out, name);
    put(out, TEXT("\":"));
}

static void string_property(struct builder *out, const char *name, struct slice value) {
    if (!value.at)
        return;
    key(out, name);
    json_put_string(out, value);
}

static void number_property(struct builder *out, const char *name, struct f64_option value) {
    if (!value.some)
        return;
    key(out, name);
    if (isfinite(value.value))
        json_put_number(out, value.value, true);
    else
        put(out, TEXT("null"));
}

static void write_action(struct builder *out, const struct sdui_projected *n) {
    if (n->action == SDUI_LOCAL) {
        key(out, "action");
        put(out, TEXT("{\"assignments\":"));
        put_unsigned(out, n->assignment_count);
        put(out, TEXT(",\"emit\":"));
        if (n->action_name.at)
            json_put_string(out, n->action_name);
        else
            put(out, TEXT("null"));
        put(out, TEXT(",\"kind\":\"local\"}"));
    } else if (n->action == SDUI_SERVER_ACTION) {
        key(out, "action");
        put(out, TEXT("{\"kind\":\"server\",\"name\":"));
        json_put_string(out, n->action_name);
        put_byte(out, '}');
    }
}

// Property order matches the sorted map on the wire.
static void write_node(struct builder *out, const struct sdui_projected *n) {
    put_byte(out, '{');
    write_action(out, n);
    string_property(out, "ariaLabel", n->aria_label);
    if (n->bool_value.some) {
        key(out, "boolValue");
        put(out, n->bool_value.value ? TEXT("true") : TEXT("false"));
    }
    if (n->bound_cell.some) {
        key(out, "boundCell");
        put_unsigned(out, n->bound_cell.value);
    }
    if (n->chart) {
        key(out, "chart");
        put(out, TEXT("{\"mark\":"));
        put_unsigned(out, n->mark);
        put(out, TEXT(",\"seriesIdx\":"));
        put_unsigned(out, n->series_idx);
        put_byte(out, '}');
        key(out, "chartIndex");
        put_unsigned(out, n->chart_index);
    }
    if (n->component_id.at) {
        key(out, "island");
        put(out, TEXT("{\"component\":"));
        json_put_string(out, n->component_id);
        put(out, TEXT(",\"slot\":"));
        json_put_string(out, n->slot_name);
        put_byte(out, '}');
    }
    string_property(out, "label", n->label);
    number_property(out, "max", n->max);
    number_property(out, "min", n->min);
    key(out, "nodeIdx");
    put_unsigned(out, n->node_idx);
    if (n->number_value.some && isfinite(n->number_value.value))
        number_property(out, "numberValue", n->number_value);
    key(out, "parentIdx");
    if (n->parent_idx == UINT16_MAX)
        put(out, TEXT("null"));
    else
        put_unsigned(out, n->parent_idx);
    string_property(out, "placeholder", n->placeholder);
    key(out, "slot");
    put_unsigned(out, n->slot);
    number_property(out, "step", n->step);
    if (n->style) {
        key(out, "style");
        put_unsigned(out, n->style);
    }
    string_property(out, "tag", n->semantic_tag);
    if (n->text.length)
        string_property(out, "text", n->text);
    string_property(out, "value", n->value);
    put_byte(out, '}');
}

struct u8_list sdui_scene_json(const struct sdui_scene *scene) {
    struct builder out = {};
    put(&out, TEXT("{\"arenaId\":"));
    put_unsigned(&out, scene->arena_id);
    put(&out, TEXT(",\"nodes\":["));
    for (uint32_t i = 0; i < scene->nodes.count; i++) {
        if (i)
            put_byte(&out, ',');
        write_node(&out, sdui_node_at(scene->nodes, i));
    }
    put(&out, TEXT("],\"profile\":"));
    json_put_string(&out, scene->sandboxed ? TEXT("sandboxed") : TEXT("first_party"));
    put(&out, TEXT(",\"revision\":"));
    put_unsigned(&out, scene->revision);
    put(&out, TEXT(",\"skeletonId\":\""));
    put_unsigned(&out, scene->skeleton_id);
    put(&out, TEXT("\"}"));
    return bytes_of_text(built(&out));
}
#endif
