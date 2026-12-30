// engine/core-engine/src/host_commands.rs
#include "core-engine.h"

static struct slice_option host_commands_optional_word(struct plan_value_list args, struct slice default_);
static struct range_mode_option host_commands_range_mode(struct plan_value_list args);
static uint32_t host_commands_selection_offset(double value);

static struct host_command_slice_reveal_target_option host_commands_some(
    struct host_command_slice_reveal_target command) {
    return (struct host_command_slice_reveal_target_option){true, command};
}

#if EXACT_NATIVE && (EXACT_ANDROID_FRAMES || EXACT_DOCUMENT_COMMANDS)
static struct host_command_slice_reveal_target_option host_commands_frame(struct slice id,
                                                                          struct frame_command command) {
    return host_commands_some((struct host_command_slice_reveal_target){
        .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_FRAME, .frame = {id, command}});
}
#endif

#if EXACT_NATIVE && EXACT_ANDROID_FRAMES
// `as i32` saturates, and NaN gives 0. `history.go` also drops a fraction.
static int32_t host_commands_i32(double value) {
    if (isnan(value))
        return 0;
    if (value >= INT32_MAX)
        return INT32_MAX;
    if (value <= INT32_MIN)
        return INT32_MIN;
    return (int32_t)value;
}
#endif

// host_commands.rs:126-135
struct text_range text_range_new(struct u32_x2 offsets, enum range_mode mode) {
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    return (struct text_range){.offsets = offsets, .mode = mode, .generation = 0, .revision = 0, .ticket = 0};
#else
    return (struct text_range){.offsets = offsets, .mode = mode, .generation = 0, .revision = 0};
#endif
}

// host_commands.rs:138-143
uint32_t text_range_ticket([[maybe_unused]] const struct text_range *self) {
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    return self->ticket;
#else
    return 0;
#endif
}

