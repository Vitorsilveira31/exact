// modules/packages/media/src/lib.rs and modules/schema/src/local.rs
#include "apk-stage-media.h"
#include "mobile-media.h"
#include "apk-provider-schema.h"
#include "../core-plan/core-plan.h"

static const char media_declaration[] = {
#embed "../../../modules/registry/declarations/media.json"
};

// A computed id may refer to any audio. A literal id has to match a specific node.
static struct slice_option playback_id(const struct plan *plan, const struct resources_row *resource) {
    struct slice_option id = {};
    for (uint32_t i = 0; i < resource->args.len; i++) {
        struct plan_code expr = plan->args.at[resource->args.start + i].expr;
        struct u8_list code = plan_read_code_at(plan, expr).first;
        EACH (step, bytecode_instructions_of(code)) {
            if (!step->ok)
                return (struct slice_option){};
            if (step->value.op == OPCODE_STR && !id.some)
                id = (struct slice_option){true,
                                           plan_str(plan, (struct str_id){(uint32_t)step->value.args.at[0]})};
            else if (step->value.op != OPCODE_RECORD && step->value.op != OPCODE_RETURN)
                return (struct slice_option){};
        }
    }
    return id;
}

static bool has_audio(const struct plan *plan, struct slice_option id) {
    EACH (node, plan->nodes) {
        if (!media_is_audio(plan, node))
            continue;
        EACH_BACK (binding, sites_node_bindings(plan, node)) {
            if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_ID))
                continue;
            struct slice_option own = native_tables_literal_string(plan, binding->expr);
            if (!id.some || !own.some || slice_equal(id.value, own.value))
                return true;
            break;
        }
    }
    return false;
}

static bool playback_valid(const struct plan *plan, struct slice *error) {
    EACH (row, plan->modules) {
        if (!slice_equal(plan_str(plan, row->declared), PLAYBACK_LEVEL)
            || !slice_equal(local_provider_interface(plan_str(plan, row->package)), MEDIA_PACKAGE_ID))
            continue;
        struct str_id source = plan->sources.at[row->source].name;
        EACH (resource, plan->resources) {
            if (resource->source.value == source.value && !has_audio(plan, playback_id(plan, resource))) {
                *error = TEXT("playbackLevel needs a sound. Pass the id of an audio.");
                return false;
            }
        }
        break;
    }
    return true;
}

static struct type_ref count_type(int64_t min) {
    return (struct type_ref){.kind = TYPE_REF_INT, .int_.min = {true, min}};
}

static struct type_ref text_type(uint32_t max) {
    return (struct type_ref){.kind = TYPE_REF_STRING, .string.max_bytes = {true, max}};
}

static struct type_ref rate_type(double min) {
    return (struct type_ref){.kind = TYPE_REF_FLOAT, .float_.min = {true, min}};
}

static void recording_types(struct module_schema *schema) {
    struct modules_shape_decl output = {.name = TEXT("RecordingOutput"),
                                        .doc = TEXT("Completed media recording.")};
    PUSH(&output.fields,
         APK_FIELD("durationMs", count_type(0), false, "Total captured duration in milliseconds."));
    PUSH(&output.fields, APK_FIELD("fragmentedMp4", (struct type_ref){.kind = TYPE_REF_BOOL}, false,
                                   "Whether crash-safe fragmented MP4 framing was written."));
    PUSH(&output.fields,
         APK_FIELD("path", text_type(128), true, "Temporary app file until removal or session end."));
    PUSH(&output.fields,
         APK_FIELD("width", count_type(1), true, "Width of the upright picture in pixels, on Android."));
    PUSH(&output.fields,
         APK_FIELD("height", count_type(1), true, "Height of the upright picture in pixels, on Android."));
    PUSH(&output.fields,
         APK_FIELD("frameRate", rate_type(0), true, "Frames per second that the file holds, on Android."));
    PUSH(&output.fields, APK_FIELD("size", count_type(1), true, "Bytes of the movie file, on Android."));
    PUSH(&schema->shapes, output);
    PUSH(&schema->enums, {TEXT("AudioCodec"), TEXTS(TEXT("rfc6716-voice"), TEXT("aac"), TEXT("pcm16")),
                          TEXT("Audio recording codec.")});
    PUSH(&schema->enums, {TEXT("VideoFacingMode"), TEXTS(TEXT("user"), TEXT("environment")),
                          TEXT("The direction that a camera faces.")});
}

