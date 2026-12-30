// engine/core-engine/src/viewport/owner.rs
#include "../core-engine.h"

static enum verdict core_engine_core_engine_appkit_owner(struct core_engine_core_engine *self,
                                                         struct content_owner_id owner,
                                                         struct owner_sample report, struct sheet_geometry g,
                                                         struct window_frames_option column);

// owner.rs:254-261
enum verdict core_engine_core_engine_update_sheet(struct core_engine_core_engine *self,
                                                  struct content_owner_id owner, struct owner_sample report,
                                                  struct sheet_geometry g) {
    return core_engine_core_engine_appkit_owner(self, owner, report, g, (struct window_frames_option){});
}

#if EXACT_HOST_APPKIT
// owner.rs:265-273
enum verdict core_engine_core_engine_update_column(struct core_engine_core_engine *self,
                                                   struct content_owner_id owner, struct owner_sample report,
                                                   struct sheet_geometry g, struct window_frames frames) {
    return core_engine_core_engine_appkit_owner(self, owner, report, g,
                                                (struct window_frames_option){true, frames});
}
#endif

// owner.rs:275-311
static enum verdict core_engine_core_engine_appkit_owner(struct core_engine_core_engine *self,
                                                         struct content_owner_id owner,
                                                         struct owner_sample report, struct sheet_geometry g,
                                                         struct window_frames_option column) {
    // The sheet's pane is also its content view and window root.
    struct segment_rect content;
    struct safe_area_insets root, pane;
    uint32_t parent;
    if (column.some) {
        content = column.value.content;
        root = column.value.content_safe;
        pane = g.pane_safe;
        parent = 0;
    } else {
        content = g.pane;
        root = report.safe_area;
        pane = report.safe_area;
        parent = 1;
    }
    struct native_band chain[7] = {
        window_band(0, g.pane, (struct safe_area_insets_option){true, pane}),
        window_band(parent, g.presenter, (struct safe_area_insets_option){true, g.presenter_safe}),
        window_band(2, g.session, (struct safe_area_insets_option){true, g.session_safe}),
        window_band(3, content, (struct safe_area_insets_option){true, root}),
        window_band(4, content, (struct safe_area_insets_option){true, root}),
        window_band(6, content, (struct safe_area_insets_option){true, g.content}),
        window_band(7, g.display,
                    g.has_screen == 1 ? (struct safe_area_insets_option){true, g.screen}
                                      : (struct safe_area_insets_option){}),
    };
    if (column.some) {
        chain[0].kinds = 8;
        chain[1].kinds = 4;
    }
    struct native_report native = native_report_chain(LIST_AT(struct native_band_list, chain));
    native.auxiliary = (g.has_screen == 1 && g.reads_auxiliary) ? &g.auxiliary : nullptr;
    if (g.has_screen > 1 || !native_report_valid_appkit(native))
        return VERDICT_APP_REFUSED;
    report.safe_area = window_clearance(report.safe_area);
    struct viewport_controller_margins_option margins = {};
    if (column.some)
        margins = (struct viewport_controller_margins_option){
            true, viewport_controller_margins_from_f32_x2((struct f32_x2){{0.f, 0.f}})};
    return core_engine_core_engine_report_owner(self, owner, (struct owner_sample_option){true, report},
                                                (struct f32_option){}, margins, (struct i32_x4_x5_option){},
                                                native);
}
