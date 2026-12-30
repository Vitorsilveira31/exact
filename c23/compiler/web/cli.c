// cli/src/static_web.rs and web/src/{build_entry,diagnostic,output}.rs
#include "route-loading.h"
#include "cold-controls.h"
#include "cli.h"
#include "embed.h"
#include "fragment.h"
#include "measure.h"
#include "witness.h"
#include "../base/file.h"
#include "../base/outside.h"
#include <stdio.h>

struct web_options {
    struct slice app, out;
    struct web_recording record;
    bool json;
};

static struct slice_option option(struct slice_slice_map values, struct slice key) {
    const struct slice *value = slice_slice_map_get(values, key);
    return value ? (struct slice_option){true, *value} : (struct slice_option){};
}

static struct slice parse_web(struct slice_list args, struct web_options *options) {
    if (!args.count || !slice_is(args.at[0], "build"))
        return TEXT("Expected build APP --out DIRECTORY");
    if (args.count < 2 || slice_starts(args.at[1], TEXT("-")))
        return TEXT("Expected an app directory");
    options->app = args.at[1];
    struct slice_set flags = {};
    struct slice_slice_map values = {};
    for (uint32_t i = 2; i < args.count; i++) {
        struct slice flag = args.at[i];
        if (slice_in(flag, "--dev", "--json", "--closure", "--map", "--agent-manifest", "--test-hooks", "--embed")
            && slice_set_add(&flags, flag))
            continue;
        if (!slice_in(flag, "--out", "--fragment", "--previous", "--history", "--element"))
            return format("Unexpected argument {}", flag);
        if (++i >= args.count || slice_starts(args.at[i], TEXT("-")))
            return format("{} needs a value", flag);
        if (slice_slice_map_has(values, flag))
            return format("{} is repeated", flag);
        slice_slice_map_put(&values, flag, args.at[i]);
    }
    struct web_recording *record = &options->record;
    record->development = slice_set_has(flags, TEXT("--dev"));
    record->test_hooks = slice_set_has(flags, TEXT("--test-hooks"));
    record->agent_manifest = slice_set_has(flags, TEXT("--agent-manifest"));
    record->report_closure = slice_set_has(flags, TEXT("--closure"));
    record->app_source_maps = slice_set_has(flags, TEXT("--map"));
    record->embed = slice_set_has(flags, TEXT("--embed"));
    record->previous = option(values, TEXT("--previous"));
    record->element = option(values, TEXT("--element"));
    struct slice_option fragment = option(values, TEXT("--fragment"));
    record->fragment = fragment.value;
    record->has_fragment = fragment.some;
    if (record->app_source_maps && !options->json)
        return TEXT("--map needs --json to return private TypeScript maps");
    if (record->test_hooks && !record->development)
        return TEXT("--test-hooks needs --dev");
    if (record->test_hooks && (record->agent_manifest || record->embed || fragment.some))
        return TEXT("--test-hooks cannot be combined with --agent-manifest, --embed or --fragment");
    if (record->agent_manifest && fragment.some)
        return TEXT("--agent-manifest cannot be combined with --fragment");
    if (record->embed && fragment.some)
        return TEXT("--embed cannot be combined with --fragment");
    if (record->embed && record->agent_manifest)
        return TEXT("--embed cannot be combined with --agent-manifest");
    if (record->element.some && !record->embed)
        return TEXT("--element requires --embed");
    struct slice_option history = option(values, TEXT("--history"));
    record->history = history.some ? history.value : record->embed ? TEXT("memory") : TEXT("document");
    if (slice_in(record->history, "hash", "memory")) {
        if (!record->embed)
            return format("--history {} requires --embed", record->history);
    } else if (!slice_is(record->history, "document")) {
        return format("Unknown --history mode {}; expected document, memory, or hash",
                      json_print(json_text(record->history)));
    }
    struct slice_option out = option(values, TEXT("--out"));
    if (!out.some)
        return TEXT("Expected --out DIRECTORY");
    options->out = out.value;
    return (struct slice){};
}

static struct json empty_array(void) {
    return json_array((struct json_list){});
}

static struct json artifacts(struct slice directory, struct slice_slice_map files) {
    struct json_list rows = {};
    EACH (file, files) {
        struct u8_x32 digest = sha256(file->value);
        struct slice revision = hex_text(digest.at, sizeof digest.at);
        PUSH(&rows, OBJECT({TEXT("path"), json_text(path_join(directory, file->key))},
                           {TEXT("revision"), json_text(revision)},
                           {TEXT("bytes"), json_u64(file->value.length)}));
    }
    return json_array(rows);
}

