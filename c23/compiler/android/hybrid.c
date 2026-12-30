// android/hybrid/src/jni.rs, jni/raw.rs, jni/window.rs and lib.rs
#include "../base/flags.h"
#if EXACT_ANDROID
#include "hybrid.h"
#include "hybrid-window.h"
#include "hybrid-ibex.h"
#if EXACT_WALL_CLOCK
#include "hybrid-wall-clock.h"
#endif
#include "../model/verdict.h"
#include "../core-engine/dialogs.h"
#include "../core-engine/preferences.h"
#include "../core-engine/scroll-input.h"
#include "../core-engine/app-shared.h"
#include "../core-plan/admit.h"
#include "../location/reason.h"
#include "../plan/decode.h"
#if EXACT_VECTORS && !EXACT_BOUND_SHAPES
#include "../vector/vector.h"
#endif

#if !EXACT_NO_MARKDOWN
JNIEXPORT const uint8_t EXACT_MARKDOWN = 1;
#endif

void hybrid_refuse(JNIEnv *env, struct slice error) {
    if ((*env)->ExceptionCheck(env))
        return;
    jclass problem = (*env)->FindClass(env, "java/lang/IllegalStateException");
    if (!problem)
        return;
    // ThrowNew accepts modified UTF-8. Match the host's ASCII diagnostics.
    struct builder safe = {};
    for (uint32_t i = 0; i < error.length;) {
        uint32_t code = next_code_point(error, &i);
        put_byte(&safe, !code ? ' ' : code < 128 ? (char)code : '?');
    }
    (*env)->ThrowNew(env, problem, built(&safe).at);
    (*env)->DeleteLocalRef(env, problem);
}

bool hybrid_read_bytes(JNIEnv *env, jbyteArray bytes, struct u8_list *out) {
    *out = (struct u8_list){};
    if (!bytes)
        return true;
    jsize length = (*env)->GetArrayLength(env, bytes);
    if ((*env)->ExceptionCheck(env))
        return false;
    if (!length)
        return true;
    uint8_t *data = allocate(length);
    (*env)->GetByteArrayRegion(env, bytes, 0, length, (jbyte *)data);
    if ((*env)->ExceptionCheck(env))
        return false;
    *out = (struct u8_list){data, length, length};
    return true;
}

jbyteArray hybrid_bytes(JNIEnv *env, struct u8_list bytes) {
    if (bytes.count > INT32_MAX) {
        hybrid_refuse(env, format("jni.array-overflow: {} bytes", bytes.count));
        return nullptr;
    }
    jbyteArray result = (*env)->NewByteArray(env, (jsize)bytes.count);
    if (result && bytes.count) {
        (*env)->SetByteArrayRegion(env, result, 0, (jsize)bytes.count, (const jbyte *)bytes.at);
        if ((*env)->ExceptionCheck(env))
            return nullptr;
    }
    return result;
}

bool hybrid_read_string(JNIEnv *env, jstring value, struct slice *out) {
    *out = TEXT("");
    if (!value)
        return true;
    jsize length = (*env)->GetStringLength(env, value);
    if ((*env)->ExceptionCheck(env))
        return false;
    if (!length)
        return true;
    const jchar *units = (*env)->GetStringChars(env, value, nullptr);
    if (!units)
        return false;
    struct builder text = {};
    for (jsize i = 0; i < length; i++) {
        uint32_t code = units[i];
        if (code >= 0xd800 && code <= 0xdfff) {
            if (code > 0xdbff || i + 1 == length || units[i + 1] < 0xdc00 || units[i + 1] > 0xdfff) {
                (*env)->ReleaseStringChars(env, value, units);
                return false;
            }
            code = 0x10000 + ((code - 0xd800) << 10) + units[++i] - 0xdc00;
        }
        put_code_point(&text, code);
    }
    (*env)->ReleaseStringChars(env, value, units);
    *out = built(&text);
    return true;
}

jstring hybrid_string(JNIEnv *env, struct slice text) {
    jchar local[64];
    uint32_t capacity = text.length <= 64 ? 64 : utf16_length(text);
    if (capacity > INT32_MAX) {
        hybrid_refuse(env, format("jni.string-overflow: {} utf16 units", capacity));
        return nullptr;
    }
    jchar *units = capacity <= 64 ? local : allocate(sizeof(jchar) * capacity);
    jsize length = 0;
    for (uint32_t i = 0; i < text.length;) {
        uint32_t code = next_code_point(text, &i);
        if (code < 0x10000)
            units[length++] = (jchar)code;
        else {
            code -= 0x10000;
            units[length++] = 0xd800 + (code >> 10);
            units[length++] = 0xdc00 + (code & 1023);
        }
    }
    return (*env)->NewString(env, units, length);
}

struct slice hybrid_url_scheme(struct slice url) {
    uint32_t start = 0;
    while (start < url.length && (uint8_t)url.at[start] <= ' ')
        start++;
    if (start < url.length && is_ascii_letter(url.at[start])) {
        for (uint32_t i = start + 1; i < url.length; i++) {
            char ch = url.at[i];
            if (ch == ':')
                return slice_range(url, start, i);
            if (!is_ascii_alphanumeric(ch) && ch != '+' && ch != '-' && ch != '.')
                break;
        }
    }
    return (struct slice){};
}

// Paths, queries and refusal.detail can carry a token. Report only the scheme.
struct slice hybrid_url_named(struct slice url) {
    struct slice scheme = hybrid_url_scheme(url);
    if (!scheme.length)
        return TEXT("a URL with no scheme");
    if (scheme.length > 64)
        return TEXT("a URL whose scheme is longer than 64 characters");
    return slice_ascii_lower((struct slice){scheme.at, scheme.length + 1});
}

struct slice hybrid_open_error(struct slice url, const struct model_refusal *error) {
    return format("open {} failed: {} ({})", hybrid_url_named(url), model_reason_name(error->reason),
                  error->fix);
}

struct hybrid_waker {
    JavaVM *vm;
    jobject owner;
    jmethodID wake;
    struct mutex *lock;
};

static void release_lock(void *lock) {
    mutex_free(lock);
}