// host_commands.rs:205-267
struct host_command_slice_reveal_target_option host_commands_element_command(struct slice name,
                                                                             struct plan_value_list args) {
    if (!args.count)
        return (struct host_command_slice_reveal_target_option){};
    struct slice_option id = plan_value_as_str(&args.at[0]);
    if (!id.some || !id.value.length)
        return (struct host_command_slice_reveal_target_option){};
    struct plan_value_list rest = SUBLIST(args, 1, args.count);
#if EXACT_NATIVE && EXACT_DOCUMENT_COMMANDS
    if (slice_is(name, "reload") && rest.count == 1)
        return host_commands_frame(id.value, (struct frame_command){.kind = FRAME_COMMAND_RELOAD});
    if (slice_is(name, "openFind") && !rest.count)
        return host_commands_frame(id.value, (struct frame_command){.kind = FRAME_COMMAND_FIND});
#endif
#if EXACT_NATIVE && EXACT_ANDROID_FRAMES
    if (slice_is(name, "reload") && rest.count == 1 && rest.at[0].kind == PLAN_VALUE_OPTION
        && !rest.at[0].option)
        return host_commands_frame(id.value, (struct frame_command){.kind = FRAME_COMMAND_RELOAD});
    if (slice_is(name, "navigate") && rest.count == 1) {
        struct slice_option url = plan_value_as_str(&rest.at[0]);
        if (!url.some)
            return (struct host_command_slice_reveal_target_option){};
        return host_commands_frame(
            id.value, (struct frame_command){.kind = FRAME_COMMAND_NAVIGATE, .navigate = url.value});
    }
    if (slice_is(name, "traverseHistory") && rest.count == 1 && rest.at[0].kind == PLAN_VALUE_NUMBER)
        return host_commands_frame(id.value,
                                   (struct frame_command){.kind = FRAME_COMMAND_TRAVERSE,
                                                          .traverse = host_commands_i32(rest.at[0].number)});
    if (slice_is(name, "stopLoading") && !rest.count)
        return host_commands_frame(id.value, (struct frame_command){.kind = FRAME_COMMAND_STOP});
    if (slice_is(name, "replyMessage") && rest.count == 1) {
        // The page host makes the id of a message from its `iframe` and a number.
        struct slice node = {}, message = {};
        if (!slice_split_once(id.value, TEXT("."), &node, &message))
            return (struct host_command_slice_reveal_target_option){};
        int32_t number = 0;
        if (!slice_i32(message, &number))
            return (struct host_command_slice_reveal_target_option){};
        struct slice_option text = plan_value_as_str(&rest.at[0]);
        if (!text.some)
            return (struct host_command_slice_reveal_target_option){};
        return host_commands_frame(
            node, (struct frame_command){.kind = FRAME_COMMAND_REPLY, .reply = {number, text.value}});
    }
#endif
    if (slice_is(name, "focus"))
        return host_commands_some((struct host_command_slice_reveal_target){
            .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_FOCUS, .focus = id.value});
#if EXACT_FIELD_COMMANDS
    if (slice_is(name, "blur") && !rest.count)
        return host_commands_some((struct host_command_slice_reveal_target){
            .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_BLUR_FIELD, .blur_field = id.value});
#endif
    if (slice_is(name, "selectText") && !rest.count)
        return host_commands_some((struct host_command_slice_reveal_target){
            .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_SELECT_TEXT, .select_text = id.value});
    if (slice_is(name, "setSelectionRange") && rest.count >= 2 && rest.at[0].kind == PLAN_VALUE_NUMBER
        && rest.at[1].kind == PLAN_VALUE_NUMBER && isfinite(rest.at[0].number)
        && isfinite(rest.at[1].number)) {
        struct u32_x2 offsets = {{host_commands_selection_offset(rest.at[0].number),
                                  host_commands_selection_offset(rest.at[1].number)}};
        struct range_mode_option mode = host_commands_range_mode(SUBLIST(rest, 2, rest.count));
        if (!mode.some)
            return (struct host_command_slice_reveal_target_option){};
        struct text_range *range = BOX(text_range_new(offsets, mode.value));
        return host_commands_some((struct host_command_slice_reveal_target){
            .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_TEXT_RANGE, .text_range = {id.value, range}});
    }
    if (slice_is(name, "setRangeText")) {
        struct host_commands_text_replacement *text = host_commands_replacement(rest);
        if (!text)
            return (struct host_command_slice_reveal_target_option){};
        return host_commands_some((struct host_command_slice_reveal_target){
            .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_REPLACE_TEXT, .replace_text = {id.value, text}});
    }
    if (slice_is(name, "format") && rest.count >= 1) {
        struct slice_option command = plan_value_as_str(&rest.at[0]);
        if (!command.some)
            return (struct host_command_slice_reveal_target_option){};
        struct slice_option word = host_commands_optional_word(SUBLIST(rest, 1, rest.count), TEXT(""));
        if (!word.some)
            return (struct host_command_slice_reveal_target_option){};
        struct slice_x2 pair = {{command.value, word.value}};
        return host_commands_some((struct host_command_slice_reveal_target){
            .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_FORMAT, .format = {id.value, BOX(pair)}});
    }
#if !EXACT_CORE_PRODUCT || EXACT_AUDIO_REPORTS || EXACT_MEDIA_SEEK
    if (slice_is(name, "fastSeek") && rest.count == 1 && rest.at[0].kind == PLAN_VALUE_NUMBER
        && isfinite(rest.at[0].number))
        return host_commands_some((struct host_command_slice_reveal_target){
            .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_SEEK_MEDIA,
            .seek_media = {id.value, double_bits(rest.at[0].number)}});
#endif
#if !EXACT_CORE_PRODUCT || EXACT_VIDEO_PICTURE
    if (slice_is(name, "requestPictureInPicture") && !rest.count)
        return host_commands_some((struct host_command_slice_reveal_target){
            .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_FLOAT_VIDEO, .float_video = {true, id.value}});
#endif
    if (slice_is(name, "scrollBy") && rest.count == 2 && rest.at[0].kind == PLAN_VALUE_NUMBER
        && rest.at[1].kind == PLAN_VALUE_NUMBER) {
        float dx = (float)rest.at[0].number, dy = (float)rest.at[1].number;
        if (!isfinite(dx) || !isfinite(dy))
            return (struct host_command_slice_reveal_target_option){};
        return host_commands_some((struct host_command_slice_reveal_target){
            .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_SCROLL_BY,
            .scroll_by = {id.value, {{float_bits(dx), float_bits(dy)}}}});
    }
    return (struct host_command_slice_reveal_target_option){};
}

