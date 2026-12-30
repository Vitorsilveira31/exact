// js/ts-build/src/web.rs, account_esm
#include "module-login.h"
#include "local-modules.h"
#include "../base/command.h"
#include "../driver/sources/ts-source.h"

static bool stage_files(struct slice stage, struct slice_slice_map files, struct slice *error) {
    struct slice directory = path_join(stage, TEXT("app"));
    EACH (file, files) {
        EACH (component, path_components(file->key)) {
            if (component->kind != PATH_NORMAL) {
                *error = format("Invalid browser module path {}", file->key);
                return false;
            }
        }
        struct slice path = path_join(directory, file->key);
        struct slice_option parent = path_parent(path);
        struct file_error io;
        if (!parent.some || !path_starts_with(path, directory)) {
            *error = format("Invalid browser module path {}", file->key);
            return false;
        }
        if (!directory_make_all(parent.value, &io) || !file_write_text(path, file->value, &io)) {
            *error = format("Cannot prepare modules/web/{}: {}", file->key, io.text);
            return false;
        }
    }
    return true;
}

static bool factory_only(struct slice output, struct slice *error) {
    // A computed import can survive bundling without an edge in the metafile.
    // It would then resolve through the browser's shared module map.
#if CONTRACT_TS_IMPORTS
    struct ts_tokens tokens = {};
    if (!ts_lex(output, &tokens)) {
        *error = TEXT("Invalid account module");
        return false;
    }
    for (uint32_t i = 0; i + 1 < tokens.count; ++i) {
        if (ts_is(tokens, i, "import") && ts_is(tokens, i + 1, "(")
            && !(i && (ts_is(tokens, i - 1, ".") || ts_is(tokens, i - 1, "?.")))) {
            *error = TEXT("Use static import paths so every account module is instantiated per login");
            return false;
        }
    }
#else
    if (slice_contains(output, TEXT("import("))) {
        *error = TEXT("Use static import paths so every account module is instantiated per login");
        return false;
    }
#endif
    return true;
}

static bool bundle_login(struct slice tool, struct slice stage, struct slice_slice_map files,
                         struct slice entry, struct slice *out, struct slice *error) {
    TRY(stage_files(stage, files, error));
    struct file_error io;
    struct slice import = json_print(json_text(format("./app/{}", entry)));
    struct slice wrapper = format("import * as app from {}; __exactLogin.sources = app;", import);
    if (!file_write_text(path_join(stage, TEXT("__exact_login.mjs")), wrapper, &io)) {
        *error = io.text;
        return false;
    }

    struct process command = {.directory = stage, .output = PROCESS_CAPTURED, .errors = PROCESS_CAPTURED};
#if !defined(_WIN32)
    command.words = TEXTS(TEXT("/usr/bin/env"), TEXT("-u"), TEXT("NODE_PATH"));
#endif
    EXTEND(&command.words,
           TEXTS(tool, TEXT("./__exact_login.mjs"), TEXT("--supported:top-level-await=true"),
                 TEXT("--banner:js=export async function create(__exactLogin){"),
                 TEXT("--footer:js=return __exactLogin.sources;}"), TEXT("--bundle"), TEXT("--format=esm"),
                 TEXT("--minify"), TEXT("--platform=browser"), TEXT("--tsconfig-raw={}"),
                 TEXT("--entry-names=index"), TEXT("--chunk-names=chunk-[hash]"),
                 TEXT("--out-extension:.js=.mjs"), TEXT("--log-level=error"), TEXT("--metafile=meta.json"),
                 TEXT("--outdir=__exact_web"), TEXT("--target=es2020")));
    struct process_result result;
    if (!process_run(&command, &result, &io)) {
        *error = format("Cannot start {}: {}", tool, io.text);
        return false;
    }
    if (result.code) {
        *error = slice_trim(result.errors);
        return false;
    }
    struct slice meta;
    if (!file_read_text(path_join(stage, TEXT("meta.json")), &meta, &io)) {
        *error = io.text;
        return false;
    }
    struct json document;
    TRY(json_parse(meta, &document, error));
    struct json inputs = json_member(&document, TEXT("inputs"));
    struct json outputs = json_member(&document, TEXT("outputs"));
    struct slice path = TEXT("__exact_web/index.mjs");
    struct json output = json_member(&outputs, path);
    struct json imports = json_member(&output, TEXT("imports"));
    if (inputs.kind != JSON_OBJECT || outputs.kind != JSON_OBJECT || outputs.object.count != 1
        || imports.kind != JSON_ARRAY || imports.array.count) {
        *error = TEXT("Use static import paths so every account module is instantiated per login");
        return false;
    }
    EACH (input, inputs.object) {
        struct slice name;
        if (!slice_is(input->key, "__exact_login.mjs")
            && !(slice_strip_prefix(input->key, TEXT("app/"), &name) && slice_slice_map_has(files, name))) {
            *error = format("Account module {} is outside modules/web", input->key);
            return false;
        }
    }
    if (!file_read_text(path_join(stage, path), out, &io)) {
        *error = io.text;
        return false;
    }
    return factory_only(*out, error);
}

bool web_module_login(struct slice_slice_map files, struct slice entry, struct slice *out,
                      struct slice *error) {
    struct slice tool, stage;
    TRY(web_bundler_path(&tool, error));
    struct file_error io;
    if (!temporary_directory_new((struct temporary_options){}, &stage, &io)) {
        *error = io.text;
        return false;
    }
    bool ok = bundle_login(tool, stage, files, entry, out, error);
    directory_remove_all(stage, nullptr);
    return ok;
}
