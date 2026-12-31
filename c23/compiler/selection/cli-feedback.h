// `exact feedback`: redaction, identity, sessions and submission (cli/src/ops/feedback/).
#ifndef EXACT_SELECTION_CLI_FEEDBACK_H
#define EXACT_SELECTION_CLI_FEEDBACK_H
#include "cli-op.h"
#include "../base/file.h"

// ---- Redaction (cli/src/ops/feedback/redact.rs) ----------------------------------------------

struct cli_feedback_redact_report {
    struct slice redacted;
    size_t secret_matches;
    size_t high_entropy_hits;
};

struct cli_feedback_redact_report cli_feedback_redact_text(struct slice input);
size_t cli_feedback_count_high_entropy_tokens(struct slice input);
bool cli_feedback_sanitize_repro_url(struct slice raw, struct slice *out);

// ---- Identity and consent (cli/src/ops/feedback/identity.rs) ----------------------------------

enum cli_feedback_consent_mode : uint8_t {
    CLI_FEEDBACK_CONSENT_ASK = 0,
    CLI_FEEDBACK_CONSENT_LOCAL = 1,
    CLI_FEEDBACK_CONSENT_ALWAYS = 2,
    CLI_FEEDBACK_CONSENT_NEVER = 3,
};

const char *cli_feedback_consent_mode_name(enum cli_feedback_consent_mode mode);
const char *cli_feedback_consent_mode_debug(enum cli_feedback_consent_mode mode);
bool cli_feedback_consent_mode_parse(struct slice name, enum cli_feedback_consent_mode *out);

struct cli_feedback_project_consent {
    enum cli_feedback_consent_mode mode;
    bool include_surface;
    struct slice_option cohort_project_id;
};

MAP(cli_feedback_project_map, struct slice, struct cli_feedback_project_consent, slice_order);

struct cli_feedback_config {
    struct cli_feedback_project_map projects;
    bool allow_source_disclosure;
};

struct cli_feedback_project_consent cli_feedback_project_consent_default(void);
struct cli_feedback_config cli_feedback_load_config(void);
bool cli_feedback_save_config(const struct cli_feedback_config *cfg, struct slice *error);
struct cli_feedback_project_consent
cli_feedback_effective_consent_for(const struct cli_feedback_config *cfg, struct slice key);
struct cli_feedback_project_consent cli_feedback_effective_consent(struct slice project_dir);
bool cli_feedback_effective_consent_with_config(struct slice project_dir,
                                                const struct cli_feedback_config *cfg,
                                                struct cli_feedback_project_consent *out);

struct slice cli_feedback_sha256_hex(struct slice data);
struct slice cli_feedback_hex_encode(const uint8_t *bytes, size_t count);
struct slice cli_feedback_mint_uuid_v4(void);

struct slice cli_feedback_config_root_dir(void);
struct slice cli_feedback_consent_config_path(void);
struct slice cli_feedback_salt_file_path(void);
bool cli_feedback_is_globally_disabled(void);
bool cli_feedback_is_ephemeral_env(void);
bool cli_feedback_is_agent_sandbox_env(void);
bool cli_feedback_git_output(struct slice project_dir, struct slice_list args, struct slice *out);
bool cli_feedback_git_rev_parse(struct slice project_dir, struct slice flag, struct slice *out);
struct slice cli_feedback_canonical_project_key(struct slice project_dir);
bool cli_feedback_write_new_salt(struct slice path, struct slice *hex, struct slice *error);
bool cli_feedback_load_or_create_machine_salt(struct u8_list *out, struct slice *error);
bool cli_feedback_reset_machine_salt(struct slice *prefix, struct slice *error);
struct slice cli_feedback_compute_workspace_id_for(struct slice key);

// ---- Sessions and audit (cli/src/ops/feedback/session.rs) --------------------------------------

#define CLI_FEEDBACK_MAX_CLI_TELEMETRY_LINES 500u
#define CLI_FEEDBACK_DEFAULT_SESSION_GAP_SECS (4u * 60u * 60u)

