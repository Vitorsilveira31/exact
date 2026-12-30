// android/hybrid/src/player.rs, video.rs, audio.rs, seeks.rs and picture.rs
#include "../base/flags.h"
#if EXACT_ANDROID && (EXACT_VIDEO || EXACT_AUDIO || EXACT_AUDIO_REPORTS || EXACT_MEDIA_SEEK || EXACT_VIDEO_PICTURE)
#include "hybrid-delta-wire.h"
#include "../core-engine/media.h"

#if EXACT_AUDIO_REPORTS
JNIEXPORT void JNICALL Java_exact_android_PlayerNative_report(
    JNIEnv *env, jclass, jlong handle, jlong revision, jint node, jint generation, jint kind,
    jdouble seconds, jstring source, jlong now_ms) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    struct native_event_option event = native_event_of(kind);
    struct slice url;
    if (!s || !event.some || !hybrid_read_string(env, source, &url))
        return;
    struct scene_target target = scene_target_new(revision, node, generation);
    struct api_event report = {
        .kind = API_EVENT_NATIVE,
        .native = {target, event.value, double_bits(seconds), url},
    };
    hybrid_run_displayed(s, target, shown_input_from_api_event(report), now_ms);
}
#endif

#if EXACT_VIDEO_PICTURE
static void unavailable(void *, struct host_facts *facts) {
    facts->floats_video = false;
}

JNIEXPORT void JNICALL Java_exact_android_PictureNative_unavailable(JNIEnv *, jclass, jlong handle) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (s)
        core_engine_core_engine_update_host_facts(s->engine, unavailable, nullptr);
}
#endif

#if EXACT_VIDEO || EXACT_AUDIO
static uint32_t player_flags(const struct hybrid_session *s, uint32_t id) {
#if EXACT_AUDIO_REPORTS || !EXACT_CORE_PRODUCT
    const struct scene_item *item = snapshot_snapshot_item(&s->delta.snapshot, id);
    if (item && core_engine_core_engine_hears_player(s->engine, id, item->node.generation,
                                                    EVENT_KIND_TIMEUPDATE))
        return 1u << 10;
#else
    (void)s;
    (void)id;
#endif
    return 0;
}
#endif

#if EXACT_VIDEO
static bool has_video(const struct scene_sides *sides, uint32_t id) {
#if EXACT_AUDIO
    if (u64_audio_playback_slice_pair_map_has(sides->audio_playback, id))
        return false;
#endif
    return u64_video_media_slice_pair_map_has(sides->videos, id);
}

static void encode_video(struct hybrid_session *s, const struct scene_revision *rev,
                         const struct hybrid_patch *patch) {
    struct hybrid_delta *delta = &s->delta;
    const struct scene_sides *sides = &delta->snapshot.sides;
    struct u32_set removed = {}, upserts = {};
    if (patch->whole)
        delta->live_videos.count = 0;
    else if (rev) {
        EACH (row, rev->videos) {
            if (has_video(sides, row->node)) {
                u32_set_add(&delta->live_videos, row->node);
                u32_set_add(&upserts, row->node);
            }
        }
        EACH (r, rev->removals) {
            uint32_t id = (uint32_t)r->key;
            if ((r->table == SCENE_TABLE_VIDEO_MEDIA || r->table == SCENE_TABLE_NODE)
                && !u64_video_media_slice_pair_map_has(sides->videos, id)
                && u32_set_remove(&delta->live_videos, id))
                u32_set_add(&removed, id);
        }
    }
    EACH (id, patch->nodes) {
        const struct scene_item *item = snapshot_snapshot_item(&delta->snapshot, *id);
        if (item && item->node.kind == SCENE_KIND_VIDEO && has_video(sides, *id)
            && u32_set_add(&delta->live_videos, *id))
            u32_set_add(&upserts, *id);
    }
    if (!upserts.count && !removed.count)
        return;
    struct u8_list *buf = &delta->bytes;
    wire_word(buf, 0x45585644); // EXVD
    PUSH(buf, patch->whole);
    wire_word(buf, removed.count);
    wire_bytes(buf, removed.at, removed.count * sizeof *removed.at);
    wire_word(buf, upserts.count);
    EACH (id, upserts) {
        const struct video_media_slice_pair *row = u64_video_media_slice_pair_map_get(sides->videos, *id);
        const struct video_media *media = &row->first;
        wire_word(buf, *id);
        wire_word(buf, media->flags | player_flags(s, *id));
        PUSH(buf, (uint8_t)media->fit);
        wire_float(buf, media->volume);
        wire_float(buf, media->rate);
        wire_float(buf, media->position);
        wire_string(buf, row->second);
    }
}
#endif

