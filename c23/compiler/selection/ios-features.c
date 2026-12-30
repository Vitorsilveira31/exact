// Selection for standalone UIKit products in apple/tool/src/build.rs and build/hook_selection.rs.
#include "ios-features.h"
#include "ios-hooks.h"
#include "android.h"
#include "../modules/modules.h"

static bool has_entries(struct json json, const char *key) {
    struct json value = json_member(&json, slice_of(key));
    return (value.kind == JSON_OBJECT && value.object.count) || (value.kind == JSON_ARRAY && value.array.count);
}

static bool sdui(const struct plan *p) {
    EACH (fetch, p->fetches) {
        for (uint32_t i = 0; i < fetch->headers.len; ++i) {
            struct fetch_parts_row header = p->fetch_parts.at[fetch->headers.start + i];
            if (slice_equal_ignore_case(plan_str(p, header.name), TEXT("Accept"))
                && slice_is(plan_str(p, header.value), "application/vnd.exact.x3rs+bin"))
                return true;
        }
    }
    EACH (binding, p->bindings) {
        if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_SEMANTIC_TAG))
            continue;
        struct slice_option name = native_tables_literal_string(p, binding->expr);
        if (!name.some || slice_in(name.value, "remote-surface", "widget-surface"))
            return true;
    }
    return false;
}

static void fixtures(struct ios_links *h) {
    struct slice name = h->name;
    bool simulator = h->simulator, development = h->development;
    h->observation = ios_flag(h, "OBSERVATION");
    h->simulator_nav_walk = h->observation && h->navigation && !h->resident;
    h->appearance_acceptance = (simulator || development) && slice_is(name, "apple-appearance");
    h->notes_acceptance = development && !h->resident && slice_is(name, "notes");
    h->captured_input_acceptance = simulator && !h->resident
        && slice_in(name, "apple-list-captured-inputs", "apple-image-captured-inputs");
    h->list_acceptance = !h->resident && (slice_is(name, "apple-list-captured-inputs")
        || ((development || simulator) && slice_in(name, "apple-list", "apple-list-loopback")));
    h->navigation_acceptance = simulator && (slice_in(name, "apple-navigation", "navigation-inset-work")
        || slice_starts(name, TEXT("navigation-late-scroll-")));
    h->scene_admission_acceptance = simulator && slice_is(name, "scene-admission");
    h->nested_paging_fixture = simulator && slice_in(name, "nested-paging", "nested-paging-direct", "nested-paging-placements");
    h->nav_pop_acceptance = simulator && (slice_is(name, "phase-urls") || slice_starts(name, TEXT("phase-urls-")));
    h->native_callback_acceptance = simulator && (slice_is(name, "native-callbacks")
        || slice_starts(name, TEXT("native-callbacks-")));
    h->tabs_acceptance = development && slice_is(name, "apple-tabs");
    h->alerts_acceptance = (simulator || development) && slice_is(name, "apple-alerts");
    h->fields_acceptance = development && slice_in(name, "apple-fields", "phase-field-composition");
    h->image_acceptance = h->images && development && slice_in(name, "apple-images", "apple-image-mount");
    h->image_accessibility_acceptance = h->observation && h->images && h->accessibility && !h->canvas;
    h->accessibility_acceptance = h->accessibility && development && (slice_in(name, "product-tabs",
        "hidden-row-access", "inline-access", "tab-hints", "editor-hints", "disclosure-access", "input-labels",
        "access-focus", "button-value", "activation-point") || (h->resident && !h->canvas));
    h->vector_acceptance = h->vectors && development && slice_starts(name, TEXT("apple-vectors"));
    if (simulator) {
        h->decoration_checks = slice_is(name, "field-decorations") && h->field_decorations;
        h->atom_checks = slice_is(name, "inline-atoms") && h->inline_atoms;
        h->field_atom_checks = slice_is(name, "field-atoms") && h->field_atoms;
        h->atom_press_checks = slice_is(name, "press-atoms") && h->atom_press;
        h->run_checks = slice_is(name, "inline-runs") && runs_pads_runs(h->plan);
        h->fit_checks = slice_is(name, "fitting-text");
        h->leaving_checks = slice_is(name, "leaving-field");
        h->language_checks = slice_is(name, "languages") && select_text_language(h->plan);
        h->selected_run_checks = slice_is(name, "selected-runs");
        h->measured_checks = slice_is(name, "measured") && ios_flag(h, "RANGE_FRAMES");
    }
}

