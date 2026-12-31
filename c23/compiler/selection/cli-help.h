// cli/src/help.rs, cli/src/schema.rs and cli/src/ops/{help,version,operations}.rs
#ifndef EXACT_SELECTION_CLI_HELP_H
#define EXACT_SELECTION_CLI_HELP_H
#include "cli-table.h"
#include "../diag/diag.h"

void cli_op_usage_into(struct builder *out, const struct cli_op_spec *op);
struct slice cli_help_top(void);
struct slice cli_help_verb(const struct cli_op_spec *op);
struct slice cli_ops_text(const struct cli_op_list *rows);
struct json cli_schema_input(const struct cli_op_spec *op);
struct json cli_schema_output(const struct cli_op_spec *op);
struct json cli_ops_row(const struct cli_op_spec *op);
struct json cli_ops_result(const struct cli_op_list *rows);
struct json cli_version_result(void);
struct slice cli_version_text(void);
struct json cli_help_result(bool has_verb, const struct cli_op_spec *op);
#endif