static struct field_decl_list video_options(void) {
    struct field_decl_list args = {};
    PUSH(&args,
         APK_FIELD("facingMode", apk_named(TEXT("VideoFacingMode")), true, "The camera, `user` by default."));
    PUSH(&args,
         APK_FIELD("width", count_type(1), true, "Pixels of the picture with the device on its side."));
    PUSH(&args,
         APK_FIELD("height", count_type(1), true, "Pixels of the picture with the device on its side."));
    PUSH(&args, APK_FIELD("frameRate", rate_type(1), true, "Frames per second."));
    PUSH(&args, APK_FIELD("maxDuration", count_type(1), true,
                          "Milliseconds after which the recording ends, at most ten minutes."));
    return args;
}

static void capability(struct slice_decl *part, struct slice grant, struct slice permission) {
    PUSH(&part->grants, {.kind = GRANT_SPEC_CAPABILITY, .capability = {grant}});
    PUSH(&part->contributions,
         {.kind = BUNDLE_CONTRIBUTION_ANDROID_PERMISSION, .android_permission = {permission}});
}

static void recording(struct module_schema *schema, bool video) {
    struct slice_decl part = {
        .name = video ? VIDEO : MODULES_MEDIA_AUDIO,
        .link_unit = video ? TEXT("exact_pkg_media_video") : TEXT("exact_pkg_media_audio"),
        .shared_rust_core = {true, TEXT("exact-pkg-media")},
        .doc = video ? TEXT("Camera and microphone recorded together on one capture clock.")
                     : TEXT("Audio recording (zero camera grants).")};
    capability(&part, TEXT("media.microphone"), TEXT("android.permission.RECORD_AUDIO"));
    if (video)
        capability(&part, TEXT("media.camera"), TEXT("android.permission.CAMERA"));
    PUSH(&schema->slices, part);
    struct operation_decl start = {
        .name = video ? START_VIDEO : MODULES_MEDIA_START,
        .slice = part.name,
        .affinity = EXECUTION_AFFINITY_POOL,
        .result = {.kind = TYPE_REF_UNIT},
        .errors = TEXTS(TEXT("AlreadyRecording"), TEXT("PermissionDenied"), TEXT("Unavailable")),
        .coordinators = TEXTS(TEXT("audio-capture-session")),
        .contention = CONTENTION_POLICY_BUSY,
        .grants = part.grants,
        .requires_user_activation = video,
        .requires_foreground = video,
        .doc = video ? TEXT("Start a movie with microphone audio.")
                     : TEXT("Start audio-only recording without touching camera slice."),
    };
    if (video) {
        start.args = video_options();
        PUSH(&start.resources, {MEDIA_PACKAGE_ID, TEXT("camera")});
    }
    PUSH(&start.resources, {MEDIA_PACKAGE_ID, TEXT("microphone")});
    struct operation_decl stop = start;
    stop.name = video ? STOP_VIDEO : MEDIA_STOP;
    stop.args = (struct field_decl_list){};
    stop.result = apk_named(TEXT("RecordingOutput"));
    stop.errors = TEXTS(TEXT("NotRecording"), TEXT("DurationExceeded"), TEXT("PayloadTooLarge"),
                        TEXT("RecordingFailed"));
    stop.requires_foreground = stop.requires_user_activation = false;
    stop.doc = video ? TEXT("Finish both tracks and return the temporary MP4.")
                     : TEXT("Finish the recording and return its metadata and available app file.");
    PUSH(&schema->operations, start);
    PUSH(&schema->operations, stop);
}

