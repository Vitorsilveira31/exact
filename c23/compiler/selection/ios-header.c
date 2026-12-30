// apple/tool/src/build.rs, captured_inputs.rs and measured.rs
#include "ios-header.h"
#include "ios-features.h"

static const char list_hooks[] =
    "@MainActor @inline(__always) func enableListPlacement(_ session: UnsafeMutableRawPointer) { let scale = UITraitCollection.current.displayScale; exact_session_place_lists(session, scale > 0 ? 1 / Double(scale) : 0) }\n"
    "@MainActor @inline(__always) func captureListPlacementsHook(_ view: SessionView, _ revision: Revision) { for row in revision.scroll_placements { view.captureListRows(row) } }\n"
    "@MainActor @inline(__always) func noteListPlacementsHook(_ view: SessionView, _ revision: Revision) { view.noteListPlacements(revision.presented) }\n"
    "@MainActor @inline(__always) func listSizeHook(_ view: SessionView, _ scroll: UIScrollView, _ id: UInt32, _ size: CGSize) -> CGSize { view.listSize(scroll, id, size) }\n"
    "@MainActor @inline(__always) func stageListPlacementsHook(_ view: SessionView) { view.applyListPlacements(staging: true) }\n"
    "@MainActor @inline(__always) func applyListPlacementsHook(_ view: SessionView) { view.applyListPlacements() }\n"
    "@MainActor @inline(__always) func finishListRestHook(_ view: SessionView) { view.applyListPlacements(afterEmptyTake: true) }\n"
    "@MainActor @inline(__always) func listGestureHook(_ view: SessionView, _ id: UInt32, _ generation: UInt32) -> Bool { view.hasListGesture(id, generation) }\n"
    "@MainActor @inline(__always) func listCoastHook(_ view: SessionView, _ id: UInt32, _ generation: UInt32, _ offset: Double, _ lead: Double) -> Bool { view.refillCoastingList(id, generation, offset, lead) { exact_session_list_coast($0, $1, &$2, &$3) } }\n"
    "@MainActor @inline(__always) func listMovementHook(_ view: SessionView, _ scroll: UIScrollView, _ active: Bool, _ ending: Bool) -> Bool { view.listMovement(scroll, active, ending) }\n"
    "@MainActor @inline(__always) func reportListsHook(_ view: SessionView, above pictures: some Sequence<UInt32>) { view.reportLists(above: pictures) }\n"
    "@MainActor @inline(__always) func revealListStartHook(_ view: SessionView, _ scroll: UIScrollView) -> Bool { view.revealListStart(scroll) }\n"
    "@MainActor @inline(__always) func boundListDragHook(_ view: SessionView, _ scroll: UIScrollView) { view.boundListDrag(scroll) }\n"
    "@MainActor @inline(__always) func beginListGestureHook(_ view: SessionView, _ scroll: UIScrollView) { view.beginListGesture(scroll) }\n"
    "@MainActor @inline(__always) func resumeListPlacementsHook(_ view: SessionView, _ scroll: UIScrollView) { view.resumeListPlacements(scroll) }\n";

static const char tier2_header[] =
    "const void *exact_session_font_ref(void *, uint32_t, uint32_t);\n"
    "uint64_t exact_session_tier2_invalidate_env(void *);\n";

static const char stress_header[] =
    "const uint8_t *exact_session_tier2_benchmark(void *, size_t *);\n"
    "size_t exact_tier2_benchmark_into(uint32_t, uint8_t *, size_t);\n"
    "const uint8_t *exact_session_stress_prepare(void *, uint32_t, size_t *);\n"
    "const uint8_t *exact_session_stress_reflow(void *, float, float, float, uint32_t, size_t *);\n";

