// Android hybrid DEX and JNI selection (LLP 1224.000 D3).
#include "apk-jni.h"
#include "apk-assets.h"
#include "apk-symbols.h"
#include "../modules/modules.h"

struct jni {
    struct slice_set dex;
    struct slice_set methods;
    struct slice native_view_symbol;
    bool markdown;
};

// Read-only data markers and weak or global text exports have distinct roles.
static struct jni read_jni(struct slice_set dex, struct slice symbols) {
    struct jni host = {.dex = dex};
    EACH (line, slice_lines(symbols)) {
        struct slice name;
        char kind;
        if (!apk_nm_symbol(*line, &kind, &name))
            continue;
        if (kind == 'T' || kind == 'W')
            slice_set_add(&host.methods, name);
        if (kind == 'R' && slice_is(name, "EXACT_MARKDOWN"))
            host.markdown = true;
        if (!host.native_view_symbol.length && slice_starts(name, TEXT("Java_exact_android_ExactNativeViewHost_")))
            host.native_view_symbol = name;
    }
    return host;
}

static bool scene_wire(const struct plan *plan, struct slice_set dex, struct slice_list names, struct slice *error) {
    if (slice_list_has(names, TEXT("EXACT_CHILD_ORDER")) != slice_set_has(dex, TEXT("exact.android.ChildOrder"))) {
        *error = TEXT("Android library and DEX disagree on child order. Rebuild both together.");
        return false;
    }
    bool scheme = android_viewport_scheme(plan) || slice_list_has(names, TEXT("EXACT_RELOADABLE"));
    if (scheme != slice_list_has(names, TEXT("Java_exact_android_WindowScheme_setDark"))
        || scheme != slice_set_has(dex, TEXT("exact.android.WindowScheme"))
        || slice_set_has(dex, TEXT("exact.android.WindowSchemeStubKt"))) {
        *error = TEXT("Rebuild the Android library and DEX together for this plan's colour scheme.");
        return false;
    }
    static const struct {
        bool (*required)(const struct plan *);
        struct slice marker, reader, description;
    } pairs[] = {
        {android_material_backdrop, TEXT("EXACT_MATERIAL_BACKDROP"), TEXT("exact.android.MaterialBackdrop"),
         TEXT("the material backdrop")},
        {android_bound_shapes, TEXT("EXACT_BOUND_SHAPES"), TEXT("exact.android.BoundShapes"), TEXT("bound SVG shapes")},
        {android_bound_dashes, TEXT("EXACT_BOUND_DASHES"), TEXT("exact.android.BoundDashes"), TEXT("bound SVG dashes")},
    };
    for (size_t i = 0; i < sizeof pairs / sizeof *pairs; i++) {
        bool required = pairs[i].required(plan);
        if (required != slice_list_has(names, pairs[i].marker) || required != slice_set_has(dex, pairs[i].reader)) {
            *error = format("Android plan, library and DEX disagree on {}. Rebuild the host for this plan.",
                            pairs[i].description);
            return false;
        }
    }
    return true;
}

static bool check_protocol(const struct apk_expected *expected, struct slice_set dex, struct slice_list names,
                           struct slice *error) {
    if (slice_set_has(dex, TEXT("exact.android.ExactDocumentActivity")) != expected->document) {
        *error = TEXT("Android protocol routes and windows disagree with the document activity in DEX");
        return false;
    }
    if (!expected->pushes && !expected->routes)
        return true;
    static const struct slice methods[] = {
        TEXT("Java_exact_android_Native_appCreate"),
        TEXT("Java_exact_android_Native_createInApp"),
        TEXT("Java_exact_android_Native_open"),
    };
    for (size_t i = 0; i < sizeof methods / sizeof *methods; i++) {
        if (!slice_list_has(names, methods[i])) {
            *error = format("Android protocol routes and push need {} in {}", methods[i], APK_HYBRID_LIB);
            return false;
        }
    }
    return true;
}

static bool check_no_bytecode(const struct apk_options *options, struct slice_set dex,
                              struct slice_list names, struct slice *error) {
    if (slice_set_has(dex, TEXT("exact.android.IbexNative"))) {
        *error = TEXT("non-ibc APK DEX leaked exact.android.IbexNative (violates P9)");
        return false;
    }
    if (!options->all_features) {
        EACH (name, names) {
            if (slice_starts(*name, TEXT("Java_exact_android_IbexNative_"))) {
                *error = format("non-ibc APK {} leaked JNI export {} (violates P9)", APK_HYBRID_LIB, *name);
                return false;
            }
        }
    }
    return true;
}

