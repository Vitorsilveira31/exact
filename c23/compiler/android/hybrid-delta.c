// android/hybrid/src/flight.rs and jni.rs (LLP 1247.000 D1–D2)
#include "../base/flags.h"
#if EXACT_ANDROID
#include "hybrid-delta-wire.h"
#include "../core-engine/revision-names.h"
#include "../core-engine/scroll-input.h"
#include "../core-engine/scene-commands.h"

#define DIALOG_COMMANDS (EXACT_DIALOGS && (EXACT_FIELD_COMMANDS || EXACT_MEDIA_SEEK \
                                           || EXACT_VIDEO_PICTURE || EXACT_ANDROID_FRAMES))

#if EXACT_ANDROID_SHARE && EXACT_ANDROID_OPEN_URL
// NUL separates a share from an address and ends its title. Keep rejected shares
// in order so the Activity can refuse their empty contents.
static struct slice share_text(const struct share_request_u32 *request) {
    if (!request || request->pictures.count)
        return TEXT("\0\0");
    struct slice title = slice_replace(request->title, TEXT("\0"), TEXT(""));
    struct slice text = request->text;
    if (request->url.some) {
        struct slice url = request->url.value;
        struct slice scheme = hybrid_url_scheme(url);
        if (!scheme.length || slice_is_ignore_case(scheme, "file"))
            return TEXT("\0\0");
        text = text.length ? format("{} {}", text, url) : url;
    }
    struct builder out = {};
    put(&out, TEXT("\0"));
    put(&out, title);
    put(&out, TEXT("\0"));
    put(&out, text);
    return built(&out);
}
#endif

// Reveal and field commands have six words. The media tails retain their typed commands.
static void queue_commands(struct hybrid_session *s, struct host_command_list commands) {
    (void)s;
    EACH (command, commands) {
#if EXACT_ANDROID_OPEN_URL
        if (command->kind == HOST_COMMAND_OPEN_URL) {
            struct slice url = command->open_url;
            if (EXACT_ANDROID_SHARE && url.length && !url.at[0])
                url = (struct slice){};
            PUSH(core_engine_core_engine_android_launches(s->engine), url);
            continue;
        }
#if EXACT_ANDROID_SHARE
        if (command->kind == HOST_COMMAND_SHARE) {
            PUSH(core_engine_core_engine_android_launches(s->engine), share_text(command->share));
            continue;
        }
#endif
#endif
#if EXACT_ANDROID_FRAMES
        if (command->kind == HOST_COMMAND_FRAME)
            PUSH(&s->delta.frame_commands, *command);
#endif
#if EXACT_MEDIA_SEEK
        if (command->kind == HOST_COMMAND_SEEK_MEDIA)
            PUSH(&s->delta.media_commands, *command);
#endif
#if EXACT_VIDEO_PICTURE
        if (command->kind == HOST_COMMAND_FLOAT_VIDEO)
            PUSH(&s->delta.media_commands, *command);
#endif
#if EXACT_LIST_REVEALS || EXACT_FIELD_COMMANDS
        uint32_t words[6] = {};
        switch (command->kind) {
#if EXACT_LIST_REVEALS
        case HOST_COMMAND_REVEAL_INSETS:
            words[0] = command->reveal_insets.first;
            for (unsigned i = 0; i < 4; i++)
                words[i + 2] = (uint32_t)command->reveal_insets.second.at[i];
            break;
        case HOST_COMMAND_REVEAL: {
            struct reveal_position pos = command->reveal.second;
            words[0] = command->reveal.first;
            if (pos.kind == REVEAL_POSITION_ALIGN) {
                words[1] = 1;
                words[2] = pos.align.block;
                words[3] = pos.align.inline_;
                words[4] = pos.align.smooth;
            } else {
                words[1] = 2;
                words[2] = pos.offset;
            }
            break;
        }
#endif
#if EXACT_FIELD_COMMANDS
        case HOST_COMMAND_FOCUS:
            words[0] = command->focus;
            words[1] = 3;
            break;
        case HOST_COMMAND_BLUR_FIELD:
        case HOST_COMMAND_BLUR:
            words[0] = command->kind == HOST_COMMAND_BLUR_FIELD ? command->blur_field : 0;
            words[1] = 4;
            break;
#endif
        default:
            continue;
        }
        struct u32_list row = {words, 6, 6};
        EXTEND(&s->delta.commands, row);
#endif
    }
}

