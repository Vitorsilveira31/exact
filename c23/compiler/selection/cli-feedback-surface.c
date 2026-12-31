// cli/src/ops/feedback/surface.rs
#include "cli-feedback.h"
#include "../syntax/syntax.h"

static bool known_host_target(struct slice host) {
    return slice_in(host, "web", "ios", "macos", "android", "linux", "windows", "watchos",
                    "tvos");
}

bool cli_feedback_compute_exact3_surface_summary(struct slice project_dir,
                                                 struct cli_feedback_surface_summary *out,
                                                 struct slice *error) {
    struct slice contract_path = path_join(project_dir, TEXT("app.contract"));
    if (!path_is_file(contract_path)) {
        *error = TEXT("no app.contract found for --surface");
        return false;
    }
    struct slice source;
    struct file_error io = {};
    if (!file_read_text(contract_path, &source, &io)) {
        *error = format("read app.contract: {}", io.text);
        return false;
    }
    size_t screen_count = 0, state_count = 0, action_count = 0;
    struct slice_set audit_codes = {};
    struct ast_file file = {};
    struct syntax_error syntax_problem = {};
    if (parser_parse(source, &file, &syntax_problem)) {
        screen_count = file.components.count;
        EACH (component, file.components) {
            state_count += component->states.count;
            EACH (action, component->actions)
                if (ast_action_is_authored(action))
                    action_count++;
            action_count += component->mutations.count + component->tasks.count;
        }
    } else {
        slice_set_add(&audit_codes, TEXT("CONTRACT-SYNTAX"));
    }

    struct slice_set host_targets = {};
    struct slice raw;
    if (file_read_text(path_join(project_dir, TEXT("app.json")), &raw, nullptr)) {
        struct json value;
        struct slice problem = {};
        if (json_parse(raw, &value, &problem)) {
            struct json hosts = json_member(&value, TEXT("hosts"));
            if (hosts.kind == JSON_ARRAY) {
                EACH (host, hosts.array) {
                    if (host->kind == JSON_STRING && known_host_target(host->string))
                        slice_set_add(&host_targets, host->string);
                }
            }
        }
    }
    if (!host_targets.count)
        slice_set_add(&host_targets, TEXT("web"));

    struct slice_list targets = {}, codes = {};
    EACH (target, host_targets)
        PUSH(&targets, *target);
    EACH (code, audit_codes)
        PUSH(&codes, *code);
    *out = (struct cli_feedback_surface_summary){
        .kind = TEXT("exact3-structural-v1"),
        .screen_count = screen_count,
        .state_count = state_count,
        .action_count = action_count,
        .host_targets = targets,
        .audit_codes = codes,
    };
    return true;
}

struct json cli_feedback_surface_summary_value(const struct cli_feedback_surface_summary *summary) {
    return OBJECT({TEXT("kind"), json_text(summary->kind)},
                  {TEXT("screenCount"), json_u64(summary->screen_count)},
                  {TEXT("stateCount"), json_u64(summary->state_count)},
                  {TEXT("actionCount"), json_u64(summary->action_count)},
                  {TEXT("hostTargets"), json_texts(summary->host_targets)},
                  {TEXT("auditCodes"), json_texts(summary->audit_codes)});
}
