// apple/src/window.rs
#include "../base/host.h"
#include "window-entries.h"
#include "session-product.h"

#if !EXACT_CORE_PRODUCT
// The arguments of a plain constructor's boot.
struct window_plain_boot {
    uint64_t id;
    struct api_viewport viewport;
    void (*measure)(const uint8_t *, size_t, float, float, struct scene_metrics *);
};

// The arguments of a styled constructor's boot.
struct window_styled_boot {
    uint64_t id;
    struct api_viewport viewport;
    void (*measure)(const struct measure_run *, size_t, const struct measure_paragraph *, const uint8_t *,
                    size_t, float, struct scene_metrics *);
};

#endif

// The arguments of each layout or interaction report, read by its callback.
struct window_split_width {
    uint32_t route;
    uint32_t width;
};

struct window_modal_bounds {
    uint32_t modal_group;
    float width;
    float height;
};

struct window_visit_owner {
    uint64_t visit;
    struct content_owner_id owner;
    bool flag;
};

struct window_owner {
    struct content_owner_id owner;
    struct owner_sample_option report;
};

struct window_owner_keyboard {
    struct content_owner_id owner;
    struct owner_sample_option report;
    float keyboard;
};

struct window_controller_native {
    struct content_owner_id owner;
    struct owner_sample report;
    struct f32_option keyboard;
    struct viewport_controller_margins margins;
    struct layout_regions regions;
    struct native_report chain;
};

// window.rs:381-402
// Both catalogue sessions and plan-specific products resolve commands in Core. The engine selects
// the command set and holds scene-bound work until presentation.
//
// # Safety
// The receiver must accept the context for this call without reentering the session.
uint32_t window_deliver_host_commands(struct core_engine_core_engine *engine,
                                      struct acknowledgement_option shown, void *context,
                                      void (*receive)(void *, uint32_t, uint32_t)) {
    struct host_command_list commands =
        shown.some ? core_engine_core_engine_take_acknowledged_host_commands(engine, shown.value)
                   : core_engine_core_engine_take_host_commands(engine);
#if EXACT_APPLE && EXACT_CORE_DYNAMIC
    struct slice_option missed = core_engine_core_engine_take_missed_reveal(engine);
    if (missed.some)
        settings_log(format("scrollIntoView({:?}): no such id on screen.", missed.value));
#endif
    if (receive)
        EACH (command, commands) {
            struct u32_u32_pair_list wire = window_host_command_wire(*command);
            EACH (pair, wire)
                receive(context, pair->first, pair->second);
        }
    return commands.count;
}

#if !EXACT_CORE_PRODUCT
// The boot of a plain session: the text measurer is required.
static bool window_boot_plain(void *context, struct u8_list bytes, struct links_registry links,
                              struct session_state_core_engine_core_engine *out, struct slice *error) {
    struct window_plain_boot *boot = context;
    if (!boot->measure) {
        *error = TEXT("missing text measurer; supply the platform callback");
        return false;
    }
    struct platform_measure *measure = BOX((struct platform_measure){boot->measure});
    struct api_platform *platform = BOX(platform_measure_as_api_platform(measure));
    return session_state_core_engine_core_engine_boot_selected(true, bytes, boot->id, boot->viewport,
                                                               platform, links, out, error);
}

// The boot of a styled session.
static bool window_boot_styled(void *context, struct u8_list bytes, struct links_registry links,
                               struct session_state_core_engine_core_engine *out, struct slice *error) {
    struct window_styled_boot *boot = context;
    if (!boot->measure) {
        *error = TEXT("missing text measurer; supply the platform callback");
        return false;
    }
    struct platform_styled_measure *measure = BOX((struct platform_styled_measure){boot->measure});
    struct styled_platform *platform = BOX(platform_styled_measure_as_styled_platform(measure));
    return session_state_core_engine_core_engine_boot_styled_selected(true, bytes, boot->id, boot->viewport,
                                                                      platform, links, out, error);
}

// The Debug names of `enum reason`, in its order, as `{:?}` writes them.
static const struct slice window_reason_names[] = {
    TEXT("Table"),        TEXT("Syntax"),           TEXT("Escape"),    TEXT("Utf8"),
    TEXT("UnknownRoute"), TEXT("UnknownParameter"), TEXT("Duplicate"), TEXT("Missing"),
    TEXT("Type"),         TEXT("Placement"),        TEXT("Limit"),
};