static bool commands_pending(const struct hybrid_delta *delta) {
    (void)delta;
#if EXACT_ANDROID_FRAMES
    if (delta->frame_commands.count)
        return true;
#endif
#if EXACT_MEDIA_SEEK || EXACT_VIDEO_PICTURE
    if (delta->media_commands.count)
        return true;
#endif
#if EXACT_LIST_REVEALS || EXACT_FIELD_COMMANDS
    if (delta->commands.count)
        return true;
#endif
    return false;
}

bool hybrid_pending(const struct hybrid_session *s) {
#if EXACT_DIALOGS
    if (hybrid_dialog_pending(s))
        return true;
#endif
#if EXACT_NATIVE && EXACT_ANDROID_CANVAS && EXACT_CANVAS_IMAGES && (EXACT_ANDROID_IMAGE_EVENTS || !EXACT_CORE_PRODUCT)
    if (core_engine_core_engine_image_scene_pending(s->engine))
        return true;
#endif
    const struct hybrid_delta *delta = &s->delta;
    return delta->take_failed || delta->sequence || delta->need_whole || s->pending_theme_refresh
           || commands_pending(delta);
}

static struct acknowledgement identity(struct scene_header h) {
    return (struct acknowledgement){h.session, h.revision, h.generation};
}

static void invalidate(struct hybrid_session *s) {
    struct hybrid_delta *delta = &s->delta;
#if EXACT_DIALOGS
    hybrid_dialog_clear(s);
#endif
#if EXACT_VIDEO
    delta->live_videos.count = 0;
#endif
#if EXACT_NATIVE_VIEWS
    delta->native_views.count = 0;
#endif
#if EXACT_AUDIO
    delta->sent_audio.count = 0;
#endif
#if EXACT_BACKDROP_BLUR
    delta->backdrops.count = 0;
#endif
#if EXACT_DYNAMIC_COLOURS || EXACT_MATERIAL_BACKDROP
    hybrid_surface_clear(s);
#endif
    delta->positions_ready = false;
    delta->feedback.count = 0;
    delta->sent = (struct hybrid_sent_map){};
    delta->gestures.count = 0;
    delta->names = (struct u32_slice_map){};
}

static bool settle(struct hybrid_session *s, jlong sequence, jlong revision, jint generation, bool ok) {
    if (!s || sequence <= 0 || revision < 0 || generation < 0)
        return false;
    struct hybrid_delta *delta = &s->delta;
    struct acknowledgement ack = identity(delta->snapshot.header);
    if (delta->sequence != (uint64_t)sequence || ack.revision != (uint64_t)revision
        || ack.generation != (uint32_t)generation)
        return false;
    if (!delta->theme_only) {
        enum verdict verdict;
        if (!ok)
            verdict = core_engine_core_engine_refuse(s->engine, ack);
        else
#if EXACT_DIALOGS
            verdict = hybrid_dialog_ack(s, ack);
#else
            verdict = core_engine_core_engine_acknowledge(s->engine, ack);
#endif
        if (verdict != VERDICT_ACCEPTED)
            return false;
        if (ok)
            queue_commands(s, core_engine_core_engine_take_acknowledged_host_commands(s->engine, ack));
    }
    if (ok)
        delta->need_whole = false;
    else {
        invalidate(s);
        if (delta->theme_only)
            s->pending_theme_refresh = true;
        else {
#if DIALOG_COMMANDS
#if EXACT_ANDROID_FRAMES
            delta->frame_commands.count = 0;
#endif
#if EXACT_LIST_REVEALS || EXACT_FIELD_COMMANDS
            delta->commands.count = 0;
#endif
#if EXACT_MEDIA_SEEK || EXACT_VIDEO_PICTURE
            delta->media_commands.count = 0;
#endif
#endif
            delta->need_whole = true;
        }
    }
    delta->sequence = 0;
#if EXACT_DIALOGS
    if (ok && !delta->theme_only)
        hybrid_dialog_after_ack(s);
#endif
#if EXACT_GEOMETRY_OBSERVERS
    if (ok && !delta->theme_only)
        hybrid_report_sizes(s);
#endif
    return true;
}

static struct slice_option previous_name(void *context, uint32_t id) {
    const struct hybrid_delta *delta = context;
    const struct slice *name = u32_slice_map_get(delta->names, id);
    return name ? (struct slice_option){true, *name} : (struct slice_option){};
}