static const char carrier_header[] =
    "void *exact_ibex_carrier_create(const uint8_t *, size_t, const uint8_t *, size_t);\n"
    "bool exact_ibex_carrier_call(void *, const uint8_t *, size_t, const uint8_t *, size_t, const uint8_t **, size_t *);\n"
    "const uint8_t *exact_ibex_carrier_error(void *, size_t *);\n"
    "void exact_ibex_carrier_free(void *);\n"
    "void *exact_mac_calls_start(const uint8_t *, size_t, const uint8_t *, size_t, const char *, void *, void (*)(void *, bool), void (*)(void *));\n"
    "bool exact_mac_calls_pump(void *, void *);\n"
    "void exact_mac_calls_close(void *);\n";

static const char gesture_header[] =
    "typedef void (*ExactGestureCommitEmit)(void *, uint64_t, uint32_t, const uint8_t *, size_t);\n"
    "typedef void (*ExactReorderOffsetEmit)(void *, uint64_t, double);\n"
    "typedef void (*ExactReorderTargetEmit)(void *, uint64_t, const uint8_t *, size_t);\n"
    "typedef bool (*ExactReorderListQuery)(void *, uint32_t, double *);\n"
    "typedef void (*ExactReorderHandleEmit)(void *, uint32_t, bool);\n"
    "typedef void (*ExactReorderVisit)(const void *, void *, ExactReorderRowEmit);\n"
    "void *exact_gesture_session_create(void);\n"
    "void exact_gesture_set_still(void *, bool);\n"
    "void exact_gesture_session_free(void *);\n"
    "typedef struct { uint32_t primary; bool photo; bool pressOnly; bool handoff; double minimum; } ExactGestureRegistration;\n"
    "ExactGestureRegistration exact_gesture_register_dsl(void *, uint64_t, const uint8_t *, size_t);\n"
    "uint32_t exact_gesture_scroll_arbitration(void *, uint32_t, uint32_t);\n"
    "bool exact_gesture_node_failed(void *, uint64_t);\n"
    "uint32_t exact_gesture_step_pointer(void *, uint32_t, uint32_t, double, double, double, double, double, const uint64_t *, size_t);\n"
    "uint32_t exact_gesture_advance(void *, double);\n"
    "double exact_gesture_next_deadline(void *);\n"
    "void exact_gesture_measure(void *, uint64_t, double);\n"
    "void exact_gesture_detach_node(void *, uint64_t);\n"
    "size_t exact_gesture_take_haptics(void *, uint32_t *, size_t);\n"
    "size_t exact_gesture_take_commits(void *, void *, ExactGestureCommitEmit);\n"
    "bool exact_gesture_observe_style(void *, uint64_t, uint32_t, double, double, double);\n"
    "bool exact_gesture_sample_transform(void *, uint64_t, double, double *);\n"
    "bool exact_gesture_reorder_sync_snapshot(void *, const void *, ExactReorderVisit, double, void *, ExactReorderListQuery, ExactReorderHandleEmit);\n"
    "uint32_t exact_gesture_reorder_step_pointer(void *, uint32_t, uint32_t, double, double, double, const uint64_t *, size_t, void *, ExactReorderListQuery);\n"
    "bool exact_gesture_reorder_refresh(void *, double, uint64_t, void *, ExactReorderListQuery);\n"
    "void exact_gesture_reorder_reject_hold(void *, double);\n"
    "void exact_gesture_reorder_cancel(void *, double);\n"
    "bool exact_gesture_reorder_autoscroll(void *, uint64_t *, uint32_t *, double *);\n"
    "bool exact_gesture_reorder_lifted(void *, double, uint64_t *, double *);\n"
    "bool exact_gesture_reorder_sibling_offsets(void *, double, void *, ExactReorderOffsetEmit);\n"
    "void exact_gesture_reorder_companions(void *, void *, ExactReorderOffsetEmit);\n"
    "uint32_t exact_gesture_reorder_available_actions(void *, uint64_t, void *, ExactReorderTargetEmit);\n"
    "bool exact_gesture_reorder_step_action(void *, uint64_t, uint32_t, uint64_t, double);\n";