static struct hybrid_waker *new_waker(JNIEnv *env, jobject owner) {
    JavaVM *vm = nullptr;
    if (!owner || (*env)->GetJavaVM(env, &vm) != JNI_OK)
        return nullptr;
    jclass type = (*env)->GetObjectClass(env, owner);
    jmethodID wake = type ? (*env)->GetMethodID(env, type, "onAuthFenceWake", "()V") : nullptr;
    if (type)
        (*env)->DeleteLocalRef(env, type);
    jobject reference = wake ? (*env)->NewGlobalRef(env, owner) : nullptr;
    if (!reference) {
        (*env)->ExceptionClear(env);
        return nullptr;
    }
    struct hybrid_waker *waker = BOX((struct hybrid_waker){vm, reference, wake, mutex_new()});
    owns(waker, release_lock, waker->lock);
    return waker;
}

static void wake_window(void *context) {
    struct hybrid_waker *waker = context;
    if (!waker)
        return;
    JavaVM *vm = waker->vm;
    JNIEnv *env = nullptr;
    jint status = (*vm)->GetEnv(vm, (void **)&env, JNI_VERSION_1_6);
    bool attach = status == JNI_EDETACHED;
    if (attach)
        status = (*vm)->AttachCurrentThread(vm, (void *)&env, nullptr);
    if (status != JNI_OK)
        return;
    // A sibling may already have taken a wake when this window closes.
    // Retain only the local reference while calling back into the activity.
    mutex_lock(waker->lock);
    jobject owner = waker->owner ? (*env)->NewLocalRef(env, waker->owner) : nullptr;
    mutex_unlock(waker->lock);
    if (owner)
        (*env)->CallVoidMethod(env, owner, waker->wake);
    if ((*env)->ExceptionCheck(env))
        (*env)->ExceptionClear(env);
    if (owner)
        (*env)->DeleteLocalRef(env, owner);
    if (attach)
        (*vm)->DetachCurrentThread(vm);
}

static void release_window(JNIEnv *env, struct hybrid_session *s) {
#if ANDROID_IBEX_CARRIER
    hybrid_ibex_close(s);
#elif EXACT_RUST_SOURCES
    hybrid_sources_close(s);
#endif
#if ANDROID_CLIPBOARD_WRITER
    hybrid_close_clipboard(s);
#endif
    if (s->http)
        hybrid_close_loader(s);
    if (s->engine)
        core_engine_core_engine_drop(s->engine);
    if (s->waker) {
        mutex_lock(s->waker->lock);
        jobject owner = TAKE(&s->waker->owner);
        mutex_unlock(s->waker->lock);
        (*env)->DeleteGlobalRef(env, owner);
    }
    if (s->host.platform)
        hybrid_text_destroy(env, s->host.platform);
    collect_soon();
}

static bool read_plan(JNIEnv *env, jbyteArray plan, bool app, struct plan_input *input) {
    struct u8_list bytes = {};
    TRY(hybrid_read_bytes(env, plan, &bytes));
    struct slice error = {};
#if EXACT_CORE_PRODUCT
    struct core_plan_links links = native_android_target();
    unsigned __int128 tables = core_plan_links_admitted_tables_mask(&links);
#else
    unsigned __int128 tables = ALL_MASK;
#endif
    // The private copy from GetByteArrayRegion stays immutable for the plan.
    bool ok = plan_input_decode_bundled(bytes, tables, input, &error);
#if !EXACT_CORE_PRODUCT
    if (ok)
        ok = plan_input_for_page_target(*input, TEXT("android"), input, &error);
#endif
#if EXACT_NO_MARKDOWN
    if (ok && native_tables_node_has(input->plan, GENERATED_NODE_TYPE_TEXT, GENERATED_PROP_ID_MARKUP)) {
        error = TEXT("Rebuild the Android host with Markdown for this plan.");
        ok = false;
    }
#endif
    if (!ok) {
        hybrid_refuse(env, format("the {} refused the plan: {}", app ? TEXT("app") : TEXT("session"), error));
        return false;
    }
    return true;
}

#if !EXACT_CORE_PRODUCT
// android/hybrid/src/core_engine.rs, check_presenters
static bool unavailable_command(void *context, struct slice name, uint64_t arity) {
    struct slice *error = context;
    if (!EXACT_ANDROID_OPEN_URL && arity == 1 && slice_is(name, "openURL"))
        *error = TEXT("Android openURL requires --cfg exact_android_open_url");
    else if (!EXACT_ANDROID_SHARE && slice_is(name, "share"))
        *error = TEXT("Android share requires --cfg exact_android_open_url --cfg exact_android_share");
    else if (!EXACT_ANDROID_HAPTICS && slice_is(name, "haptic"))
        *error = TEXT("Android haptic requires --cfg exact_android_haptics");
    else if (!EXACT_SOUNDS && slice_list_has(SOUND_COMMANDS, name))
        *error = TEXT("Android playSound requires --cfg exact_sounds");
    else if (!EXACT_MEDIA_SEEK && slice_is(name, "fastSeek"))
        *error = TEXT("fastSeek requires --cfg exact_media_seek");
    else if (!EXACT_VIDEO_PICTURE && slice_in(name, "requestPictureInPicture", "exitPictureInPicture"))
        *error = TEXT("picture in picture requires --cfg exact_video_picture");
    else if (!EXACT_MOTION_TRANSACTION && slice_is(name, "motion"))
        *error = TEXT("motion requires --cfg exact_motion_transaction");
    else if (!EXACT_KEY_ROUTES && slice_is(name, "stopPropagation"))
        *error = TEXT(
            "a canvas or box with tabindex and keydown requires --cfg exact_native --cfg exact_key_routes");
    else
        return false;
    return true;
}

static bool reads_composing(void *context, uint32_t id) {
    const struct plan *plan = context;
    const struct actions_row *action = plan_action(plan, id);
    uint32_t event = action->params.len - 1;
    auto code = bytecode_instructions_of(plan_code_at(plan, action->body));
    // Reading field 8 or forwarding the whole input record needs the composing flag.
    bool loaded = false;
    EACH (instruction, code) {
        if (!instruction->ok)
            continue;
        struct bytecode_instruction op = instruction->value;
        if (loaded && (op.op != OPCODE_FIELD || op.args.at[0] == 8))
            return true;
        loaded = op.op == OPCODE_LOAD_PARAM && op.args.at[0] == event;
    }
    return loaded;
}

