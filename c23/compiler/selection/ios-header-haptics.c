// apple/tool/src/build/haptics.rs and ahap.rs
#include "ios-header.h"
#include "apple-icons.h"
#include <math.h>

static bool read_resource(struct slice app, struct slice name, struct u8_list *bytes, struct slice *error) {
    struct slice path;
    bool valid = slice_starts(name, TEXT("haptics/")) && !slice_ends(name, TEXT("/")) && !slice_ends(name, TEXT("/."));
    for (uint32_t i = 0; valid && i < name.length;) {
        uint32_t c = next_code_point(name, &i);
        valid = c != '\\' && c != ':' && !is_control(c);
    }
    if (!valid || !apple_asset_path(app, name, &path) || !path_is_file(path)) {
        *error = format("use a relative path under haptics/ for {:?}", name);
        return false;
    }
    struct file_options options = {.read = true, .no_follow = true};
    int32_t fd;
    struct file_error io;
    if (!file_open(path, options, &fd, &io)) {
        *error = io.text;
        return false;
    }
    bool ok = file_read_from(fd, bytes, &io);
    file_close(fd);
    if (!ok)
        *error = io.text;
    return ok;
}

// Foundation accepts trailing commas. Keep the original offsets for diagnostics.
static struct slice validation_copy(struct u8_list bytes) {
    bool quoted = false, escaped = false;
    uint8_t previous = 0;
    for (uint32_t i = 0; i < bytes.count; ++i) {
        uint8_t c = bytes.at[i];
        if (quoted) {
            if (!escaped && c == '"')
                quoted = false;
            escaped = !escaped && c == '\\';
        } else if (c == '"') {
            quoted = true;
        } else if (c == ',' && previous != '[' && previous != '{' && previous != ',') {
            uint32_t j = i + 1;
            while (j < bytes.count && strchr(" \r\n\t\f", bytes.at[j]) && bytes.at[j])
                ++j;
            if (j < bytes.count && (bytes.at[j] == ']' || bytes.at[j] == '}'))
                bytes.at[i] = ' ';
        }
        if (!strchr(" \r\n\t\f", c))
            previous = c;
    }
    return text_of_bytes(bytes);
}

static bool keys(const struct json *object, const char *names, struct slice *error) {
    if (object->kind != JSON_OBJECT) {
        *error = TEXT("expected a dictionary");
        return false;
    }
    struct slice_list allowed = slice_split_ascii_whitespace(slice_of(names));
    EACH (row, object->object) {
        if (!slice_list_has(allowed, row->key)) {
            *error = format("unknown field {:?}", row->key);
            return false;
        }
    }
    return true;
}

static double number(const struct json *object, const char *field) {
    struct json value = json_member(object, slice_of(field));
    double n;
    return json_is_f64(&value, &n) ? n : NAN;
}

static bool timing(double start, double offset) {
    // Check the sign before rounding, then the scheduled time at playback precision.
    return start >= 0 && offset >= 0 && isfinite((float)start + (float)offset);
}

static bool parameter(const struct json *param, struct slice kind, bool audio, struct slice *error) {
    TRY(keys(param, "ParameterID ParameterValue", error));
    struct json name = json_member(param, TEXT("ParameterID"));
    struct json input = json_member(param, TEXT("ParameterValue"));
    if (name.kind != JSON_STRING) {
        *error = TEXT("expected a ParameterID");
        return false;
    }
    struct slice id = name.string;
    double value;
    if (slice_is(id, "Sustained") && input.kind == JSON_BOOL)
        return true;
    if (!json_is_f64(&input, &value)) {
        *error = format("{} needs a numeric ParameterValue", id);
        return false;
    }
    if (slice_is(id, "Sustained") && value != 0 && value != 1) {
        *error = TEXT("set Sustained to 0 or 1");
        return false;
    }
    bool valid = slice_in(id, "AttackTime", "DecayTime", "ReleaseTime", "Sustained")
        || (audio ? slice_in(id, "AudioVolume", "AudioPan", "AudioPitch", "AudioBrightness")
                  : slice_in(id, "HapticIntensity", "HapticSharpness"));
    if (!valid || !isfinite((float)value)) {
        *error = format("invalid {} event parameter {} = {}", kind, id, value);
        return false;
    }
    return true;
}