static bool dynamic_names(const struct plan *plan) {
    EACH (b, plan->bindings) {
        if (b->kind == BINDING_KIND_PROP && b->id == GENERATED_PROP_ID_TEST_ID
            && !bytecode_direct(plan_code_at(plan, b->expr), OPCODE_STR).some)
            return true;
    }
    return false;
}

#if !EXACT_DYNAMIC_COLOURS
static bool has_colour_roles(const struct scene_revision *rev) {
#if EXACT_SCENE_COLOURS
    if (rev->colour_roles.count)
        return true;
#endif
    EACH (image, rev->imagery)
        if (image->symbol_ink)
            return true;
    return false;
}

#endif

// The snapshot still holds the last settled coordinates. A frame with changed roots,
// child lists or side rows must retain the corresponding node data.
static struct u32_list moved_nodes(const struct hybrid_session *s, const struct scene_revision *rev) {
    const struct hybrid_delta *delta = &s->delta;
    const struct snapshot_snapshot *scene = &delta->snapshot;
#if EXACT_DIALOGS
    if (hybrid_dialog_moving(s))
        return (struct u32_list){};
#endif
    if (rev->header.whole || !rev->nodes.count || rev->removals.count || rev->positions.count
        || rev->header.roots != scene->roots.count || rev->children.count < rev->header.roots
        || !u32_list_equal(scene->roots, SUBLIST(rev->children, 0, rev->header.roots))
        || delta->gestures.count || scene->sides.entries.count || scene->sides.reorders.count
        || hybrid_http_pending(s))
        return (struct u32_list){};
    EACH_SIDE(side)
        if (side_rows(side, rev)->count)
            return (struct u32_list){};
    struct u32_list moved = {};
    EACH (node, rev->nodes) {
        const struct scene_item *item = snapshot_snapshot_item(scene, node->node);
        const struct hybrid_sent *sent = hybrid_sent_map_get(delta->sent, node->node);
        if (!item || !sent || sent->generation != node->generation || (node->flags & SCROLLS))
            return (struct u32_list){};
        const struct scene_node *old = &item->node;
        if (node->kind != old->kind || node->flags != old->flags
            || memcmp(&node->width, &old->width, sizeof(float))
            || memcmp(&node->height, &old->height, sizeof(float)))
            return (struct u32_list){};
        if (memcmp(&node->x, &old->x, sizeof(float)) || memcmp(&node->y, &old->y, sizeof(float)))
            PUSH(&moved, node->node);
    }
    return moved;
}