static bool takes_focus(void *, uint32_t) {
    return true;
}

static struct slice unavailable_events(const struct plan *plan) {
    struct handlers_row_ref_list input = {}, focus = {};
    bool composition = false;
    bool resize = false;
    bool context_menu = false;
    EACH (handler, plan->handlers) {
        if (!EXACT_VIDEO_PICTURE && media_picture_event(handler->event))
            return TEXT("picture in picture requires --cfg exact_video_picture");
        switch (handler->event) {
        case EVENT_KIND_CONTEXTMENU:
            context_menu = true;
            break;
        case EVENT_KIND_RESIZE:
            resize = true;
            break;
        case EVENT_KIND_COMPOSITIONSTART:
        case EVENT_KIND_COMPOSITIONEND:
            composition = true;
            break;
        case EVENT_KIND_INPUT:
            PUSH(&input, handler);
            break;
        case EVENT_KIND_BLUR:
        case EVENT_KIND_FOCUS:
        case EVENT_KIND_FOCUSIN:
        case EVENT_KIND_FOCUSOUT:
            PUSH(&focus, handler);
            break;
        default:
            break;
        }
    }
    if (!EXACT_CONTEXT_EVENTS
        && (context_menu || core_plan_binds_property(plan, GENERATED_PROP_ID_CONTEXT_POPOVER)))
        return TEXT("contextmenu and contextPopover require --cfg exact_context_events");
    if (!EXACT_COMPOSITION
        && (composition || (input.count && plan_takes_record(plan, input, 1, reads_composing, (void *)plan))))
        return TEXT("Rebuild the Android host with compositionstart, compositionend and isComposing.");
    if (!EXACT_FOCUS_PAIRS && focus.count && plan_takes_record(plan, focus, 0, takes_focus, nullptr))
        return TEXT("An action that takes a FocusEvent requires --cfg exact_native --cfg exact_focus_pairs");
    if (!EXACT_GEOMETRY_OBSERVERS && resize)
        return TEXT("Android resize requires --cfg exact_native --cfg exact_geometry_observers");
    return TEXT("");
}

static void set_role(void *context, struct slice roles) {
    bool *found = context;
    EACH (role, slice_split_ascii_whitespace(roles))
        *found |= slice_in(*role, "listbox", "tree", "grid", "treegrid");
}

static void external_href(void *context, struct slice href) {
    bool *found = context;
    *found |= href.length && (href.at[0] != '/' || slice_starts(href, TEXT("//")));
}

static bool progressive_blur(void *, struct slice name) {
    return slice_is(name, "progressive-blur");
}

static bool active_paint(const struct plan *plan, struct bindings_row binding, bool numeric) {
    if (paint_values_literal_none(plan, binding))
        return false;
    struct plan_value_option literal = computed_literal_value(plan, binding);
    if (!literal.some)
        return true;
    struct slice_option value = plan_value_as_str(&literal.value);
    if (!value.some)
        return numeric;
    struct slice text = slice_trim(value.value);
    return text.length && !slice_is_ignore_case(text, "none") && !slice_is_ignore_case(text, "unset")
           && !slice_is_ignore_case(text, "initial");
}

static bool literal_gesture(const struct plan *plan, const struct bindings_row *binding) {
    if (!binding)
        return false;
    auto code = bytecode_instructions_of(plan_code_at(plan, binding->expr));
    if (code.count != 4 || !code.at[0].ok || !code.at[1].ok || !code.at[2].ok || !code.at[3].ok)
        return false;
    const struct bytecode_instruction *key = &code.at[0].value, *value = &code.at[1].value,
                                      *build = &code.at[2].value;
    return key->op == OPCODE_STR && value->op == OPCODE_STR && build->op == OPCODE_NATIVE_PROPS
           && build->args.at[0] == 1 && code.at[3].value.op == OPCODE_RETURN
           && key->args.at[0] < plan->strings.count && value->args.at[0] < plan->strings.count
           && slice_is(plan->strings.at[key->args.at[0]], "exact-gesture")
           && slice_trim(plan->strings.at[value->args.at[0]]).length;
}

static void has_percent(void *context, struct slice value) {
    bool *found = context;
    *found |= slice_contains(value, TEXT("%"));
}

static bool translates(const struct plan *plan, const struct nodes_row *node) {
    const struct bindings_row *dataset = nullptr;
    bool standalone = false;
    for (uint32_t i = 0; i < node->bindings.len; i++) {
        const struct bindings_row *b = &plan->bindings.at[node->bindings.start + i];
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_DATASET))
            dataset = b;
        bool percent = bindings_row_is_style(*b, GENERATED_STYLE_ID_TRANSLATE_PERCENT);
        if (percent) {
            bool found = false;
            code_closed_words(plan, *b, has_percent, &found);
            if (found)
                return true;
        }
        if (percent || bindings_row_is_style(*b, GENERATED_STYLE_ID_TRANSLATE)
            || bindings_row_is_style(*b, GENERATED_STYLE_ID_TRANSLATE_Z))
            standalone |= active_paint(plan, *b, true);
    }
    return standalone && !literal_gesture(plan, dataset);
}

#if EXACT_VECTORS && !EXACT_BOUND_SHAPES
static bool bound_shape(const struct plan *plan, const struct nodes_row *node) {
    if (node->node_type < GENERATED_NODE_TYPE_SVG_PATH || node->node_type > GENERATED_NODE_TYPE_SVG_ELLIPSE)
        return false;
    if (lower_has_bound_path(plan, (uint32_t)(node - plan->nodes.at)))
        return true;
    EACH (b, sites_node_bindings(plan, node)) {
        bool radius = node->node_type == GENERATED_NODE_TYPE_SVG_CIRCLE
                      && bindings_row_is_style(*b, GENERATED_STYLE_ID_R);
        if ((radius || bindings_row_is_style(*b, GENERATED_STYLE_ID_STROKE_WIDTH)
             || bindings_row_is_style(*b, GENERATED_STYLE_ID_STROKE_OPACITY)
             || bindings_row_is_style(*b, GENERATED_STYLE_ID_STROKE_DASHARRAY)
             || bindings_row_is_style(*b, GENERATED_STYLE_ID_STROKE_DASHOFFSET))
            && lower_value(plan, b->expr).kind == LOWER_VALUE_BOUND)
            return true;
    }
    return false;
}
#endif