struct cli_feedback_session_meta {
    struct slice session_id;
    struct slice_option run_id;
    struct slice started_at;
    uint64_t started_epoch;
    uint64_t last_activity_epoch;
    struct slice_option ended_at;
    struct u64_option ended_epoch;
    bool sealed;
    struct slice_option cohort_project_id;
    struct slice_option base_git_head;
};

struct cli_feedback_telemetry_line {
    struct slice id;
    struct slice ts;
    uint64_t epoch;
    struct slice source;
    struct slice component;
    struct slice_option exact_revision;
    struct slice verb;
    struct slice_option target;
    int32_t exit;
    uint64_t ms;
    struct slice_list error_codes;
};

struct cli_feedback_telemetry_line_option {
    bool some;
    struct cli_feedback_telemetry_line value;
};
struct cli_feedback_note_detail {
    struct slice_option expected;
    struct slice_option observed;
    struct slice_option workaround;
    struct slice_option detail;
    struct slice_option repro_input;
    struct slice_option repro_url;
    struct slice_option exact_revision;
    struct cli_feedback_telemetry_line_option command;
};
struct cli_feedback_note_detail_option {
    bool some;
    struct cli_feedback_note_detail value;
};

struct cli_feedback_note {
    struct slice id;
    struct slice ts;
    struct slice component;
    struct slice kind;
    struct slice_option area;
    struct slice_option capability;
    struct slice_option status;
    struct slice_option error_code;
    struct slice_option seam;
    struct slice_option receipt_ref;
    struct u32_option cost_min;
    struct slice summary;
    struct cli_feedback_note_detail_option detail;
    size_t secret_matches;
    size_t high_entropy_hits;
};

struct cli_feedback_receipt_ack {
    struct slice ts;
    struct slice receipt_id;
    struct slice reason;
    size_t secret_matches;
    size_t high_entropy_hits;
};

struct cli_feedback_blocking_receipt {
    struct slice id;
    struct slice kind;
    struct slice description;
    bool explained;
    bool acked;
};

struct cli_feedback_audit_summary {
    size_t total_receipts;
    size_t explained_receipts;
    size_t acked_receipts;
    size_t unexplained_receipts;
    size_t note_count;
    size_t workaround_count;
    size_t need_count;
    size_t win_count;
    size_t uncoded_cli_failures;
};

struct cli_feedback_telemetry_event {
    struct slice component;
    struct slice source;
    struct slice event_type;
    struct slice_option verb;
    struct slice_option target;
    struct slice_option code_or_topic;
    uint64_t count;
    struct u64_option span_ms;
    struct bool_option recovered;
};

LIST(cli_feedback_telemetry_line_list, struct cli_feedback_telemetry_line);
LIST(cli_feedback_note_list, struct cli_feedback_note);
LIST(cli_feedback_receipt_ack_list, struct cli_feedback_receipt_ack);
LIST(cli_feedback_blocking_receipt_list, struct cli_feedback_blocking_receipt);
LIST(cli_feedback_telemetry_event_list, struct cli_feedback_telemetry_event);

struct cli_feedback_audit_evaluation {
    struct cli_feedback_session_meta meta;
    struct cli_feedback_blocking_receipt_list receipts;
    struct cli_feedback_audit_summary summary;
    struct cli_feedback_telemetry_event_list telemetry_events;
    struct cli_feedback_telemetry_line_list commands;
    size_t cli_failures;
    size_t uncoded_cli_failures;
    struct cli_feedback_note_list notes;
    struct cli_feedback_receipt_ack_list acks;
};

struct slice cli_feedback_format_utc_rfc3339(uint64_t epoch_secs);
uint64_t cli_feedback_now_epoch_secs(void);
struct slice cli_feedback_now_rfc3339(void);
struct slice cli_feedback_feedback_root(struct slice project_dir);
struct slice cli_feedback_session_dir(struct slice project_dir, struct slice session_id);
bool cli_feedback_is_safe_session_id(struct slice s);
bool cli_feedback_lock_file(struct slice lock_path, int32_t *fd, struct slice *error);
void cli_feedback_unlock_file(int32_t fd);
bool cli_feedback_write_atomic(struct slice path, struct slice bytes, struct slice *error);
bool cli_feedback_begin_session(struct slice project_dir, struct slice_option cohort_project_id,
                                struct cli_feedback_session_meta *out, struct slice *error);