static void level_stream(struct module_schema *schema, bool playback) {
    struct stream_decl stream = {
        .name = playback ? PLAYBACK_LEVEL : MEDIA_LEVEL,
        .slice = playback ? PLAYBACK : MODULES_MEDIA_AUDIO,
        .item = {.kind = TYPE_REF_FLOAT, .float_ = {{true, 0}, {true, 1}}},
        .contract = {.kind = STREAM_CONTRACT_LATEST_VALUE, .latest_value = {60}},
        .doc = playback ? TEXT("Linear peak amplitude of a playing `audio`, zero while it is silent.")
                        : TEXT("Linear peak amplitude of the active recording, zero while idle."),
    };
    if (playback)
        PUSH(&stream.args, APK_FIELD("id", text_type(1024), false, "The `id` of an `audio`."));
    else
        PUSH(&stream.grants, {.kind = GRANT_SPEC_CAPABILITY, .capability = {TEXT("media.microphone")}});
    PUSH(&schema->streams, stream);
}

bool apk_stage_media_schema(const struct plan *plan, struct slice id, struct module_schema *schema,
                            struct slice *error) {
    TRY(playback_valid(plan, error));
    struct slice digest = apk_declaration_digest(mobile_media_declaration());
    bool audio = false, meter = false, video = false, playback = false;
    EACH (row, plan->modules) {
        if (!slice_equal(plan_str(plan, row->package), id))
            continue;
        struct slice name = plan_str(plan, row->declared), part;
        bool live = slice_equal(name, MEDIA_LEVEL) || slice_equal(name, PLAYBACK_LEVEL);
        if (slice_equal(name, MODULES_MEDIA_START) || slice_equal(name, MEDIA_STOP)
            || slice_equal(name, MEDIA_LEVEL)) {
            audio = true;
            meter |= live;
            part = MODULES_MEDIA_AUDIO;
        } else if (slice_equal(name, START_VIDEO) || slice_equal(name, STOP_VIDEO)) {
            video = true;
            part = VIDEO;
        } else if (slice_equal(name, PLAYBACK_LEVEL)) {
            playback = true;
            part = PLAYBACK;
        } else {
            *error = format("{} has no provider for {}", id, name);
            return false;
        }
        if (row->send == live || row->live != live
            || !slice_equal(plan_str(plan, row->request), format("schema:{}:{}", part, digest))) {
            *error = format("Recompile {} with the installed {} schema", id, part);
            return false;
        }
    }
    if (!audio && !video && !playback) {
        *error = format("No linked operations in {}", id);
        return false;
    }
    struct provider_decl provider = apk_provider(TEXT("default"), TEXT("CameraXRecorder"), RECEIPT_CLASS_ATTENDED);
    mobile_media_schema(schema, provider, audio, meter, playback, video);
    return true;
}

struct slice mobile_media_declaration(void) {
    return APK_SOURCE(media_declaration);
}

void mobile_media_schema(struct module_schema *schema, struct provider_decl provider,
                         bool audio, bool meter, bool playback, bool video) {
    *schema = (struct module_schema){.package_id = MEDIA_PACKAGE_ID,
                                     .kind = MODULES_MODULE_KIND_FIRST_PARTY,
                                     .version = TEXT("0.1.0"),
                                     .doc = TEXT("Unified audio, video, and live camera capture with "
                                                 "separate audio, photo and movie link units.")};
    PUSH(&schema->coordinators, {TEXT("audio-capture-session"), COORDINATOR_POLICY_SHARE});
    PUSH(&schema->providers, provider);
    recording_types(schema);
    if (audio)
        recording(schema, false);
    if (meter)
        level_stream(schema, false);
    if (playback) {
        PUSH(&schema->slices, {.name = PLAYBACK,
                               .link_unit = TEXT("exact_pkg_media_playback"),
                               .doc = TEXT("The level of a playing `audio` (no microphone and no grant).")});
        level_stream(schema, true);
    }
    if (video)
        recording(schema, true);
}