static struct slice unavailable_bindings(const struct plan *plan) {
    bool blur = !EXACT_BACKDROP_BLUR && slice_list_has(plan->strings, TEXT("progressive-blur"));
    EACH (binding, plan->bindings) {
        if (!EXACT_EXIT_MOTION && bindings_row_is_style(*binding, GENERATED_STYLE_ID_EXIT_ANIMATION)
            && active_paint(plan, *binding, false))
            return TEXT("Android -exact-exit-animation requires --cfg exact_native --cfg exact_exit_motion");
        if (!EXACT_GRADIENTS && bindings_row_is_style(*binding, GENERATED_STYLE_ID_BACKGROUND_IMAGE)
            && active_paint(plan, *binding, false))
            return TEXT("Android linear backgrounds require --cfg exact_native --cfg exact_gradients");
        if (!EXACT_LAYOUT_MOTION && bindings_row_is_style(*binding, GENERATED_STYLE_ID_LAYOUT_TRANSITION)) {
            struct presentation_presentation policy = {};
            if (presentation_presentation_style(&policy, plan, *binding, nullptr)
                && (policy.transitions & 16))
                return TEXT("Android layout transitions require the layout motion presenter");
        }
        if (!EXACT_TRANSFORMS && bindings_row_is_style(*binding, GENERATED_STYLE_ID_ROTATE)) {
            struct angles_option angles = presentation_angles(plan, *binding, true);
            if (angles.some && (angles.value == ANGLES_MOVING || angles.value == ANGLES_DEGREES))
                return TEXT("Android transforms require --cfg exact_native --cfg exact_transforms");
        }
        if (binding->kind != BINDING_KIND_PROP)
            continue;
        if (!EXACT_ACCESS_SETS) {
            struct generated_prop_id_option prop = generated_prop_id_from_wire(binding->id);
            bool set = prop.some && generated_prop_id_widget_aria(prop.value);
            if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_ACCESSIBILITY_ROLE)
                && !code_closed_words(plan, *binding, set_role, &set))
                set = true;
            if (set)
                return TEXT("An app's own list box, tree or grid requires --cfg exact_native --cfg "
                            "exact_access_sets");
        }
        if (blur && bindings_row_is_prop(*binding, GENERATED_PROP_ID_BACKGROUND_MATERIAL)
            && !paint_values_literal_none(plan, *binding)
            && predicates_any_word(plan, *binding, progressive_blur, nullptr))
            return TEXT("Android progressive-blur requires --cfg exact_native --cfg exact_backdrop_blur");
        if (!EXACT_HREFS && bindings_row_is_prop(*binding, GENERATED_PROP_ID_HREF)) {
            bool external = false;
            if (!code_closed_string_words(plan, *binding, external_href, &external) || external)
                return TEXT("Android external links require --cfg exact_native --cfg exact_hrefs");
        }
    }
    return TEXT("");
}