static bool event(const struct json *object, bool *has_audio, struct slice_list *waveforms, struct slice *error) {
    TRY(keys(object, "Time EventType EventDuration EventParameters EventWaveformPath "
                     "EventWaveformLoopEnabled EventWaveformUseVolumeEnvelope", error));
    struct json type = json_member(object, TEXT("EventType"));
    struct slice kind = type.kind == JSON_STRING ? type.string : TEXT("");
    double duration = json_get(object, TEXT("EventDuration")) ? number(object, "EventDuration") : 0;
    if (!timing(number(object, "Time"), duration)) {
        *error = TEXT("use finite, nonnegative Time and EventDuration in seconds");
        return false;
    }
    bool positive = (float)duration > 0;
    bool audio = slice_in(kind, "AudioCustom", "AudioContinuous");
    if (!audio && !slice_in(kind, "HapticTransient", "HapticContinuous")) {
        *error = format("unknown EventType {:?}, use HapticTransient, HapticContinuous, AudioContinuous or AudioCustom", kind);
        return false;
    }
    if (slice_is(kind, "HapticContinuous") && (!positive || duration > 30)) {
        *error = TEXT("set HapticContinuous EventDuration above 0 and at most 30 seconds");
        return false;
    }
    if (slice_is(kind, "AudioContinuous") && !positive) {
        *error = TEXT("set a positive AudioContinuous EventDuration");
        return false;
    }
    const struct json *wave = json_get(object, TEXT("EventWaveformPath"));
    const struct json *loop = json_get(object, TEXT("EventWaveformLoopEnabled"));
    const struct json *volume = json_get(object, TEXT("EventWaveformUseVolumeEnvelope"));
    if (slice_is(kind, "AudioCustom")) {
        if (!wave || wave->kind != JSON_STRING || !slice_trim(wave->string).length) {
            *error = TEXT("set EventWaveformPath for AudioCustom");
            return false;
        }
        if ((loop && loop->kind != JSON_BOOL) || (volume && volume->kind != JSON_BOOL)) {
            *error = TEXT("use booleans for waveform options");
            return false;
        }
        if (loop && loop->boolean && !positive) {
            *error = TEXT("set a positive EventDuration for looping AudioCustom");
            return false;
        }
        PUSH(waveforms, wave->string);
    } else if (wave || loop || volume) {
        *error = TEXT("use EventWaveform fields only with AudioCustom");
        return false;
    }
    const struct json *params = json_get(object, TEXT("EventParameters"));
    if (params) {
        if (params->kind != JSON_ARRAY) {
            *error = TEXT("expected a list of EventParameters");
            return false;
        }
        EACH (row, params->array)
            TRY(parameter(row, kind, audio, error));
    }
    *has_audio |= audio;
    return true;
}

static bool control(const struct json *object, bool curve, struct slice *error) {
    TRY(keys(object, curve ? "Time ParameterID ParameterCurveControlPoints" : "Time ParameterID ParameterValue", error));
    struct json name = json_member(object, TEXT("ParameterID"));
    struct slice id = name.kind == JSON_STRING ? name.string : TEXT("");
    if (!slice_in(id, "HapticIntensityControl", "HapticSharpnessControl", "HapticAttackTimeControl",
                  "HapticDecayTimeControl", "HapticReleaseTimeControl", "AudioVolumeControl", "AudioPanControl",
                  "AudioPitchControl", "AudioBrightnessControl", "AudioAttackTimeControl", "AudioDecayTimeControl",
                  "AudioReleaseTimeControl")) {
        *error = format("unknown dynamic ParameterID {:?}", id);
        return false;
    }
    double start = number(object, "Time");
    struct json points = json_member(object, TEXT("ParameterCurveControlPoints"));
    if (curve && (points.kind != JSON_ARRAY || !points.array.count)) {
        *error = TEXT("supply ParameterCurveControlPoints in increasing Time order");
        return false;
    }
    double last = 0;
    for (uint32_t i = 0; i < (curve ? points.array.count : 1); ++i) {
        const struct json *point = curve ? &points.array.at[i] : object;
        if (curve)
            TRY(keys(point, "Time ParameterValue", error));
        double offset = curve ? number(point, "Time") : 0;
        if (i && offset < last) {
            *error = TEXT("supply ParameterCurveControlPoints in increasing Time order");
            return false;
        }
        if (!timing(start, offset)) {
            *error = format("{} needs finite, nonnegative Time", id);
            return false;
        }
        if (!isfinite((float)number(point, "ParameterValue"))) {
            *error = format("{} needs a finite ParameterValue", id);
            return false;
        }
        last = offset;
    }
    return true;
}

static bool validate(struct u8_list bytes, bool *audio, struct slice_list *waveforms, struct slice *error) {
    struct json object;
    if (!json_parse(validation_copy(bytes), &object, error)) {
        *error = format("invalid AHAP JSON: {}", *error);
        return false;
    }
    TRY(keys(&object, "Version Pattern Metadata", error));
    if (number(&object, "Version") != 1) {
        *error = TEXT("use AHAP Version 1.0");
        return false;
    }
    struct json pattern = json_member(&object, TEXT("Pattern"));
    if (pattern.kind != JSON_ARRAY) {
        *error = TEXT("expected a Pattern array");
        return false;
    }
    bool found = false;
    for (uint32_t i = 0; i < pattern.array.count; ++i) {
        const struct json *entry = &pattern.array.at[i];
        TRY(keys(entry, "Event Parameter ParameterCurve", error));
        if (entry->object.count != 1) {
            *error = format("Pattern[{}]: expected one event or parameter", i);
            return false;
        }
        const struct slice_json_map_entry *row = entry->object.at;
        bool is_event = slice_is(row->key, "Event");
        bool ok = is_event ? event(&row->value, audio, waveforms, error)
                           : control(&row->value, slice_is(row->key, "ParameterCurve"), error);
        if (!ok) {
            *error = format("Pattern[{}]: {}", i, *error);
            return false;
        }
        found |= is_event;
    }
    if (!found)
        *error = TEXT("add at least one Event to Pattern");
    return found;
}

