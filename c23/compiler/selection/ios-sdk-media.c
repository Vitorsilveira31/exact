// modules/schema/src/local/apple.rs and modules/packages/{media,notifications}/src/lib.rs
#include "ios-providers.h"
#include "mobile-media.h"
#include "apk-modules.h"

static bool has_slice(const struct module_schema *schema, struct slice name) {
    EACH (part, schema->slices)
        if (slice_equal(part->name, name))
            return true;
    return false;
}

static void recording_schema(struct module_schema *schema) {
    struct provider_decl provider = ios_provider(TEXT("AVCaptureSession"), RECEIPT_CLASS_ATTENDED);
    mobile_media_schema(schema, provider, true, true, true, true);
    EACH (part, schema->slices) {
        struct bundle_contribution_list contributions = {};
        EACH (permission, part->contributions) {
            if (permission->kind != BUNDLE_CONTRIBUTION_ANDROID_PERMISSION) {
                PUSH(&contributions, *permission);
                continue;
            }
            bool camera = slice_is(permission->android_permission.name, "android.permission.CAMERA");
            struct bundle_contribution purpose = {
                .kind = BUNDLE_CONTRIBUTION_INFO_PLIST,
                .info_plist = {
                    camera ? TEXT("NSCameraUsageDescription") : TEXT("NSMicrophoneUsageDescription"),
                    camera ? TEXT("Capture photos and video.") : TEXT("Record audio."),
                },
            };
            PUSH(&contributions, purpose);
            PUSH(&contributions, *permission);
        }
        part->contributions = contributions;
    }
    // Muting shares the movie capture resources, but needs no new foreground activation.
    EACH (op, schema->operations) {
        if (!slice_equal(op->name, START_VIDEO))
            continue;
        struct operation_decl mute = *op;
        mute.name = MUTE_VIDEO;
        mute.requires_foreground = mute.requires_user_activation = false;
        mute.errors = TEXTS(TEXT("NotRecording"));
        mute.args = (struct field_decl_list){};
        PUSH(&mute.args, {TEXT("muted"), {.kind = TYPE_REF_BOOL}, false, TEXT("True for silence.")});
        mute.doc = TEXT("Silence or restore microphone samples in the movie.");
        PUSH(&schema->operations, mute);
        break;
    }
}

static bool recording(struct slice app, const struct plan *plan, struct slice id,
                      struct ios_sdk *out, struct slice *error) {
    struct module_schema *schema = &out->schema;
    recording_schema(schema);
    TRY(ios_linked_slice(plan, id, schema, mobile_media_declaration(), error));
    struct json manifest;
    TRY(apk_module_manifest(app, &manifest, error));
    bool control = json_get(&manifest, TEXT("controls")) != nullptr;
    bool playback = has_slice(schema, PLAYBACK);
    bool capture = !playback || schema->slices.count > 1;
    bool audio = has_slice(schema, MODULES_MEDIA_AUDIO);
    if (capture) {
        PUSH(&out->sources, TEXT("ExactMedia.swift"));
        PUSH(&out->sources, control ? TEXT("ControlProvider.swift") : TEXT("RecordingProvider.swift"));
    } else {
        PUSH(&out->sources, TEXT("PlaybackProvider.swift"));
    }
    if (audio) {
        PUSH(&out->sources, TEXT("Voice.swift"));
        PUSH(&out->sources, TEXT("VoiceProvider.swift"));
    }
    if (has_slice(schema, VIDEO)) {
        PUSH(&out->sources, TEXT("Movie.swift"));
        PUSH(&out->sources, TEXT("VideoProvider.swift"));
        if (!audio)
            PUSH(&out->sources, TEXT("MovieProvider.swift"));
    } else if (capture && !control) {
        PUSH(&out->sources, TEXT("AudioProvider.swift"));
    }
    EACH (stream, schema->streams)
        if (slice_equal(stream->name, MEDIA_LEVEL))
            PUSH(&out->sources, TEXT("RecordingLevel.swift"));
    if (playback)
        PUSH(&out->sources, TEXT("PlaybackLevel.swift"));
    return true;
}