static struct slice unavailable_presenter(const struct plan *plan) {
    struct slice command = {};
    if (queries_any_command(plan, unavailable_command, &command))
        return command;
    if (!EXACT_SOUNDS && plan->sounds.count)
        return TEXT("Android playSound requires --cfg exact_sounds");
    if (!EXACT_VIDEO_ALPHA && core_plan_binds_property(plan, GENERATED_PROP_ID_ALPHA))
        return TEXT("alpha on a video requires --cfg exact_video_alpha");
    if (!(EXACT_CANVAS_IMAGES && EXACT_VIDEO_POSTER)
        && core_plan_binds_property(plan, GENERATED_PROP_ID_POSTER))
        return TEXT("poster requires --cfg exact_canvas_images --cfg exact_video_poster");
    if (!EXACT_KEY_ROUTES) {
        EACH (listener, native_tables_listeners(plan, EVENT_KIND_KEY)) {
            const struct nodes_row *node = &listener->second;
            if (node->node_type != GENERATED_NODE_TYPE_VIEW && node->node_type != GENERATED_NODE_TYPE_CANVAS)
                continue;
            EACH (b, sites_node_bindings(plan, node))
                if (bindings_row_is_prop(*b, GENERATED_PROP_ID_TAB_INDEX))
                    return TEXT("a canvas or box with tabindex and keydown requires --cfg exact_native "
                                "--cfg exact_key_routes");
        }
    }
    EACH (node, plan->nodes) {
        if (!EXACT_CANVAS_IMAGES && node->node_type == GENERATED_NODE_TYPE_IMAGE)
            return TEXT("node.Image requires --cfg exact_canvas_images on Android");
        if (!EXACT_ANDROID_FRAMES && node->node_type == GENERATED_NODE_TYPE_WEB_VIEW)
            return TEXT("Rebuild the Android host with --cfg exact_android_frames for iframe");
        if (node->node_type == GENERATED_NODE_TYPE_VIDEO) {
            bool audio = media_is_audio(plan, node);
            if (!EXACT_VIDEO && !audio)
                return TEXT("Android node.Video requires --cfg exact_video");
            if (!EXACT_AUDIO && audio)
                return TEXT("Android node.Audio requires --cfg exact_audio");
            if (!EXACT_AUDIO_REPORTS) {
                EACH (id, handlers_range_iter(node->handlers)) {
                    enum event_kind event = plan_handler(plan, *id)->event;
                    if (event == EVENT_KIND_ERROR || media_player_event(event))
                        return TEXT("Android video and audio handlers require --cfg exact_native "
                                    "--cfg exact_audio_reports");
                }
            }
        }
        if (node->node_type == GENERATED_NODE_TYPE_CONTROL) {
            struct slice_option type = sites_literal_text(plan, node, GENERATED_PROP_ID_TYPE);
            if (!EXACT_SELECT_CONTROL && type.some && slice_is(type.value, "select"))
                return TEXT("select requires --cfg exact_native --cfg exact_select_control");
            struct layout_kind_option kind = sites_form_control(plan, node);
            if (!EXACT_DATE_INPUT && kind.some
                && (kind.value == LAYOUT_KIND_DATE || kind.value == LAYOUT_KIND_TIME
                    || kind.value == LAYOUT_KIND_DATE_TIME_LOCAL))
                return TEXT("date and time inputs require --cfg exact_native --cfg exact_date_input");
        }
        if (!EXACT_FIELD_SIZING && sites_site_growing_textarea(plan, node))
            return TEXT(
                "Android field-sizing=\"content\" requires --cfg exact_native --cfg exact_field_sizing");
        if (!EXACT_VERTICAL_INPUT && sites_vertical_input(plan, node))
            return TEXT("-exact-text-axis requires --cfg exact_vertical_input");
        if (!EXACT_VECTORS && node->node_type == GENERATED_NODE_TYPE_SVG)
            return TEXT("inline SVG requires --cfg exact_vectors on Android");
#if EXACT_VECTORS && !EXACT_BOUND_SHAPES
        if (bound_shape(plan, node))
            return TEXT("a bound SVG shape requires --cfg exact_bound_shapes on Android, "
                        "and exact_bound_dashes for its dashes");
#endif
        if (!EXACT_TRANSFORMS && translates(plan, node))
            return TEXT("Android transforms require --cfg exact_native --cfg exact_transforms");
        if (!EXACT_NATIVE_VIEWS && node->node_type == GENERATED_NODE_TYPE_NATIVE_VIEW)
            return TEXT("node.NativeView requires --cfg exact_native --cfg exact_native_views");
    }
    if (!EXACT_ANDROID_TOGGLES && sites_needs_toggle(plan))
        return TEXT("a checkbox or switch requires --cfg exact_native --cfg exact_android_toggles");
    if (!EXACT_ANDROID_SLIDER && sites_needs_slider(plan))
        return TEXT("a range input requires --cfg exact_native --cfg exact_android_slider");
    if (!EXACT_PULL_REFRESH && predicates_plan_uses_refresh(plan))
        return TEXT("refresh and refreshing require --cfg exact_pull_refresh");
    if (!EXACT_OWN_SPINBUTTON && sites_own_spinbutton(plan))
        return TEXT("a spinbutton requires --cfg exact_native --cfg exact_own_spinbutton");
    if (!EXACT_ANDROID_SELECTION && style_selection_uses_text_selection(plan))
        return TEXT("user-select=\"text\" requires --cfg exact_android_selection");
    if (!EXACT_ANDROID_GROUPS && style_selection_uses_selection_group(plan, false))
        return TEXT("user-select on a container requires --cfg exact_android_groups");
    struct slice events = unavailable_events(plan);
    if (events.length)
        return events;
    struct slice bindings = unavailable_bindings(plan);
    if (bindings.length)
        return bindings;
    if (!EXACT_ACCESS_ACTIONS && core_plan_access_actions(plan))
        return TEXT("aria-actions requires --cfg exact_native --cfg exact_access_actions");
    if (!EXACT_ACCESS_OPTIONS && core_plan_button_value(plan))
        return TEXT("-exact-accessibility-value requires --cfg exact_native --cfg exact_access_options");
    if (!EXACT_ANDROID_SHORTCUTS
        && core_plan_binds_property(plan, GENERATED_PROP_ID_ACCESSIBILITY_KEY_SHORTCUTS))
        return TEXT("aria-keyshortcuts requires --cfg exact_native --cfg exact_android_shortcuts");
    if (!android_check_android_commands(plan, EXACT_FIELD_COMMANDS, EXACT_LIST_REVEALS, &command))
        return command;
    if (!EXACT_DIALOGS) {
        if (queries_needs_dialogs(plan) || queries_dialog_commands_required(plan))
            return TEXT("Android dialogs require --cfg exact_native --cfg exact_dialogs");
        EACH (route, plan->routes)
            if (plan_sheet_stops(plan, route).count)
                return TEXT("Android dialogs require --cfg exact_native --cfg exact_dialogs");
    }
    if (!EXACT_FIELD_DECORATIONS && core_plan_field_decorations(plan))
        return TEXT("Android decorations require --cfg exact_native --cfg exact_field_decorations");
    if (!EXACT_INLINE_ATOMS && core_plan_atom_faces(plan))
        return TEXT("Android atomFaces require --cfg exact_native --cfg exact_inline_atoms");
    if (!EXACT_ATOM_PRESS && core_plan_atom_press(plan))
        return TEXT("Android atompress requires --cfg exact_native --cfg exact_atom_press");
    if (!atoms_check_canvas_atoms(plan, EXACT_TIER2_TEXT, &command))
        return command;
    if (!EXACT_DYNAMIC_COLOURS && predicates_plan_uses_android_palette(plan))
        return TEXT("Android colour roles, accent-color, button faces, progress, toggles, sliders and pull "
                    "to refresh require --cfg exact_dynamic_colours on android/hybrid");
    if (!EXACT_SCENE_ADMISSION
        && (predicates_plan_uses_accent_color(plan) || predicates_plan_uses_color_scheme(plan)))
        return TEXT("plan uses accent-color or color-scheme scopes, which requires --cfg exact_native --cfg "
                    "exact_scene_admission on android/hybrid");
    if (!decorations_check_decorations(plan, ADMISSION_HOST_ANDROID_CANVAS, &command))
        return command;
    return TEXT("");
}
#endif

struct window_args {
    struct plan_input input;
    struct exact_app *app;
#if EXACT_ROOT_SETTINGS || EXACT_ANDROID_DELIVERY
    struct hybrid_app *options;
#endif
    uint64_t id;
    bool primary;
    bool rooted;
    struct slice url;
    struct u8_list navigation;
    struct u8_list kept;
    struct api_viewport viewport;
    struct safe_area_insets insets;
    bool dark;
    bool reduced_motion;
    jobject measurer;
    jobject waker;
#if EXACT_WALL_CLOCK
    const struct hybrid_wall_sample *wall_clock;
#endif
#if EXACT_WALL_CLOCK || ANDROID_IBEX_CARRIER
    struct u8_list code;
#endif
};

