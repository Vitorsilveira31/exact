// contract/cli/src/module_targets/refusals.rs
#include "../driver.h"

static const struct slice REFUSALS_IOS_1[] = {TEXT("ios")};
const struct slice_list_slice_pair REFUSALS_IOS = {{(void *)REFUSALS_IOS_1, 1, 0}, TEXT("an iOS")};
static const struct slice APPLE_1[] = {TEXT("ios"), TEXT("macos")};
static const struct slice APPLE_AND_WEB_1[] = {TEXT("ios"), TEXT("macos"), TEXT("web")};
static const struct slice APPLE_AND_ANDROID_1[] = {TEXT("ios"), TEXT("macos"), TEXT("android")};

static struct compile_error_option lower_some(struct slice id, struct slice message,
                                              struct syntax_span span) {
    return (struct compile_error_option){
        true, compile_error_from_lower_error((struct lower_error){id, message, span})};
}

static struct compile_error_option name_some(struct slice id, struct slice message, struct syntax_span span) {
    return (struct compile_error_option){true, helpers_name_error(id, message, span)};
}

static struct syntax_span_option apple_site_button_role(const struct sites *sites) {
    return sites->button_role;
}

static struct syntax_span_option apple_site_button_spinner(const struct sites *sites) {
    return sites->button_spinner;
}

static struct syntax_span_option apple_site_default_focus(const struct sites *sites) {
    return sites->default_focus;
}

static struct syntax_span_option apple_site_input_labels(const struct sites *sites) {
    return sites->input_labels;
}

static struct syntax_span_option apple_site_button_value(const struct sites *sites) {
    return sites->button_value;
}

static struct syntax_span_option apple_site_neutral_value(const struct sites *sites) {
    return sites->neutral_value;
}

static struct syntax_span_option apple_site_stepper(const struct sites *sites) {
    return sites->stepper;
}

static struct syntax_span_option apple_site_activation_point(const struct sites *sites) {
    return sites->activation_point;
}

static struct syntax_span_option apple_site_severity(const struct sites *sites) {
    return sites->severity;
}

static struct syntax_span_option apple_site_alert_icon(const struct sites *sites) {
    return sites->alert_icon;
}

static struct syntax_span_option apple_site_speak_as(const struct sites *sites) {
    return sites->speak_as;
}

static struct syntax_span_option apple_site_app_region(const struct sites *sites) {
    return sites->app_region;
}

static struct syntax_span_option apple_site_access_details(const struct sites *sites) {
    return sites->access_details;
}