static void badge(struct module_schema *schema) {
    struct slice_decl part = {
        .name = TEXT("badge"),
        .link_unit = TEXT("exact_pkg_notifications_badge"),
        .doc = TEXT("The number on the app's icon."),
    };
    PUSH(&part.grants, {.kind = GRANT_SPEC_CAPABILITY, .capability = {TEXT("notifications.deliver")}});
    PUSH(&schema->slices, part);
    struct operation_decl op = {
        .name = TEXT("setAppBadge"),
        .slice = part.name,
        .affinity = EXECUTION_AFFINITY_MAIN,
        .result = {.kind = TYPE_REF_UNIT},
        .errors = TEXTS(TEXT("PermissionDenied"), TEXT("Unavailable")),
        .contention = CONTENTION_POLICY_QUEUE,
        .grants = part.grants,
        .doc = TEXT("Show a number on the app's icon."),
    };
    struct type_ref count = {.kind = TYPE_REF_INT, .int_ = {{true, 0}, {true, INT32_MAX}}};
    PUSH(&op.args, {TEXT("count"), count, false, TEXT("The number to show. Zero clears it.")});
    PUSH(&schema->operations, op);
    op.name = TEXT("clearAppBadge");
    op.args = (struct field_decl_list){};
    op.doc = TEXT("Clear the number on the app's icon.");
    PUSH(&schema->operations, op);
}

static bool notifications(const struct plan *plan, struct slice id, struct ios_sdk *out, struct slice *error) {
    struct provider_decl provider = ios_provider(TEXT("UNUserNotificationCenter"), RECEIPT_CLASS_UNATTENDED);
    struct target_support *target = &provider.targets.at[0];
    target->refusal_reason = (struct slice_option){true, TEXT("Remove pushEvents() on iOS. Use it on the web.")};
    PUSH(&target->predicates, {SLICE_PREDICATE, TEXTS(TEXT("local"), TEXT("dismiss"), TEXT("push"), TEXT("badge"))});
    struct module_schema *schema = &out->schema;
    mobile_notifications_schema(schema, provider, true, true);
    badge(schema);
    mobile_notifications_push(schema);
    struct modules_shape_decl event = {
        .name = TEXT("PushEvent"),
        .doc = TEXT("A visible push or a notification click in an open page."),
    };
    struct type_ref text = {.kind = TYPE_REF_STRING, .string.max_bytes = {true, 4096}};
    EACH (field, TEXTS(TEXT("kind"), TEXT("title"), TEXT("body"), TEXT("tag"), TEXT("action"),
                       TEXT("data"), TEXT("navigate")))
        PUSH(&event.fields, {*field, text, false, TEXT("")});
    PUSH(&schema->shapes, event);
    TRY(ios_linked_slice(plan, id, schema, mobile_notifications_declaration(), error));
    if (has_slice(schema, TEXT("local"))) {
        PUSH(&out->sources, TEXT("ExactNotifications.swift"));
        PUSH(&out->sources, TEXT("NotificationProvider.swift"));
    } else {
        PUSH(&out->sources, TEXT("PushOnly.swift"));
    }
    if (has_slice(schema, TEXT("dismiss")))
        PUSH(&out->sources, TEXT("CancelProvider.swift"));
    if (has_slice(schema, TEXT("push")))
        PUSH(&out->sources, TEXT("PushProvider.swift"));
    if (has_slice(schema, TEXT("badge")))
        PUSH(&out->sources, TEXT("BadgeProvider.swift"));
    return true;
}

bool ios_sdk_media(struct slice app, const struct plan *plan, struct slice id, struct ios_sdk *out,
                   struct slice *error) {
    *out = (struct ios_sdk){};
    struct slice package = local_provider_interface(id);
    if (slice_equal(package, MEDIA_PACKAGE_ID))
        return recording(app, plan, id, out, error);
    if (slice_equal(package, NOTIFICATIONS))
        return notifications(plan, id, out, error);
    *error = format("No iOS provider for {}", id);
    return false;
}
