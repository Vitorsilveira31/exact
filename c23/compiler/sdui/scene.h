// sdui/host/src/scene_project.rs and slot_delta.rs
#ifndef COMPILER_SDUI_SCENE_H
#define COMPILER_SDUI_SCENE_H
#include "codec.h"
#include "host.h"

MAP(sdui_slots, uint32_t, struct sdui_scalar, u32_order);

struct sdui_projected {
    uint16_t node_idx, parent_idx;
    uint32_t slot, generation, style;
    enum sdui_node_kind kind;
    struct slice semantic_tag, text;
    // Null distinguishes an absent property from a present empty string.
    struct slice label, value, placeholder, aria_label;
    struct f64_option number_value, min, max, step;
    struct bool_option bool_value;
    struct u16_option bound_cell;
    enum sdui_action_kind action;
    uint16_t assignment_count;
    struct slice action_name, component_id, slot_name;
    bool chart;
    uint8_t mark, fmt;
    uint16_t series_idx;
    uint32_t chart_index;
    uint64_t series_hash;
};
// A live edit shares unchanged pages with the last published scene.
enum { SDUI_NODE_PAGE = 64, SDUI_REMOTE_LIMIT = 4096, SDUI_WIDGET_LIMIT = 512 };
struct sdui_node_page {
    struct sdui_projected *at[SDUI_NODE_PAGE];
};
struct sdui_pages {
    struct sdui_node_page *at[SDUI_REMOTE_LIMIT / SDUI_NODE_PAGE];
};
struct sdui_projected_list {
    struct sdui_pages *pages;
    uint32_t count;
};

static inline struct sdui_projected *sdui_node_at(struct sdui_projected_list nodes, uint32_t i) {
    return nodes.pages->at[i / SDUI_NODE_PAGE]->at[i % SDUI_NODE_PAGE];
}
bool sdui_append_projected(struct sdui_projected_list *nodes, struct sdui_projected *node);

struct sdui_scene {
    uint32_t arena_id, revision;
    uint64_t skeleton_id;
    bool sandboxed;
    struct sdui_projected_list nodes;
    struct u32_list slot_order;
    size_t bytes;
    uint32_t patch_base;
    struct u32_set changed;
};
struct sdui_recorded {
    struct sdui_scene *cur, *prev;
};

int32_t sdui_build_widget(ExactSduiHost *host, const struct sdui_skeleton *skeleton,
                          const struct sdui_graph *graph, uint32_t arena_id,
                          uint32_t revision, struct sdui_scene *out);
int32_t sdui_build_remote(ExactSduiHost *host, const struct sdui_skeleton *skeleton,
                          const struct slice_set *components, const struct sdui_slots *slot_values,
                          uint32_t arena_id, uint32_t revision, const struct sdui_scene *prev,
                          struct sdui_scene *out);
uint8_t sdui_slot_field(uint8_t kind);
int32_t sdui_patch_scene(ExactSduiHost *host, const struct sdui_scene *prev,
                         struct sdui_patch_list patches, uint32_t revision, struct sdui_scene *out);
int32_t sdui_evict_scene(ExactSduiHost *host, const struct sdui_scene *scene);
struct u8_list sdui_texts_json(const struct sdui_scene *scene);
struct u8_list sdui_scene_json(const struct sdui_scene *scene);
void sdui_replace(struct sdui_recorded *rec, struct sdui_scene *scene);
int32_t sdui_prj1(const struct sdui_recorded *rec, uint32_t since, struct u8_list *out);
// A reader receives slot numbers for display. Only the projecting session owns their generations.
int32_t sdui_read_prj1(struct u8_list bytes, bool *delta, struct sdui_scene *out);
#endif