static void details(const struct web_build *build, struct json *result) {
    if (build->layout_warnings.count)
        json_set(result, TEXT("layout_warnings"), json_texts(build->layout_warnings));
    if (build->local_workers)
        json_set(result, TEXT("local_workers"), json_bool(true));
    if (build->regions.kind == JSON_OBJECT)
        json_set(result, TEXT("regions"), build->regions);
    if (build->control_needs.kind == JSON_OBJECT)
        json_set(result, TEXT("control_needs"), build->control_needs);
    if (build->route_loading.kind == JSON_OBJECT)
        json_set(result, TEXT("route_loading"), build->route_loading);
    if (build->static_route_reasons.kind == JSON_OBJECT)
        json_set(result, TEXT("static_route_reasons"), build->static_route_reasons);
    if (build->head_policies.kind == JSON_OBJECT)
        json_set(result, TEXT("head_policies"), build->head_policies);
    if (build->reader_policies.kind == JSON_OBJECT) {
        json_set(result, TEXT("reader_policies"), build->reader_policies);
        if (build->reader_worker.length)
            json_set(result, TEXT("reader_worker"), json_text(build->reader_worker));
    }
    const struct web_recording *record = build->recording;
    if (record && record->witness_plan)
        json_set(result, TEXT("lowering_witness"),
                 web_lowering_witness(record->witness_plan, build->files, web_publication_key(record)));
}

static void refusal(struct json_list *findings, int status, struct slice error, bool private_map) {
    struct slice id = status == 2 ? TEXT("web.usage") : status == 3 ? TEXT("web.environment") : TEXT("web.input-invalid");
    struct slice code, message;
    if (status == 1 && slice_starts(error, TEXT("manifest-"))
        && slice_split_once(error, TEXT(": "), &code, &message))
        id = code;
    struct slice class = status == 2 ? TEXT("usage") : status == 3 ? TEXT("environment") : TEXT("finding");
    struct slice fix = TEXT("Repair the Contract source at the compiler's range");
    if (status == 2)
        fix = TEXT("Use build APP --out NEW_DIRECTORY [--dev] [--fragment ID] [--previous DIRECTORY] "
                   "[--agent-manifest] [--json [--map]]");
    if (status == 3)
        fix = TEXT("Choose a new output destination in a writable parent and retry");
    if (status == 3 && slice_starts(error, TEXT("Cannot open app:")))
        fix = TEXT("Pass an existing app directory");
    if (status == 2 && slice_starts(error, TEXT("The fragment root must")))
        fix = TEXT("Pass an id beginning with an ASCII letter or _");
    if (status == 1 && slice_contains(error, TEXT(" uses reserved prefix /")))
        fix = TEXT("Choose a path outside the web publisher's reserved paths");
    if (status == 1 && slice_starts(error, TEXT("Agent manifest sidecar overlaps")))
        fix = TEXT("Rename the colliding route or asset, or build without the agent manifest sidecar");
    if (status == 1 && slice_starts(error, TEXT("Cannot build agent manifest:")))
        fix = TEXT("Repair the declared tool face or rebuild the app");
    web_refusal(findings, id, class, error, fix, json_null(), private_map);
}

static struct json next_commands(struct json_list findings) {
    struct json_list commands = {};
    EACH (finding, findings) {
        struct json fixes = json_member(finding, TEXT("fixes"));
        if (fixes.kind != JSON_ARRAY)
            continue;
        EACH (fix, fixes.array) {
            struct json action = json_member(fix, TEXT("action"));
            struct json args = json_member(&action, TEXT("argv"));
            if (args.kind != JSON_ARRAY)
                continue;
            bool known = false;
            EACH (prior, commands)
                known |= json_equal(args, json_member(prior, TEXT("argv")));
            if (!known)
                PUSH(&commands, OBJECT({TEXT("argv"), args}, {TEXT("why"), json_member(fix, TEXT("title"))},
                                       {TEXT("applicability"), json_member(fix, TEXT("applicability"))}));
        }
    }
    return json_array(commands);
}

static int error_status(struct json_list findings) {
    int status = 0;
    EACH (finding, findings) {
        struct json severity = json_member(finding, TEXT("severity"));
        if (severity.kind != JSON_STRING || !slice_is(severity.string, "error"))
            continue;
        struct json type = json_member(finding, TEXT("class"));
        int level = type.kind != JSON_STRING ? 1 : slice_is(type.string, "environment") ? 3
                    : slice_is(type.string, "usage") ? 2 : slice_is(type.string, "internal") ? 4 : 1;
        if (level > status)
            status = level;
    }
    return status;
}