static bool take(struct hybrid_session *s) {
    struct hybrid_delta *delta = &s->delta;
    if (delta->sequence)
        return false;
#if DIALOG_COMMANDS
    // Commands belong to the acknowledged dialog stack, even if a newer scene is ready.
    if (commands_pending(delta)) {
        hybrid_encode(s, nullptr, (struct u32_list){}, false, (struct u32_list){});
        delta->theme_only = true;
        delta->sequence = ++delta->next_sequence;
        return true;
    }
#endif
    delta->take_failed = false;
    if (!delta->next_sequence)
        delta->dynamic_names = dynamic_names(core_engine_core_engine_plan(s->engine));
    // A refusal invalidates the base. Give the producer one chance to supply a whole scene.
    for (unsigned attempt = 0; attempt < 2; attempt++) {
        struct scene_revision_u32_list_pair_option next = {};
        if (!core_engine_core_engine_take_revision_with_test_ids(
                s->engine, delta->dynamic_names ? previous_name : nullptr, delta, &next, &s->error)) {
            delta->take_failed = true;
            return false;
        }
        const struct scene_revision *rev = next.some ? &next.value.first : nullptr;
        bool whole = s->pending_theme_refresh || delta->need_whole;
        struct u32_list moved = {};
        if (rev) {
            if (!whole && !next.value.second.count)
                moved = moved_nodes(s, rev);
            struct acknowledgement ack = identity(rev->header);
#if !EXACT_DYNAMIC_COLOURS
            if (has_colour_roles(rev)) {
                s->error = TEXT("scene emitted colour roles without --cfg exact_dynamic_colours");
                core_engine_core_engine_refuse(s->engine, ack);
                return false;
            }
#endif
#if EXACT_EXIT_MOTION
            hybrid_leaving(s, rev);
#endif
            if (!snapshot_snapshot_apply(&delta->snapshot, rev, &s->error)) {
                core_engine_core_engine_refuse(s->engine, ack);
                invalidate(s);
                delta->need_whole = true;
                continue;
            }
#if EXACT_BACK_FENCE
            hybrid_snapshot_entries(s);
#endif
#if EXACT_HREFS
            s->snapshot_auth_epoch = core_engine_core_engine_seen_auth_epoch(s->engine);
#endif
#if EXACT_LIST_REVEALS || EXACT_FIELD_COMMANDS || EXACT_MOTION_TRANSACTION || EXACT_MEDIA_SEEK \
    || EXACT_VIDEO_PICTURE || EXACT_ANDROID_FRAMES
            struct host_command_list commands = {};
            core_engine_core_engine_take_scene_commands(s->engine, ack, &commands);
#if EXACT_MOTION_TRANSACTION
            EACH (cmd, commands)
                if (cmd->kind == HOST_COMMAND_STILL_TRANSITIONS)
                    delta->still = true;
#endif
            queue_commands(s, commands);
#endif
#if EXACT_DIALOGS
            hybrid_dialog_reconcile(s);
#endif
            whole |= rev->header.whole != 0;
        } else {
            queue_commands(s, core_engine_core_engine_take_host_commands(s->engine));
        }
        hybrid_follow_app_scheme(s);
#if EXACT_DIALOGS
        if (!rev && delta->snapshot.roots.count)
            hybrid_dialog_flush(s);
#endif
        whole |= s->pending_theme_refresh;
        if (!rev) {
            if (!delta->snapshot.roots.count)
                return false;
            bool pending = whole || hybrid_pending(s);
#if EXACT_AUDIO && EXACT_AUDIO_LEVEL
            pending |= hybrid_sound_renamed(s);
#endif
            if (!pending)
                return false;
        }
        if (whole)
            invalidate(s);
#if DIALOG_COMMANDS
        bool hold = rev && hybrid_dialog_hold_commands(s);
#if EXACT_ANDROID_FRAMES
        struct host_command_list frames = delta->frame_commands;
        if (hold)
            delta->frame_commands = (struct host_command_list){};
#endif
#if EXACT_LIST_REVEALS || EXACT_FIELD_COMMANDS
        struct u32_list held = delta->commands;
        if (hold)
            delta->commands = (struct u32_list){};
#endif
#if EXACT_MEDIA_SEEK || EXACT_VIDEO_PICTURE
        struct host_command_list media = delta->media_commands;
        if (hold)
            delta->media_commands = (struct host_command_list){};
#endif
#endif
        hybrid_encode(s, rev, next.value.second, whole, moved);
#if DIALOG_COMMANDS
#if EXACT_ANDROID_FRAMES
        if (hold)
            delta->frame_commands = frames;
#endif
#if EXACT_LIST_REVEALS || EXACT_FIELD_COMMANDS
        if (hold)
            delta->commands = held;
#endif
#if EXACT_MEDIA_SEEK || EXACT_VIDEO_PICTURE
        if (hold)
            delta->media_commands = media;
#endif
#endif
        s->pending_theme_refresh = false;
        delta->theme_only = !rev;
        delta->sequence = ++delta->next_sequence;
        return true;
    }
    return false;
}

jbyteArray hybrid_take_delta(JNIEnv *env, struct hybrid_session *s) {
    if (!s || !take(s))
        return nullptr;
    jbyteArray result = hybrid_bytes(env, s->delta.bytes);
    if (!result) {
        struct scene_header h = s->delta.snapshot.header;
        settle(s, s->delta.sequence, h.revision, h.generation, false);
    }
    return result;
}

JNIEXPORT jbyteArray JNICALL Java_exact_android_Native_takeDelta(JNIEnv *env, jclass, jlong handle) {
    HOST_CALL;
    return hybrid_take_delta(env, hybrid_get(handle));
}

JNIEXPORT jlong JNICALL Java_exact_android_Native_inFlightSeq(JNIEnv *, jclass, jlong handle) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    return s ? (jlong)s->delta.sequence : 0;
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_hasPendingRevision(JNIEnv *, jclass, jlong handle) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    return s && hybrid_pending(s);
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_acknowledgeDelta(
    JNIEnv *, jclass, jlong handle, jlong sequence, jlong revision, jint generation) {
    HOST_CALL;
    return settle(hybrid_get(handle), sequence, revision, generation, true);
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_refuseDelta(
    JNIEnv *, jclass, jlong handle, jlong sequence, jlong revision, jint generation) {
    HOST_CALL;
    return settle(hybrid_get(handle), sequence, revision, generation, false);
}
#endif