static bool palette(bool required, struct slice_set dex, struct slice *error) {
    if (required) {
        if (slice_set_has(dex, TEXT("exact.android.DynamicPaletteNative")))
            return true;
        *error = TEXT("dynamic-colour APK DEX is missing exact.android.DynamicPaletteNative");
        return false;
    }
    static const struct slice classes[] = {
        TEXT("exact.android.DynamicPaletteNative"), TEXT("exact.android.ExactDynamicPalette"),
    };
    for (size_t i = 0; i < sizeof classes / sizeof *classes; i++) {
        if (slice_set_has(dex, classes[i])) {
            *error = format("non-dynamic-colour APK DEX leaked {} (violates P9 zero-cost isolation)", classes[i]);
            return false;
        }
    }
    return true;
}

static bool present(struct slice_set actual, struct slice item, bool required, const char *kind, struct slice *error) {
    if (slice_set_has(actual, item) == required)
        return true;
    *error = format("{} {} {}", required ? "add" : "remove", kind, item);
    return false;
}

static bool product(const struct jni *host, const struct plan *plan, bool host_dev, struct slice *error) {
    bool controller = host_dev || android_gestures(plan);
    if (slice_set_has(host->dex, TEXT("exact.android.GestureController$StyleSlot")) != controller) {
        *error = format("{} the DEX gesture controller for this plan", controller ? "add" : "remove");
        return false;
    }
    TRY(present(host->methods, TEXT("Java_exact_android_Native_gestureCreate"), controller, "JNI export", error));
    TRY(present(host->methods, TEXT("Java_exact_android_Native_gestureSetBoxStyle"), controller, "JNI export", error));
    if (!host->markdown && select_markdown(plan)) {
        *error = TEXT("Rebuild the Android library with Markdown for this plan.");
        return false;
    }
    return true;
}

static bool open_url(void *, struct slice name, uint64_t arity) {
    return arity == 1 && slice_is(name, "openURL");
}

static bool clipboard(const struct jni *host, bool html, struct slice *error) {
    TRY(present(host->dex, TEXT("exact.modules.exact_clipboard.ExactClipboardSanitizer"), html, "DEX class", error));
    EACH (name, host->methods) {
        if (slice_starts(*name, TEXT("exact_clipboard_"))
            || slice_is(*name, "Java_exact_modules_exact_1clipboard_ExactClipboardSanitizer_sanitizePng")) {
            *error = format("remove unused clipboard export {}", *name);
            return false;
        }
    }
    TRY(present(host->methods, TEXT("Java_exact_modules_exact_1clipboard_ExactClipboardSanitizer_sanitizeHtml"),
                html, "JNI export", error));
    return present(host->methods, TEXT("Java_exact_modules_exact_1clipboard_ExactClipboardSanitizer_plainText"),
                   html, "JNI export", error);
}

