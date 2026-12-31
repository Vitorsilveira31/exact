// cli/src/build_why.rs and web/src/build_record.rs
#include "cli-why.h"
#include "../base/file.h"
#include "../base/outside.h"
#include "../web/build-record.h"
#include "../web/assets.h"

static struct slice member_text(const struct json *object, struct slice key) {
    const struct json *value = object ? json_get(object, key) : nullptr;
    return value && value->kind == JSON_STRING ? value->string : (struct slice){};
}

static bool member_uint(const struct json *object, struct slice key, uint64_t *out) {
    const struct json *value = object ? json_get(object, key) : nullptr;
    if (!value)
        return false;
    if (value->kind == JSON_UNSIGNED) {
        *out = value->whole;
        return true;
    }
    if (value->kind == JSON_SIGNED && value->negative >= 0) {
        *out = (uint64_t)value->negative;
        return true;
    }
    return false;
}

// cli/src/build_why.rs `revision`.
static bool source_revision(struct slice *out, struct slice *error) {
    struct slice_option root = environment(TEXT("EXACT_TOOLCHAIN_ROOT"));
    if (root.some) {
        struct slice_option pin = path_file_name(root.value);
        if (!pin.some || !text_is_utf8(pin.value)) {
            *error = TEXT("Cannot identify the installed toolchain revision");
            return false;
        }
        *out = pin.value;
        return true;
    }
#ifdef EXACT_SOURCE_REVISION
    *out = TEXT(EXACT_SOURCE_REVISION);
    return true;
#else
    struct slice executable = {};
    struct file_error io = {};
    struct u8_list bytes = {};
    if (!program_path(&executable, &io) || !file_read(executable, &bytes, &io)) {
        *error = format("Cannot identify the toolchain revision: {}", io.text);
        return false;
    }
    struct u8_x32 hash = sha256(text_of_bytes(bytes));
    *out = hex_text(hash.at, sizeof hash.at);
    return true;
#endif
}

static struct json why_refusal(struct slice message) {
    struct json diagnostic = cli_diagnostic_new(&SESSION_WHY_UNANSWERED, message);
    json_set(&diagnostic, TEXT("lost"), json_text(TEXT("No build record was read.")));
    struct slice_list argv = {};
    PUSH(&argv, TEXT("exact"));
    PUSH(&argv, TEXT("--static-web"));
    PUSH(&argv, TEXT("build"));
    PUSH(&argv, TEXT("APP"));
    PUSH(&argv, TEXT("--out"));
    PUSH(&argv, TEXT("DIR"));
    cli_diagnostic_add_fix(&diagnostic,
                           cli_fix_command(TEXT("Bake the original app to a fresh output directory"),
                                           APPLICABILITY_NONE, argv));
    return diagnostic;
}

static struct slice record_name(const struct web_asset_stamp *stamp) {
    return format(".exact-build-{:x}-{:x}-{:x}-{:x}.json", stamp->device, stamp->node,
                  (uint64_t)stamp->seconds, (uint64_t)stamp->nanos);
}

// web/src/build_record.rs `read` with a toolchain, then `why`: the build record of `out`.
static bool read_build(struct slice out_path, bool has_app, struct slice app_dir,
                       struct slice toolchain, struct json *build_out, struct slice *error) {
    struct slice canonical = {};
    struct file_error io = {};
    if (!path_canonical(out_path, &canonical, &io)) {
        *error = TEXT("The output has no build record");
        return false;
    }
    struct web_asset_stamp stamp = {};
    if (!web_asset_stamp_read(canonical, true, &stamp, &io) || !stamp.is_dir) {
        *error = TEXT("The output has no build record");
        return false;
    }
    struct slice_option parent = path_parent(canonical);
    struct slice records = path_join(path_join(parent.some ? parent.value : canonical, TEXT(".exact")),
                                     TEXT("web-builds"));
    struct slice record_path = path_join(records, record_name(&stamp));
    struct u8_list bytes = {};
    struct file_error read_error = {};
    if (!file_read(record_path, &bytes, &read_error)) {
        *error = read_error.kind == FILE_NOT_FOUND
                     ? TEXT("The output has no build record, or files were added or removed "
                            "since the build")
                     : format("Cannot read the build record: {}", read_error.text);
        return false;
    }
    struct json receipt = {};
    struct web_asset_stamp recorded = {};
    struct slice parse_error = {};
    if (!web_read_build_record(text_of_bytes(bytes), &receipt, &recorded, &parse_error)) {
        *error = parse_error;
        return false;
    }
    if (!slice_equal(member_text(&receipt, TEXT("toolchain")), toolchain)) {
        *error = TEXT("The build record belongs to a different toolchain revision");
        return false;
    }
    if (has_app) {
        struct slice app_canonical = {};
        if (!path_canonical(app_dir, &app_canonical, &io)) {
            *error = TEXT("Cannot resolve the app directory");
            return false;
        }
        struct u8_x32 digest = sha256(app_canonical);
        struct slice expected = hex_text(digest.at, sizeof digest.at);
        struct slice recorded_app = member_text(&receipt, TEXT("app"));
        if (!slice_equal(recorded_app, expected) && !slice_equal(recorded_app, app_canonical)) {
            *error = TEXT("The build record belongs to a different app");
            return false;
        }
    }
    struct slice record_file = {};
    struct slice_option own_name = path_file_name(record_path);
    if (own_name.some)
        record_file = own_name.value;
    struct json build = json_member(&receipt, TEXT("build"));
    struct slice_option target_name = path_file_name(member_text(&build, TEXT("target")));
    struct slice_option out_name = path_file_name(canonical);
    if (!slice_equal(record_file, record_name(&recorded))
        || !target_name.some || !out_name.some || !slice_equal(target_name.value, out_name.value)) {
        *error = TEXT("The build record belongs to a different output directory");
        return false;
    }
    json_set(&build, TEXT("target"), json_text(canonical));
    *build_out = build;
    return true;
}