// refusals.rs:22-101
static const struct apple_only APPLE_ONLY_1[] = {
    {
        .hosts = {{(void *)APPLE_1, 2, 0}, TEXT("an iOS or macOS")},
        .used = core_plan_button_role,
        .site = apple_site_button_role,
        .message = TEXT("has no system toolbar buttons. Name the words to show there, such as "
                        "`-exact-fallback-title=\"Done\"`"),
    },
    {
        .hosts = {{(void *)APPLE_1, 2, 0}, TEXT("an iOS or macOS")},
        .used = core_plan_button_spinner,
        .site = apple_site_button_spinner,
        .message = TEXT("cannot show a `progress` in a native button. Put it beside the button"),
    },
    {
        .hosts = {{(void *)APPLE_1, 2, 0}, TEXT("an iOS or macOS")},
        .used = core_plan_default_focus,
        .site = apple_site_default_focus,
        .message =
            TEXT("cannot suggest where a screen reader starts. Remove `-exact-accessibility-default-focus`"),
    },
    {
        .hosts = {{(void *)APPLE_1, 2, 0}, TEXT("an iOS or macOS")},
        .used = core_plan_input_labels,
        .site = apple_site_input_labels,
        .message = TEXT("takes no other spoken names for a button. Remove `-exact-input-labels` and keep one "
                        "concise `aria-label`"),
    },
    {
        .hosts = {{(void *)APPLE_AND_ANDROID_1, 3, 0}, TEXT("an iOS, macOS or Android")},
        .used = core_plan_button_value,
        .site = apple_site_button_value,
        .message = TEXT("has no value for a button. Remove `-exact-accessibility-value` and put the value "
                        "into `aria-label`"),
    },
    {
        .hosts = {{(void *)APPLE_1, 2, 0}, TEXT("an iOS or macOS")},
        .used = core_plan_slider_neutral,
        .site = apple_site_neutral_value,
        .message = TEXT("fills a slider from `min`. Remove `-exact-neutral-value`"),
    },
    {
        .hosts = {{(void *)APPLE_1, 2, 0}, TEXT("an iOS or macOS")},
        .used = sites_needs_stepper,
        .site = apple_site_stepper,
        .message = TEXT("has no native stepper. Remove `appearance=\"-exact-stepper\"` to show a slider"),
    },
    {
        .hosts = {{(void *)REFUSALS_IOS_1, 1, 0}, TEXT("an iOS")},
        .used = core_plan_activation_point,
        .site = apple_site_activation_point,
        .message = TEXT("has no touch of VoiceOver to place. Remove `-exact-accessibility-activation-point`"),
    },
    {
        .hosts = {{(void *)APPLE_1, 2, 0}, TEXT("an iOS or macOS")},
        .used = core_plan_critical_alert,
        .site = apple_site_severity,
        .message = TEXT("has no caution symbol for an alert. Remove `-exact-severity`"),
    },
    {
        .hosts = {{(void *)APPLE_AND_WEB_1, 3, 0}, TEXT("an iOS, macOS or web")},
        .used = sites_alert_icon,
        .site = apple_site_alert_icon,
        .message = TEXT("has no place for a picture in an alert. Remove the `image`"),
    },
    {
        .hosts = {{(void *)APPLE_AND_WEB_1, 3, 0}, TEXT("an iOS, macOS or web")},
        .used = core_plan_speak_as,
        .site = apple_site_speak_as,
        .message = TEXT("cannot say how a screen reader reads a text. Remove `speak-as`"),
    },
    {
        .hosts = {{(void *)APPLE_AND_WEB_1, 3, 0}, TEXT("an iOS, macOS or web")},
        .used = core_plan_app_region,
        .site = apple_site_app_region,
        .message = TEXT("moves a window by its title bar alone. Remove `app-region`"),
    },
    {
        .hosts = {{(void *)APPLE_AND_WEB_1, 3, 0}, TEXT("an iOS, macOS or web")},
        .used = core_plan_access_details,
        .site = apple_site_access_details,
        .message = TEXT("cannot offer a list as the details of an element. Remove `aria-details`, and keep "
                        "the list where a screen reader reaches it"),
    },
};
const struct apple_only_list APPLE_ONLY = {(void *)APPLE_ONLY_1, 13, 0};

// refusals.rs:104-115
struct compile_error_option apple_only_refusal(const struct apple_only *self, struct slice target,
                                               struct syntax_span span) {
    if (slice_list_has(self->hosts.first, target))
        return (struct compile_error_option){};
    return lower_some(TEXT("lower-attr-tag"),
                      format("`{}` {}, or use it in {} entry.", target, self->message, self->hosts.second),
                      span);
}

// refusals.rs:118-124
struct compile_error_option refusals_access_actions_refusal(struct slice target, struct syntax_span span) {
    if (slice_in(target, "web", "ios", "macos", "android"))
        return (struct compile_error_option){};
    return lower_some(TEXT("lower-attr-tag"),
                      format("`{}` cannot offer another button's press on an element. Remove `aria-actions`. "
                             "The buttons it names stay available on their own.",
                             target),
                      span);
}

// refusals.rs:126-133
struct compile_error_option refusals_text_language_refusal(struct slice target, struct syntax_span span) {
    if (slice_in(target, "web", "ios", "macos", "linux", "android"))
        return (struct compile_error_option){};
    return lower_some(
        TEXT("lower-attr-tag"),
        format("`{}` cannot choose glyphs and line breaks by `lang`. Remove `lang` to use the system's "
               "language. The web, iOS, macOS, Linux and Android typeset a text in the language of the "
               "nearest `lang`.",
               target),
        span);
}