static bool bridges(const struct jni *host, const struct plan *plan, bool calls, bool all_features,
                    struct slice *error) {
    bool delivery = slice_set_has(host->dex, TEXT("exact.android.ExactDeliveryApplication"));
    bool wall_clock = select_wall_clock(plan) || select_bundle_version(plan);
    bool sounds = apk_sounds_required(plan);
    bool share = select_share(plan);
    const struct {
        const char *name;
        bool required;
        const char *methods[3];
    } classes[] = {
        {"ProgressKt", select_progress(plan), {}},
        {"ProgressStubKt", false, {}},
        {"TogglesKt", select_toggles(plan), {}},
        {"TogglesStubKt", false, {}},
        {"SliderKt", select_slider(plan), {}},
        {"SliderStubKt", false, {}},
        {"SpinbuttonKt", select_own_spinbutton(plan), {}},
        {"SpinbuttonStubKt", false, {}},
        {"ButtonValueKt", select_button_value(plan), {}},
        {"ButtonValueStubKt", false, {}},
        {"ExactPickerHost", select_date_picker(plan), {}},
        {"ExactPickerHostStubKt", false, {}},
        {"TimePickerKt", select_time_picker(plan), {}},
        {"TimePickerStubKt", false, {}},
        {"SelectHost", select_select(plan), {}},
        {"SelectMenuStubKt", false, {}},
        {"KeyframesNative", select_keyframes(plan), {"play"}},
        {"KeyframesStubKt", false, {}},
        {"ExitNative", select_exit_motion(plan), {"play", "sample", "end"}},
        {"ExitMotionStubKt", false, {}},
        {"PlacementNative", select_list_placement(plan), {"scale", "answer", "scroll"}},
        {"SettingsNative", select_root_settings(plan), {"createApp"}},
        {"ExactDelivery", delivery, {"bindRelease"}},
        {"LocalCalls", calls, {"take", "complete", "sample"}},
        {"app.GeneratedLocalCalls", calls, {}},
        {"orientation.OrientationNative", select_orientationlock(plan), {"observe"}},
        {"power.WakeNative", select_wakelock(plan), {"takeDelta"}},
        {"PageNative", select_page(plan), {"set"}},
        {"ExactPageStubKt", false, {}},
        {"PlayerNative", select_player_events(plan), {"report"}},
        {"PlayerReportsStubKt", false, {}},
        {"MediaSeekStubKt", false, {}},
        {"MotionTransactionStubKt", false, {}},
        {"PlaybackLevelStubKt", false, {}},
        {"VideoAlphaStubKt", false, {}},
        {"PictureNative", select_video_picture(plan), {"unavailable"}},
        {"VideoPictureStubKt", false, {}},
        {"VideoPosterStubKt", false, {}},
        {"SchemeNative", select_set_scheme(plan), {"take"}},
        {"AppSchemeStubKt", false, {}},
        {"MotionNative", select_reduced_motion(plan), {"set"}},
        {"MotionPreferenceStubKt", false, {}},
        {"WallClockNative", wall_clock, {"create", "refresh"}},
        {"HapticNative", select_haptic_commands(plan), {"take"}},
        {"HapticsStubKt", false, {}},
        {"SoundNative", sounds, {"take", "files"}},
        {"SoundOutput", sounds, {}},
        {"SoundsStubKt", false, {}},
        {"OpenUrlNative", share || queries_any_command(plan, open_url, nullptr), {"take"}},
        {"ShareKt", share, {}},
        {"ShareStubKt", false, {}},
    };
    for (size_t i = 0; i < sizeof classes / sizeof *classes; i++) {
        bool required = classes[i].required;
        if (all_features && !required)
            continue;
        struct slice name = format("exact.android.{}", classes[i].name);
        TRY(present(host->dex, name, required, "DEX class", error));
        if (!classes[i].methods[0])
            continue;
        struct slice prefix = slice_replace(name, TEXT("."), TEXT("_"));
        for (size_t j = 0; j < 3 && classes[i].methods[j]; j++) {
            struct slice symbol = format("Java_{}_{}", prefix, classes[i].methods[j]);
            TRY(present(host->methods, symbol, required, "JNI export", error));
        }
    }
    bool html = false;
    EACH (module, plan->modules) {
        struct slice id = plan_str(plan, module->package);
        if (slice_starts(id, TEXT("local/")) && slice_equal(local_provider_interface(id), CLIPBOARD_PACKAGE_ID)
            && slice_equal(plan_str(plan, module->declared), WRITE_HTML)) {
            html = true;
            break;
        }
    }
    return clipboard(host, html, error);
}

static bool leaked_view_class(struct slice name, bool calls, bool overflow, bool all_features) {
    struct slice outer;
    if (!slice_split_once(name, TEXT("$"), &outer, nullptr))
        outer = name;
    if (!slice_strip_prefix(outer, TEXT("exact.android."), &outer))
        return false;
    if (slice_in(outer, "SceneOverflowIndex", "SceneOverflowKt"))
        return !overflow && !all_features;
    // A call-only provider still needs the shared Kotlin module API.
    if (slice_in(outer, "ExactModule", "ExactNativeInstance", "ExactNativeEvents", "ExactModuleEntry",
                 "ExactModuleContext", "ExactTicket", "ExactFrameTick", "ExactPermissionDenied",
                 "ExactNativeFactory", "ExactNativeApiKt"))
        return !calls;
    return slice_in(outer, "ExactNativeViewHost", "ExactNativeContainer", "app.GeneratedExactModuleEntry",
                    "ExactNativeViewHostStubKt", "ExactNativeViewHostKt", "ExactNativeViewWireKt",
                    "NativeViewGeometryKt", "NativeViewBackdropKt", "NativeViewSpec", "SharedNativeModuleState",
                    "NativeViewProjection", "ParsedNativeViewTail", "NativeAffine2D", "NativeContainerAxMode",
                    "BackdropClipOutScratch", "SceneOverflowStubKt", "OcclusionSyncCache", "OcclusionSyncCacheKt");
}

