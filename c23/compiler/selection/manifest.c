// engine/core-link/src/native.rs and predicates.rs
#include "queries.h"
#include "manifest.h"
#include "../base/file.h"

static bool app_manifest(struct slice path, struct json *manifest, struct slice *error) {
    struct u8_list bytes;
    struct file_error io;
    if (!file_read(path, &bytes, &io)) {
        if (io.kind == FILE_NOT_FOUND) {
            *manifest = json_null();
            return true;
        }
        *error = format("{}: {}", path, io.text);
        return false;
    }
    struct slice problem;
    if (!json_parse(text_of_bytes(bytes), manifest, &problem)) {
        *error = format("{}: {}", path, problem);
        return false;
    }
    return true;
}

static bool wrong_arity(void *context, struct slice name, uint64_t argc) {
    return argc != 1 && code_clipboard_command(context, name);
}

bool select_clipboard_writer(const struct plan *plan, struct json manifest, struct slice *answer,
                             struct slice *error) {
    *answer = TEXT("0");
    if (!code_clipboard_writer_required(plan))
        return true;
    if (queries_any_command(plan, wrong_arity, (void *)plan)) {
        *error = TEXT("copyText takes one text argument");
        return false;
    }
    struct json grants = json_member(&manifest, TEXT("grants"));
    if (grants.kind == JSON_ARRAY) {
        EACH (grant, grants.array) {
            if (grant->kind == JSON_STRING && slice_is(grant->string, "clipboard.write")) {
                *answer = TEXT("1");
                return true;
            }
        }
    }
    *error = TEXT("copyText(text) requires the clipboard.write grant in app.json");
    return false;
}

static bool sound_command(void *context, struct slice name, uint64_t argc) {
    (void)context;
    (void)argc;
    return slice_list_has(SOUND_COMMANDS, name);
}

static bool sound_session(const struct plan *plan, struct slice path, struct slice *answer, struct slice *error) {
    if (!plan->sounds.count && !queries_any_command(plan, sound_command, nullptr))
        return true;
    struct json manifest;
    TRY(app_manifest(path, &manifest, error));
    struct json session = json_member(&manifest, TEXT("audio_session"));
    struct slice name = session.kind == JSON_STRING ? session.string : TEXT("ambient");
    if (!slice_in(name, "ambient", "playback", "playback-mix")) {
        *error = format("audio_session in app.json is {}. Use ambient, playback or playback-mix.", name);
        return false;
    }
    *answer = name;
    return true;
}

static void policy_word(void *context, struct slice word) {
    if (slice_is(word, "continuesIfPossible"))
        *(bool *)context = true;
}

bool select_may_continue_video(const struct plan *plan, const struct nodes_row *node) {
    // The last policy wins. An open expression may select background playback at runtime.
    for (uint32_t i = node->bindings.len; i > 0; i--) {
        struct bindings_row binding = plan_binding(plan, node->bindings.start + i - 1);
        if (bindings_row_is_prop(binding, GENERATED_PROP_ID_AUDIOVISUAL_BACKGROUND_PLAYBACK_POLICY)) {
            bool continues = false;
            return !code_closed_string_words(plan, binding, policy_word, &continues) || continues;
        }
    }
    return false;
}

bool select_background_playback(const struct plan *plan, struct json manifest, struct slice *answer,
                                struct slice *error) {
    *answer = TEXT("0");
    struct json session = json_member(&manifest, TEXT("audio_session"));
    bool playback = session.kind == JSON_STRING && slice_is(session.string, "playback");
    EACH (node, plan->nodes) {
        if (node->node_type != GENERATED_NODE_TYPE_VIDEO || media_is_audio(plan, node)
            || !select_may_continue_video(plan, node))
            continue;
        if (!playback) {
            *error = TEXT("For audiovisualBackgroundPlaybackPolicy to continue on Android, set audio_session "
                          "to playback in app.json or use pauses.");
            return false;
        }
        *answer = TEXT("1");
        return true;
    }
    if (playback && select_audio(plan))
        *answer = TEXT("1");
    return true;
}

enum query_status select_manifest(const struct plan *plan, struct slice flag, struct slice path,
                                  struct slice *answer, struct slice *error) {
    *answer = TEXT("0");
    bool ok;
    if (slice_is(flag, "--has-clipboard-writer")) {
        if (!code_clipboard_writer_required(plan))
            return QUERY_OK;
        struct json manifest;
        ok = app_manifest(path, &manifest, error) && select_clipboard_writer(plan, manifest, answer, error);
    } else if (slice_is(flag, "--has-background-playback")) {
        if (!select_audio(plan) && !select_video(plan))
            return QUERY_OK;
        struct json manifest;
        ok = app_manifest(path, &manifest, error) && select_background_playback(plan, manifest, answer, error);
    } else if (slice_is(flag, "--has-sounds"))
        ok = sound_session(plan, path, answer, error);
    else
        return QUERY_UNKNOWN;
    return ok ? QUERY_OK : QUERY_FAILED;
}