// Boots the session from the app's plan, then gives it the wake guard and the initial URL.
static bool window_boot_in_app(void *app_raw, struct slice_option initial, struct links_registry links,
                               struct wake_box *wake, void *context,
                               bool (*boot)(void *context, struct u8_list, struct links_registry,
                                            struct session_state_core_engine_core_engine *out,
                                            struct slice *error),
                               struct session_state_core_engine_core_engine *session, struct slice *error) {
    if (!app_raw) {
        *error = TEXT("missing ExactApp handle");
        return false;
    }
    struct app_handle *handle = app_raw;
    if (initial.some) {
        links.open_at_creation = false;
        initial.value = slice_copy(initial.value);
    }
    if (!boot(context, handle->plan_bytes, links, session, error))
        return false;
    session->window_io.wake_guard = (struct wake_box_option){true, *wake};
    if (!initial.some)
        return true;
    struct loaded_loaded_core_engine_core_engine_callback *loaded;
    if (!session_state_core_engine_core_engine_engine(session, &loaded, error))
        return false;
    struct slice opened = {};
    struct model_refusal refusal = {};
    if (loaded_loaded_core_engine_core_engine_callback_open(loaded, initial.value, &opened, &refusal))
        return true;
    struct builder text = {};
    put_format(&text, "Refusal {{ reason: {}, detail: {:?}, fix: {:?} }}",
               window_reason_names[refusal.reason], refusal.detail, refusal.fix);
    *error = built(&text);
    return false;
}

// window.rs:405-439
static void *window_create_non_core_in_app(void *app_raw, void *links, const uint8_t *initial_url,
                                           size_t initial_url_len, void *wake_ctx, void (*wake_fn)(void *),
                                           void (*wake_drop)(void *),
                                           bool (*boot)(void *context, struct u8_list, struct links_registry,
                                                        struct session_state_core_engine_core_engine *out,
                                                        struct slice *error),
                                           void *context) {
    struct wake_box wake = wake_box_new(wake_ctx, wake_fn, wake_drop);
    struct links_registry registry = links_registry_take(links);
    struct slice_option initial = {};
    struct slice error = {};
    struct session_state_core_engine_core_engine session = {};
    bool ok = window_initial_location(initial_url, initial_url_len, &initial, &error)
              && window_boot_in_app(app_raw, initial, registry, &wake, context, boot, &session, &error);
    if (ok)
        return hold(BOX(session));
    if (session.engine.some) {
        core_engine_core_engine_drop(&session.engine.value.engine);
        loader_loader_data_capability_drop(&session.engine.value.loader);
    }
    wake_box_drop(&wake);
    return hold(BOX(session_state_core_engine_core_engine_failed(error)));
}
#endif

// window.rs:466-470
// The kind at a place in the range that one command takes.
static uint32_t window_kind_at(struct u32_range kinds, uint32_t place) {
    return kinds.start + place;
}

// The words of a fixed-width command: at most six, after its first word.
struct window_wire_words {
    uint32_t at[6];
    uint32_t count;
};

// The first pair of a fixed-width command: its kind and its first word. The rest follow in order.
static struct u32_u32_pair window_wire_fixed(struct window_wire_words *rest, uint32_t kind, uint32_t first,
                                             const uint32_t *words, uint32_t count) {
    for (uint32_t i = 0; i < count; i++)
        rest->at[i] = words[i];
    rest->count = count;
    return (struct u32_u32_pair){kind, first};
}

// One pair of `kind` for each code point of the text.
static void window_push_chars(struct u32_u32_pair_list *parts, uint32_t kind, struct slice text) {
    for (uint32_t i = 0; i < text.length;)
        PUSH(parts, {kind, next_code_point(text, &i)});
}

// window.rs:455-463
#if EXACT_MAC_TEXT_EXPORT || EXACT_DOCUMENT_COMMANDS
// The bytes of the text in words of four, little-endian, each under the first kind; then its
// length under the last kind.
static void window_text_words(struct u32_u32_pair_list *parts, struct u32_range kinds, struct slice text) {
    for (uint32_t i = 0; i < text.length; i += 4) {
        uint32_t word = 0;
        for (uint32_t j = 0; j < 4 && i + j < text.length; j++)
            word |= (uint32_t)(uint8_t)text.at[i + j] << (8 * j);
        PUSH(parts, {kinds.start, word});
    }
    PUSH(parts, {kinds.end, text.length});
}
#endif