// refusals.rs:136-154
struct compile_error_option refusals_suggestions_refusal(struct slice target, bool range,
                                                         struct syntax_span span) {
    bool shown = slice_is(target, "web") || (range && slice_is(target, "linux"));
    if (shown)
        return (struct compile_error_option){};
    struct slice hosts = range ? TEXT("The web and Linux mark") : TEXT("The web offers");
    struct slice remedy =
        range ? format(
                    "`{}` draws a slider without marks. Remove `list`: the slider moves by `step` without it",
                    target)
              : format(
                    "`{}` offers no suggestions for a text field. Remove `list` and show a `button` for each "
                    "suggestion below the field",
                    target);
    return lower_some(TEXT("lower-attr-tag"),
                      format("{}. {} the `option`s of the `datalist`.", remedy, hosts), span);
}

// refusals.rs:164-179
struct compile_error_option refusals_reminder_refusal(const struct plan *plan, struct slice target) {
    struct slice message;
    if (!slice_in(target, "android", "linux") && local_routed_reminders(plan)) {
        message = format(
            "Remove tapUrl from scheduleLocal on {}. Only Android and Linux open reminder paths.", target);
    } else {
        // Another target has no `scheduleLocal`, which its own refusal names.
        bool shows_at_once = slice_in(target, "android", "linux", "web");
        struct slice chosen = {};
        bool found = false;
        EACH (option, REMINDER_TIMES) {
            if (shows_at_once && local_reminds_with(plan, *option)) {
                chosen = *option;
                found = true;
                break;
            }
        }
        if (!found)
            return (struct compile_error_option){};
        message = format(
            "Remove `{}` from scheduleLocal on {}, or make the call under `if page.platform == \"ios\":`, "
            "where `page` is the resource `exactPage()`. On {} a reminder shows when the call runs.",
            chosen, target, target);
    }
    return name_some(TEXT("contract-module-target-unsupported"), message, (struct syntax_span){});
}

// refusals.rs:182-226
struct slice_option refusals_call_refusal(struct slice package, struct slice operation, struct slice target) {
    if (slice_equal(package, MEDIA_PACKAGE_ID) && slice_equal(operation, MUTE_VIDEO)
        && slice_is(target, "android"))
        return (struct slice_option){
            true, format("`{}` from `{}` is not available on `android` yet. It works on iOS. On `android`, "
                         "`startVideoRecording` records with sound from start to end.",
                         operation, package)};
    if (!slice_equal(package, CLIPBOARD_IDENTITY_PACKAGE_ID))
        return (struct slice_option){};
    struct slice paste;
    if (slice_is(target, "windows"))
        paste = TEXT("let a person paste into a text field");
    else if (slice_in(target, "ios", "macos", "android", "web"))
        paste = TEXT("always show the button that pastes, and call `readText` from it");
    else if (slice_is(target, "linux"))
        paste = TEXT("follow `clipboardKinds`, which tells whether there is text to paste");
    else
        return (struct slice_option){};
    struct slice copy = slice_is(target, "windows") ? TEXT("copy the text with `copyText`")
                                                    : TEXT("copy the text with `writeText`");

    bool writes = slice_equal(operation, WRITE_HTML) || slice_equal(operation, WRITE_URL);
    if ((writes && slice_in(target, "web", "linux"))
        || (slice_equal(operation, CLIPBOARD_IDENTITY_CHANGES) && slice_is(target, "linux")))
        return (struct slice_option){};
    if ((slice_equal(operation, WRITE_HTML) && slice_is(target, "android"))
        || (slice_equal(operation, HAS_WEB_URL) && slice_in(target, "ios", "macos")))
        return (struct slice_option){};