static void media(struct ios_links *h) {
    const struct plan *p = h->plan;
    h->vectors = select_vectors(p) || ios_flag(h, "VECTORS");
    h->images = select_images(p) || select_atom_faces(p);
    h->image_data = h->images && android_image_data(p);
    h->image_cache_only = h->images && admission_sites_cache_only_images(p).count;
    h->image_companion = h->images && ios_flag(h, "IMAGE_COMPANION");
    h->image_control_hit = h->images && ios_flag(h, "IMAGE_CONTROL_HIT");
    h->video = select_video(p);
    h->audio = select_audio(p);
    h->playback.audio = h->audio;
    EACH (operation, p->modules)
        h->playback.audio_level |= h->audio && operation->live
            && slice_equal(local_provider_interface(plan_str(p, operation->package)), MEDIA_PACKAGE_ID)
            && slice_equal(plan_str(p, operation->declared), PLAYBACK_LEVEL);
    h->playback.audio_reports = h->audio && select_player_events(p);
    h->playback.video_reports = h->video && select_player_events(p);
    h->playback.video_seek = h->video && select_media_seek(p);
    h->playback.video_policy = h->video && select_video_policy(p);
    h->playback.artwork = select_media_artwork(p);
    h->playback.picture = select_video_picture(p);
    EACH (node, p->nodes) {
        if (node->node_type == GENERATED_NODE_TYPE_IMAGE) {
            h->image_events.load |= sites_handles(p, node, EVENT_KIND_LOAD);
            h->image_events.error |= sites_handles(p, node, EVENT_KIND_ERROR);
        }
        if (h->surfaces && node->node_type == GENERATED_NODE_TYPE_CANVAS)
            h->surface_events |= sites_handles(p, node, EVENT_KIND_MESSAGE) || sites_handles(p, node, EVENT_KIND_ERROR);
    }
}

static bool has_controls(const struct ios_links *h) {
    return h->slider || h->stepper || h->switch_control || h->color_well || h->file_picker
        || h->date_picker.day || h->date_picker.time || h->date_picker.date_time;
}

static bool native_hints(const struct ios_links *h, const struct ios_scan *scan) {
    const struct plan *p = h->plan;
    bool readers = h->press_detail || h->alerts || h->hrefs || h->hover || h->context_events || h->refresh
        || h->box_shadow || h->motion || h->native_tab_bar || h->visual_effects || h->snap || h->viewport
        || h->gestures || h->video || h->reader || h->select_control || has_controls(h) || h->scroll_edge;
    bool host = readers || h->list_selection || h->atom_press || h->scene_admission || h->nav_chrome
        || h->field_policy || h->audio || h->image_events.load || h->image_events.error;
    bool fields = h->padded_fields || scan->markdown_labels || h->field_selection || h->search_field
        || select_text_selection(p) || scan->text_insets || runs_symbol_runs(p) || h->field_keys;
    return host || fields || h->surface_events || h->native_views || h->material || h->transform || h->markdown
        || h->hatches || scan->native_fields || scan->native_props || h->access_focus || h->alpha_shadow
        || h->control_label || h->menu_commands || h->icon_rows || h->selection_actions || scan->marked_input
        || h->composition || h->paste || h->press_haptics || h->foreground_blur || h->owner.scroll_drag_start
        || scan->timeline || h->field_decorations || plan_result_actions(p).count || select_list_placement(p)
        || select_gradients(p);
}

static void text_controls(struct ios_links *h) {
    const struct plan *p = h->plan;
    h->inline_controls = select_inline_controls(p) || runs_symbol_runs(p) || h->atom_press;
    bool pressable = false;
    EACH (node, p->nodes) {
        pressable |= node->node_type == GENERATED_NODE_TYPE_PRESSABLE;
        if (node->node_type != GENERATED_NODE_TYPE_TEXT || !code_has_press_action(p, node))
            continue;
        bool inline_text = false;
        for (struct u32_option id = node->parent; id.some;) {
            struct nodes_row parent = plan_node(p, id.value);
            inline_text |= parent.node_type == GENERATED_NODE_TYPE_TEXT;
            id = parent.parent;
        }
        h->text_controls |= !inline_text;
    }
    h->scroll_touch = h->scroll && (h->button || pressable || h->hrefs
        || h->inline_controls || h->text_controls || h->control_label);
}

