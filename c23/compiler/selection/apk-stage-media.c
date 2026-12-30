// android/tool/src/native_views/media.rs
#include "apk-stage-media.h"
#include "apk-stage-activity.h"
#include "apk-stage-bindings.h"
#include "apk-stage-packages.h"
#include "apk-provider-schema.h"

#define MEDIA_KOTLIN TEXT("exact.modules.exact_media")
static const char playback_level[] = {
#embed "../../../modules/packages/media/android/PlaybackLevel.kt"
};
static const char video_provider[] = {
#embed "../../../modules/packages/media/android/VideoProvider.kt"
};
static const char movie_take[] = {
#embed "../../../modules/packages/media/android/MovieTake.kt"
};
static const char exact_media[] = {
#embed "../../../modules/packages/media/android/ExactMedia.kt"
};
static const char recording_provider[] = {
#embed "../../../modules/packages/media/android/RecordingProvider.kt"
};
static const char recording_level[] = {
#embed "../../../modules/packages/media/android/RecordingLevel.kt"
};

static bool source(struct apk_stage_context *s, struct slice name, struct slice data, struct slice *error) {
    TRY(apk_stage_write(s->dir, name, data, error));
    s->sources++;
    return true;
}

static struct module_schema media_slice(const struct module_schema *schema, struct slice name) {
    struct module_schema part = *schema;
    part.slices = (struct slice_decl_list){};
    part.operations = (struct operation_decl_list){};
    part.streams = (struct stream_decl_list){};
    EACH (slice, schema->slices)
        if (slice_equal(slice->name, name))
            PUSH(&part.slices, *slice);
    EACH (op, schema->operations)
        if (slice_equal(op->slice, name))
            PUSH(&part.operations, *op);
    EACH (stream, schema->streams)
        if (slice_equal(stream->slice, name))
            PUSH(&part.streams, *stream);
    return part;
}

static bool stage_playback(struct apk_stage_context *s, const struct module_schema *schema,
                           struct slice *error) {
    struct module_schema part = media_slice(schema, PLAYBACK);
    part.shapes.count = 0;
    TRY(source(s, TEXT("PlaybackLevel.kt"), APK_SOURCE(playback_level), error));
    struct slice_option bindings;
    TRY(apk_stage_bindings(&part, MEDIA_KOTLIN, TEXT(""), TEXT(""), &bindings, error));
    if (!bindings.some) {
        *error = TEXT("Missing playback stream");
        return false;
    }
    return source(s, TEXT("PlaybackBindings.kt"), bindings.value, error);
}

static bool stage_recorder(struct apk_stage_context *s, struct slice id, const struct module_schema *part,
                           bool video, struct slice_list permissions, struct slice *field,
                           struct slice *error) {
    struct slice owner;
    if (video) {
        s->camera = true;
        *field = TEXT("camera");
        owner = TEXT("VideoProvider");
        TRY(source(s, TEXT("VideoProvider.kt"), APK_SOURCE(video_provider), error));
        TRY(source(s, TEXT("MovieTake.kt"), APK_SOURCE(movie_take), error));
    } else {
        *field = TEXT("recorder");
        owner = TEXT("RecordingProvider");
        TRY(source(s, TEXT("ExactMedia.kt"), APK_SOURCE(exact_media), error));
        TRY(source(s, TEXT("RecordingProvider.kt"), APK_SOURCE(recording_provider), error));
        if (part->streams.count) {
            owner = TEXT("MeteredRecordingProvider");
            TRY(source(s, TEXT("RecordingLevel.kt"), APK_SOURCE(recording_level), error));
        }
    }
    struct slice_option bindings;
    TRY(apk_stage_bindings(part, TEXT("exact.android.app"), owner, MEDIA_KOTLIN, &bindings, error));
    if (!bindings.some) {
        *error = TEXT("Missing recording operations");
        return false;
    }
    TRY(source(s, format("{}Bindings.kt", owner), bindings.value, error));
    put_format(&s->held, "    private val {} = {}.{}()\n", *field, MEDIA_KOTLIN, owner);
    PUSH(&s->closes, format("{}.close()", *field));
    struct slice_list asked = {};
    EACH (permission, permissions) {
        if (!video && slice_ends(*permission, TEXT(".CAMERA")))
            continue;
        struct slice quoted;
        TRY(apk_stage_literal(*permission, &quoted, error));
        PUSH(&asked, quoted);
    }
    put_format(&s->presentations, "        \"{}/{}\" -> setOf({})\n", id,
               video ? START_VIDEO : MODULES_MEDIA_START, slice_join(asked, TEXT(", ")));
    return true;
}

bool apk_stage_media(struct apk_stage_context *s, struct slice id, const struct module_schema *schema,
                     struct slice_list asked, struct slice *error) {
    struct slice_set selected = {};
    EACH (part, schema->slices)
        slice_set_add(&selected, part->name);
    struct slice_slice_pair_list targets = {};
    if (slice_set_has(selected, PLAYBACK)) {
        TRY(stage_playback(s, schema, error));
        PUSH(&targets, {format("operation == \"{}\"", PLAYBACK_LEVEL), MEDIA_KOTLIN});
    }
    struct slice_list recorders = {};
    if (slice_set_has(selected, VIDEO))
        PUSH(&recorders, VIDEO);
    if (slice_set_has(selected, MODULES_MEDIA_AUDIO))
        PUSH(&recorders, MODULES_MEDIA_AUDIO);
    if (recorders.count)
        TRY(apk_stage_kotlin(schema, recorders, s->dir, &s->sources, error));
    EACH (name, recorders) {
        struct module_schema part = media_slice(schema, *name);
        struct slice field;
        TRY(stage_recorder(s, id, &part, slice_equal(*name, VIDEO), asked, &field, error));
        PUSH(&targets, {TEXT("operation.endsWith(\"VideoRecording\")"), field});
    }
    if (!targets.count) {
        *error = TEXT("Missing media operations");
        return false;
    }
    struct slice invoke = TEXT("invokeExact(context, operation, arguments, command) { bytes, latest -> "
                               "emitSample(context, bytes, latest) }");
    put_format(&s->calls, "        \"{}\" -> ", id);
    if (recorders.count == 2) {
        // Both start on the main thread. The other recorder cannot start between the check and the call.
        put_format(
            &s->calls,
            "{{ check(!(if (operation == \"{}\") camera.busy else operation == \"{}\" && recorder.busy)) "
            "{{ \"AlreadyRecording: stop the current recording first\" }}; ",
            MODULES_MEDIA_START, START_VIDEO);
    }
    struct slice last = POP(&targets)->second;
    EACH (target, targets)
        put_format(&s->calls, "if ({}) {}.{} else ", target->first, target->second, invoke);
    put_format(&s->calls, "{}.{}{}\n", last, invoke, recorders.count == 2 ? " }" : "");
    return true;
}