    struct slice hosts, instead;
    if (slice_equal(operation, HAS_WEB_URL)) {
        hosts = TEXT("iOS and macOS");
        instead = paste;
    } else if (slice_equal(operation, READ_TEXT) && slice_is(target, "windows")) {
        hosts = TEXT("iOS, macOS, Android, Linux and the web");
        instead = paste;
    } else if (slice_equal(operation, WRITE_HTML)) {
        hosts = TEXT("Android, Linux and the web");
        instead = copy;
    } else if (slice_equal(operation, WRITE_URL)) {
        hosts = TEXT("Linux and the web");
        instead = copy;
    } else if (slice_equal(operation, CLIPBOARD_IDENTITY_CHANGES)) {
        hosts = TEXT("Linux");
        instead = paste;
    } else {
        return (struct slice_option){};
    }

    struct slice yet;
    if (slice_is(target, "web"))
        yet = TEXT(", because a page can learn what the clipboard holds only by asking to read it");
    else if (slice_equal(operation, HAS_WEB_URL))
        yet = TEXT("");
    else
        yet = TEXT(" yet");
    return (struct slice_option){
        true, format("`{}` from `@exact/clipboard` is not available on `{}`{}. It works on {}. On `{}`, {}.",
                     operation, target, yet, hosts, target, instead)};
}

// refusals.rs:229-257
struct slice_slice_pair_list refusals_option_refusals(const struct plan *plan, struct slice target) {
    struct slice_slice_pair_list out = {};
    EACH (row, plan->modules) {
        struct slice call = plan_str(plan, row->declared);
        struct slice interface = local_provider_interface(plan_str(plan, row->package));
        struct slice_list options = {};
        if (slice_equal(interface, CLIPBOARD_IDENTITY_PACKAGE_ID))
            options = CLIPBOARD_OPTIONS;
        else if (slice_equal(interface, MEDIA_PACKAGE_ID))
            options = VIDEO_OPTIONS;
        struct slice substitute = plan_str(plan, row->substitute);
        EACH (option, options) {
            if (!local_passes(substitute, *option))
                continue;
            bool video = slice_list_has(VIDEO_OPTIONS, *option);
            struct slice why;
            if (video && slice_is(target, "ios"))
                why = TEXT("it works on Android. iOS records with the front camera at 640 × 480 until "
                           "`stopVideoRecording`");
            else if (video)
                continue;
            else if (slice_equal(*option, EXPIRES_IN) && slice_is(target, "android"))
                why = TEXT(
                    "Android has no expiry to set. From Android 13 the system clears the clipboard by itself "
                    "after about an hour");
            else if (slice_equal(*option, EXPIRES_IN) && slice_is(target, "ios"))
                why = TEXT("Exact cannot set an expiry on iOS yet");
            else if (slice_equal(*option, EXPIRES_IN))
                why = format("the clipboard of `{}` has no expiry", target);
            else if (slice_equal(*option, SENSITIVE) && slice_in(target, "ios", "macos"))
                why = format(
                    "Exact cannot mark a copy as sensitive on `{}` yet. It works on Android. It has no "
                    "effect on Linux, Windows and the web",
                    target);
            else
                continue;
            struct slice name = plan_str(plan, plan_source(plan, row->source)->name);
            struct slice message = format("Remove `{}` from `{}` on `{}`: {}.", *option, call, target, why);
            PUSH(&out, {name, message});
        }
    }
    return out;
}

// refusals.rs:259-265
struct compile_error_option refusals_scroll_clip_margin_refusal(struct slice target,
                                                                struct syntax_span span) {
    if (slice_in(target, "web", "android"))
        return (struct compile_error_option){};
    return lower_some(
        TEXT("lower-attr-tag"),
        format("`{}` cuts the content of a `scroll` at its edges. Remove `-exact-scroll-clip-margin` and "
               "leave room for a shadow inside the `scroll`, such as `padding-top=8 padding-bottom=8`, "
               "which makes it 16 taller. The web and Android draw past the edges.",
               target),
        span);
}

static int drag_path_span_order(const void *a, const void *b) {
    return syntax_span_order(&((const struct drag_path *)a)->span, &((const struct drag_path *)b)->span);
}

