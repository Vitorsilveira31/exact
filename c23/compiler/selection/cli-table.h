// cli/src/spec.rs and the rows generated from cli/tables/operations.toml
#ifndef EXACT_SELECTION_CLI_TABLE_H
#define EXACT_SELECTION_CLI_TABLE_H
#include "../base/common.h"

struct cli_flag_spec {
    struct slice name, help;
};
LIST(cli_flag_list, struct cli_flag_spec);

struct cli_arg_spec {
    struct slice name, kind, help;
    bool required, positional, many, omit_if_absent;
    bool ranged;
    int64_t minimum, maximum;
};
LIST(cli_arg_list, struct cli_arg_spec);

struct cli_target_spec {
    struct slice name, help;
    bool required, many;
};

struct cli_op_spec {
    struct slice verb, summary, description, handler;
    struct slice_list hosts;
    bool engine;
    bool has_without_host;
    struct slice without_host;
    bool has_target;
    struct cli_target_spec target;
    struct cli_flag_list flags;
    struct cli_arg_list args;
    struct slice_list side_effects;
    struct slice progress, cancellation;
    struct slice_list refusals;
    struct slice output;
    bool has_output_defs;
    struct slice output_defs;
    bool has_refused;
    struct slice refused;
};
LIST(cli_op_list, struct cli_op_spec);

struct cli_section_spec {
    struct slice title;
    struct slice_list verbs;
};
LIST(cli_section_list, struct cli_section_spec);

struct cli_budget {
    uint32_t verbs, help_bytes;
};

struct cli_table {
    struct slice_list hosts;
    struct cli_flag_list flags;
    struct slice_list refusals;
    struct cli_budget budget;
    struct cli_op_list operations;
    struct cli_section_list sections;
    // The shared output schema definitions, by the name a row's output_defs gives.
    struct slice_json_map output_defs;
};

// The parsed operation table. It is built once per arena from the embedded
// tables/operations.toml.
const struct cli_table *cli_table(void);
const struct cli_op_spec *cli_table_operation(struct slice verb);
// Whether the row needs a host: it lists hosts, is not an engine verb and has no without_host.
bool cli_op_requires_host(const struct cli_op_spec *op);
#endif