static void captured_entries(struct ios_links *h, struct builder *header) {
    bool navigation = h->navigation;
    bool controller = navigation || h->dialog_owner;
    bool inspect = h->simulator || h->development || h->observation;
    bool posted = h->native_input && h->captured_shown;
    bool direct = h->native_input;
    bool live_routes = direct && h->window_host && h->owner.reloadable;
    bool history = h->back_history || h->playback.picture;
    const char *bytes_in = "void *, const uint8_t *, size_t";
    const char *length_out = "void *, size_t *";
    const char *ack = "void *, const ExactSceneAcknowledgement *";
    const char *measure = h->text_styles ? "ExactStyledMeasure" : "ExactMeasure";
    const char *create_args = slice_c(format(
        "void *, uint64_t, bool, bool, float, float, float, {}, void *, const uint8_t *, "
        "size_t, void *, void (*)(void *), void (*)(void *)", measure));
    const struct {
        bool selected;
        const char *name, *result, *args;
    } entries[] = {
        {true, "open", "bool", bytes_in},
        {true, "resize", "bool", "void *, float, float, float"},
        {true, "back", "bool", "void *"},
        {history, "traverse", "bool", "void *, ExactSceneAcknowledgement, uint32_t, uint64_t, uint64_t"},
        {true, "dismiss_modal", "bool", "void *, uint64_t, uint32_t"},
        {navigation, "set_webpage_origin", "void", bytes_in},
        {navigation, "set_dual_screen", "void", "void *, bool"},
        {navigation, "set_fold_geometry", "void", "void *, bool, uint32_t, uint32_t"},
        {navigation && direct, "set_search_selection", "int32_t", "void *, uint64_t, ExactContentOwnerId, bool"},
        {navigation, "attach_inspector", "int32_t", "void *, uint64_t, ExactContentOwnerId, bool"},
        {navigation, "set_sheet_interaction", "int32_t", "void *, uint64_t, ExactContentOwnerId, bool"},
        {navigation, "set_modal_bounds", "int32_t", "void *, uint32_t, float, float"},
        {navigation, "target_id", "const uint8_t *", length_out},
        {navigation, "sync_auth_fence", "bool", "void *"},
        {navigation, "take_window_intent", "uint32_t", "void *, const uint8_t **, size_t *, const uint8_t **, size_t *, bool *, uint64_t *"},
        {navigation, "export_nav", "const uint8_t *", length_out},
        {navigation, "restore_nav", "bool", bytes_in},
        {navigation, h->text_styles ? "create_styled_in_app" : "create_in_app", "void *", create_args},
        {true, "run", "bool", "void *"},
        {true, "take", "void *", "void *"},
        {true, "free", "void", "void *"},
        {true, "error", "const uint8_t *", length_out},
        {true, "url", "const uint8_t *", length_out},
        {true, "acknowledge", "bool", ack},
        {true, "refuse", "bool", ack},
        {inspect, "drive", "const uint8_t *", "void *, const uint8_t *, size_t, size_t *"},
        {inspect, "keep_turns", "void", "void *"},
        {true, "fixtures", "bool", bytes_in},
        {h->development, "development_sites", "bool", bytes_in},
        {h->reports, "scrolled", "bool", "void *, uint64_t, uint32_t, const ExactSceneTarget *, double, double, bool"},
        {h->reports, "scroll_quiet", "bool", "void *, uint32_t, double *, double *"},
        {h->reports, "scroll_interactive", "void", "void *, bool"},
        {h->reports, "take_renewed", "void", "void *, void *, void (*)(void *, uint32_t)"},
        {posted, "native", "bool", "void *, const ExactSceneTarget *, const ExactShownIdentity *, uint32_t, uint64_t, const uint8_t *, size_t, bool *"},
        {direct, "native_decision", "bool", "void *, ExactSceneNativeDecision *"},
        {live_routes, "inset_readers", "ExactInsetReaders", "void *"},
        {live_routes, "sheet_preferences", "void", "void *, void *, void (*)(void *, uint32_t, bool, double), void (*)(void *, uint32_t, bool, const bool *, const bool *, size_t)"},
        {live_routes, "route_stops", "void", "void *, void *, void (*)(void *, uint32_t, size_t, const char *, double)"},
        {h->captured_clock, "live_clock", "bool", "void *, ExactNow"},
        {h->captured_clock, "present_frames", "bool", "void *, double"},
        {h->captured_clock, "deadline", "bool", "void *, double, double *, double *, ExactArmedDeadline **"},
        {h->captured_clock, "wake", "bool", "void *, const ExactArmedDeadline *, double, bool *"},
        {direct && h->captured_shown, "alert_target", "bool", "void *, const ExactSceneTarget *"},
        {h->captured_shown, "run_shown", "bool", "void *, bool *"},
        {h->captured_shown, "shown_identity", "ExactShownIdentity *", "void *"},
        {h->captured_shown, "press", "bool", "void *, const ExactSceneTarget *, const ExactShownIdentity *, bool *"},
        {h->captured_shown, "text", "bool", "void *, const ExactSceneTarget *, const ExactShownIdentity *, const uint8_t *, size_t, bool *"},
        {controller, "update_owner", "int32_t", "void *, ExactContentOwnerId, const ExactOwnerSample *"},
        {navigation, "update_owner_with_keyboard", "int32_t", "void *, ExactContentOwnerId, const ExactOwnerSample *, float"},
        {controller, "update_controller", "int32_t", "void *, ExactContentOwnerId, const ExactOwnerSample *, ExactControllerMargins, const float *"},
        {controller && direct, "update_controller_native", "int32_t", "void *, ExactContentOwnerId, const ExactOwnerSample *, ExactControllerMargins, const float *, const ExactLayoutRegions *, const ExactNativeBand *, size_t, const ExactReservedRegions *"},
        {controller && direct, "update_controller_chain", "int32_t", "void *, ExactContentOwnerId, const ExactOwnerSample *, ExactControllerMargins, const float *, const ExactLayoutRegions *, const ExactNativeBand *, size_t"},
        {controller && direct, "update_controller_regions", "int32_t", "void *, ExactContentOwnerId, const ExactOwnerSample *, ExactControllerMargins, const float *, const ExactLayoutRegions *"},
        {direct, "resize_with_insets", "int32_t", "void *, float, float, float, ExactSafeAreaInsets"},
        {direct, "resize_with_sample", "int32_t", "void *, const ExactViewportSample *"},
        {direct, "keyboard_settled", "int32_t", "void *, float"},
        {direct, "resize_placed", "int32_t", "void *, const ExactViewportSample *, float"},
        {direct, "resize_native", "int32_t", "void *, const ExactViewportSample *, float, const ExactNativeBand *, size_t, const ExactReservedRegions *"},
        {direct, "resize_placed_chain", "int32_t", "void *, const ExactViewportSample *, float, const ExactNativeBand *, size_t"},
        {direct, "update_view_geometry", "int32_t", "void *, uint64_t, ExactContentOwnerId, const ExactLayoutRegions *, const ExactSafeAreaInsets *"},
        {direct, "update_scroll_geometry", "int32_t", "void *, uint64_t, ExactContentOwnerId, const ExactScrollMeasurement *"},
        {direct, "next_view_geometry", "uint8_t", "void *, size_t *, ExactContentOwnerId *"},
        {direct, "next_scroll_sample", "int32_t", "void *, size_t *, ExactContentOwnerId *, uint8_t *, ExactScrollMeasurement *"},
        {direct, "column_rects", "size_t", "void *, ExactColumnRect *, size_t"},
        {direct, "scroll_terms", "bool", "void *, uint64_t, uint32_t, ExactScrollTerms *"},
        {direct, "scroll_padding", "bool", "void *, uint64_t, uint32_t, ExactSafeAreaInsets *"},
        {direct, "scroll_clearance", "bool", "void *, uint64_t, uint32_t, ExactScrollClearance *"},
        {direct, "navigation_clearance", "bool", "void *, uint64_t, uint32_t, ExactNavigationClearance *"},
        {direct, "reads_native_hierarchy", "bool", "void *, bool"},
        {direct, "viewport_cover", "bool", "void *"},
        {direct, "viewport_layout_pass", "uint64_t", "void *"},
    };
    for (size_t i = 0; i < sizeof entries / sizeof *entries; ++i) {
        if (!entries[i].selected)
            continue;
        const char *name = entries[i].name;
        put_format(header, "{} exact_clock_shown_{}({});\n", entries[i].result, name, entries[i].args);
        put_format(&h->out, "let exact_session_{} = exact_clock_shown_{}\n", name, name);
    }
}