#if EXACT_AUDIO
// Sheets leave lower pages visible. A selected tab inside a sheet still hides the previous tab.
static bool page_covered(const struct snapshot_snapshot *scene, uint32_t node) {
    if (!snapshot_snapshot_navigation_covered(scene, node))
        return false;
    struct scene_entry_slice_pair_ref_list entries = snapshot_snapshot_entries(scene);
    struct u32_option group = {};
    for (struct u32_option id = {true, node}; id.some && !group.some;
         id = snapshot_snapshot_parent(scene, id.value)) {
        EACH (entry, entries) {
            if ((*entry)->first.node == id.value) {
                group = (struct u32_option){true, (*entry)->first.modal_group};
                break;
            }
        }
    }
    struct u32_set sheets = {};
    EACH (entry, entries) {
        const struct scene_entry *e = &(*entry)->first;
        if (e->presentation == SCENE_PRESENTATION_SHEET || e->presentation == SCENE_PRESENTATION_INSPECTOR)
            u32_set_add(&sheets, e->modal_group);
    }
    bool selected = false, page_selected = false;
    struct scene_entry_list pages = {};
    EACH (entry, entries) {
        const struct scene_entry *e = &(*entry)->first;
        bool tab = scene_entry_stack(e).some;
        selected |= tab;
        if (e->modal_group <= group.value || !u32_set_has(sheets, e->modal_group)) {
            PUSH(&pages, *e);
            page_selected |= tab;
        }
    }
    if (selected && !page_selected)
        return true;
    struct u32_set covered = snapshot_snapshot_covered_entry_roots(pages);
    for (struct u32_option id = {true, node}; id.some; id = snapshot_snapshot_parent(scene, id.value))
        if (u32_set_has(covered, id.value))
            return true;
    return false;
}

static bool audio_covered(const struct hybrid_session *s, uint32_t node) {
    const struct snapshot_snapshot *scene = &s->delta.snapshot;
#if EXACT_DIALOGS
    for (struct u32_option id = {true, node}; id.some; id = snapshot_snapshot_parent(scene, id.value))
        if (u32_set_has(s->dialogs->hidden_roots, id.value) && !hybrid_dialog_open(s, id.value))
            return true;
#endif
    return page_covered(scene, node);
}

static struct u8_list audio_list(const struct hybrid_session *s) {
    const struct snapshot_snapshot *scene = &s->delta.snapshot;
    struct u8_list list = {};
    EACH (row, scene->sides.audio_playback) {
        const struct audio_playback *audio = &row->value.first;
        uint32_t node = audio->node;
        const struct video_media_slice_pair *media = u64_video_media_slice_pair_map_get(scene->sides.videos, node);
        const struct scene_item *item = snapshot_snapshot_item(scene, node);
        if (!media || !item)
            continue;
        uint32_t covered = audio_covered(s, node) ? 1u << 6 : 0;
        wire_word(&list, node);
        wire_word(&list, item->node.generation);
        wire_word(&list, media->first.flags | covered | player_flags(s, node));
        wire_float(&list, audio->volume);
        wire_float(&list, audio->rate);
        wire_string(&list, media->second);
#if EXACT_AUDIO_LEVEL
        struct scene_delta_text_option id =
            core_engine_core_engine_element_id(s->engine, node, item->node.generation);
        wire_string(&list, id.some ? id.value.value : TEXT(""));
#endif
    }
    return list;
}

#if EXACT_AUDIO_LEVEL
bool hybrid_sound_renamed(const struct hybrid_session *s) {
    return !u8_list_equal(s->delta.sent_audio, audio_list(s));
}
#endif
#endif

#if EXACT_MEDIA_SEEK || EXACT_VIDEO_PICTURE
static void encode_commands(struct hybrid_delta *delta) {
    struct u8_list *buf = &delta->bytes;
#if EXACT_MEDIA_SEEK
    uint32_t moves = 0;
    EACH (cmd, delta->media_commands)
        moves += cmd->kind == HOST_COMMAND_SEEK_MEDIA;
    if (moves) {
        wire_word(buf, 0x4558534b); // EXSK
        wire_word(buf, moves);
        EACH (cmd, delta->media_commands) {
            if (cmd->kind != HOST_COMMAND_SEEK_MEDIA)
                continue;
            double ms = round(bits_double(cmd->seek_media.second) * 1000.);
            wire_word(buf, cmd->seek_media.first);
            wire_word(buf, (uint32_t)fmin(INT32_MAX, fmax(0., ms)));
        }
    }
#endif
#if EXACT_VIDEO_PICTURE
    // One floating window per session. Node zero closes it.
    for (uint32_t i = delta->media_commands.count; i; --i) {
        const struct host_command *cmd = &delta->media_commands.at[i - 1];
        if (cmd->kind == HOST_COMMAND_FLOAT_VIDEO) {
            wire_word(buf, 0x45585050); // EXPP
            wire_word(buf, cmd->float_video.some ? cmd->float_video.value : 0);
            break;
        }
    }
#endif
    delta->media_commands.count = 0;
}
#endif

#if EXACT_VIDEO || EXACT_AUDIO || EXACT_MEDIA_SEEK || EXACT_VIDEO_PICTURE
void hybrid_encode_media(struct hybrid_session *s, const struct scene_revision *rev,
                         const struct hybrid_patch *patch) {
#if EXACT_VIDEO
    encode_video(s, rev, patch);
#else
    (void)rev;
#endif
#if EXACT_AUDIO
    struct u8_list list = audio_list(s);
    if (patch->whole || !u8_list_equal(s->delta.sent_audio, list)) {
        wire_word(&s->delta.bytes, 0x45584155); // EXAU
        wire_word(&s->delta.bytes, list.count);
        wire_bytes(&s->delta.bytes, list.at, list.count);
        s->delta.sent_audio = list;
    }
#elif !EXACT_VIDEO
    (void)patch;
#endif
#if EXACT_MEDIA_SEEK || EXACT_VIDEO_PICTURE
    encode_commands(&s->delta);
#endif
}
#endif
#endif