// refusals.rs:287-309 (the `dragged` closure)
static bool drag_path_dragged(struct slice target, const struct drag_path *path) {
    struct slice text = path->text;
    struct slice below;
    if (slice_strip_prefix(text, TEXT("app:/data/"), &below) && slice_is(target, "linux")) {
        // What `exact_fs::open_granted_file` opens. The last part of a computed path is open.
        struct slice_list parts = slice_split(below, TEXT("/"));
        uint32_t count = parts.count;
        if (!path->whole)
            count--;
        for (uint32_t i = 0; i < below.length; i++)
            if (below.at[i] == '\\' || below.at[i] == '%')
                return false;
        for (uint32_t i = 0; i < count; i++)
            if (slice_in(parts.at[i], "", ".", ".."))
                return false;
        return true;
    }
    if (!path->whole)
        return slice_starts(text, TEXT("assets/")) || slice_starts(TEXT("assets/"), text)
               || (slice_is(target, "linux") && slice_starts(TEXT("app:/data/"), text));
    struct slice before, ext;
    if (!slice_rsplit_once(text, TEXT("."), &before, &ext))
        ext = (struct slice){};
    return slice_starts(text, TEXT("assets/"))
           && (slice_equal_ignore_case(ext, TEXT("jpg")) || slice_equal_ignore_case(ext, TEXT("jpeg"))
               || slice_equal_ignore_case(ext, TEXT("png")));
}

// refusals.rs:268-326
struct compile_error_list refusals_drag_file_refusals(struct slice target, const struct sites *sites) {
    struct compile_error_list out = {};
    if (slice_is(target, "android")) {
        struct slice message =
            TEXT("`android` does not start drags yet, so `files` in a `DataTransfer` has no effect "
                 "there. Remove the drag, or use it in an iOS, macOS or Linux entry.");
        // A component that the app uses twice has two lists in one place.
        struct syntax_span_list spans = COPY(sites->drag_files);
        SORT(&spans, syntax_span_order);
        DEDUP(&spans, syntax_span_order);
        EACH (span, spans)
            PUSH(&out, compile_error_from_lower_error(
                           (struct lower_error){TEXT("lower-attr-value"), message, *span}));
        return out;
    }
    if (!slice_in(target, "ios", "macos", "linux"))
        return out;
    struct slice works = slice_is(target, "linux")
                             ? TEXT("`files` takes JPEG and PNG pictures below `assets/`, and files below "
                                    "`app:/data/` by their exact "
                                    "path, without `..`, `%` or `\\`.")
                             : TEXT("`files` takes JPEG and PNG pictures below `assets/`. Only Linux drags "
                                    "the files that an app keeps in "
                                    "`app:/data/`.");
    struct drag_path_list refused = {};
    EACH (path, sites->drag_paths) {
        if (!drag_path_dragged(target, path))
            PUSH(&refused, *path);
    }
    // A map keyed by span keeps the last path of each span, in span order.
    SORT(&refused, drag_path_span_order);
    for (uint32_t i = 0; i < refused.count; i++) {
        const struct drag_path *path = &refused.at[i];
        if (i + 1 < refused.count && syntax_span_order(&refused.at[i + 1].span, &path->span) == 0)
            continue;
        struct slice rest = path->whole ? TEXT("") : TEXT("…");
        struct slice message = format("`{}` cannot drag `{}{}`. {}", target, path->text, rest, works);
        PUSH(&out, compile_error_from_lower_error(
                       (struct lower_error){TEXT("lower-attr-value"), message, path->span}));
    }
    return out;
}

// refusals.rs:328-348
struct compile_error_option refusals_map_user_refusal(const struct plan *plan, struct slice target,
                                                      const struct sources_sources *sources) {
    if (!slice_in(target, "ios", "macos", "android") || !level_has_user(level_of(plan)))
        return (struct compile_error_option){};
    struct syntax_span span = {};
    const struct package_view *view = sources ? sources_sources_map_view(sources) : nullptr;
    if (view && view->map_user.some)
        span = view->map_user.value;
    struct compile_error error = helpers_name_error(
        TEXT("contract-view-prop"),
        format("`map-user` needs the web. On `{}`, show the position with a `map-marker`. Use `if "
               "page.platform == \""
               "web\":` with the resource `page = exactPage()` to draw `map-user` only on the web.",
               target),
        span);
    if (sources)
        error = sources_sources_resolve(sources, error);
    return (struct compile_error_option){true, error};
}