static void emit_captured(struct ios_links *h, struct builder *header) {
    struct builder *swift = &h->out;
    if (h->worlds) {
        if (h->surfaces) {
            put(header, TEXT("const uint8_t *exact_clock_shown_surface_args(void *, uint32_t, uint32_t, size_t *, uint32_t *);\n"));
            put(swift, TEXT("let exact_session_surface_args = exact_clock_shown_surface_args\n"));
        }
        put(header, TEXT("bool exact_clock_shown_set_surface_record(void *, const uint8_t *, size_t, const uint8_t *, size_t);\n"
                         "             bool exact_clock_shown_take_surface_message(void *, const uint8_t **, size_t *, const uint8_t **, size_t *);\n"));
        put(swift, TEXT("let exact_session_set_surface_record = exact_clock_shown_set_surface_record\n"
                        "             let exact_session_take_surface_message = exact_clock_shown_take_surface_message\n"));
    }
    captured_entries(h, header);
    bool split = h->route_split && h->pane_choice;
    EACH (s, h->plan->route_splits)
        split |= s->max_pane > s->min_pane;
    if (h->window_host && split) {
        put(header, TEXT("int32_t exact_clock_shown_set_split_width(void *, uint32_t, uint32_t);\n"));
        put(swift, TEXT("let exact_session_set_split_width = exact_clock_shown_set_split_width\n"));
    }
    if (h->placement) {
        put(header, TEXT("bool exact_clock_shown_placed(void *, uint64_t, uint32_t, const ExactSceneTarget *, uint32_t, uint32_t, uint32_t, double, double, bool);\n"
                         "void exact_clock_shown_place_lists(void *, double);\n"
                         "bool exact_clock_shown_list_coast(void *, uint32_t, double *, double *);\n"));
        put(swift, TEXT("let exact_session_placed = exact_clock_shown_placed\n"
                        "let exact_session_place_lists = exact_clock_shown_place_lists\n"
                        "let exact_session_list_coast = exact_clock_shown_list_coast\n"));
        put(swift, slice_of(list_hooks));
    }
    if (h->test_identifiers) {
        put(header, TEXT("ExactIdentifierCursor *exact_clock_shown_identifiers(void *, ExactIdentifierCursor *, void *, ExactIdentifierReceive);\n"));
        put(swift, TEXT("let exact_session_identifiers = exact_clock_shown_identifiers\n"));
    }
}