// window.rs:475-610
struct u32_u32_pair_list window_host_command_wire(struct host_command command) {
    struct window_wire_words rest = {};
    struct u32_u32_pair_list parts = {};
    struct u32_u32_pair first = {};
    switch (command.kind) {
    case HOST_COMMAND_SET_SCHEME:
        first = (struct u32_u32_pair){1, command.set_scheme};
        break;
    case HOST_COMMAND_FOCUS:
        first = (struct u32_u32_pair){2, command.focus};
        break;
#if EXACT_DOCUMENT_COMMANDS
    case HOST_COMMAND_FRAME:
        switch (command.frame.second.kind) {
        case FRAME_COMMAND_POST:
            window_text_words(&parts, (struct u32_range){87, 88}, command.frame.second.post);
            first = (struct u32_u32_pair){86, command.frame.first};
            break;
        case FRAME_COMMAND_RELOAD:
            first = (struct u32_u32_pair){89, command.frame.first};
            break;
        case FRAME_COMMAND_FIND:
            first = (struct u32_u32_pair){103, command.frame.first};
            break;
        }
        break;
#endif
    case HOST_COMMAND_SELECT_TEXT:
        first = (struct u32_u32_pair){60, command.select_text};
        break;
    case HOST_COMMAND_REPLACE_TEXT: {
        struct host_commands_text_replacement *edit = command.replace_text.second;
        if (edit->range.some) {
            PUSH(&parts, {62, edit->range.value.at[0]});
            PUSH(&parts, {63, edit->range.value.at[1]});
        }
        window_push_chars(&parts, 64, edit->text);
        PUSH(&parts, {65, edit->selection});
        first = (struct u32_u32_pair){61, command.replace_text.first};
        break;
    }
    case HOST_COMMAND_FORMAT: {
        struct slice_x2 *words = command.format.second;
        window_push_chars(&parts, 64, words->at[0]);
        PUSH(&parts, {64, '\n'});
        window_push_chars(&parts, 64, words->at[1]);
        PUSH(&parts, {65, 4});
        first = (struct u32_u32_pair){61, command.format.first};
        break;
    }
    case HOST_COMMAND_TEXT_RANGE: {
        struct text_range *range = command.text_range.second;
        uint32_t node = command.text_range.first;
        uint32_t words[7] = {node,
                             range->generation,
                             (uint32_t)range->revision,
                             (uint32_t)(range->revision >> 32),
                             range->offsets.at[0],
                             range->offsets.at[1],
                             range->mode};
        uint32_t ticket = text_range_ticket(range);
        if (ticket) {
            for (uint32_t i = 0; i < 7; i++)
                PUSH(&parts, {67 + i, words[i]});
            first = (struct u32_u32_pair){102, ticket};
        } else {
            first = window_wire_fixed(&rest, 67, node, words + 1, 6);
        }
        break;
    }
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
    case HOST_COMMAND_COMMIT_RANGE: {
        struct range_commit *commit = command.commit_range;
        struct slice replacement = commit->replacement.some ? commit->replacement.value : (struct slice){};
        window_push_chars(&parts, 97, replacement);
        PUSH(&parts, {98, commit->replacement.some});
        uint32_t words[6] = {commit->text.at[1],       commit->text.at[2],
                             commit->offsets.at[0],    commit->offsets.at[1],
                             (uint32_t)commit->ticket, (uint32_t)(commit->ticket >> 32)};
        first = window_wire_fixed(&rest, 90, commit->text.at[0], words, 6);
        break;
    }
#endif
    case HOST_COMMAND_REMOVE_ALL_RANGES:
        first = (struct u32_u32_pair){66, 0};
        break;
    case HOST_COMMAND_BLUR:
        first = (struct u32_u32_pair){3, 0};
        break;
#if EXACT_MODAL_BLUR || !EXACT_CORE_PRODUCT
    case HOST_COMMAND_BLUR_BEFORE_MODAL:
        first = (struct u32_u32_pair){3, command.blur_before_modal};
        break;
#endif
    case HOST_COMMAND_FOCUS_WINDOW:
        // Kind 4 releases a context menu request on the worker.
        first = (struct u32_u32_pair){5, 0};
        break;
    case HOST_COMMAND_HIDE_WINDOW:
        first = (struct u32_u32_pair){6, 0};
        break;
    case HOST_COMMAND_CLOSE_WINDOW:
        first = (struct u32_u32_pair){99, 0};
        break;
    case HOST_COMMAND_SET_WINDOW_OPACITY:
        first = (struct u32_u32_pair){7, command.set_window_opacity};
        break;
    case HOST_COMMAND_SET_PAGE_ZOOM: {
        uint32_t high = (uint32_t)(command.set_page_zoom >> 32);
        first = window_wire_fixed(&rest, 74, (uint32_t)command.set_page_zoom, &high, 1);
        break;
    }
    case HOST_COMMAND_FULLSCREEN:
        first = (struct u32_u32_pair){8, command.fullscreen};
        break;
    case HOST_COMMAND_REVEAL_INSETS: {
        struct i32_x4 values = command.reveal_insets.second;
        uint32_t words[4] = {(uint32_t)values.at[0], (uint32_t)values.at[1], (uint32_t)values.at[2],
                             (uint32_t)values.at[3]};
        first = window_wire_fixed(&rest, 48, command.reveal_insets.first, words, 4);
        break;
    }
    // Kind 9 releases a worker shortcut. Keep the full node id in the second word.
    case HOST_COMMAND_REVEAL: {
        struct reveal_position position = command.reveal.second;
        // Invert the exponent so every finite signed offset clears the small tags.
        uint32_t kind =
            position.kind == REVEAL_POSITION_ALIGN
                ? window_kind_at((struct u32_range){16, 47}, position.align.block + 4 * position.align.inline_
                                                                 + 16 * position.align.smooth)
                : position.offset ^ float_bits(INFINITY);
        first = (struct u32_u32_pair){kind, command.reveal.first};
        break;
    }
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    case HOST_COMMAND_REVEAL_TICKET:
        first =
            (struct u32_u32_pair){window_kind_at((struct u32_range){100, 101}, command.reveal_ticket.second),
                                  command.reveal_ticket.first};
        break;
#endif
    case HOST_COMMAND_SHARE:
        // A refused request still occupies its place in the ordered drain.
        if (command.share)
            first = share_encode(*command.share, &parts);
        else
            first = (struct u32_u32_pair){15, 0};
        break;
    case HOST_COMMAND_SCROLL_BY:
        first = window_wire_fixed(&rest, 54, command.scroll_by.first, command.scroll_by.second.at, 2);
        break;
#if !EXACT_CORE_PRODUCT || EXACT_AUDIO_REPORTS
    case HOST_COMMAND_SEEK_MEDIA: {
        uint64_t bits = command.seek_media.second;
        uint32_t words[2] = {(uint32_t)bits, (uint32_t)(bits >> 32)};
        first = window_wire_fixed(&rest, 80, command.seek_media.first, words, 2);
        break;
    }
#endif
#if !EXACT_CORE_PRODUCT || EXACT_VIDEO_PICTURE
    case HOST_COMMAND_FLOAT_VIDEO:
        first = command.float_video.some ? (struct u32_u32_pair){84, command.float_video.value}
                                         : (struct u32_u32_pair){85, 0};
        break;
#endif
    case HOST_COMMAND_OPEN_URL:
        // Start, one word per scalar, then the word that opens it.
        window_push_chars(&parts, 58, command.open_url);
        PUSH(&parts, {59, 0});
        first = (struct u32_u32_pair){57, 0};
        break;
#if EXACT_MAC_TEXT_EXPORT
    case HOST_COMMAND_TEXT_EXPORT:
        window_push_chars(&parts, 77, command.text_export.second->first);
        window_text_words(&parts, (struct u32_range){78, 79}, command.text_export.second->second);
        first = (struct u32_u32_pair){76, command.text_export.first};
        break;
#endif
#if EXACT_MOTION_RESULTS
    case HOST_COMMAND_AWAIT_MOTION:
        UNREACHABLE("no Apple host admits `then=` of `motion`");
#endif
#if EXACT_FIELD_COMMANDS || EXACT_MOTION_TRANSACTION                                                         \
    || (EXACT_NATIVE && EXACT_ANDROID_FRAMES && !EXACT_DOCUMENT_COMMANDS)                                    \
    || (EXACT_CORE_PRODUCT && EXACT_MEDIA_SEEK && !EXACT_AUDIO_REPORTS)
    default:
        // The Rust match has no arm for the kinds that some other builds add (frames, field blur, transitions).
        UNREACHABLE("the Apple host has no arm for this host command");
#endif
    }
    struct u32_u32_pair_list wire = {};
    PUSH(&wire, first);
    for (uint32_t i = 0; i < rest.count; i++)
        PUSH(&wire, {first.first + 1 + i, rest.at[i]});
    EXTEND(&wire, parts);
    return wire;
}

