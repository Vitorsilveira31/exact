#ifndef EXACT_ANDROID_HYBRID_DIALOGS_H
#define EXACT_ANDROID_HYBRID_DIALOGS_H
#include "../core-engine/core-engine.h"
#if EXACT_DIALOGS
struct hybrid_session;
struct hybrid_patch;
#if EXACT_ROUTE_SHEETS || !EXACT_CORE_PRODUCT
#include "hybrid-dialogs-routes.h"
#endif

struct hybrid_invoker {
    uint32_t target, command;
    struct u32_u32_pair opener;
#if EXACT_CONTEXT_EVENTS && EXACT_POPOVER_ANCHOR
    struct u32_u32_pair_option point;
#endif
};
LIST(hybrid_invoker_list, struct hybrid_invoker);

struct hybrid_dialogs {
    struct u32_u32_pair_list open;
    struct u32_set popovers, changed_panels, hidden_roots, reopened;
#if EXACT_POPOVER_ANCHOR
    struct u64_u32_u32_pair_map openers;
    struct u32_u32_map areas;
#if EXACT_CONTEXT_EVENTS
    struct u64_u32_u32_pair_map points;
#endif
#endif
    struct u8_list last_tail;
    bool pending_tail_sync, projection_dirty;
    struct hybrid_invoker_list deferred;
    struct u32_set closed_in_pending_turn;
    struct dialog_command_list commands;
    uint64_t next_request, last_now_ms;
    struct u32_u32_pair_option refused_text;
#if EXACT_ROUTE_SHEETS || !EXACT_CORE_PRODUCT
    struct hybrid_route_sheets routes;
    struct u32_set route_pages, uncovered;
    struct u32_option outgrown;
#endif
};

void hybrid_dialog_init(struct hybrid_session *s);
void hybrid_dialog_time(struct hybrid_session *s, uint64_t now_ms);
struct bool_option hybrid_dialog_press(struct hybrid_session *s, struct scene_target target,
                                       struct slice mouse, uint64_t now_ms);
void hybrid_dialog_text(struct hybrid_session *s, uint32_t node, bool accepted);
bool hybrid_no_dialogs(struct hybrid_session *s);
bool hybrid_dialog_blocks(struct hybrid_session *s, uint32_t node);
bool hybrid_dialog_request(struct hybrid_session *s, uint32_t id, struct u32_option expected_gen,
                           bool fence, bool projected, uint64_t now_ms);
bool hybrid_dialog_open(const struct hybrid_session *s, uint32_t id);
bool hybrid_dialog_pending(const struct hybrid_session *s);
bool hybrid_dialog_moving(const struct hybrid_session *s);
bool hybrid_dialog_hold_commands(const struct hybrid_session *s);
void hybrid_dialog_clear(struct hybrid_session *s);
enum verdict hybrid_dialog_ack(struct hybrid_session *s, struct acknowledgement ack);
void hybrid_dialog_after_ack(struct hybrid_session *s);
void hybrid_dialog_reconcile(struct hybrid_session *s);
void hybrid_dialog_flush(struct hybrid_session *s);
void hybrid_dialog_follow(struct hybrid_session *s, const struct scene_revision *rev,
                          struct hybrid_patch *patch);
void hybrid_dialog_encode(struct hybrid_session *s, bool whole);
bool hybrid_dialog_window(const struct hybrid_session *s, uint32_t id);
uint32_t hybrid_dialog_closedby(struct hybrid_session *s, const struct scene_dialog *row);
uint32_t hybrid_dialog_root(const struct hybrid_session *s, uint32_t id);
bool hybrid_dialog_opens(const struct hybrid_session *s, const struct hybrid_invoker *item);
struct u32_u32_pair_list hybrid_dialog_hidden_by(struct hybrid_session *s, uint32_t target,
                                                 struct u32_option opener);
#if EXACT_CONTEXT_EVENTS && EXACT_POPOVER_ANCHOR
bool hybrid_context_names(struct hybrid_session *s, struct hybrid_invoker item);
#endif
#endif
#endif