#if EXACT_ANDROID_DELIVERY
static void installed_release(void *context, struct host_facts *facts) {
    const struct hybrid_app *app = context;
    facts->delivery.seq = app->release_sequence;
}
#endif

static bool prepare_engine(struct hybrid_session *s, const struct window_args *window, struct slice *error) {
    struct plan_input input = window->input;
#if !EXACT_CORE_PRODUCT
    *error = unavailable_presenter(input.plan);
    if (error->length)
        return false;
#endif
#if !EXACT_LOCAL_CALLS
    EACH (row, input.plan->modules) {
        if (slice_starts(plan_str(input.plan, row->package), TEXT("local/"))) {
            *error = TEXT("Android app-owned operations require exact_local_calls");
            return false;
        }
    }
#endif
    struct core_plan_links links = native_android_target();
#if !EXACT_CORE_PRODUCT
    links = core_plan_links_with_clipboard_writer(links, ANDROID_CLIPBOARD_WRITER);
    links = core_plan_links_with_orientationlock(links, EXACT_ORIENTATIONLOCK);
    links = core_plan_links_with_wakelock(links, EXACT_WAKELOCK);
#if EXACT_LOCAL_CALLS
    links = links_android_accounts(links, input.plan);
#endif
    links.property_mask = (links.property_mask & ~TABS) | panels_tabs(input.plan);
#if !EXACT_ANDROID_CANVAS
    struct native_tables *native = BOX(*links.native);
    native->host = (struct admission_host_option){true, ADMISSION_HOST_ANDROID_CANVAS};
    links.native = native;
#endif
#endif
    struct core_engine_core_engine *engine = NEW(struct core_engine_core_engine);
    TRY(core_engine_core_engine_product_with(input, window->id, s->host, links, boot_admitted_new, nullptr,
                                             engine, error));
    s->engine = engine;
#if EXACT_ANDROID_PLACEMENT
    core_engine_core_engine_set_list_placement(engine, true, 0);
#endif
#if EXACT_PAGE || !EXACT_CORE_PRODUCT
    core_engine_core_engine_set_window_focus(engine, false);
#endif
    core_engine_core_engine_set_native_button_sizing(engine, true);
    core_engine_core_engine_set_portable_symbols(engine, true);
    core_engine_core_engine_set_drawn_bars(engine, true);
    core_engine_core_engine_set_back_to_first_tab(engine, ANDROID_BACK_TO_FIRST_TAB);
    if (queries_back_guards_required(input.plan))
        TRY(core_engine_core_engine_select_back_guards(engine, error));
    core_engine_core_engine_install_field_policy(engine);
    core_engine_core_engine_install_field_submit(engine);
#if EXACT_NATIVE_VIEWS || EXACT_OWN_SPINBUTTON || EXACT_KEY_ROUTES
    core_engine_core_engine_install_key_receiver(engine);
#endif
#if EXACT_NATIVE_VIEWS
    core_engine_core_engine_install_hover_receiver(engine);
#endif
    if (window->app) {
        core_engine_core_engine_set_rooted(engine, window->rooted);
#if EXACT_ANDROID_DELIVERY
        if (window->options->release_sequence)
            core_engine_core_engine_update_host_facts(engine, installed_release, window->options);
#endif
#if EXACT_ROOT_SETTINGS
        core_engine_core_engine_set_root_settings(engine, window->options->settings);
#endif
        core_engine_core_engine_attach_app(engine, window->app, window->primary, wake_window, s->waker);
    }
    return true;
}

static bool open_at(struct core_engine_core_engine *engine, struct slice url, struct u8_list kept,
                    struct model_refusal *error) {
    struct slice opened = {};
    if (kept.count)
        return core_engine_core_engine_open_kept(engine, url, kept, &opened, error);
    return core_engine_core_engine_open(engine, url, &opened, error);
}

static bool resized(enum verdict result) {
    return result == VERDICT_ACCEPTED || result == VERDICT_IDLE;
}

static bool open_window(struct hybrid_session *s, const struct window_args *window, struct slice *error) {
    struct core_engine_core_engine *engine = s->engine;
    uint32_t preferences = window->reduced_motion;
#if EXACT_VIEWPORT_SCHEME || !EXACT_CORE_PRODUCT
    if (s->dark)
        preferences |= 1u << 4;
#endif
    if (preferences && !resized(core_engine_core_engine_resize_preferences(engine, preferences))) {
        *error = TEXT("the window refused its initial preferences");
        return false;
    }
#if ANDROID_IBEX_CARRIER
    TRY(hybrid_ibex_open(s, window->code, error));
#else
#if EXACT_WALL_CLOCK
    if (window->code.count) {
        *error = TEXT("app.ibc requires exact-android built with --features ibex-carrier");
        return false;
    }
#endif
#if EXACT_RUST_SOURCES
    TRY(hybrid_sources_open(s, wake_window, error));
#else
    if (queries_has_app_sources(window->input.plan)) {
        *error =
            TEXT("plan declares app sources and requires exact-android built with --features ibex-carrier");
        return false;
    }
#endif
#endif
    struct safe_area_insets insets = window->insets;
    if (insets.top || insets.right || insets.bottom || insets.left) {
        enum verdict result = core_engine_core_engine_resize_with_insets(engine, s->host.viewport, insets);
        if (!resized(result)) {
            struct model_refusal_option reason = core_engine_core_engine_resize_refusal(engine);
            s->error = format("resize refused: {} {}", session_verdict_debug(result),
                              reason.some ? reason.value.detail : TEXT(""));
        }
    }
    struct slice url = window->url.length ? window->url : TEXT("/");
    struct u8_list kept = window->primary && !window->rooted ? window->kept : (struct u8_list){};
    struct model_refusal refusal = {};
    if (!open_at(engine, url, kept, &refusal)) {
        // A link from an older release may name a page that no longer exists.
        if (url.at[0] != '/' || url.length == 1 || !open_at(engine, TEXT("/"), kept, &refusal)) {
            *error = format("the window refused to open {}: {} ({})", hybrid_url_named(url),
                            model_reason_name(refusal.reason), refusal.fix);
            return false;
        }
    }
    struct slice why = {};
    if (window->navigation.count
        && !core_engine_core_engine_restore_nav_snapshot(engine, window->navigation, &why))
        s->error = s->error.length ? format("{}; {}", s->error, why) : why;
    s->shown_identity = core_engine_core_engine_shown_identity(engine);
#if EXACT_DIALOGS
    if (!core_engine_core_engine_select_dialog_commands(engine, &s->dialog_commands_enabled, &why))
        s->dialog_commands_enabled = false;
    hybrid_dialog_init(s);
#endif
#if EXACT_HREFS
    s->snapshot_auth_epoch = core_engine_core_engine_seen_auth_epoch(engine);
#endif
    hybrid_clock_start(s);
    hybrid_pump_loader(s, 0);
    return true;
}