// host_commands.rs:269-275
static struct slice_option host_commands_optional_word(struct plan_value_list args, struct slice default_) {
    if (!args.count)
        return (struct slice_option){true, default_};
    if (args.count == 1)
        return plan_value_as_str(&args.at[0]);
    return (struct slice_option){};
}

// host_commands.rs:277-279
static struct range_mode_option host_commands_range_mode(struct plan_value_list args) {
    struct slice_option word = host_commands_optional_word(args, TEXT("none"));
    if (!word.some)
        return (struct range_mode_option){};
    return range_mode_parse(word.value);
}

// host_commands.rs:282-287
static uint32_t host_commands_selection_offset(double value) {
    if (EXACT_HOST_APPKIT) {
        // Web IDL converts an unsigned long before HTML checks range order.
        double r = fmod(trunc(value), 4294967296.0);
        if (isnan(r))
            return 0;
        if (r < 0)
            r += 4294967296.0;
        return (uint32_t)r;
    }
    // `as u32` saturates: NaN and negative values give 0.
    if (!(value > 0))
        return 0;
    if (value >= 4294967296.0)
        return UINT32_MAX;
    return (uint32_t)value;
}

// host_commands.rs:289-316
struct host_commands_text_replacement *host_commands_replacement(struct plan_value_list args) {
    if (!args.count)
        return nullptr;
    struct plan_value_list rest = SUBLIST(args, 1, args.count);
    struct u32_x2_option range = {};
    struct slice_option mode = {true, TEXT("preserve")};
    if (rest.count >= 2 && rest.at[0].kind == PLAN_VALUE_NUMBER && rest.at[1].kind == PLAN_VALUE_NUMBER) {
        double start = rest.at[0].number, end = rest.at[1].number;
        if (!isfinite(start) || !isfinite(end) || start < 0.0 || start > end)
            return nullptr;
        range = (struct u32_x2_option){
            true, {{host_commands_selection_offset(start), host_commands_selection_offset(end)}}};
        if (range.value.at[0] > range.value.at[1])
            return nullptr;
        mode = host_commands_optional_word(SUBLIST(rest, 2, rest.count), TEXT("preserve"));
        if (!mode.some)
            return nullptr;
    } else if (rest.count) {
        return nullptr;
    }
    enum replacement_selection selection;
    if (slice_is(mode.value, "preserve"))
        selection = REPLACEMENT_SELECTION_PRESERVE;
    else if (slice_is(mode.value, "select"))
        selection = REPLACEMENT_SELECTION_SELECT;
    else if (slice_is(mode.value, "start"))
        selection = REPLACEMENT_SELECTION_START;
    else if (slice_is(mode.value, "end"))
        selection = REPLACEMENT_SELECTION_END;
    else
        return nullptr;
    struct slice_option text = plan_value_as_str(&args.at[0]);
    if (!text.some)
        return nullptr;
    struct host_commands_text_replacement replacement = {text.value, range, selection};
    return BOX(replacement);
}

// host_commands.rs:318-329
uint64_t host_commands_page_zoom(double value) {
    // Preserve an invalid dynamic argument for the issuing window to refuse.
    if (!isfinite(value) || value <= 0.0)
        return double_bits(NAN);
    // An accumulated step around Actual Size must not create fractional overflow (LLP 1021).
    static const double STEPS[] = {0.5, 0.75, 0.85, 1., 1.15, 1.25, 1.5, 1.75, 2., 2.5, 3.};
    for (size_t i = 0; i < sizeof STEPS / sizeof STEPS[0]; i++)
        if (fabs(value - STEPS[i]) <= 1e-9)
            return double_bits(STEPS[i]);
    return double_bits(value < 0.25 ? 0.25 : value > 5.0 ? 5.0 : value);
}

