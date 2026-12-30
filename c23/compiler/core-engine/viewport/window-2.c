// engine/core-engine/src/viewport/window.rs
#include "../core-engine.h"

static struct native_band_x6 window_appkit_bands(const struct window_frames *frames,
                                                 struct safe_area_insets insets,
                                                 struct safe_area_insets_option content,
                                                 struct safe_area_insets_option screen);

// Helper for the edges of `window::resize_with_window_insets` in page points: `(f64::from(v) / zoom) as f32`.
static struct safe_area_insets window_page_edges(struct safe_area_insets edges, double zoom) {
    struct f32_x4 values = viewport_inset_edges(edges);
    for (size_t i = 0; i < 4; i++)
        values.at[i] = (float)((double)values.at[i] / zoom);
    return viewport_insets(values);
}

// window.rs:5-7
// An AppKit safe rectangle can reach past the view. Only the part
// inside its bounds is unavailable to layout. Leave invalid data invalid.
struct safe_area_insets window_clearance(struct safe_area_insets raw) {
    struct f32_x4 edges = viewport_inset_edges(raw);
    for (size_t i = 0; i < 4; i++) {
        if (isfinite(edges.at[i]))
            edges.at[i] = fmaxf(edges.at[i], 0.f);
    }
    return viewport_insets(edges);
}

// window.rs:12-71
enum verdict core_engine_core_engine_resize_with_window_insets(struct core_engine_core_engine *self,
                                                               struct api_viewport viewport,
                                                               struct safe_area_insets insets,
                                                               struct window_insets window) {
    struct viewport_sample next = core_engine_core_engine_viewport_sample(self);
    next.width = viewport.width;
    next.height = viewport.height;
    next.font = viewport.font;
    next.safe_area = (EXACT_HOST_APPKIT || window.frames.some) ? window_clearance(insets) : insets;
    if (window.system_dark.some)
        next.preferences = (next.preferences & ~16u) | ((uint32_t)window.system_dark.value << 4);
    if (window.screen_reader.some) {
        next.preferences =
            (next.preferences & ~(3u << 17)) | (1u << 17) | ((uint32_t)window.screen_reader.value << 18);
    }
    if (window.fullscreen.some) {
        // The display-mode bits: `fullscreen` is 2, and 0 is the host's usual mode.
        next.preferences = (next.preferences & ~(7u << 11)) | ((uint32_t)window.fullscreen.value << 12);
    }
    if (window.display.some) {
        uint32_t mask = WINDOW_INSETS_DISPLAY;
        next.preferences = (next.preferences & ~mask) | (window.display.value & mask);
    }
    float gap = window_state_layout_env(&self->window).keyboard_gap;
    // Keep the host values for hierarchy readers. Only layout uses page points.
    struct window_frames_option frames = window.frames;
    window.frames = (struct window_frames_option){};
    struct native_band_x6 bands = {};
    struct native_report_option native = {};
    if (frames.some) {
        double zoom = frames.value.page_zoom;
        if (!isfinite(zoom) || zoom <= 0.)
            return VERDICT_APP_REFUSED;
        bands = window_appkit_bands(&frames.value, insets, window.content, window.screen);
        struct native_report report = native_report_chain(LIST_AT(struct native_band_list, bands.at));
        report.auxiliary =
            (window.screen.some && frames.value.reads_auxiliary) ? &frames.value.auxiliary : nullptr;
        if (!native_report_valid_appkit(report))
            return VERDICT_APP_REFUSED;
        if (zoom != 1.) {
            next.safe_area = window_page_edges(next.safe_area, zoom);
            if (window.content.some)
                window.content.value = window_page_edges(window.content.value, zoom);
            if (window.screen.some)
                window.screen.value = window_page_edges(window.screen.value, zoom);
        }
        native = (struct native_report_option){true, report};
    }
    return core_engine_core_engine_resize_placed_at(
        self, next, gap, (struct window_insets_option){true, window}, native, false);
}

// window.rs:110-118
struct native_band window_band(uint32_t relation, struct segment_rect rect,
                               struct safe_area_insets_option insets) {
    return (struct native_band){
        .relation = relation,
        .available = (uint32_t)insets.some,
        .frame = {{rect.x, rect.y, rect.width, rect.height}},
        .insets = viewport_inset_edges(insets.some ? insets.value : (struct safe_area_insets){}),
    };
}

// window.rs:120-137
static struct native_band_x6 window_appkit_bands(const struct window_frames *frames,
                                                 struct safe_area_insets insets,
                                                 struct safe_area_insets_option content,
                                                 struct safe_area_insets_option screen) {
    struct safe_area_insets_option session = {true, insets};
    // The content view supplies its own raw safe area, independent of contentLayoutRect.
    struct safe_area_insets_option root = {true, frames->content_safe};
    return (struct native_band_x6){{
        window_band(0, frames->session, session),
        window_band(2, frames->session, session),
        window_band(3, frames->content, root),
        window_band(4, frames->content, root),
        window_band(6, frames->content, content),
        window_band(7, frames->display, screen),
    }};
}