static jlong create_window(JNIEnv *env, struct window_args window, hybrid_window_font font) {
    struct hybrid_font_sample sample = {};
    if (!hybrid_font_read(env, font, &sample))
        return 0;
    window.viewport.font = sample.points;
#if EXACT_REDUCED_MOTION
    if (!hybrid_reduced_motion(env, &window.reduced_motion))
        return 0;
#endif
    struct styled_platform *platform = hybrid_text_create(env, window.measurer);
    if (!platform)
        return 0;
    struct hybrid_session *s = NEW(struct hybrid_session);
    s->host = (struct host_inputs){window.viewport, platform, METRICS_COLUMN_WEB};
    s->app = window.app;
    s->dark = window.dark;
    s->system_dark = window.dark;
    s->waker = new_waker(env, window.waker);
#if EXACT_RUST_SOURCES
    if (!s->waker) {
        release_window(env, s);
        hybrid_refuse(env, TEXT("provide an Android owner with onAuthFenceWake()"));
        return 0;
    }
#endif
    struct slice error = {};
    bool prepared = prepare_engine(s, &window, &error);
#if ANDROID_TIER2_TEXT && EXACT_TIER2_TEXT
    if (prepared && !hybrid_tier2_install(env, s->engine, platform)) {
        prepared = false;
        error = TEXT("failed to install Tier2Shaper");
    }
#endif
    if (prepared) {
#if EXACT_WALL_CLOCK
        hybrid_wall_start(s, window.wall_clock);
#endif
        hybrid_font_stage(s->engine, &sample);
        if (open_window(s, &window, &error))
            return (jlong)(uintptr_t)hold(s);
    }
    release_window(env, s);
    if (!prepared || !window.app)
        error = format("the session refused the plan: {}", error);
    hybrid_refuse(env, error);
    return 0;
}

static jlong create_single(JNIEnv *env, struct window_args window, hybrid_window_font font, jbyteArray plan,
                           jbyteArray kept) {
    window.id = 1;
    window.primary = true;
    if (!read_plan(env, plan, false, &window.input) || !hybrid_read_bytes(env, kept, &window.kept))
        return 0;
    return create_window(env, window, font);
}

static jlong create_shared(JNIEnv *env, struct window_args window, hybrid_window_font font, jlong app,
                           jlong session_id, jboolean primary, jboolean rooted, jstring initial_url,
                           jbyteArray navigation, jbyteArray kept, jobject waker) {
    window.app = hybrid_app_get(app);
#if EXACT_ROOT_SETTINGS || EXACT_ANDROID_DELIVERY
    window.options = hybrid_app_options(app);
#endif
#if EXACT_ROOT_SETTINGS
    if (window.options && !window.options->settings) {
        hybrid_refuse(env, TEXT("persisted state requires the Android preferences store"));
        return 0;
    }
#endif
    window.id = (uint64_t)session_id;
    window.primary = primary;
    window.rooted = rooted;
    window.waker = waker;
    if (!window.app || !hybrid_read_string(env, initial_url, &window.url)
        || !hybrid_read_bytes(env, navigation, &window.navigation)
        || !hybrid_read_bytes(env, kept, &window.kept))
        return 0;
    window.input = exact_app_plan_input(window.app);
    return create_window(env, window, font);
}

#if EXACT_WALL_CLOCK || ANDROID_IBEX_CARRIER
static bool read_ibc(JNIEnv *env, jbyteArray ibc, struct u8_list *code) {
    if (!hybrid_read_bytes(env, ibc, code))
        return false;
    if (code->count)
        return true;
    hybrid_refuse(env, TEXT("empty app.ibc bytecode"));
    return false;
}
#endif

#if EXACT_WALL_CLOCK
JNIEXPORT jlong JNICALL Java_exact_android_WallClockNative_create(
    JNIEnv *env, jclass, jbyteArray plan, jlong app, jlong session_id, jboolean primary, jboolean rooted,
    jstring url, jbyteArray nav, jbyteArray kept, jbyteArray ibc, jfloat width, jfloat height,
    hybrid_window_font font, jfloat top, jfloat right, jfloat bottom, jfloat left, jboolean dark,
    jobject measurer, jobject waker, jdouble epoch_ms, jdouble utc_offset, jstring zone, jstring locale,
    jstring format_locale, jstring version, jstring build) {
    HOST_CALL;
    struct hybrid_wall_sample sample = {
        .epoch_ms = epoch_ms, .utc_offset_minutes = utc_offset, .installed_version = version && build};
    if (!hybrid_wall_read(env, &sample, zone, locale, format_locale))
        return 0;
    if (sample.installed_version
        && (!hybrid_read_string(env, version, &sample.version)
            || !hybrid_read_string(env, build, &sample.build)))
        return 0;
    struct window_args window = {.viewport = {.width = width, .height = height},
                                 .insets = {top, right, bottom, left},
                                 .dark = dark,
                                 .measurer = measurer,
                                 .wall_clock = &sample};
    if (ibc && !read_ibc(env, ibc, &window.code))
        return 0;
    if (!app) {
#if EXACT_RUST_SOURCES
        window.waker = waker;
#endif
        return create_single(env, window, font, plan, kept);
    }
    return create_shared(env, window, font, app, session_id, primary, rooted, url, nav, kept, waker);
}
#endif

