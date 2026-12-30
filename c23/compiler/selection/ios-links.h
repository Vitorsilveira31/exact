// apple/tool/src/build.rs and build/swift_hooks.rs
#ifndef COMPILER_SELECTION_IOS_LINKS_H
#define COMPILER_SELECTION_IOS_LINKS_H
#include "ios-window.h"
#include "queries.h"
#include "../driver/driver.h"
#include "../base/file.h"

enum ios_delivery {
    IOS_DELIVERY_NONE,
    IOS_DELIVERY_VIEW,
    IOS_DELIVERY_ORIGIN,
    IOS_DELIVERY_ACCOUNT,
};

struct ios_links {
    const struct plan *plan;
    const struct manifest *manifest;
    struct slice app, name, dest, root;
    struct slice_list flags;
    struct slice *error;
    struct builder out;

    bool appearance, group_opacity, heading, text_styles, typography, middle_ellipsis, line_room;
    bool inline_controls, text_controls, button, radio_segments, field, header_search, search_field;
    bool padded_fields, field_length, spaced_fields, field_input, field_keys, key_releases;
    bool canvas_keyboard, shortcuts, undo_button, pad_buttons, press_detail, popover_side, popover_anchor;
    bool background_layers, pane_choice, menu_commands, icon_rows, icon_items, button_hints, access_options;
    bool access_focus, textarea, field_selection, smart_typing, writing_suggestions, selection_actions;
    bool field_decorations, paste, paste_html, field_atoms, field_presses, decoration_checks, atom_checks;
    bool field_atom_checks, atom_press_checks, run_checks, fit_checks, leaving_checks, language_checks;
    bool selected_run_checks, measured_checks, selected_labels, growing_textarea, markdown, native_hints;
    bool vectors, vector_motion, vector_loops, hrefs, spring_links, route_zoom, shared_elements, drag_links;
    struct u8_list vector_colours, background_colours;
    bool local_drops, images, image_companion, later_rows, image_data, image_cache_only, image_edges;
    struct { bool load, error; } image_events;
    bool symbol_paint, reader, video, native_views, hatches, app_modules, background_calls;
    struct {
        bool audio, audio_reports, audio_ticks, audio_level, video_seek, video_reports, video_ticks;
        bool video_policy, part, picture, background, exclusive, artwork;
    } playback;
    bool menu_interactions, select_control, live_options, option_groups, option_lines, slider, stepper;
    bool color_well, slider_text, slider_neutral, switch_control, control_label, file_picker, picked_files;
    bool file_cancel, material, progressive_blur, box_shadow, alpha_shadow, keyframe_shadows, transform;
    struct { bool day, time, date_time; } date_picker;
    bool uses_transform, scroll_edge, refresh, motion, scroll_timelines, drag_timelines, native_tab_bar;
    bool remote_tab_icons, custom_fonts, font_lines, window_tint, hover, context_events, visual_effects;
    struct slice_list app_fonts;
    struct u32_x2_option app_accent;
    bool snap, scrolls_left, document_head, test_identifiers, scene_content, scroll_only_automation_seed;
    bool accessibility, colour_scopes, row_recycle, moving_mounts, ordered_materials, recycled_glass_groups;
    bool row_raster, geometry_only, worker_engine, scroll, scroll_touch, pinned_headers, grouped_rows;
    bool delete_rows, swipe_actions, chrome_badges, chrome_readouts, chrome_prominence, header_default;
    bool viewport, fold_env, keyboard_geometry;
    struct ios_owner owner;
    bool clock, alerts, alert_default, captured_shown, captured_clock, frame_timers, canvas, worlds;
    struct slice world_selector;
    struct slice_list contact_surfaces;
    bool surfaces, surface_events, sdui, canvas_field_events, resident, development, observation;
    bool simulator_nav_walk, notes_acceptance, tabs_acceptance, navigation_acceptance, appearance_acceptance;
    bool alerts_acceptance, fields_acceptance, image_acceptance, list_acceptance, image_accessibility_acceptance;
    bool accessibility_acceptance, vector_acceptance, scene_admission_acceptance, canvas_acceptance;
    bool captured_input_acceptance, nested_paging_fixture, dialog_access_fixture, nav_pop_acceptance;
    bool native_callback_acceptance, ibex_carrier, app_http, app_upload, app_download;
    enum ios_delivery delivery;
    struct slice_option auth;
    bool gestures, gesture_commits, tap_positions, percent_knees;
    struct { bool some, axis, selection; } layout_pan;
    bool window_host, back_history, account_view, account_windows, in_app_abi, in_app_styled;
    bool route_split, modal_sheets, page_grounds, selected_stop, route_grabber, window_split_acceptance;
    bool tier2_text, tier2_stress_lab;

    bool nav_chrome, reports, scene_admission, field_change, field_policy, composition, field_submit;
    bool atom_press, inline_atoms, list_selection, audio, transport, requests, image_control_hit;
    bool paragraphs, foreground_blur, navigation, captured, wall_clock, native_input, dialog_owner;
    bool sheet_return, image_sizes, placement, dialog_commands, back_guards, field_commands;
    bool field_completion, secure_field, next_on_pad, keys, simulator;
    bool bar_menus, contexts, press_haptics, first_section_top, separator_keys, key_surface;
};

bool apple_links(const struct plan *plan, struct slice app, struct slice dest, struct slice_list flags,
                 struct slice *error);
bool ios_flag(const struct ios_links *h, const char *flag);
bool ios_has_acceptance(const struct ios_links *h);
bool ios_feature_hooks(struct ios_links *h);
void ios_acceptance_hooks(struct ios_links *h);
bool ios_features(struct ios_links *h);
void ios_feature_inputs(struct ios_links *h);
bool ios_hooks(struct ios_links *h);
bool ios_read(struct ios_links *h, const char *path, struct slice *out);
bool ios_include(struct ios_links *h, const char *path);
void ios_method(struct ios_links *h, const char *attribute, const char *signature, const char *body);
void ios_fallback(struct ios_links *h, const char *signature, const char *body);
bool ios_effect_hooks(struct ios_links *h);
bool ios_image_hooks(struct ios_links *h);
bool ios_haptic_hooks(struct ios_links *h);
void ios_suite_hook(struct ios_links *h, const char *signature, struct slice_list lines);
bool ios_image_loader(struct ios_links *h);
bool ios_background_hooks(struct ios_links *h);
#endif
