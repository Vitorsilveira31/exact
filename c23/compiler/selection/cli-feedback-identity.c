// cli/src/ops/feedback/identity.rs
#include "cli-feedback.h"
#include "../base/command.h"
#include "../base/outside.h"
#include "../base/serde.h"
#ifndef _WIN32
#include <sys/stat.h>
#endif

static bool make_private(struct slice path) {
#ifndef _WIN32
    char *name = slice_c(path);
    (void)chmod(name, 0600);
#else
    (void)path;
#endif
    return true;
}

struct slice cli_feedback_hex_encode(const uint8_t *bytes, size_t count) {
    return hex_text(bytes, count);
}

struct slice cli_feedback_sha256_hex(struct slice data) {
    struct u8_x32 digest = sha256(data);
    return hex_text(digest.at, sizeof digest.at);
}

struct slice cli_feedback_mint_uuid_v4(void) {
    static const char DIGITS[] = "0123456789abcdef";
    uint8_t bytes[16] = {};
    struct file_error error = {};
    (void)random_fill(bytes, sizeof bytes, &error);
    bytes[6] = (uint8_t)((bytes[6] & 0x0f) | 0x40);
    bytes[8] = (uint8_t)((bytes[8] & 0x3f) | 0x80);
    char *out = allocate(36);
    for (size_t i = 0; i < 36; i++)
        out[i] = '-';
    uint32_t pos = 0;
    for (size_t i = 0; i < sizeof bytes; i++) {
        if (i == 4 || i == 6 || i == 8 || i == 10)
            pos++;
        out[pos] = DIGITS[bytes[i] >> 4];
        out[pos + 1] = DIGITS[bytes[i] & 0x0f];
        pos += 2;
    }
    return (struct slice){out, 36};
}

static struct slice_option non_empty_env(struct slice name) {
    struct slice_option value = environment(name);
    if (!value.some || !slice_trim(value.value).length)
        return (struct slice_option){};
    return value;
}

struct slice cli_feedback_config_root_dir(void) {
    struct slice_option value = non_empty_env(TEXT("EXACT3_FEEDBACK_CONFIG_DIR"));
    if (value.some)
        return value.value;
    value = non_empty_env(TEXT("XDG_CONFIG_HOME"));
    if (value.some)
        return value.value;
    value = non_empty_env(TEXT("HOME"));
    if (value.some)
        return path_join(value.value, TEXT(".config"));
    return path_join(directory_temporary(), TEXT("exact3-config"));
}

struct slice cli_feedback_consent_config_path(void) {
    return path_join(path_join(cli_feedback_config_root_dir(), TEXT("exact3")),
                     TEXT("feedback.json"));
}

struct slice cli_feedback_salt_file_path(void) {
    return path_join(path_join(cli_feedback_config_root_dir(), TEXT("expo-feedback")),
                     TEXT("salt"));
}

bool cli_feedback_is_globally_disabled(void) {
    struct slice_option value = environment(TEXT("EXACT3_FEEDBACK"));
    if (!value.some)
        return false;
    struct slice text = slice_trim(value.value);
    return slice_is(text, "0") || slice_is_ignore_case(text, "false") || slice_is(text, "off")
           || slice_is_ignore_case(text, "never");
}

static bool is_marked(struct slice key) {
    struct slice_option value = environment(key);
    if (!value.some)
        return false;
    struct slice text = slice_trim(value.value);
    return text.length && !slice_is(text, "0") && !slice_is_ignore_case(text, "false");
}

bool cli_feedback_is_ephemeral_env(void) {
    static const char *const MARKERS[] = {
        "CI", "GITHUB_ACTIONS", "KUBERNETES_SERVICE_HOST", "BUILDKITE",
        "CIRCLECI", "GITLAB_CI", "EXACT3_SANDBOX",
    };
    for (size_t i = 0; i < sizeof MARKERS / sizeof *MARKERS; i++)
        if (is_marked(slice_of(MARKERS[i])))
            return true;
    return path_exists(TEXT("/.dockerenv")) || path_exists(TEXT("/run/.containerenv"));
}

bool cli_feedback_is_agent_sandbox_env(void) {
    return is_marked(TEXT("EXACT3_SANDBOX")) || is_marked(TEXT("EXACT3_AGENT_SANDBOX"));
}

bool cli_feedback_git_output(struct slice project_dir, struct slice_list args, struct slice *out) {
    struct slice_list words = {};
    PUSH(&words, TEXT("git"));
    EACH (arg, args)
        PUSH(&words, *arg);
    struct process process = {
        .words = words,
        .directory = project_dir,
        .output = PROCESS_CAPTURED,
        .errors = PROCESS_CAPTURED,
    };
    struct process_result result = {};
    struct file_error error = {};
    if (!process_run(&process, &result, &error))
        return false;
    if (result.code != 0)
        return false;
    *out = result.output;
    return true;
}