static bool native_views(const struct jni *host, const struct apk_options *options, const struct apk_expected *expected,
                         const struct plan *plan, bool calls, struct slice *error) {
    bool views = expected->local_views;
    EACH (node, plan->nodes) {
        if (node->node_type == GENERATED_NODE_TYPE_NATIVE_VIEW) {
            views = true;
            break;
        }
    }
    if (options->expect_native_views.some && views != options->expect_native_views.value) {
        *error = format("plan native-view usage ({}) disagrees with verify-hybrid expectation ({})",
                        views, options->expect_native_views.value);
        return false;
    }
    bool overflow = views || select_scene_overflow(plan);
    if (overflow && !slice_set_has(host->dex, TEXT("exact.android.SceneOverflowIndex"))) {
        *error = TEXT("Scrolling or native views require DEX class exact.android.SceneOverflowIndex");
        return false;
    }
    if (views) {
        static const struct slice classes[] = {
            TEXT("exact.android.ExactNativeViewHost"), TEXT("exact.android.ExactModule"),
            TEXT("exact.android.ExactNativeInstance"), TEXT("exact.android.ExactNativeEvents"),
            TEXT("exact.android.ExactNativeContainer"), TEXT("exact.android.ExactModuleEntry"),
            TEXT("exact.android.app.GeneratedExactModuleEntry"),
        };
        for (size_t i = 0; i < sizeof classes / sizeof *classes; i++) {
            if (!slice_set_has(host->dex, classes[i])) {
                *error = format("native-view APK DEX is missing {}", classes[i]);
                return false;
            }
        }
        struct slice capability = TEXT("Java_exact_android_ExactNativeViewHost_nativeCapability");
        if (!slice_set_has(host->methods, capability)) {
            *error = format("native-view {} is missing dynamic export {}"
                            "; rebuild with --cfg exact_native_views", APK_HYBRID_LIB, capability);
            return false;
        }
    } else {
        EACH (name, host->dex) {
            if (leaked_view_class(*name, calls, overflow, options->all_features)) {
                *error = format("non-native-view APK DEX leaked {} (violates P9 zero-native-view isolation)", *name);
                return false;
            }
        }
        if (host->native_view_symbol.length) {
            *error = format("non-native-view {} leaked dynamic symbol {} (violates P9 zero-native-view isolation)",
                            APK_HYBRID_LIB, host->native_view_symbol);
            return false;
        }
    }
    if (expected->unstripped_has_views.some && expected->unstripped_has_views.value != views) {
        *error = views ? TEXT("native-view libexact_android.so is missing exact_android::native_views symbols"
                              "; rebuild with --cfg exact_native_views")
                       : TEXT("non-native-view libexact_android.so leaked exact_android::native_views symbols"
                              " (violates P9 zero-native-view isolation)");
        return false;
    }
    return true;
}

static bool world_surface(struct slice world, struct slice_set dex, struct slice *error) {
    struct slice surface = TEXT("dev.exact.shell.ExactWorldSurface");
    if (world.length) {
        if (slice_set_has(dex, surface))
            return true;
        *error = format("world app {:?} DEX is missing {}", world, surface);
        return false;
    }
    struct slice glyphs = TEXT("dev.exact.shell.ExactWorldGlyphs");
    if (slice_set_has(dex, surface) || slice_set_has(dex, glyphs)) {
        *error = format("non-world APK DEX leaked {} (violates P9 zero-world isolation)",
                        slice_set_has(dex, surface) ? surface : glyphs);
        return false;
    }
    return true;
}

bool apk_check_jni(const struct apk_options *options, const struct apk_expected *expected,
                   const struct plan *plan, struct slice_set dex, struct slice symbols, struct slice *error) {
    const struct slice *exports = slice_slice_map_get(expected->exports, APK_HYBRID_LIB);
    if (!exports) {
        *error = format("missing dynamic exports for {}", APK_HYBRID_LIB);
        return false;
    }
    struct slice_list names = apk_export_names(*exports);
    TRY(scene_wire(plan, dex, names, error));
    TRY(check_protocol(expected, dex, names, error));
    TRY(check_no_bytecode(options, dex, names, error));
    TRY(palette(options->expect_dynamic_colours, dex, error));

    bool calls = expected->local_calls || plan_account_call(plan).some;
    EACH (module, plan->modules) {
        if (slice_starts(plan_str(plan, module->package), TEXT("local/"))) {
            calls = true;
            break;
        }
    }
    struct jni host = read_jni(dex, symbols);
    TRY(product(&host, plan, options->host_dev, error));
    TRY(bridges(&host, plan, calls, options->all_features, error));
    TRY(native_views(&host, options, expected, plan, calls, error));
    return world_surface(expected->world, dex, error);
}
