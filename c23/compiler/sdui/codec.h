#ifndef EXACT_MOBILE_SDUI_CODEC_H
#define EXACT_MOBILE_SDUI_CODEC_H
#include "../base/common.h"
#include "../../../sdui/include/exact_sdui.h"
#include "cells.h"

enum sdui_profile : uint8_t { SDUI_FIRST_PARTY = 1, SDUI_SANDBOXED = 2 };
enum {
    SDUI_MAX_DEPTH_FIRST_PARTY = 32,
    SDUI_MAX_DEPTH_SANDBOXED = 16,
    SDUI_MAX_EVENT_PAYLOAD_BYTES = 4096,
    SDUI_MAX_SLOT_DELTA_PATCHES = 64,
    SDUI_MAX_STYLE_PRESETS = 64,
    SDUI_MAX_TABLE_COLUMNS = 8,
};
struct sdui_budget {
    size_t max_bytes, bytes_used, alloc_used, items_used, strings_used;
};
struct sdui_style {
    uint8_t surface, tone, emphasis, padding, gap, align;
    uint32_t word;
};
LIST(sdui_style_list, struct sdui_style);

enum sdui_node_kind : uint8_t {
    SDUI_COLUMN, SDUI_ROW, SDUI_CARD, SDUI_GRID, SDUI_TEXT, SDUI_KPI, SDUI_BUTTON,
    SDUI_SLIDER, SDUI_SWITCH, SDUI_INPUT, SDUI_SELECT, SDUI_TABS, SDUI_TABLE_VIEW, SDUI_EACH,
    SDUI_CHART, SDUI_MATH, SDUI_DIAGRAM, SDUI_PREVIEW_CARD,
    SDUI_COMPONENT_ISLAND = 128, SDUI_DEFERRED_SLOT = 129,
};
enum sdui_attr_kind : uint8_t {
    SDUI_TEXT_SINK, SDUI_NUMERIC_PROP, SDUI_BINDING_CELL, SDUI_FORMAT_HINT, SDUI_CHART_SPEC,
    SDUI_EACH_TABLE, SDUI_VISIBILITY, SDUI_ISLAND_REF, SDUI_FORBIDDEN_STRING_SINK,
    SDUI_MATH_AST, SDUI_DIAGRAM_SPEC, SDUI_VECTOR_SCENE,
};
struct sdui_attr {
    enum sdui_attr_kind kind;
    union {
        struct { uint8_t sink; struct sdui_formula expr; };
        struct { uint8_t prop; double value; };
        uint16_t cell_idx;
        uint8_t fmt;
        struct { uint8_t mark; uint16_t series_idx; };
        uint16_t table_idx;
        struct { struct slice component_id, slot_name; uint16_t fallback_node; };
        struct slice bytes;
    };
};
LIST(sdui_attr_list, struct sdui_attr);

struct sdui_field {
    struct slice key;
    struct sdui_formula expr;
};
LIST(sdui_field_list, struct sdui_field);
enum sdui_action_kind : uint8_t { SDUI_NO_ACTION, SDUI_LOCAL, SDUI_SERVER_ACTION };
struct sdui_action {
    enum sdui_action_kind kind;
    struct sdui_assign_list assignments;
    bool emit;
    struct slice action_name;
    struct sdui_field_list fields;
    uint64_t envelope_digest;
};
struct sdui_node {
    uint16_t parent;
    enum sdui_node_kind kind;
    uint32_t template_id;
    uint16_t style_rule;
    struct sdui_attr_list attrs;
    struct sdui_action action;
};
LIST(sdui_node_list, struct sdui_node);

struct sdui_skeleton {
    uint32_t version;
    struct sdui_cell_list cells;
    struct sdui_table_list tables;
    struct sdui_calc_list calcs;
    struct sdui_series_list series;
    struct sdui_node_list nodes;
    struct slice style_ir;
    struct sdui_style_list style_presets;
};
struct sdui_patch {
    uint16_t cell_idx;
    struct sdui_scalar value;
};
LIST(sdui_patch_list, struct sdui_patch);
enum sdui_frame_kind : uint8_t {
    SDUI_INIT = 1, SDUI_SKELETON, SDUI_SLOT_DELTA, SDUI_APPEND_NODE,
    SDUI_APPEND_ROW, SDUI_WIDGET_EVENT, SDUI_DONE,
};
struct sdui_frame {
    enum sdui_frame_kind kind;
    uint64_t skeleton_id;
    union {
        struct { struct slice id, title; uint64_t envelope_digest; } init;
        struct sdui_skeleton skeleton;
        struct { uint64_t seq; struct sdui_patch_list patches; } delta;
        struct sdui_node append_node;
        struct { uint16_t table_idx; struct sdui_scalar_list values; } append_row;
        struct { struct slice action, payload_json; } event;
    };
};

int32_t sdui_decode(enum sdui_profile profile, struct u8_list bytes, struct sdui_frame *out);
int32_t sdui_decode_budget(enum sdui_profile profile, struct u8_list bytes, struct sdui_frame *out,
                           struct sdui_budget *budget);
#endif