static void presentation(struct ios_links *h, const struct ios_scan *scan) {
    const struct plan *p = h->plan;
    h->scene_admission = h->canvas || h->document_head || h->colour_scopes || select_set_scheme(p);
    h->scene_content = h->navigation || h->alerts;
    bool hints = native_hints(h, scan);
    h->native_hints = hints || ios_flag(h, "NATIVE_HINTS");
    h->geometry_only = !hints && h->native_hints;
    h->heading = h->navigation || ios_prop(p, GENERATED_PROP_ID_ACCESSIBILITY_ROLE);
    h->paragraphs = select_paragraphs(p);
    h->typography |= h->paragraphs || h->native_hints || h->images || h->canvas || scan->markdown_labels
        || select_text_language(p) || ios_flag(h, "TYPOGRAPHY");
    h->text_styles = h->field || h->typography || scan->text_style || ios_flag(h, "TEXT_STYLES");
    h->appearance = h->canvas || h->hatches || h->box_shadow || h->motion || h->native_tab_bar
        || h->nav_chrome || h->colour_scopes || h->hover || h->context_events || h->material
        || h->transform || h->gestures || select_shared_elements(p) || scan->view_regions
        || h->owner.view_margins || scan->view_style;
    h->chrome_badges = h->nav_chrome && h->appearance;
    h->pinned_headers &= h->appearance;
    h->grouped_rows = h->appearance && presentation_has_grouped_rows(p);
    h->swipe_actions &= h->snap;
    h->in_app_abi = h->navigation && !h->canvas;
    h->in_app_styled = h->text_styles;
    h->header_search = ios_uikit_search(p) && h->field && h->window_host && !h->worker_engine && !h->canvas;
    text_controls(h);
}

bool ios_features(struct ios_links *h) {
    const struct plan *p = h->plan;
    struct ios_scan scan = {};
    struct slice scene;
    TRY(ios_read(h, "../scene/tables/scene.json", &scene));
    TRY(json_parse(scene, &scan.scene, h->error));
    struct json json = h->manifest->json;
    h->development = ios_flag(h, "DEVELOPMENT");
    h->canvas = ios_flag(h, "CANVAS");
    h->surfaces = has_entries(json, "surfaces");
    h->worlds = h->surfaces || has_entries(json, "worlds");
    h->owner = ios_owner_policy(p);
    if (h->canvas)
        h->owner.element_scroll = false;
    h->navigation = h->window_host = p->router.some;
    h->route_split = p->route_splits.count != 0;
    h->modal_sheets = h->navigation && queries_route_sheets(p);
    h->alerts = queries_needs_dialogs(p);
    h->hrefs = ios_prop(p, GENERATED_PROP_ID_HREF);
    h->spring_links = ios_prop(p, GENERATED_PROP_ID_SPRINGLOAD);
    h->drag_links = ios_prop(p, GENERATED_PROP_ID_TRANSFER_TEXT) || ios_prop(p, GENERATED_PROP_ID_TRANSFER_FILES);
    h->local_drops = ios_prop(p, GENERATED_PROP_ID_TRANSFER_TYPE) && (ios_prop(p, GENERATED_PROP_ID_DROP_ACCEPT)
        || ios_listens(p, EVENT_KIND_DRAGENTER) || ios_listens(p, EVENT_KIND_DRAGOVER) || ios_listens(p, EVENT_KIND_DRAGLEAVE));
    h->sdui = sdui(p);
    h->atom_press = select_atom_press(p);
    h->inline_atoms = select_atom_faces(p);
    h->list_selection = ios_flag(h, "LIST_SELECTION");
    h->font_lines = select_fonts(p);
    h->custom_fonts = h->font_lines || ios_binds_style(p, GENERATED_STYLE_ID_FONT_FAMILY)
        || ios_binds_style(p, GENERATED_STYLE_ID_FONT_STYLE);
    h->app_accent = style_fixed_role_pair(p, TEXT("AccentColor"));
    h->window_tint = h->app_accent.some;
    ios_feature_geometry(h);
    h->test_identifiers = ios_prop(p, GENERATED_PROP_ID_TEST_ID);
    h->native_views = p->views.count != 0;
    h->hatches = p->hatches.count != 0;
    h->app_modules = p->modules.count || ios_flag(h, "APP_MODULES");
    h->background_calls = h->app_modules && has_entries(json, "background_tasks");
    h->clock = select_clock(p);
    h->requests = p->fetches.count || p->mutations.count || p->sources.count || p->resources.count;
    h->transport = ios_flag(h, "TRANSPORT");
    h->press_detail = select_press_detail(p);
    h->worker_engine = ios_flag(h, "WORKER_ENGINE");
    EACH (timer, p->timers)
        h->frame_timers |= timer->frame;
    struct json host = json_member(&json, TEXT("host"));
    struct json ios = json_member(&host, TEXT("ios"));
    struct json info = json_member(&ios, TEXT("infoPlist"));
    if (info.kind == JSON_OBJECT)
        EACH (item, info.object)
            h->icon_items |= slice_starts(item->key, TEXT("UIApplicationShortcutItems"));
    media(h);
    ios_feature_controls(h, &scan);
    ios_feature_style(h, &scan);
    ios_feature_routes(h, &scan);
    ios_select_gestures(h, false, false, false);
    ios_feature_colours(h);
    presentation(h, &scan);
    fixtures(h);
    ios_feature_inputs(h);
    return true;
}