static void constructor(struct ios_links *h, struct builder *header) {
    struct builder *swift = &h->out;
    if (h->dialog_commands) {
        put(header, TEXT("bool exact_clock_shown_acknowledge_dialogs(void *, const ExactSceneAcknowledgement *, void *, void (*)(void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t));\n"
                         "void exact_clock_shown_set_presented_dialogs(void *, const uint32_t *, size_t);\n"));
        put(swift, TEXT("let takeDialogCommands = exact_clock_shown_acknowledge_dialogs\n"
                        "let publishDialogStack = exact_clock_shown_set_presented_dialogs\n"));
    }
    struct slice create = format("{}create{}{}{}", h->captured ? "exact_clock_shown_" : "exact_session_",
                                 h->text_styles ? "_styled" : "",
                                 h->captured && (h->scroll || h->reports) ? "_inputs" : "",
                                 h->dialog_commands ? "_dialogs" : h->back_guards ? "_back_guards" : "");
    if (h->captured)
        put_format(header, "void *{}(const uint8_t *, size_t, uint64_t, float, float, float, {}, void *);\n",
                   create, h->text_styles ? "ExactStyledMeasure" : "ExactMeasure");
    put_format(swift, "func createAppSession(_ b: UnsafePointer<UInt8>?, _ n: Int, _ id: UInt64, _ w: Float, _ h: Float, _ font: Float, _ openAtCreation: Bool = true) -> UnsafeMutableRawPointer? {{ let made = {}(b,n,id,w,h,font,{},appLinks(openAtCreation)); if let made {{ keepTurnRecords(made) }}; return made }}\n",
               create, h->text_styles ? "measureStyledText" : "measureText");
    bool buttons = h->button;
    EACH (node, h->plan->nodes) {
        struct scene_kind_option kind = ios_native_kind(h->plan, node);
        buttons |= kind.some && kind.value == SCENE_KIND_PRESSABLE;
    }
    if (!h->accessibility && buttons)
        put(swift, TEXT("@inline(__always) func hasButtonCaptions(_: Snapshot) -> Bool { true }\n"));
}