#if EXACT_RUST_SOURCES
JNIEXPORT jlong JNICALL Java_exact_android_RustSources_createStandalone(
    JNIEnv *env, jclass, jbyteArray plan, jbyteArray kept, jfloat width, jfloat height,
    hybrid_window_font font, jfloat top, jfloat right, jfloat bottom, jfloat left, jboolean dark,
    jobject measurer, jobject waker) {
    HOST_CALL;
    struct window_args window = {.viewport = {.width = width, .height = height},
                                 .insets = {top, right, bottom, left},
                                 .dark = dark,
                                 .measurer = measurer,
                                 .waker = waker};
    return create_single(env, window, font, plan, kept);
}
#else
JNIEXPORT jlong JNICALL Java_exact_android_Native_createWithKept(JNIEnv *env, jclass, jbyteArray plan,
                                                                 jbyteArray kept, jfloat width, jfloat height,
                                                                 hybrid_window_font font, jfloat top,
                                                                 jfloat right, jfloat bottom, jfloat left,
                                                                 jboolean dark, jobject measurer) {
    HOST_CALL;
    struct window_args window = {.viewport = {.width = width, .height = height},
                                 .insets = {top, right, bottom, left},
                                 .dark = dark,
                                 .measurer = measurer};
    return create_single(env, window, font, plan, kept);
}
#endif

#if ANDROID_IBEX_CARRIER
JNIEXPORT jlong JNICALL Java_exact_android_IbexNative_createWithKeptAndIbc(
    JNIEnv *env, jclass, jbyteArray plan, jbyteArray kept, jbyteArray ibc, jfloat width, jfloat height,
    hybrid_window_font font, jfloat top, jfloat right, jfloat bottom, jfloat left, jboolean dark,
    jobject measurer) {
    HOST_CALL;
    struct window_args window = {.viewport = {.width = width, .height = height},
                                 .insets = {top, right, bottom, left},
                                 .dark = dark,
                                 .measurer = measurer};
    if (!read_ibc(env, ibc, &window.code))
        return 0;
    return create_single(env, window, font, plan, kept);
}

JNIEXPORT jlong JNICALL Java_exact_android_IbexNative_createInAppWithIbc(
    JNIEnv *env, jclass, jlong app, jlong session_id, jboolean primary, jboolean rooted, jstring initial_url,
    jbyteArray navigation, jbyteArray kept, jbyteArray ibc, jfloat width, jfloat height,
    hybrid_window_font font, jfloat top, jfloat right, jfloat bottom, jfloat left, jboolean dark,
    jobject measurer, jobject waker) {
    HOST_CALL;
    struct window_args window = {.viewport = {.width = width, .height = height},
                                 .insets = {top, right, bottom, left},
                                 .dark = dark,
                                 .measurer = measurer};
    if (!read_ibc(env, ibc, &window.code))
        return 0;
    return create_shared(env, window, font, app, session_id, primary, rooted, initial_url, navigation, kept,
                         waker);
}
#endif

static jlong create_app(JNIEnv *env, jbyteArray plan, struct root_settings *settings) {
    struct plan_input input = {};
    if (!read_plan(env, plan, true, &input))
        return 0;
    struct session_app *app = session_app_new(input);
#if EXACT_ROOT_SETTINGS || EXACT_ANDROID_DELIVERY
    struct hybrid_app *options = BOX((struct hybrid_app){.app = &app->app});
#if EXACT_ROOT_SETTINGS
    options->settings = settings;
#else
    (void)settings;
#endif
    return (jlong)(uintptr_t)hold(options);
#else
    (void)settings;
    return (jlong)(uintptr_t)hold(&app->app);
#endif
}

JNIEXPORT jlong JNICALL Java_exact_android_Native_appCreate(JNIEnv *env, jclass, jbyteArray plan) {
    HOST_CALL;
    return create_app(env, plan, nullptr);
}

#if EXACT_ROOT_SETTINGS
JNIEXPORT jlong JNICALL Java_exact_android_SettingsNative_createApp(JNIEnv *env, jobject preferences,
                                                                   jbyteArray plan) {
    HOST_CALL;
    struct root_settings *store = hybrid_settings(env, preferences);
    if (!store) {
        hybrid_refuse(env, TEXT("cannot attach the Android preferences store"));
        return 0;
    }
    return create_app(env, plan, store);
}
#endif

#if EXACT_ANDROID_DELIVERY
JNIEXPORT void JNICALL Java_exact_android_ExactDelivery_bindRelease(JNIEnv *, jobject, jlong handle,
                                                                   jlong sequence) {
    HOST_CALL;
    if (handle)
        hybrid_app_options(handle)->release_sequence = (uint64_t)sequence;
}
#endif

JNIEXPORT void JNICALL Java_exact_android_Native_appDestroy(JNIEnv *, jclass, jlong handle) {
    HOST_CALL;
    if (handle) {
        let_go((void *)(uintptr_t)handle);
        collect_soon();
    }
}

JNIEXPORT jlong JNICALL Java_exact_android_Native_createInApp(
    JNIEnv *env, jclass, jlong app, jlong session_id, jboolean primary, jboolean rooted, jstring initial_url,
    jbyteArray navigation, jbyteArray kept, jfloat width, jfloat height, hybrid_window_font font, jfloat top,
    jfloat right, jfloat bottom, jfloat left, jboolean dark, jobject measurer, jobject waker) {
    HOST_CALL;
    struct window_args window = {.viewport = {.width = width, .height = height},
                                 .insets = {top, right, bottom, left},
                                 .dark = dark,
                                 .measurer = measurer};
    return create_shared(env, window, font, app, session_id, primary, rooted, initial_url, navigation, kept,
                         waker);
}

JNIEXPORT jbyteArray JNICALL Java_exact_android_Native_takeKept(JNIEnv *env, jclass, jlong handle) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return nullptr;
    struct u8_list_option kept = core_engine_core_engine_take_kept(s->engine);
    return kept.some ? hybrid_bytes(env, kept.value) : nullptr;
}

JNIEXPORT jstring JNICALL Java_exact_android_Native_lastError(JNIEnv *env, jclass, jlong handle) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    return hybrid_string(env, s ? TAKE(&s->error) : TEXT(""));
}

JNIEXPORT void JNICALL Java_exact_android_Native_destroy(JNIEnv *env, jclass, jlong handle) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (s) {
        release_window(env, s);
        let_go(s);
    }
}
#endif