#if EXACT_CORE_PRODUCT
static void window_wake(void *context) {
    wake_box_call(context);
}

// The registration, including any notification in flight, owns the wake context (LLP 1212.003 D1).
static void *window_create_core(struct launch_app_handle *app, uint64_t id, bool primary, bool rooted,
                                struct api_viewport viewport, struct api_platform *plain,
                                struct styled_platform *styled, const uint8_t *initial_url,
                                size_t initial_url_len, struct wake_box wake) {
    struct slice_option initial = {};
    struct slice error = {};
    struct session_state_core_engine_core_engine session = {};
    struct core_engine_core_engine engine = {};
    struct wake_box *owner = BOX(wake);
    if (!window_initial_location(initial_url, initial_url_len, &initial, &error))
        goto failed;
    if (!app) {
        error = TEXT("missing ExactApp handle");
        goto failed;
    }
    if (!plain && !styled) {
        error = TEXT("missing text measurer; supply the platform callback");
        goto failed;
    }
    if (initial.some)
        initial.value = slice_copy(initial.value);
    bool launched = styled ? launch_styled_window(*app, id, primary, rooted, viewport, styled, window_wake,
                                                  owner, &engine, &error)
                           : launch_window(app, id, primary, rooted, viewport, session_plain_platform(plain),
                                           window_wake, owner, &engine, &error);
    if (!launched)
        goto failed;
    owns(owner, wake.drop_fn, (void *)wake.ctx);
    if (!session_state_core_engine_core_engine_prepare_with_url(engine, initial, &session, &error)) {
        collect_soon();
        return hold(BOX(session_state_core_engine_core_engine_failed(error)));
    }
    return hold(BOX(session));

failed:
    wake_box_drop(owner);
    return hold(BOX(session_state_core_engine_core_engine_failed(error)));
}
#endif

