// cli/op/src/lib.rs and cli/src/render.rs: the envelope every command returns
#ifndef EXACT_SELECTION_CLI_OP_H
#define EXACT_SELECTION_CLI_OP_H
#include "../base/common.h"
#include "../diag/diag.h"

enum cli_verdict {
    CLI_VERDICT_PASS = 0,
    CLI_VERDICT_FINDINGS = 1,
    CLI_VERDICT_USAGE = 2,
    CLI_VERDICT_ENVIRONMENT = 3,
    CLI_VERDICT_INTERNAL = 4,
};

struct cli_next {
    struct slice_list argv;
    struct slice why;
    enum applicability applicability;
};
LIST(cli_next_list, struct cli_next);

struct cli_artifact {
    struct slice path, revision;
    uint64_t bytes;
};
LIST(cli_artifact_list, struct cli_artifact);

// What a handler returns: its result as data and as text, and the rest of the envelope.
struct cli_outcome {
    struct json result;
    struct slice text;
    struct json_list findings;
    struct cli_next_list next;
    struct cli_artifact_list artifacts;
};

struct cli_receipt {
    struct slice_list argv;
    struct json input;
    uint64_t elapsed_ms;
};

struct cli_envelope {
    bool has_verb;
    struct slice verb;
    enum cli_verdict verdict;
    int exit_code;
    struct json result;
    struct json_list findings;
    struct cli_next_list next;
    struct cli_artifact_list artifacts;
    struct slice text;
    struct cli_receipt receipt;
};

struct cli_outcome cli_outcome_new(struct json result, struct slice text);
struct cli_outcome cli_outcome_refused(struct json_list findings);
enum cli_verdict cli_verdict_of(const struct json_list *findings, bool strict);
struct slice cli_verdict_word(enum cli_verdict verdict);
struct slice cli_applicability_word(enum applicability applicability);
struct slice cli_applicability_describe(enum applicability applicability);
struct cli_envelope cli_envelope_new(bool has_verb, struct slice verb, struct cli_outcome outcome,
                                     struct cli_receipt receipt, bool strict);
struct slice cli_render_argv(struct slice_list argv);
struct slice cli_render_diagnostic(const struct json *diagnostic, int depth);
struct slice cli_envelope_text(const struct cli_envelope *envelope);
struct slice cli_envelope_json_text(const struct cli_envelope *envelope);
int cli_emit(const struct cli_envelope *envelope, bool json);

// Diagnostic records as the JSON the diagnostic record schema describes.
struct json cli_diagnostic_new(const struct id *id, struct slice message);
struct json cli_fix_command(struct slice title, enum applicability applicability, struct slice_list argv);
void cli_diagnostic_add_fix(struct json *diagnostic, struct json fix);

struct slice cli_cwd(void);
struct slice_list cli_argv_with_exact(int argc, char **argv);
uint64_t cli_elapsed_ms(int64_t start_ns);
#endif