#if EXACT_NATIVE
// host_commands.rs:487-491
void core_engine_core_engine_collect_before_cancel(struct core_engine_core_engine *self,
                                                   enum event_kind event) {
    if (ANDROID_URL_BRIDGE && event == EVENT_KIND_CANCEL)
        core_engine_core_engine_collect_host_commands(self, (struct slot_id_option){});
}
#endif

// The commands that a drain keeps, from the platform, the program's flags and the authored page.
struct collect_drain {
    bool authored;
    bool appkit;
    bool apple;
    bool reveal_targets;
    bool hostless_lists;
};

static bool collect_drains(void *context, struct slice name, size_t n) {
    const struct collect_drain *d = context;
#if EXACT_MODAL_BLUR || !EXACT_CORE_PRODUCT
    if (slice_equal(name, BLUR_BEFORE_MODAL))
        return true;
#endif
#if EXACT_NATIVE && EXACT_ANDROID_FRAMES
    if (queries_frame_command(name, n))
        return true;
#endif
#if EXACT_NATIVE && EXACT_DOCUMENT_COMMANDS
    if (queries_document_command(name, n))
        return !d->authored;
#endif
    if (slice_is(name, "setScheme") || slice_is(name, "blur"))
        return true;
    // The test viewport handles field focus but cannot present a window or a selection.
    if (slice_is(name, "focus"))
        return n != 0 || !d->authored;
    if (slice_is(name, "share"))
        return NATIVE_SHARE;
#if EXACT_MAC_TEXT_EXPORT
    if (slice_is(name, "saveFile"))
        return n == 4;
#endif
    if (slice_is(name, "selectText") || slice_is(name, "setRangeText") || slice_is(name, "format"))
        return d->apple && !d->authored;
    if (slice_is(name, "setSelectionRange"))
        return !d->authored && (d->appkit || (d->apple && n == 3));
    if (slice_is(name, "scrollBy"))
        return d->apple && CORE_ENGINE_CORE_ENGINE_HOST_REVEALS && n == 3;
#if !EXACT_CORE_PRODUCT || EXACT_AUDIO_REPORTS || EXACT_MEDIA_SEEK
    if (slice_is(name, "fastSeek"))
        return (d->apple || EXACT_MEDIA_SEEK) && !d->authored && n == 2;
#endif
#if !EXACT_CORE_PRODUCT || EXACT_VIDEO_PICTURE
    if (slice_is(name, "requestPictureInPicture") || slice_is(name, "exitPictureInPicture"))
        return (d->apple || EXACT_VIDEO_PICTURE) && !d->authored
               && n == (slice_starts(name, TEXT("r")) ? 1 : 0);
#endif
    if (slice_is(name, "scrollIntoView"))
        return d->reveal_targets && !(d->hostless_lists && n == 7);
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    if (slice_starts(name, REVEAL_THEN))
        return d->reveal_targets;
    if (slice_starts(name, SELECTION_THEN))
        return d->apple && !d->authored;
#endif
    if (slice_is(name, "openURL"))
        return n == 1 && (d->apple || ANDROID_URL_BRIDGE || CORE_ENGINE_WEB_LINKS);
    if (slice_is(name, "removeAllRanges"))
        return d->appkit;
#if EXACT_MOTION_TRANSACTION
    if (slice_is(name, "motion"))
        return n == 1;
#endif
#if EXACT_MOTION_RESULTS
    if (slice_starts(name, MOTION_THEN))
        return true;
#endif
    if (slice_is(name, "close"))
        return n == 0 && d->appkit;
    // Keep its place among the commands that show the window.
    if (slice_is(name, "hideWindow") && CORE_ENGINE_KEPT_WINDOW)
        return true;
    if (slice_is(name, "requestFullscreen"))
        return n == 0 && (d->appkit || CORE_ENGINE_FULL_SCREEN);
    if (slice_is(name, "exitFullscreen") && CORE_ENGINE_FULL_SCREEN)
        return true;
    return d->appkit && core_plan_appkit_command(name);
}

// A number of a host command's argument as `as u32`: it saturates, and NaN gives 0.
static uint32_t collect_u32(double n) {
    if (n >= UINT32_MAX)
        return UINT32_MAX;
    return n > 0 ? (uint32_t)n : 0;
}