// web/src/admission.rs. Prepare both modes without publishing any files.
int web_check_site(struct slice entry, struct compile_session *session, struct json_list *findings) {
    for (int mode = 0; mode < 2; mode++) {
        struct web_recording record = {.development = mode != 0};
        struct web_build build = {.recording = &record, .check_session = session};
        record.findings = &build.findings;
        struct slice error = {};
        bool prepared = web_compile_site(entry, &build, &error);
        int status = error_status(build.findings);
        if (!prepared && !status) {
            status = build.environment_error ? 3 : 1;
            refusal(&build.findings, status, error, false);
        }
        EACH (item, build.findings) {
            struct json severity = json_member(item, TEXT("severity"));
            if (!mode || (severity.kind == JSON_STRING && slice_is(severity.string, "error")))
                PUSH(findings, *item);
        }
        if (status)
            return status;
    }
    return 0;
}

static struct json receipt(struct slice_list args, const struct web_options *options, struct slice contract,
                           int64_t started, bool parsed, bool prepared) {
    const struct web_recording *record = &options->record;
    struct json row = web_build_receipt(contract, options->out, prepared ? record : nullptr, started);
    json_set(&row, TEXT("argv"), json_texts(args));
    if (parsed) {
        struct json *input = json_get(&row, TEXT("input"));
        json_set(input, TEXT("app"), json_text(options->app));
        json_set(input, TEXT("dev"), json_bool(record->development));
        json_set(input, TEXT("fragment"), record->has_fragment ? json_text(record->fragment) : json_null());
    } else {
        json_set(&row, TEXT("input"), json_null());
        json_set(&row, TEXT("elapsed_ms"), json_u64(0));
    }
    return row;
}

static void web_terminal(struct slice verdict, const struct web_build *build, const struct json *result, int status) {
    struct builder text = {};
    put_format(&text, "{}: ", verdict);
    if (!status) {
        put_format(&text, "Built {} files", build->files.count);
        const struct json *largest = json_get(result, TEXT("largest_page"));
        if (largest) {
            struct json raw = json_member(largest, TEXT("raw"));
            struct json compressed = json_member(largest, TEXT("compressed"));
            char sizes[96];
            snprintf(sizes, sizeof sizes, "%.1f kB, %.1f kB compressed", raw.whole / 1000., compressed.whole / 1000.);
            put_format(&text, "\nLargest page: {}, {}", json_member(largest, TEXT("file")).string, slice_of(sizes));
        }
        web_route_report_text(&text, &build->route_loading);
        web_cold_notes(&text, &build->control_needs);
        EACH (warning, build->layout_warnings)
            put_format(&text, "\nwarning: {}", *warning);
    } else if (status != 2) {
        struct slice_u32_map counts = {};
        EACH (finding, build->findings) {
            struct json id = json_member(finding, TEXT("id"));
            if (id.kind == JSON_STRING) {
                bool fresh;
                uint32_t *count = slice_u32_map_entry(&counts, id.string, &fresh);
                ++*count;
            }
        }
        EACH (entry, counts) {
            if (entry != counts.at)
                put(&text, TEXT("; "));
            put_format(&text, "{}: {}", entry->key, entry->value);
        }
    }
    EACH (finding, build->findings) {
        struct json id = json_member(finding, TEXT("id"));
        struct json message = json_member(finding, TEXT("message"));
        if (id.kind == JSON_STRING && message.kind == JSON_STRING)
            put_format(&text, "\n[{}] {}", id.string, message.string);
        struct json fixes = json_member(finding, TEXT("fixes"));
        if (fixes.kind == JSON_ARRAY)
            EACH (fix, fixes.array) {
                struct json title = json_member(fix, TEXT("title"));
                if (title.kind == JSON_STRING)
                    put_format(&text, "\n{}", title.string);
            }
    }
    put_byte(&text, '\n');
    print(built(&text));
}