// # Safety
// The app handle is live and ownership of links transfers once.
// A non-null initial URL is readable for its length. The wake callbacks
// accept the context until the last wake owner calls the drop callback.
void *exact_session_create_in_app(void *app_raw, uint64_t id, bool primary, bool rooted, float width,
                                  float height, float font,
                                  void (*measure)(const uint8_t *, size_t, float, float,
                                                  struct scene_metrics *),
                                  void *links, const uint8_t *initial_url, size_t initial_url_len,
                                  void *wake_ctx, void (*wake_fn)(void *), void (*wake_drop)(void *)) {
    HOST_CALL;
#if EXACT_CORE_PRODUCT
    (void)links;
    struct api_viewport viewport = viewport_host_viewport(width, height, font);
    struct wake_box wake = wake_box_new(wake_ctx, wake_fn, wake_drop);
    struct api_platform *plain = nullptr;
    if (measure)
        plain = BOX(platform_measure_as_api_platform(BOX((struct platform_measure){measure})));
    return window_create_core(app_raw, id, primary, rooted, viewport, plain, nullptr, initial_url,
                              initial_url_len, wake);
#else
    struct window_plain_boot boot = {id, viewport_host_viewport(width, height, font), measure};
    (void)primary;
    (void)rooted;
    return window_create_non_core_in_app(app_raw, links, initial_url, initial_url_len, wake_ctx, wake_fn,
                                         wake_drop, window_boot_plain, &boot);
#endif
}

void *exact_session_create_styled_in_app(void *app_raw, uint64_t id, bool primary, bool rooted, float width,
                                         float height, float font,
                                         void (*measure)(const struct measure_run *, size_t,
                                                         const struct measure_paragraph *, const uint8_t *,
                                                         size_t, float, struct scene_metrics *),
                                         void *links, const uint8_t *initial_url, size_t initial_url_len,
                                         void *wake_ctx, void (*wake_fn)(void *), void (*wake_drop)(void *)) {
    HOST_CALL;
#if EXACT_CORE_PRODUCT
    (void)links;
    struct api_viewport viewport = viewport_host_viewport(width, height, font);
    struct wake_box wake = wake_box_new(wake_ctx, wake_fn, wake_drop);
    struct styled_platform *styled = nullptr;
    if (measure)
        styled =
            BOX(platform_styled_measure_as_styled_platform(BOX((struct platform_styled_measure){measure})));
    return window_create_core(app_raw, id, primary, rooted, viewport, nullptr, styled, initial_url,
                              initial_url_len, wake);
#else
    struct window_styled_boot boot = {id, viewport_host_viewport(width, height, font), measure};
    (void)primary;
    (void)rooted;
    return window_create_non_core_in_app(app_raw, links, initial_url, initial_url_len, wake_ctx, wake_fn,
                                         wake_drop, window_boot_styled, &boot);
#endif
}

