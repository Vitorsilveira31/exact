// apple/tool/src/build/window_hooks.rs
#ifndef COMPILER_SELECTION_IOS_WINDOW_H
#define COMPILER_SELECTION_IOS_WINDOW_H
#include "../plan/plan.h"

struct ios_links;

struct ios_insets {
    bool routed, controller, regions, padding, scroll_credit, dynamic_padding, reserved, keyboard;
};

struct ios_owner {
    bool arrangement, route_bar, edge_bar, enabled, keep_height, owner_keyboard;
    bool keyboard_guide, keyboard_tracking, chain;
    struct ios_insets insets;
    bool reloadable, vertical_bar, sidebar, bar_width, view_geometry, document_regions;
    bool inspector, search_detail, search_controls, reorder_credit, section_reorder;
    bool element_scroll, smooth_end, smooth_row, scroll_policy, scroll_content_inset;
    bool view_margins, controller_margins, scroll_geometry, scroll_indicators;
    bool scroll_drag_start, scroll_changes, scroll_completion;
};

struct ios_owner ios_owner_policy(const struct plan *plan);
void ios_feature_geometry(struct ios_links *h);
bool ios_header_search(const struct plan *plan);
bool ios_uikit_search(const struct plan *plan);
bool ios_host_hooks(struct ios_links *h);
bool ios_control_hooks(struct ios_links *h);
bool ios_media_hooks(struct ios_links *h);
bool ios_row_raster_hooks(struct ios_links *h);
bool ios_row_recycle_hooks(struct ios_links *h);
bool ios_session_hooks(struct ios_links *h);
bool ios_viewport_hooks(struct ios_links *h);
bool ios_owner_hooks(struct ios_links *h);
bool ios_sheet_ground(struct ios_links *h);
struct slice ios_fits_route(struct ios_links *h, const char *host);
bool ios_route_hooks(struct ios_links *h);
bool ios_app_hooks(struct ios_links *h, bool delivery, bool carrier);
#endif