// refusals.rs:350-361
struct compile_error_option refusals_max_zoom_refusal(struct slice target, struct syntax_span span) {
    struct slice instead;
    if (slice_in(target, "web", "android"))
        return (struct compile_error_option){};
    if (slice_is(target, "ios"))
        instead = TEXT("`gesture=\"photo-transform(...)\"` on the photo pinches and moves it here");
    else
        instead =
            TEXT("To show more of a photo here, give it a larger `width` and `height` from a button and let "
                 "the `scroll` scroll");
    return lower_some(
        TEXT("lower-attr-tag"),
        format("`{}` does not zoom a `scroll` yet. Remove `-exact-max-zoom` from this entry. {}. The web "
               "and Android zoom it.",
               target, instead),
        span);
}

// refusals.rs:363-369
struct compile_error_option refusals_form_width_refusal(struct slice target, struct syntax_span span) {
    if (slice_in(target, "ios", "macos", "web"))
        return (struct compile_error_option){};
    return name_some(
        TEXT("route-sizing"),
        format("`{}` cannot set a form sheet’s preferred width. Omit `width` to use the platform size.",
               target),
        span);
}

// refusals.rs:371-376
struct compile_error_option refusals_list_action_refusal(struct slice target, struct syntax_span span) {
    if (slice_in(target, "ios", "macos"))
        return (struct compile_error_option){};
    return lower_some(
        TEXT("lower-handler-type"),
        format("`{}` cannot complete a `ListActionEvent`. Pass the row key to an explicit button, for "
               "example `press=archive(card.id)` with `action archive(id: string)`, and send "
               "`archiveCards([id])`.",
               target),
        span);
}

// refusals.rs:378-380
bool refusals_can_select_rows(struct slice target) {
    return slice_in(target, "ios", "macos");
}

// refusals.rs:382-388
struct compile_error refusals_list_selection_refusal(struct slice target, struct syntax_span span) {
    return compile_error_from_lower_error((struct lower_error){
        TEXT("lower-attr-tag"),
        format("List `bind` is unavailable on `{}`. Remove `bind`, keep selected IDs in app state "
               "and use a button to toggle each row.",
               target),
        span});
}

// refusals.rs:391-402
struct compile_error_option refusals_pane_choice_refusal(struct slice target, struct slice name,
                                                         struct syntax_span span) {
    if (slice_in(target, "ios", "macos"))
        return (struct compile_error_option){};
    struct slice split_note = refusals_can_read_split(target)
                                  ? TEXT(" `splitCollapsed` tells whether the split shows one column.")
                                  : TEXT("");
    return name_some(
        TEXT("route-split-target"),
        format("`{}` cannot hide a split's pane. Keep {} for iOS and macOS.{}", target, name, split_note),
        span);
}

// refusals.rs:406-411
bool refusals_can_bind_dialog(struct slice target) {
    return slice_in(target, "web", "ios", "macos", "android", "linux", "windows");
}

// refusals.rs:413-422
struct compile_error refusals_dialog_bind_refusal(struct slice target, struct syntax_span span) {
    return compile_error_from_lower_error((struct lower_error){
        TEXT("lower-attr-tag"),
        format("`{}` does not support dialog `bind`. Use an explicit confirmation view.", target), span});
}

// refusals.rs:424-426
bool refusals_can_read_split(struct slice target) {
    return slice_in(target, "ios", "macos", "linux", "windows", "web");
}

// refusals.rs:428-435
struct slice refusals_package_usage(struct slice package, struct slice_list names) {
    if (!names.count)
        return format("`{}`", package);
    return format("`{}` ({})", package, slice_join(names, TEXT(", ")));
}

// refusals.rs:437-439
struct slice refusals_browser_refusal(struct slice target) {
    return format(
        "`Browser` from `@exact/webview` is unavailable on `{}`. Remove the view and its commands or build a "
        "standalone macOS app.",
        target);
}
