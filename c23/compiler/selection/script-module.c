#include "script-module.h"
#include "script-values.h"
#include "../base/file.h"
#include "../driver/sources/ts-source.h"
#include "../web/local-modules.h"

struct script_import_edit {
    uint32_t start, end;
    struct slice replacement;
    bool http, secrets;
};
LIST(script_import_edits, struct script_import_edit);

static bool import_word(struct ts_tokens t, uint32_t i) {
    return i < t.count && t.at[i].kind == TS_WORD;
}

static bool script_import(struct ts_tokens t, uint32_t i,
                          struct script_import_edits *edits, struct slice *error) {
    if (ts_is(t, i + 1, "type"))
        return true;
    if (ts_is(t, i + 1, "(") || ts_is(t, i + 1, ".")) {
        *error = TEXT("Hostless app.ts execution does not support dynamic imports");
        return false;
    }
    uint32_t end = i + 1;
    while (end < t.count && !ts_is(t, end, ";") && t.at[end].kind != TS_STRING)
        end = ts_next(t, end);
    if (end >= t.count || t.at[end].kind != TS_STRING) {
        *error = TEXT("Expected a module name in app.ts");
        return false;
    }
    struct slice spec = t.at[end].text;
    bool http = slice_is(spec, "exact:http");
    bool secrets = slice_is(spec, "exact:secrets");
    if (!http && !secrets) {
        *error = TEXT("Hostless app.ts execution does not support runtime imports");
        return false;
    }
    uint32_t stop = end + 1;
    if (ts_is(t, stop, ";"))
        stop++;
    if (!ts_is(t, i + 1, "{") || t.at[i + 1].mate != end - 2 || !ts_is(t, end - 1, "from")) {
        *error = format("Unsupported import form from {}", spec);
        return false;
    }
    struct builder replacement = {};
    uint32_t member = i + 2, close = t.at[i + 1].mate;
    for (; member < close;) {
        if (!import_word(t, member)) {
            *error = format("Unsupported import form from {}", spec);
            return false;
        }
        struct slice imported = t.at[member].text;
        if (http ? !slice_is(imported, "fetch") : !slice_in(imported, "read", "write", "remove")) {
            *error = format("Unsupported import {} from {}", imported, spec);
            return false;
        }
        struct slice local = imported;
        uint32_t next = member + 1;
        if (ts_is(t, next, "as")) {
            if (!import_word(t, next + 1)) {
                *error = format("Unsupported import form from {}", spec);
                return false;
            }
            local = t.at[next + 1].text;
            next += 2;
        }
        put_format(&replacement, "const {} = {}.{};", local,
                   http ? TEXT("__exact_http") : TEXT("__exact_secrets"), imported);
        if (next < close && !ts_is(t, next, ",")) {
            *error = format("Unsupported import form from {}", spec);
            return false;
        }
        member = next + ts_is(t, next, ",");
    }
    PUSH(edits, {t.at[i].start, t.at[stop - 1].end, built(&replacement), http, secrets});
    return true;
}

static bool script_imports(struct slice source, struct ts_tokens t, struct builder *out,
                           bool *uses_http, bool *uses_secrets, struct slice *error) {
    struct script_import_edits edits = {};
    for (uint32_t i = 0; i < t.count; ++i) {
        if (ts_is(t, i, "import") && !ts_is(t, i - 1, ".") && !ts_is(t, i - 1, "?."))
            TRY(script_import(t, i, &edits, error));
    }
    uint32_t at = 0;
    EACH (edit, edits) {
        if (edit->start < at)
            continue;
        put(out, slice_range(source, at, edit->start));
        put(out, edit->replacement);
        at = edit->end;
        *uses_http |= edit->http;
        *uses_secrets |= edit->secrets;
    }
    put(out, slice_from(source, at));
    return true;
}

