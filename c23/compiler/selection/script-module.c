#include "script-module.h"
#include "script-values.h"
#include "../base/file.h"
#include "../driver/sources/ts-source.h"
#include "../web/local-modules.h"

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
    for (uint32_t i = 0; i < tokens.count; i++) {
        if (ts_is(tokens, i, "import") && !ts_is(tokens, i + 1, "type")) {
            *error = TEXT("Hostless app.ts execution does not support runtime imports");
            return false;
        }
    }
    TRY(web_bundler_path(&tool, error));
    struct process command = {
        .words = TEXTS(tool, TEXT("--loader=ts"), TEXT("--format=iife"), TEXT("--global-name=ExactApp"),
                       TEXT("--target=es2020"), TEXT("--platform=neutral"), TEXT("--charset=utf8"),
                       TEXT("--log-level=error"), TEXT("--tsconfig-raw={}")),
        .input = {true, source}, .output = PROCESS_CAPTURED, .errors = PROCESS_CAPTURED,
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
    *module = (struct script_module){
        .plan = plan, .program = output.output, .sources = queries_app_source_names(plan),
    };
    return true;
}

bool script_module_call(struct script_module *module, struct slice source, struct u8_list args,
                        struct api_reply *reply, struct slice *error) {
    if (!module->runtime)
        TRY(script_js_open(module->program, &module->runtime, error));
    struct json arguments = {}, result = {};
    TRY(script_arguments(module->plan, source, args, &arguments, error));
    TRY(script_js_call(module->runtime, source, &arguments, &result, error));
    return script_reply(module->plan, source, &result, reply, error);
}

void script_module_close(struct script_module *module) {
    script_js_close(module->runtime);
    module->runtime = nullptr;
}
