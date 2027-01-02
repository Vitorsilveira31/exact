// cli/src/ops/verify.rs, session/verify/src/{lib,walk,key,facts,served}.rs,
// session/verify/api/src/lib.rs; report slices live in the session arena.
#include "cli-verify.h"
#include "verify-world.h"
#include "cli-session-internal.h"
#include "verify/urls.h"
#include "session-state.h"
#include "contract-test.h"
#include "manifest.h"
#include "contract-test-calls.h"
#include "../driver/driver.h"
#include "../driver/forma-params.h"
#include "../core-plan/admit.h"
#include "../base/file.h"
#include "../base/outside.h"
#include "../core-engine/development-design.h"
#include "../core-engine/development-scene.h"
#include "../core-engine/development-state.h"
#include "../core-engine/development-scroll.h"
#include "../core-engine/development-verify.h"
#include "../core-engine/verify-engine-state.h"
#include "../model/verdict.h"
#include "../lower/lower.h"
#include "../plan/plan.h"
#include "../diag/diag.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdatomic.h>

struct scene_metrics contract_test_measure(void *, const struct text_measure_request *request);

enum : uint32_t {
    VERIFY_COVERAGE_SIZE = 16,
};

static const struct slice VERIFY_COVERAGE_NAMES[VERIFY_COVERAGE_SIZE] = {
    TEXT("actions"), TEXT("derives"), TEXT("render bindings"), TEXT("render regions"),
    TEXT("render keys"), TEXT("handlers"), TEXT("arguments"), TEXT("timer expressions"),
    TEXT("timer delays"), TEXT("sequence expressions"), TEXT("surface arguments"),
    TEXT("route guards"), TEXT("state initializers"), TEXT("page expressions"),
    TEXT("resources"), TEXT("function bodies"),
};

#include "verify/scene_checks.c"
#include "verify/walk.inc"
#include "verify/properties-walk.inc"
#include "verify/world.c"
#include "verify/replay.c"
#include "cli-verify-receipt.inc"
#include "verify/urls-adapter.inc"
#include "verify/facts.c"
#include "verify/lib.c"
#include "verify/served.c"

static struct json verify_no_app_diag(struct slice message) {
    struct json diagnostic = cli_diagnostic_new(&SESSION_NO_APP, message);
    json_set(&diagnostic, TEXT("lost"), json_text(TEXT("Nothing ran.")));
    json_set(&diagnostic, TEXT("expected"), json_text(TEXT("an app directory")));
    cli_diagnostic_add_fix(
        &diagnostic,
        cli_fix_command(format("Read the rule for {}", SESSION_NO_APP.name),
                        APPLICABILITY_NONE,
                        TEXTS(TEXT("exact"), TEXT("explain"), SESSION_NO_APP.name)));
    return diagnostic;
}

struct cli_outcome cli_verify_run(const struct cli_session_params *params) {
    struct slice app = params->cwd;
    if (params->has_target) {
        app = path_join(params->cwd, params->target);
        if (!path_is_file(path_join(app, TEXT("app.contract")))) {
            struct json_list findings = {};
            PUSH(&findings,
                 verify_no_app_diag(format("no app.contract in `{}`", params->target)));
            return cli_outcome_refused(findings);
        }
    } else if (!path_is_file(path_join(app, TEXT("app.contract")))) {
        struct json_list findings = {};
        PUSH(&findings, verify_no_app_diag(TEXT("no app.contract in the current directory")));
        return cli_outcome_refused(findings);
    }
    struct cli_outcome out = verify_lib_run(app, &params->args, nullptr);
    if (out.result.kind == JSON_OBJECT)
        served_receipt_findings(&out);
    return out;
}