// session/host/src/build.rs Display for BuildRecord, BuildStep and BuildInput.
static void put_input(struct builder *out, const struct json *input) {
    put_format(out, "input {}", member_text(input, TEXT("file")));
    const struct json *range = json_get(input, TEXT("range"));
    if (range && range->kind == JSON_ARRAY && range->array.count == 4) {
        uint64_t v[4] = {};
        for (uint32_t i = 0; i < 4; i++) {
            const struct json *item = &range->array.at[i];
            v[i] = item->kind == JSON_UNSIGNED ? item->whole
                     : item->kind == JSON_SIGNED && item->negative >= 0 ? (uint64_t)item->negative
                                                                        : 0;
        }
        put_format(out, ":{}:{}-{}:{} changed (source before this edit)\n", v[0], v[1], v[2], v[3]);
    } else
        put(out, TEXT(" changed\n"));
}

static struct slice build_text(const struct json *build) {
    struct builder out = {};
    put_format(&out, "target {}\n", member_text(build, TEXT("target")));
    const struct json *steps = json_get(build, TEXT("steps"));
    bool all_reused = steps && steps->kind == JSON_ARRAY && steps->array.count;
    if (steps && steps->kind == JSON_ARRAY)
        EACH (step, steps->array)
            all_reused &= slice_is(member_text(step, TEXT("status")), "reused");
    if (all_reused)
        put_format(&out, "  did not rebuild; unchanged key {}\n", member_text(build, TEXT("key")));
    else
        put_format(&out, "  key {}\n", member_text(build, TEXT("key")));
    const struct json *previous = json_get(build, TEXT("previous_key"));
    if (previous && previous->kind == JSON_STRING)
        put_format(&out, "  previous key {}\n", previous->string);
    const struct json *publication = json_get(build, TEXT("publication"));
    if (publication && publication->kind == JSON_OBJECT) {
        const struct json *selection = json_get(publication, TEXT("selection"));
        if (selection && selection->kind == JSON_OBJECT)
            EACH (entry, selection->object)
                put_format(&out, "  {} {}\n", entry->key,
                           entry->value.kind == JSON_STRING ? entry->value.string
                                                            : json_print(entry->value));
        uint64_t bundle = 0, executable = 0;
        member_uint(publication, TEXT("bundle_bytes"), &bundle);
        member_uint(publication, TEXT("executable_bytes"), &executable);
        put_format(&out, "  cache key {}\n", member_text(publication, TEXT("cache_key")));
        put_format(&out, "  bundle {} bytes, executable {} bytes\n", bundle, executable);
        const struct json *reused = json_get(publication, TEXT("open_reused"));
        if (reused && reused->kind == JSON_BOOL)
            put(&out, reused->boolean ? TEXT("  open reused the running publication\n")
                                      : TEXT("  opened the publication\n"));
        const struct json *reinstalled = json_get(publication, TEXT("reinstalled"));
        if (reinstalled && reinstalled->kind == JSON_BOOL && reinstalled->boolean)
            put(&out, TEXT("  reinstalled the publication\n"));
        const struct json *replaced = json_get(publication, TEXT("plan_replaced_in_place"));
        if (replaced && replaced->kind == JSON_OBJECT) {
            put(&out, TEXT("  plan replaced in place\n    "));
            put_input(&out, replaced);
        }
        uint64_t revision = 0;
        if (member_uint(publication, TEXT("live_plan_revision"), &revision))
            put_format(&out, "  live plan applied revision {}\n", revision);
    }
    if (steps && steps->kind == JSON_ARRAY)
        EACH (step, steps->array) {
            put_format(&out, "  step {} {}\n", member_text(step, TEXT("name")),
                       member_text(step, TEXT("status")));
            const struct json *reason = json_get(step, TEXT("reason"));
            const struct json *inputs = json_get(step, TEXT("inputs"));
            if (reason && reason->kind == JSON_STRING)
                put_format(&out, "    {}\n", reason->string);
            else if (slice_is(member_text(step, TEXT("status")), "rebuilt")
                     && (!inputs || inputs->kind != JSON_ARRAY || !inputs->array.count))
                put(&out, TEXT("    input absent\n"));
            if (inputs && inputs->kind == JSON_ARRAY)
                EACH (input, inputs->array) {
                    put(&out, TEXT("    "));
                    put_input(&out, input);
                }
            uint64_t elapsed = 0;
            if (member_uint(step, TEXT("elapsed_ms"), &elapsed))
                put_format(&out, "    elapsed {} ms\n", elapsed);
        }
    return built(&out);
}