bool cli_feedback_load_session_meta(struct slice project_dir, struct slice sid,
                                    struct cli_feedback_session_meta *out);
bool cli_feedback_save_session_meta(struct slice project_dir,
                                    const struct cli_feedback_session_meta *meta,
                                    struct slice *error);
bool cli_feedback_resolve_or_create_active_session(struct slice project_dir,
                                                   struct slice_option default_label,
                                                   struct cli_feedback_session_meta *out,
                                                   struct slice *error);
bool cli_feedback_seal_session(struct slice project_dir, struct cli_feedback_session_meta *meta,
                               struct slice *error);
bool cli_feedback_append_cli_telemetry(struct slice project_dir, struct slice sid,
                                       struct cli_feedback_telemetry_line line, struct slice *error);
bool cli_feedback_append_note(struct slice project_dir, struct slice sid,
                              struct cli_feedback_note *note, struct slice *error);
bool cli_feedback_append_ack(struct slice project_dir, struct slice sid,
                             const struct cli_feedback_receipt_ack *ack, struct slice *error);
struct cli_feedback_telemetry_line_list cli_feedback_command_receipts(struct slice project_dir,
                                                                       struct slice session_id);
struct cli_feedback_audit_evaluation
cli_feedback_evaluate_session_audit(struct slice project_dir,
                                    const struct cli_feedback_session_meta *meta);

bool cli_feedback_session_meta_parse(struct slice text, struct cli_feedback_session_meta *out,
                                     struct slice *error);
bool cli_feedback_telemetry_line_parse(struct slice text, struct cli_feedback_telemetry_line *out,
                                       struct slice *error);
bool cli_feedback_note_parse(struct slice text, struct cli_feedback_note *out, struct slice *error);
bool cli_feedback_receipt_ack_parse(struct slice text, struct cli_feedback_receipt_ack *out,
                                    struct slice *error);
struct json cli_feedback_session_meta_value(const struct cli_feedback_session_meta *meta);
struct json cli_feedback_telemetry_line_value(const struct cli_feedback_telemetry_line *line);
struct json cli_feedback_note_detail_value(const struct cli_feedback_note_detail *detail);
struct json cli_feedback_note_value(const struct cli_feedback_note *note);
struct json cli_feedback_receipt_ack_value(const struct cli_feedback_receipt_ack *ack);
struct json cli_feedback_blocking_receipt_value(const struct cli_feedback_blocking_receipt *receipt);
struct json cli_feedback_audit_summary_value(const struct cli_feedback_audit_summary *summary);
struct json cli_feedback_telemetry_event_value(const struct cli_feedback_telemetry_event *event);

// ---- Tier 2 surface summary (cli/src/ops/feedback/surface.rs) ---------------------------------

struct cli_feedback_surface_summary {
    struct slice kind;
    size_t screen_count;
    size_t state_count;
    size_t action_count;
    struct slice_list host_targets;
    struct slice_list audit_codes;
};

bool cli_feedback_compute_exact3_surface_summary(struct slice project_dir,
                                                 struct cli_feedback_surface_summary *out,
                                                 struct slice *error);
struct json cli_feedback_surface_summary_value(const struct cli_feedback_surface_summary *summary);

// ---- Operations (cli/src/ops/feedback/mod.rs) -------------------------------------------------

struct cli_feedback_request {
    struct slice cwd;
    struct slice action;            // target; empty means `status`
    struct slice_slice_map strings; // only the named arguments that are present
    struct slice_slice_map integers; // decimal text of the integer arguments present
    struct slice_set flags;          // flag names that are set
};

struct cli_feedback_request cli_feedback_request_new(struct slice cwd, struct slice action);
void cli_feedback_request_set_string(struct cli_feedback_request *request, struct slice name,
                                     struct slice value);
void cli_feedback_request_set_integer(struct cli_feedback_request *request, struct slice name,
                                      int64_t value);
void cli_feedback_request_set_flag(struct cli_feedback_request *request, struct slice name);

struct cli_outcome cli_feedback_run(const struct cli_feedback_request *request);
void cli_feedback_record_cli_exit(struct slice cwd, struct slice verb, struct slice_option host,
                                  const struct cli_envelope *envelope);
#endif