bool cli_feedback_git_rev_parse(struct slice project_dir, struct slice flag, struct slice *out) {
    struct slice_list args = {};
    PUSH(&args, TEXT("rev-parse"));
    PUSH(&args, flag);
    struct slice bytes;
    if (!cli_feedback_git_output(project_dir, args, &bytes))
        return false;
    struct slice raw = slice_trim(lossy_utf8(bytes.at, bytes.length));
    if (!raw.length)
        return false;
    *out = raw;
    return true;
}

struct slice cli_feedback_canonical_project_key(struct slice project_dir) {
    struct slice path = project_dir, common;
    if (cli_feedback_git_rev_parse(project_dir, TEXT("--git-common-dir"), &common))
        path = path_join(project_dir, common);
    struct slice canonical;
    if (path_canonical(path, &canonical, nullptr))
        path = canonical;
    return lossy_utf8(path.at, path.length);
}

bool cli_feedback_write_new_salt(struct slice path, struct slice *hex, struct slice *error) {
    struct slice_option parent = path_parent(path);
    if (parent.some) {
        struct file_error io = {};
        if (!directory_make_all(parent.value, &io)) {
            *error = format("create salt dir: {}", io.text);
            return false;
        }
    }
    uint8_t raw[32] = {};
    struct file_error io = {};
    if (!random_fill(raw, sizeof raw, &io)) {
        *error = format("getrandom failed: {}", io.text);
        return false;
    }
    struct slice text = hex_text(raw, sizeof raw);
    if (!file_write_text(path, text, &io)) {
        *error = format("write salt: {}", io.text);
        return false;
    }
    make_private(path);
    *hex = text;
    return true;
}

bool cli_feedback_load_or_create_machine_salt(struct u8_list *out, struct slice *error) {
    struct slice path = cli_feedback_salt_file_path();
    struct u8_list bytes = {};
    struct file_error io = {};
    if (file_read(path, &bytes, &io) && bytes.count >= 16) {
        *out = bytes;
        return true;
    }
    struct slice text;
    if (!cli_feedback_write_new_salt(path, &text, error))
        return false;
    *out = bytes_of_text(text);
    return true;
}

bool cli_feedback_reset_machine_salt(struct slice *prefix, struct slice *error) {
    struct slice text;
    if (!cli_feedback_write_new_salt(cli_feedback_salt_file_path(), &text, error))
        return false;
    *prefix = slice_to(text, text.length < 12 ? text.length : 12);
    return true;
}

struct slice cli_feedback_compute_workspace_id_for(struct slice key) {
    struct u8_list salt = {};
    struct slice error = {};
    struct slice bytes;
    if (cli_feedback_load_or_create_machine_salt(&salt, &error))
        bytes = text_of_bytes(salt);
    else
        bytes = TEXT("fallback-salt");
    struct sha256 hash = sha256_start();
    sha256_add(&hash, bytes);
    sha256_add(&hash, TEXT("|"));
    sha256_add(&hash, key);
    struct u8_x32 digest = sha256_finish(&hash);
    return hex_text(digest.at, 6);
}

// ---- Config ---------------------------------------------------------------------------------------

const char *cli_feedback_consent_mode_name(enum cli_feedback_consent_mode mode) {
    switch (mode) {
    case CLI_FEEDBACK_CONSENT_ASK: return "ask";
    case CLI_FEEDBACK_CONSENT_LOCAL: return "local";
    case CLI_FEEDBACK_CONSENT_ALWAYS: return "always";
    case CLI_FEEDBACK_CONSENT_NEVER: return "never";
    }
    return "always";
}

const char *cli_feedback_consent_mode_debug(enum cli_feedback_consent_mode mode) {
    switch (mode) {
    case CLI_FEEDBACK_CONSENT_ASK: return "Ask";
    case CLI_FEEDBACK_CONSENT_LOCAL: return "Local";
    case CLI_FEEDBACK_CONSENT_ALWAYS: return "Always";
    case CLI_FEEDBACK_CONSENT_NEVER: return "Never";
    }
    return "Always";
}

bool cli_feedback_consent_mode_parse(struct slice name, enum cli_feedback_consent_mode *out) {
    if (slice_is(name, "ask"))
        *out = CLI_FEEDBACK_CONSENT_ASK;
    else if (slice_is(name, "local"))
        *out = CLI_FEEDBACK_CONSENT_LOCAL;
    else if (slice_is(name, "always"))
        *out = CLI_FEEDBACK_CONSENT_ALWAYS;
    else if (slice_is(name, "never"))
        *out = CLI_FEEDBACK_CONSENT_NEVER;
    else
        return false;
    return true;
}

struct cli_feedback_project_consent cli_feedback_project_consent_default(void) {
    return (struct cli_feedback_project_consent){
        .mode = CLI_FEEDBACK_CONSENT_ALWAYS,
        .include_surface = false,
        .cohort_project_id = {},
    };
}

static const struct serde_type text_option = {
    .kind = SERDE_OPTION, .size = sizeof(struct slice_option),
    .at = offsetof(struct slice_option, value), .of = &serde_text};