bool script_module_compile(struct script_module *module, struct slice app, const struct plan *plan,
                           struct slice *error) {
    struct slice file = path_join(app, TEXT("app.ts"));
    struct slice source = {}, tool = {};
    struct file_error io = {};
    if (!file_read_text(file, &source, &io)) {
        *error = format("Cannot read app.ts: {}", io.text);
        return false;
    }
    struct ts_tokens tokens = {};
    if (!ts_lex(source, &tokens)) {
        *error = TEXT("Cannot parse app.ts");
        return false;
    }
    struct builder transformed = {};
    bool uses_http = false, uses_secrets = false;
    TRY(script_imports(source, tokens, &transformed, &uses_http, &uses_secrets, error));
    struct ts_module ts = {.file = file, .text = source, .tokens = tokens};
    TRY(web_bundler_path(&tool, error));
    struct process command = {
        .words = TEXTS(tool, TEXT("--loader=ts"), TEXT("--format=iife"), TEXT("--global-name=ExactApp"),
                       TEXT("--target=es2020"), TEXT("--platform=neutral"), TEXT("--charset=utf8"),
                       TEXT("--log-level=error"), TEXT("--tsconfig-raw={}")),
        .input = {true, built(&transformed)}, .output = PROCESS_CAPTURED, .errors = PROCESS_CAPTURED,
    };
    struct process_result output = {};
    if (!process_run(&command, &output, &io)) {
        *error = format("Cannot start {}: {}", tool, io.text);
        return false;
    }
    if (output.code != 0 || !output.output.length) {
        *error = format("Cannot compile app.ts: {}", slice_trim(output.errors));
        return false;
    }
    struct slice_list lines = {};
    struct script_grants grants = {.allowed = grant_set_none()};
    struct syntax_span span;
    struct slice literal = {};
    bool fetch = false;
    if (ts_grant_export(&ts, &span, &literal)) {
        EACH (raw, slice_lines(literal)) {
            struct slice line = slice_trim(*raw);
            struct slice_list words = slice_split_whitespace(line);
            if (!words.count)
                continue;
            struct slice family = words.at[0];
            if (uses_http && slice_is(family, "net.fetch")) {
                if (words.count == 2 && slice_is(words.at[1], "self"))
                    continue;
                fetch = true;
                PUSH(&lines, line);
            } else if (uses_http && slice_is(family, "fs.read")
                       && slice_contains(output.output, TEXT("exactBodyFrom"))) {
                PUSH(&lines, line);
            } else if (uses_secrets && slice_is(family, "secret.keep")) {
                PUSH(&lines, line);
                if (words.count >= 2)
                    slice_slice_map_put(&grants.presence, words.at[1],
                                        words.count > 2 ? words.at[2] : (struct slice){});
            } else if (slice_in(family, "timers", "sqlite.open", "secret.hold")) {
                *error = format("Unsupported grant in hostless app.ts: {}", family);
                return false;
            }
        }
    }
    if (uses_http && !fetch) {
        *error = TEXT("app.ts needs valid `net.fetch` grants for `exact:http`.");
        return false;
    }
    if (lines.count)
        TRY(grant_set_parse(slice_join(lines, TEXT("\n")), &grants.allowed, error));
    *module = (struct script_module){
        .plan = plan, .program = output.output, .sources = queries_app_source_names(plan),
        .grants = grants,
    };
    return true;
}

bool script_module_call(struct script_module *module, struct slice source, bool one_shot,
                        struct u8_list args, struct api_reply *reply, bool *answered,
                        struct slice *error) {
    struct json arguments = {}, result = {};
    TRY(script_arguments(module->plan, source, args, &arguments, error));
    struct script_js *runtime = nullptr;
    TRY(script_js_open(module->program, &module->grants, &runtime, error));
    bool called = script_js_call(runtime, source, one_shot, &arguments, &result, error);
    script_js_close(runtime);
    if (!called)
        return false;
    struct json withheld = json_member(&result, TEXT("withheld"));
    if (withheld.kind == JSON_BOOL && withheld.boolean) {
        *answered = false;
        return true;
    }
    *answered = true;
    return script_reply(module->plan, source, &result, reply, error);
}