static bool patterns(struct ios_links *h, struct json *cues, bool *audio) {
    struct json apple = json_member(&h->manifest->json, TEXT("apple"));
    const struct json *bindings = json_get(&apple, TEXT("haptics"));
    if (!bindings)
        return true;
    if (bindings->kind != JSON_OBJECT) {
        *h->error = TEXT("apple.haptics must map cues to AHAP paths");
        return false;
    }
    EACH (entry, bindings->object) {
        struct slice kind = entry->key;
        if (!slice_list_has(HAPTIC_KINDS, kind)) {
            *h->error = format("apple.haptics.{}: choose a cue from {}", kind, slice_join(HAPTIC_KINDS, TEXT(", ")));
            return false;
        }
        if (entry->value.kind != JSON_STRING || !slice_ends(entry->value.string, TEXT(".ahap"))) {
            *h->error = format("apple.haptics.{}: use a .ahap file under haptics/", kind);
            return false;
        }
        struct slice cue = slice_is(kind, "impact") ? TEXT("impact-medium") : kind;
        if (json_get(cues, cue)) {
            *h->error = TEXT("apple.haptics: impact and impact-medium name the same cue; bind it once");
            return false;
        }
        struct slice file = entry->value.string, error;
        struct u8_list bytes;
        struct slice_list waveforms = {};
        if (!read_resource(h->app, file, &bytes, &error) || !validate(bytes, audio, &waveforms, &error)) {
            *h->error = format("apple.haptics.{} ({}): {}", kind, file, error);
            return false;
        }
        EACH (path, waveforms) {
            if (!read_resource(h->app, *path, &bytes, &error)) {
                *h->error = format("apple.haptics.{} ({}): EventWaveformPath: {}", kind, file, error);
                return false;
            }
        }
        json_set(cues, cue, entry->value);
    }
    return true;
}

static void swift_name(struct builder *out, struct slice cue) {
    bool upper = false;
    for (uint32_t i = 0; i < cue.length; ++i) {
        char c = cue.at[i];
        if (c != '-')
            put_byte(out, upper ? c - 'a' + 'A' : c);
        upper = c == '-';
    }
}

bool ios_haptic_commands(const struct ios_links *h) {
    return h->resident || h->delivery != IOS_DELIVERY_NONE || select_haptic_commands(h->plan);
}

bool ios_haptic_hooks(struct ios_links *h) {
    struct builder *out = &h->out;
    bool feedback = h->press_haptics || h->owner.reloadable;
    bool audio = false;
    struct json cues = json_object();
    TRY(patterns(h, &cues, &audio));
    put_text(out, feedback
        ? "@MainActor func bindPressFeedback(_ host: SessionView, _ id: UInt32) { host.syncPressFeedback(id) }\n"
        : "@MainActor @inline(__always) func bindPressFeedback(_ host: SessionView, _ id: UInt32) {}\n");
    if (ios_haptic_commands(h)) {
        put_format(out, "let takeHapticCommands = {}take_haptics\n", h->captured ? "exact_clock_shown_" : "exact_session_");
    } else if (!feedback && !h->gestures && !h->worlds) {
        if (!cues.object.count)
            return true;
        *h->error = TEXT("apple.haptics needs a haptic action, press cue, gesture or game world to play its cues");
        return false;
    }
    put_text(out, "enum HapticCue: UInt8 {\n");
    EACH (cue, HAPTIC_KINDS) {
        put_text(out, "  case ");
        swift_name(out, *cue);
        put_byte(out, '\n');
    }
    put_text(out, "}\n@MainActor struct LinkedHapticPatterns {\n");
    if (!cues.object.count) {
        put_text(out, "  var isSupported: Bool { false }\n  func stop() {}\n"
                      "  func play(_ cue: HapticCue, fallback: () -> Void) { fallback() }\n}\n");
        return true;
    }
    put_format(out, "  private let player = PatternPlayback(includesAudio: {})\n", audio);
    put_text(out, "  var isSupported: Bool { player.isSupported }\n  func stop() { player.stop() }\n"
                  "  func play(_ cue: HapticCue, fallback: @escaping @MainActor () -> Void) {\n"
                  "    switch cue {\n");
    EACH (binding, cues.object) {
        put_text(out, "    case .");
        if (slice_is(binding->key, "impact-medium"))
            put_text(out, "impact, .impactMedium");
        else
            swift_name(out, binding->key);
        put_format(out, ": player.play({:?}, fallback: fallback)\n", binding->value.string);
    }
    if (cues.object.count + 1 < HAPTIC_KINDS.count)
        put_text(out, "    default: player.play(nil, fallback: fallback)\n");
    put_text(out, "    }\n  }\n}\n");
    return true;
}