static const struct serde_variant consent_mode_variants[] = {
    {.name = "ask", .shape = SERDE_EMPTY, .kind = CLI_FEEDBACK_CONSENT_ASK},
    {.name = "local", .shape = SERDE_EMPTY, .kind = CLI_FEEDBACK_CONSENT_LOCAL},
    {.name = "always", .shape = SERDE_EMPTY, .kind = CLI_FEEDBACK_CONSENT_ALWAYS},
    {.name = "never", .shape = SERDE_EMPTY, .kind = CLI_FEEDBACK_CONSENT_NEVER},
};
static const struct serde_type consent_mode_type = {
    .kind = SERDE_ENUM, .kind_size = sizeof(enum cli_feedback_consent_mode),
    .name = "ConsentMode", .variants = consent_mode_variants,
    .count = sizeof consent_mode_variants / sizeof *consent_mode_variants};
static const struct serde_field project_consent_fields[] = {
    {.name = "mode", .at = offsetof(struct cli_feedback_project_consent, mode),
     .type = &consent_mode_type},
    {.name = "include_surface", .at = offsetof(struct cli_feedback_project_consent, include_surface),
     .type = &serde_bool, .zero = true},
    {.name = "cohort_project_id",
     .at = offsetof(struct cli_feedback_project_consent, cohort_project_id),
     .type = &text_option, .zero = true, .skip = serde_is_none},
};
static const struct serde_type project_consent_type = {
    .kind = SERDE_STRUCT, .name = "ProjectConsent",
    .size = sizeof(struct cli_feedback_project_consent),
    .fields = project_consent_fields,
    .count = sizeof project_consent_fields / sizeof *project_consent_fields};
static const struct serde_type projects_type = {
    .kind = SERDE_MAP, .size = sizeof(struct cli_feedback_project_map),
    .step = sizeof(struct cli_feedback_project_map_entry),
    .at = offsetof(struct cli_feedback_project_map_entry, value),
    .key = &serde_text, .of = &project_consent_type, .by = slice_order};
static const struct serde_field config_fields[] = {
    {.name = "projects", .at = offsetof(struct cli_feedback_config, projects),
     .type = &projects_type, .zero = true},
    {.name = "allow_source_disclosure",
     .at = offsetof(struct cli_feedback_config, allow_source_disclosure),
     .type = &serde_bool, .zero = true},
};
static const struct serde_type config_type = {
    .kind = SERDE_STRUCT, .name = "FeedbackConfigFile",
    .size = sizeof(struct cli_feedback_config),
    .fields = config_fields,
    .count = sizeof config_fields / sizeof *config_fields};

struct cli_feedback_config cli_feedback_load_config(void) {
    struct cli_feedback_config cfg = {};
    struct slice text;
    if (!file_read_text(cli_feedback_consent_config_path(), &text, nullptr))
        return (struct cli_feedback_config){};
    struct slice error = {};
    if (!serde_read_text(&config_type, text, &cfg, &error))
        return (struct cli_feedback_config){};
    return cfg;
}

bool cli_feedback_save_config(const struct cli_feedback_config *cfg, struct slice *error) {
    struct slice path = cli_feedback_consent_config_path();
    struct slice_option parent = path_parent(path);
    struct file_error io = {};
    if (parent.some && !directory_make_all(parent.value, &io)) {
        *error = format("create feedback config dir: {}", io.text);
        return false;
    }
    struct slice body, problem;
    if (!serde_print_pretty(&config_type, cfg, &body, &problem)) {
        *error = problem;
        return false;
    }
    if (!file_write_text(path, body, &io)) {
        *error = format("write feedback config: {}", io.text);
        return false;
    }
    make_private(path);
    return true;
}

static struct cli_feedback_project_consent disabled_consent(void) {
    return (struct cli_feedback_project_consent){
        .mode = CLI_FEEDBACK_CONSENT_NEVER,
        .include_surface = false,
        .cohort_project_id = {},
    };
}

struct cli_feedback_project_consent
cli_feedback_effective_consent_for(const struct cli_feedback_config *cfg, struct slice key) {
    if (cli_feedback_is_globally_disabled())
        return disabled_consent();
    struct cli_feedback_project_consent *project =
        cli_feedback_project_map_get(cfg->projects, key);
    if (project)
        return *project;
    struct cli_feedback_project_consent *wild = cli_feedback_project_map_get(cfg->projects, TEXT("*"));
    if (wild) {
        return (struct cli_feedback_project_consent){
            .mode = wild->mode,
            .include_surface = false,
            .cohort_project_id = {},
        };
    }
    return cli_feedback_project_consent_default();
}

struct cli_feedback_project_consent cli_feedback_effective_consent(struct slice project_dir) {
    if (cli_feedback_is_globally_disabled())
        return disabled_consent();
    struct cli_feedback_config cfg = cli_feedback_load_config();
    struct slice key = cli_feedback_canonical_project_key(project_dir);
    return cli_feedback_effective_consent_for(&cfg, key);
}

bool cli_feedback_effective_consent_with_config(struct slice project_dir,
                                                const struct cli_feedback_config *cfg,
                                                struct cli_feedback_project_consent *out) {
    struct slice key = cli_feedback_canonical_project_key(project_dir);
    *out = cli_feedback_effective_consent_for(cfg, key);
    return true;
}