int web_cli(int argc, char **argv) {
    int64_t started = clock_monotonic();
    struct web_options options = {};
    struct slice_list args = {};
    struct slice error = {};
    bool maps = false;
    for (int i = 0; i < argc; ++i) {
        struct slice arg = slice_of(argv[i]);
        if (!valid_utf8(arg.at, arg.length)) {
            error = TEXT("Arguments must be UTF-8");
            options.json = false;
            break;
        }
        PUSH(&args, arg);
        options.json |= slice_is(arg, "--json");
        maps |= slice_is(arg, "--map");
    }
    if (!error.length)
        error = parse_web(args, &options);
    bool parsed = !error.length;
    bool prepared = false;
    int status = parsed ? 0 : 2;
    struct web_recording *record = &options.record;
    struct web_build build = {.recording = record};
    record->findings = &build.findings;
    struct json result = {};
    struct slice contract = parsed ? path_join(options.app, TEXT("app.contract")) : (struct slice){};
    if (parsed) {
        struct slice app;
        struct file_error io;
        if (record->embed && !web_embed_options(record, &error))
            status = 2;
        else if (!path_canonical(options.app, &app, &io)) {
            status = 3;
            error = format("Cannot open app: {}", io.text);
        } else if (record->has_fragment && !web_fragment_root_valid(record->fragment)) {
            status = 2;
            error = TEXT("The fragment root must be an element id using letters, digits, _ or -");
        } else if (!web_compile_site(path_join(app, TEXT("app.contract")), &build, &error))
            status = build.environment_error ? 3 : 1;
        else if (error_status(build.findings))
            status = error_status(build.findings);
        else {
            prepared = true;
            if (!web_measure(build.files, build.statuses, options.json, &result, &error)
                || !web_publish_recorded(options.out, build.files, record, &error))
                status = 3;
        }
    }
    if (status) {
        int reported = error_status(build.findings);
        if (reported)
            status = reported;
        else
            refusal(&build.findings, status, error, !parsed && !options.json && maps);
        result = json_null();
    } else {
        details(&build, &result);
        if (record->enumerated_urls.count)
            json_set(&result, TEXT("enumerated_urls"), json_texts(record->enumerated_urls));
        if (record->app_source_maps && record->source_maps.kind == JSON_OBJECT)
            json_set(&result, TEXT("app_source_maps"), record->source_maps);
        if (record->report_closure)
            json_set(&result, TEXT("closure"), record->closure);
    }
    const struct slice verdicts[] = {TEXT("pass"), TEXT("findings"), TEXT("usage"), TEXT("environment"), TEXT("internal")};
    if (options.json) {
        struct json row = receipt(args, &options, contract, started, parsed, prepared);
        struct json envelope = OBJECT(
            {TEXT("envelope"), json_u64(1)}, {TEXT("verb"), parsed ? json_text(TEXT("build")) : json_null()},
            {TEXT("verdict"), json_text(verdicts[status])}, {TEXT("exit_code"), json_u64(status)},
            {TEXT("result"), result}, {TEXT("findings"), json_array(build.findings)},
            {TEXT("next"), next_commands(build.findings)},
            {TEXT("artifacts"), status ? empty_array() : artifacts(options.out, build.files)},
            {TEXT("receipt"), row});
        print(format("{}\n", json_print(envelope)));
    } else
        web_terminal(verdicts[status], &build, &result, status);
    return fflush(stdout) == 0 && !ferror(stdout) ? status : 3;
}

int web_cli_site(struct slice contract, struct slice directory, bool record, bool report, bool game,
                 bool development) {
    int64_t started = report ? clock_monotonic() : 0;
    struct web_recording receipt = {.development = development};
    struct web_build build = {.recording = record || report || development ? &receipt : nullptr, .game = game};
    receipt.findings = &build.findings;
    struct slice refusal = {};
    struct json result = {};
    if (!web_compile_site(contract, &build, &refusal)
        || (report && !web_measure(build.files, build.statuses, true, &result, &refusal))) {
        if (report && build.address_refusal.kind == JSON_OBJECT) {
            json_set(&build.address_refusal, TEXT("receipt"),
                     web_build_receipt(contract, directory, nullptr, started));
            print(format("{}\n", json_print(build.address_refusal)));
        } else
            print_error(format("{}: {}\n", contract, refusal));
        return build.environment_error ? 3 : 1;
    }
    bool published = record ? web_publish_recorded(directory, build.files, &receipt, &refusal)
                            : web_publish_new(directory, build.files, &refusal);
    if (!published) {
        print_error(format("{}: {}\n", directory, refusal));
        return 3;
    }
    if (report && build.findings.count)
        json_set(&result, TEXT("findings"), json_array(build.findings));
    if (report) {
        details(&build, &result);
        json_set(&result, TEXT("receipt"), web_build_receipt(contract, directory, &receipt, started));
        print(format("{}\n", json_print(result)));
    }
    return 0;
}