bool ios_header(struct ios_links *h, struct ios_header *out) {
    struct builder header = {};
    if (h->tier2_text)
        put(&header, slice_of(tier2_header));
    if (h->tier2_stress_lab)
        put(&header, slice_of(stress_header));
    if (h->sheet_return)
        put(&header, TEXT("void *exact_clock_shown_list_anchor(void *, const ExactSceneTarget *);\n"
                          "void exact_clock_shown_release_anchor(void *);\n"
                          "bool exact_clock_shown_resolve_anchor(void *, const void *, ExactSceneTarget *, double *, bool *, bool *);\n"));
    if (h->wall_clock) {
        static const char clock_hook[] = {
#embed "../../../apple/swift/WallClock.swift"
        };
        put(&header, TEXT("bool exact_session_refresh_wall_clock(void *);\n"));
        put(&h->out, TEXT("let refreshSessionWallClock = exact_session_refresh_wall_clock\n"
                          "@MainActor private var wallClockNotifications: [Notification.Name] { [UIApplication.significantTimeChangeNotification, .NSSystemTimeZoneDidChange"));
        if (select_catalogs(h->plan))
            put(&h->out, TEXT(", NSLocale.currentLocaleDidChangeNotification"));
        put(&h->out, TEXT("] }\n"));
        put(&h->out, (struct slice){clock_hook, sizeof clock_hook});
    }
    if (h->image_sizes) {
        const char *prefix = h->captured ? "exact_clock_shown_" : "exact_session_";
        put_format(&header, "bool {}image_sizes(void *, const ExactSceneNaturalImageSize *, size_t, const uint8_t *, size_t);\n", prefix);
        put_format(&h->out, "let exact_images_sizes = {}image_sizes\n", prefix);
    }
    if (h->captured)
        emit_captured(h, &header);
    constructor(h, &header);
    ios_header_fields(h, &header);
    if (h->ibex_carrier)
        put(&header, slice_of(carrier_header));
    if (h->gestures)
        put(&header, slice_of(gesture_header));
    if (ios_flag(h, "CLIPBOARD_WRITER"))
        put_format(&header, "void {}take_clipboard(void *, void *, void (*)(void *, const uint8_t *, size_t));\n",
                   h->captured ? "exact_clock_shown_" : "exact_session_");
    if (ios_haptic_commands(h))
        put_format(&header, "void {}take_haptics(void *, void *, void (*)(void *, uint8_t));\n",
                   h->captured ? "exact_clock_shown_" : "exact_session_");
    out->text = built(&header);
    return true;
}