// host_commands.rs:355-378. A refused request is null and still takes its place in the drain.
struct share_request_slice *host_commands_share(struct plan_value_list args, struct u32_option origin) {
    if (args.count < 4)
        return nullptr;
    struct slice_list pictures = {};
    const struct plan_value *files = &args.at[3];
    if (files->kind == PLAN_VALUE_OPTION && !files->option) {
        // No pictures.
    } else if (files->kind == PLAN_VALUE_LIST && files->list.count) {
        EACH (entry, files->list) {
            // Only scene references are available without a file grant.
            struct slice_option name = plan_value_as_str(entry);
            struct slice picture = {};
            if (!name.some || !slice_strip_prefix(name.value, TEXT("#"), &picture) || !picture.length)
                return nullptr;
            PUSH(&pictures, picture);
        }
    } else {
        return nullptr;
    }
    struct slice_option title = plan_value_as_str(&args.at[0]);
    struct slice_option text = plan_value_as_str(&args.at[1]);
    struct slice_option url = plan_value_as_str(&args.at[2]);
#if !EXACT_CORE_PRODUCT || EXACT_SHARE_HTML
    struct slice_option html = args.count > 4 ? plan_value_as_str(&args.at[4]) : (struct slice_option){};
#endif
    return BOX((struct share_request_slice){
        .origin = origin,
        .title = title.some ? title.value : (struct slice){},
        .text = text.some ? text.value : (struct slice){},
        .url = url,
        .pictures = pictures,
#if !EXACT_CORE_PRODUCT || EXACT_SHARE_HTML
        .html = html.some ? html.value : (struct slice){},
#endif
    });
}