static enum verdict window_report_attach_inspector(void *context, struct core_engine_core_engine *engine) {
    struct window_visit_owner *request = context;
    return core_engine_core_engine_attach_inspector(engine, request->visit, request->owner, request->flag);
}

// window.rs:786-787
int32_t exact_session_attach_inspector(void *raw, uint64_t visit, struct content_owner_id owner,
                                       bool attached) {
    HOST_CALL;
    if (EXACT_APPLE_CANVAS)
        return -1;
    struct window_visit_owner request = {visit, owner, attached};
    return session_state_core_engine_core_engine_report_layout(raw, window_report_attach_inspector, &request);
}

// window.rs:962-972
const uint8_t *exact_session_export_nav(void *raw, size_t *len) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *s = raw;
    struct loaded_loaded_core_engine_core_engine_callback *loaded;
    struct slice error = {};
    struct u8_list_option exported = {};
    if (session_state_core_engine_core_engine_engine(s, &loaded, &error))
        exported = core_engine_core_engine_export_nav_snapshot(&loaded->engine);
    return window_write_export_nav_out(s, exported, len);
}

// window.rs:974-991
bool exact_session_restore_nav(void *raw, const uint8_t *bytes, size_t len) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *s = raw;
    if (!bytes || len == 0 || len > UINT32_MAX)
        return false;
    struct loaded_loaded_core_engine_core_engine_callback *loaded;
    struct slice error = {};
    struct u8_list snapshot = {(uint8_t *)bytes, (uint32_t)len, (uint32_t)len};
    if (session_state_core_engine_core_engine_engine(s, &loaded, &error)
        && core_engine_core_engine_restore_nav_snapshot(&loaded->engine, snapshot, &error))
        return session_state_core_engine_core_engine_record(s, (struct unit_slice_result){.ok = true});
    return session_state_core_engine_core_engine_record(
        s, (struct unit_slice_result){.ok = false, .error = error});
}

static enum verdict window_report_modal_bounds(void *context, struct core_engine_core_engine *engine) {
    struct window_modal_bounds *request = context;
    return core_engine_core_engine_set_modal_container_bounds(engine, request->modal_group, request->width,
                                                              request->height);
}

// window.rs:782-783
int32_t exact_session_set_modal_bounds(void *raw, uint32_t modal_group, float width, float height) {
    HOST_CALL;
    if (EXACT_APPLE_CANVAS)
        return 0;
    struct window_modal_bounds request = {modal_group, width, height};
    return session_state_core_engine_core_engine_report_layout(raw, window_report_modal_bounds, &request);
}

static enum verdict window_report_search_selection(void *context, struct core_engine_core_engine *engine) {
    struct window_visit_owner *request = context;
    return core_engine_core_engine_set_search_selection(engine, request->visit, request->owner,
                                                        request->flag);
}

// window.rs:784-785
int32_t exact_session_set_search_selection(void *raw, uint64_t visit, struct content_owner_id field,
                                           bool active) {
    HOST_CALL;
    if (EXACT_APPLE_CANVAS)
        return -1;
    struct window_visit_owner request = {visit, field, active};
    return session_state_core_engine_core_engine_report_layout(raw, window_report_search_selection, &request);
}

static enum verdict window_report_sheet_interaction(void *context, struct core_engine_core_engine *engine) {
    struct window_visit_owner *request = context;
    return core_engine_core_engine_set_sheet_interaction(engine, request->visit, request->owner,
                                                         request->flag);
}

// window.rs:788-789
int32_t exact_session_set_sheet_interaction(void *raw, uint64_t visit, struct content_owner_id owner,
                                            bool live) {
    HOST_CALL;
    if (EXACT_APPLE_CANVAS)
        return -1;
    struct window_visit_owner request = {visit, owner, live};
    return session_state_core_engine_core_engine_report_layout(raw, window_report_sheet_interaction,
                                                               &request);
}

