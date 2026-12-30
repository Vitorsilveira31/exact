// grants/src/process.rs
#include "grants.h"

#define SPAWN TEXT("process.spawn")
#define HOLD TEXT("secret.hold")

static bool process_is_variable(struct slice name);
static struct slice_list process_held_secrets(struct slice spec);

// process.rs:27-52
bool spawn_target_parse(struct slice target, struct spawn_target *out, struct slice *error) {
    struct slice name;
    if (slice_strip_prefix(target, TEXT("path:"), &name)) {
        bool bad = name.length == 0 || slice_is(name, ".") || slice_is(name, "..");
        for (uint32_t i = 0; i < name.length && !bad;) {
            uint32_t c = next_code_point(name, &i);
            bad = c == '/' || c == '\\' || is_control(c);
        }
        if (bad) {
            *error = format("`{}`: `path:` takes a program's name alone", target);
            return false;
        }
        *out = (struct spawn_target){SPAWN_TARGET_NAME, .name = name};
        return true;
    }
    if (slice_starts(target, TEXT("doc:/"))) {
        *error = format("`{}`: a chosen document is not a program", target);
        return false;
    }
    struct path_prefix_option prefix = path_prefix_new(target);
    if (!prefix.some) {
        *error =
            format("`{}` is `path:<name>`, a `bundle:`, `home:` or `app:` path, or an absolute one", target);
        return false;
    }
    struct slice_list components = path_prefix_components(&prefix.value);
    if (components.count == 1 && slice_ends(components.at[0], TEXT(":"))) {
        *error = format("`{}`: a line names a program or a directory of them, not a whole namespace", target);
        return false;
    }
    *out = (struct spawn_target){SPAWN_TARGET_PATH, .path = prefix.value};
    return true;
}

// process.rs:65-72
bool process_is_process_line(struct slice line) {
    struct slice_list words = slice_split_whitespace(line);
    if (!words.count)
        return false;
    if (slice_equal(words.at[0], SPAWN) || slice_equal(words.at[0], HOLD))
        return true;
    return slice_is(words.at[0], "env.read") && words.count > 1 && slice_starts(words.at[1], LOGIN);
}

// process.rs:75-98
bool process_validate(struct slice line, struct slice *error) {
    struct slice_list words = slice_split_whitespace(line);
    if (words.count != 2) {
        *error = format("`{}`: one capability and one target", line);
        return false;
    }
    struct slice capability = words.at[0], target = words.at[1];
    if (slice_equal(capability, SPAWN)) {
        struct spawn_target spawn;
        return spawn_target_parse(target, &spawn, error);
    }
    if (slice_equal(capability, HOLD)) {
        if (slice_starts(target, PRESENCE_PREFIX)) {
            *error = format("`{}`: `{}` names are the runner's own", target, PRESENCE_PREFIX);
            return false;
        }
        if (!grants_valid_name(target)) {
            *error = format("`{}` is not a secret name ([a-z0-9._-]{{1,64}})", target);
            return false;
        }
        return true;
    }
    struct slice rest;
    struct slice name = slice_strip_prefix(target, LOGIN, &rest) ? rest : (struct slice){};
    if (process_is_variable(name))
        return true;
    *error = format("`{}`: `login:` takes one variable's name", target);
    return false;
}

// process.rs:101-107
// A POSIX environment variable's portable name.
static bool process_is_variable(struct slice name) {
    if (!name.length)
        return false;
    uint32_t i = 0;
    uint32_t first = next_code_point(name, &i);
    if (!is_ascii_letter(first) && first != '_')
        return false;
    while (i < name.length) {
        uint32_t c = next_code_point(name, &i);
        if (!is_ascii_alphanumeric(c) && c != '_')
            return false;
    }
    return true;
}

// process.rs:111-120
struct slice_list process_targets(struct slice spec, struct slice capability) {
    struct slice_list out = {};
    struct slice_list lines = slice_lines(spec);
    EACH (line, lines) {
        struct slice text = slice_trim(*line);
        struct slice_list words = slice_split_whitespace(text);
        if (!words.count || !slice_equal(words.at[0], capability))
            continue;
        struct slice ignored;
        if (process_is_process_line(text) && !process_validate(text, &ignored))
            continue;
        if (words.count > 1)
            PUSH(&out, words.at[1]);
    }
    return out;
}

// process.rs:150-152
// The names `spec` holds with `secret.hold`, in declaration order (D8).
static struct slice_list process_held_secrets(struct slice spec) {
    return process_targets(spec, HOLD);
}

// process.rs:155-160
struct slice_option process_named_twice(struct slice spec) {
    struct slice_list kept = process_targets(spec, TEXT("secret.keep"));
    struct slice_list held = process_held_secrets(spec);
    EACH (name, held) {
        if (slice_list_has(kept, *name))
            return (struct slice_option){
                true,
                format(
                    "secret-name-twice: `{}` is both `secret.keep` and `secret.hold`; a name is kept or held",
                    *name)};
    }
    return (struct slice_option){};
}