// host_commands.rs:494-689
void core_engine_core_engine_collect_host_commands(struct core_engine_core_engine *self,
                                                   struct slot_id_option origin) {
    if ((UINT32_MAX & LINKS_HOST_COMMANDS) == 0)
        return;
    bool authored = core_engine_core_engine_authored_test(self);
    // The authored viewport settles element and keyed list reveals itself.
    struct collect_drain drain = {.authored = authored,
                                  .reveal_targets = CORE_ENGINE_CORE_ENGINE_HOST_REVEALS && !authored};
    if (!self->session.some)
        return;
    struct state_session *session = &self->session.value;
    drain.appkit = EXACT_HOST_APPKIT;
    drain.apple = drain.appkit || core_plan_links_uikit_scene(*boot_admitted_links(&self->admitted));
    drain.hostless_lists = drain.reveal_targets && state_session_hostless_lists(session);
    struct slice_plan_value_list_pair_list drained =
        state_session_drain_command_overloads(session, collect_drains, &drain);
#if EXACT_NATIVE
    uint64_t session_id = producer_session(&self->view.scene);
#else
    uint64_t session_id = self->view.scene.session;
#endif
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    // Whether the command before this one is a reveal that the host will carry out.
    bool reveals = false;
    // Whether it is a selection.
    bool selects = false;
#endif
    EACH (pair, drained) {
        struct slice name = pair->first;
        struct plan_value_list args = pair->second;
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
        bool revealed = reveals;
        bool selected = selects;
        reveals = false;
        selects = false;
        struct u32_option ticket = reveal_results_ticket(name, args);
        if (ticket.some) {
            // The host learns the ticket before the scroll begins.
            struct host_command_slice_reveal_target_list *pending = &self->window.pending_host_commands;
            uint32_t at = pending->count - (revealed ? 1 : 0);
            if (at < pending->count && pending->at[at].kind == HOST_COMMAND_SLICE_REVEAL_TARGET_REVEAL
                && pending->at[at].reveal.first.kind == REVEAL_TARGET_ROW) {
                state_session_aim_reveal(session, ticket.value,
                                         (struct slot_id_option){true, pending->at[at].reveal.first.row});
            }
            enum ticket_target target = revealed ? TICKET_TARGET_SHOWN : TICKET_TARGET_MISSING;
            INSERT(pending, at,
                   ((struct host_command_slice_reveal_target){
                       .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_REVEAL_TICKET,
                       .reveal_ticket = {ticket.value, target}}));
            continue;
        }
        struct u32_option selection = reveal_results_selection_ticket(name, args);
        if (selection.some) {
            struct host_command_slice_reveal_target_list *pending = &self->window.pending_host_commands;
            // The arguments named no range. The host answers for a field that is not there.
            if (!selected) {
                struct host_command_slice_reveal_target none = {
                    .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_TEXT_RANGE,
                    .text_range = {{}, BOX(text_range_new((struct u32_x2){}, RANGE_MODE_NONE))}};
                PUSH(pending, none);
            }
            struct host_command_slice_reveal_target *last = LAST(*pending);
            if (last && last->kind == HOST_COMMAND_SLICE_REVEAL_TARGET_TEXT_RANGE)
                last->text_range.second->ticket = selection.value;
            continue;
        }
#endif
        struct host_command_slice_reveal_target command = {};
        if (slice_is(name, "openURL") && args.count == 1) {
            struct slice_option url = plan_value_as_str(&args.at[0]);
            if (!url.some)
                continue;
            command = (struct host_command_slice_reveal_target){
                .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_OPEN_URL, .open_url = url.value};
        }
#if EXACT_NATIVE && EXACT_DOCUMENT_COMMANDS
        else if (slice_is(name, "postMessage") && args.count == 3) {
            struct slice_option text = plan_value_as_str(&args.at[0]);
            struct slice_option id = plan_value_as_str(&args.at[1]);
            if (!text.some || !id.some)
                continue;
            command = (struct host_command_slice_reveal_target){
                .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_FRAME,
                .frame = {id.value, {.kind = FRAME_COMMAND_POST, .post = text.value}}};
        }
#endif
        else if (slice_is(name, "setScheme") && args.count >= 1) {
            struct slice_option raw = plan_value_as_str(&args.at[0]);
            if (!raw.some)
                continue;
            struct slice scheme_name = slice_ascii_lower(slice_trim(raw.value));
            uint8_t scheme = 0;
            if (slice_is(scheme_name, "light"))
                scheme = 1;
            else if (slice_is(scheme_name, "dark"))
                scheme = 2;
            else if (slice_in(scheme_name, "system", "auto", ""))
                scheme = 0;
            else
                continue;
            if (self->window.app)
                exact_app_set_app_scheme(self->window.app, session_id, scheme);
            else
                self->window.local_app_scheme = scheme;
            command = (struct host_command_slice_reveal_target){
                .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_SET_SCHEME, .set_scheme = scheme};
        } else if (slice_is(name, "focus") && args.count == 0
                   && (EXACT_HOST_APPKIT || CORE_ENGINE_KEPT_WINDOW)) {
            command = (struct host_command_slice_reveal_target){
                .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_FOCUS_WINDOW};
        } else if (slice_is(name, "removeAllRanges") && args.count == 0) {
            command = (struct host_command_slice_reveal_target){
                .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_REMOVE_ALL_RANGES};
        }
#if EXACT_MOTION_TRANSACTION
        else if (slice_is(name, "motion") && args.count == 1) {
            command = (struct host_command_slice_reveal_target){
                .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_STILL_TRANSITIONS};
        }
#endif
#if EXACT_MOTION_RESULTS
        else if (slice_starts(name, MOTION_THEN) && args.count == 2) {
            if (args.at[0].kind != PLAN_VALUE_NUMBER)
                UNREACHABLE("the session's ticket");
            struct slice_option text = plan_value_as_str(&args.at[1]);
            command = (struct host_command_slice_reveal_target){
                .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_AWAIT_MOTION,
                .await_motion = {collect_u32(args.at[0].number), text.some ? text.value : (struct slice){}}};
        }
#endif
#if EXACT_MAC_TEXT_EXPORT
        else if (slice_is(name, "saveFile")) {
            uint32_t activation = TAKE(&self->window.export_activation);
            if (activation == 0 || !origin.some)
                continue;
            struct slice_slice_pair *request = host_commands_text_export(args);
            if (!request)
                continue;
            command = (struct host_command_slice_reveal_target){
                .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_TEXT_EXPORT, .text_export = {activation, request}};
        }
#endif
#if !EXACT_CORE_PRODUCT || EXACT_VIDEO_PICTURE
        else if (slice_is(name, "exitPictureInPicture") && args.count == 0) {
            command = (struct host_command_slice_reveal_target){
                .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_FLOAT_VIDEO, .float_video = {}};
        }
#endif
#if EXACT_MODAL_BLUR || !EXACT_CORE_PRODUCT
        else if (slice_equal(name, BLUR_BEFORE_MODAL) && args.count == 1) {
            struct slice_option text = plan_value_as_str(&args.at[0]);
            if (!text.some)
                UNREACHABLE("validated modal target");
            command = (struct host_command_slice_reveal_target){
                .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_BLUR_BEFORE_MODAL, .blur_before_modal = text.value};
        }
#endif
        else if (slice_is(name, "blur") && (!args.count || !EXACT_FIELD_COMMANDS)) {
            command =
                (struct host_command_slice_reveal_target){.kind = HOST_COMMAND_SLICE_REVEAL_TARGET_BLUR};
        } else if (slice_is(name, "hideWindow") && args.count == 0) {
            command = (struct host_command_slice_reveal_target){
                .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_HIDE_WINDOW};
        } else if (slice_is(name, "close") && args.count == 0) {
            command = (struct host_command_slice_reveal_target){
                .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_CLOSE_WINDOW};
        } else if (slice_is(name, "requestFullscreen") && args.count == 0) {
            command = (struct host_command_slice_reveal_target){
                .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_FULLSCREEN, .fullscreen = true};
        } else if (slice_is(name, "exitFullscreen") && args.count == 0) {
            command = (struct host_command_slice_reveal_target){
                .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_FULLSCREEN, .fullscreen = false};
        } else if (slice_equal(name, PAGE_ZOOM_COMMAND) && args.count == 1
                   && args.at[0].kind == PLAN_VALUE_NUMBER) {
            command = (struct host_command_slice_reveal_target){
                .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_SET_PAGE_ZOOM,
                .set_page_zoom = host_commands_page_zoom(args.at[0].number)};
        } else if (slice_is(name, "setWindowOpacity") && args.count == 1
                   && args.at[0].kind == PLAN_VALUE_NUMBER) {
            // Refuse before rounding a value just outside the range back into it.
            double value = args.at[0].number;
            float opacity = (value >= 0.0 && value <= 1.0) ? (float)value : NAN;
            command = (struct host_command_slice_reveal_target){
                .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_SET_WINDOW_OPACITY,
                .set_window_opacity = float_bits(opacity)};
        } else if (NATIVE_SHARE && slice_is(name, "share")) {
            struct u32_option node = {};
            if (origin.some) {
                node = node_numbers_held(&self->view.numbers, origin.value);
                if (!node.some) {
                    struct reader_projection reader = state_session_reader(session);
                    node = reader_projection_number(&reader, origin.value);
                }
            }
            command = (struct host_command_slice_reveal_target){
                .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_SHARE, .share = host_commands_share(args, node)};
        } else {
            if (CORE_ENGINE_CORE_ENGINE_HOST_REVEALS && slice_is(name, "scrollIntoView")) {
                // Revealing a row can move its window without a scene edit.
                publication_state_forget_frames(&self->view);
                struct host_command_slice_reveal_target_option reveal = host_commands_reveal(session, args);
                if (!reveal.some)
                    continue;
                command = reveal.value;
            } else {
                struct host_command_slice_reveal_target_option element =
                    host_commands_element_command(name, args);
                if (!element.some)
                    continue;
                command = element.value;
            }
        }
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
        reveals = command.kind == HOST_COMMAND_SLICE_REVEAL_TARGET_REVEAL;
        selects = command.kind == HOST_COMMAND_SLICE_REVEAL_TARGET_TEXT_RANGE;
#endif
        PUSH(&self->window.pending_host_commands, command);
    }
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
    core_engine_core_engine_collect_range_commits(self);
#endif
}