static struct cli_outcome refused_why(struct slice message) {
    struct json_list findings = {};
    PUSH(&findings, why_refusal(message));
    return cli_outcome_refused(findings);
}

// cli/src/ops/dev.rs `dev_cache`.
static struct slice dev_cache(struct slice app, struct slice host) {
    struct slice_list ancestors = path_ancestors(app);
    EACH (ancestor, ancestors) {
        struct slice_option name = path_file_name(*ancestor);
        if (!name.some || !slice_is(name.value, "apps"))
            continue;
        struct slice_option root = path_parent(*ancestor);
        if (!root.some)
            continue;
        if (path_is_file(path_join(root.value, TEXT("loop/tables/units.toml")))
            && path_is_file(path_join(root.value, TEXT("cli/tables/operations.toml")))) {
            struct slice rest = slice_from(app, root.value.length + 1);
            return path_join(path_join(path_join(root.value, TEXT("target")), host),
                             path_join(rest, TEXT("host")));
        }
    }
    return path_join(path_join(path_join(app, TEXT(".exact")), host), TEXT("host"));
}

static struct cli_outcome why_macos(struct slice cwd, struct slice subject) {
    struct slice cache = path_join(dev_cache(cwd, TEXT("dev-macos")), TEXT("host-decision.json"));
    struct slice text = {};
    struct file_error io = {};
    struct json build = {};
    bool readable = file_read_text(cache, &text, &io) && json_parse(text, &build, &io.text);
    struct slice action = readable ? member_text(&build, TEXT("action")) : (struct slice){};
    struct slice reason;
    if (slice_is(action, "reused"))
        reason = TEXT("reused the shared host. All requirements and native inputs match");
    else if (slice_is(action, "rebuilt"))
        reason = format("built the shared host. The cache check failed on {}",
                        member_text(&build, TEXT("reason")).length
                            ? member_text(&build, TEXT("reason"))
                            : TEXT("unknown inputs"));
    else if (slice_is(action, "dedicated")) {
        const struct json *missing = json_get(&build, TEXT("missing"));
        reason = format("built a dedicated host. The shared host lacks {}",
                        missing ? json_print(*missing) : (struct slice){});
        // Rust formats the serde Value; a missing member prints as `null` via format of Value::Null.
        if (!missing)
            reason = TEXT("built a dedicated host. The shared host lacks null");
    } else {
        struct json_list findings = {};
        struct json diagnostic = cli_diagnostic_new(&SESSION_WHY_UNANSWERED,
                                                    TEXT("No readable macOS development record in this app."));
        struct slice_list argv = {};
        PUSH(&argv, TEXT("exact"));
        PUSH(&argv, TEXT("dev"));
        PUSH(&argv, TEXT("macos"));
        PUSH(&argv, TEXT("--once"));
        cli_diagnostic_add_fix(&diagnostic,
                               cli_fix_command(TEXT("Build the app once"), APPLICABILITY_NONE, argv));
        PUSH(&findings, diagnostic);
        return cli_outcome_refused(findings);
    }
    struct slice text_out = format("Last successful macOS development build {}.\n", reason);
    struct json result = json_object();
    json_set(&result, TEXT("subject"), json_text(subject));
    json_set(&result, TEXT("why"), OBJECT({TEXT("build"), build}));
    json_set(&result, TEXT("text"), json_text(text_out));
    return cli_outcome_new(result, text_out);
}

struct cli_outcome cli_why_run(bool has_target, struct slice target) {
    struct slice subject = has_target ? target : (struct slice){};
    struct slice cwd = cli_cwd();
    if (slice_is(subject, "macos/publication"))
        return why_macos(cwd, subject);
    struct slice revision = {}, error = {};
    struct cli_outcome refused = {};
    struct json build = {};
    struct slice out_path = path_join(cwd, subject);
    bool has_app = path_is_file(path_join(cwd, TEXT("app.contract")));
    if (!source_revision(&revision, &error)
        || !read_build(out_path, has_app, cwd, revision, &build, &error))
        return refused_why(error);
    (void)refused;
    struct slice text = build_text(&build);
    struct json result = json_object();
    json_set(&result, TEXT("subject"), json_text(subject));
    json_set(&result, TEXT("why"), OBJECT({TEXT("build"), build}));
    json_set(&result, TEXT("text"), json_text(text));
    return cli_outcome_new(result, text);
}