static enum verdict window_report_split_width(void *context, struct core_engine_core_engine *engine) {
    struct window_split_width *request = context;
    return core_engine_core_engine_set_split_width(engine, request->route, request->width);
}

// window.rs:780-781
int32_t exact_session_set_split_width(void *raw, uint32_t route, uint32_t width) {
    HOST_CALL;
    if (EXACT_APPLE_CANVAS)
        return -1;
    struct window_split_width request = {route, width};
    return session_state_core_engine_core_engine_report_layout(raw, window_report_split_width, &request);
}

// window.rs:932-960
uint32_t exact_session_take_window_intent(void *raw, const uint8_t **url_out, size_t *url_len_out,
                                          const uint8_t **target_out, size_t *target_len_out, bool *flag_out,
                                          uint64_t *epoch_out) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *s = raw;
    struct loaded_loaded_core_engine_core_engine_callback *loaded;
    struct slice error = {};
    struct window_intent_option intent = {};
    if (session_state_core_engine_core_engine_engine(s, &loaded, &error))
        intent = core_engine_core_engine_pop_window_intent(&loaded->engine);
    return window_write_window_intent_out(session_state_core_engine_core_engine_window_io(s), intent, url_out,
                                          url_len_out, target_out, target_len_out, flag_out, epoch_out);
}

// window.rs:918-930
const uint8_t *exact_session_target_id(void *raw, size_t *len) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *s = raw;
    struct loaded_loaded_core_engine_core_engine_callback *loaded;
    struct slice error = {};
    struct slice_option target = {};
    if (session_state_core_engine_core_engine_engine(s, &loaded, &error))
        target = core_engine_core_engine_target_content_identifier(&loaded->engine);
    return window_write_target_id_out(s, target, len);
}

static enum verdict window_report_controller_native(void *context, struct core_engine_core_engine *engine) {
    struct window_controller_native *request = context;
    return core_engine_core_engine_update_controller_native(engine, request->owner, request->report,
                                                            request->keyboard, request->margins,
                                                            request->regions, request->chain);
}

// window/controller.rs:2-85
int32_t exact_session_update_controller_native(void *raw, struct content_owner_id owner,
                                               const struct owner_sample *sample,
                                               struct viewport_controller_margins margins,
                                               const float *keyboard, const struct layout_regions *regions,
                                               const struct native_band *chain, size_t count,
                                               const struct reserved_regions *reserved) {
    HOST_CALL;
    if (EXACT_APPLE_CANVAS)
        return -1;
    if (!sample)
        return -1;
    struct native_report_option entries = viewport_native_report(chain, count, reserved);
    if (!entries.some)
        return -1;
    struct window_controller_native request = {
        owner,
        *sample,
        keyboard ? (struct f32_option){true, *keyboard} : (struct f32_option){},
        margins,
        regions ? *regions : (struct layout_regions){},
        entries.value,
    };
    return session_state_core_engine_core_engine_report_layout(raw, window_report_controller_native,
                                                               &request);
}

static enum verdict window_report_owner(void *context, struct core_engine_core_engine *engine) {
    struct window_owner *request = context;
    return core_engine_core_engine_update_owner(engine, request->owner, request->report);
}

// window/controller.rs:2-85
int32_t exact_session_update_owner(void *raw, struct content_owner_id owner,
                                   const struct owner_sample *sample) {
    HOST_CALL;
    if (EXACT_APPLE_CANVAS)
        return -1;
    struct window_owner request = {owner, sample ? (struct owner_sample_option){true, *sample}
                                                 : (struct owner_sample_option){}};
    return session_state_core_engine_core_engine_report_layout(raw, window_report_owner, &request);
}

static enum verdict window_report_owner_with_keyboard(void *context, struct core_engine_core_engine *engine) {
    struct window_owner_keyboard *request = context;
    return core_engine_core_engine_update_owner_with_keyboard(engine, request->owner, request->report,
                                                              request->keyboard);
}

// window/controller.rs:2-85
int32_t exact_session_update_owner_with_keyboard(void *raw, struct content_owner_id owner,
                                                 const struct owner_sample *sample, float keyboard) {
    HOST_CALL;
    if (EXACT_APPLE_CANVAS)
        return -1;
    struct window_owner_keyboard request = {
        owner, sample ? (struct owner_sample_option){true, *sample} : (struct owner_sample_option){},
        keyboard};
    return session_state_core_engine_core_engine_report_layout(raw, window_report_owner_with_keyboard,
                                                               &request);
}
