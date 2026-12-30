// The serial host owns all widgets, remote streams and the last committed projection.
#ifndef COMPILER_SDUI_HOST_H
#define COMPILER_SDUI_HOST_H
#include "../base/common.h"
#include "../base/host.h"
#include "../../../sdui/include/exact_sdui.h"

struct sdui_scene;
struct sdui_widget {
    uint64_t message_id, widget_hash, skeleton_id;
    uint32_t revision;
    struct sdui_graph *graph;
    struct sdui_skeleton *skeleton;
};

struct sdui_arena {
    struct sdui_widget *widget;
    struct sdui_remote *remote;
    struct sdui_recorded *recorded;
    struct u8_list event;
};
MAP(sdui_arena_map, uint32_t, struct sdui_arena, u32_order);

struct ExactSduiHost {
    uint64_t session_id, envelope_digest;
    struct slice_set registered_components, allowed_actions;
    struct sdui_arena_map arenas;
    struct core_session *session;
    uint32_t revision, sandboxed_slots;
    struct u32_option last_arena_id;
    struct u8_list last_texts;
    struct sdui_ledger *ledger;
    float viewport_height_px;
    struct slice_option artifact_id;
    bool large_detent;
};

struct sdui_arena *sdui_arena(const ExactSduiHost *host, uint32_t id, bool create);
const struct sdui_scene *sdui_last_scene(const ExactSduiHost *host, uint32_t id);
bool sdui_record_scene(ExactSduiHost *host, uint32_t arena_id, struct sdui_scene *scene);
bool sdui_read_string(const uint8_t *bytes, size_t len, struct slice *out);
int32_t sdui_copy(struct u8_list data, uint8_t *ptr, size_t cap, size_t *len);
static inline uint32_t sdui_next_revision(uint32_t revision) {
    return revision == UINT32_MAX ? 1 : revision + 1;
}
#endif
