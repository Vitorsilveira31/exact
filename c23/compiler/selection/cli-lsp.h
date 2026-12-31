// cli/src/ops/lsp.rs: the Contract language server (LLP 1209.009 D3), lifecycle,
// diagnostics and code actions. Symbol features wait for the editor symbols port.
#ifndef EXACT_SELECTION_CLI_LSP_H
#define EXACT_SELECTION_CLI_LSP_H
#include "cli-op.h"

struct cli_lsp_result {
    struct cli_outcome outcome;
    // True when the serve loop ended cleanly (shutdown then exit, or the client went away):
    // the caller prints nothing, as the Rust main does for a finished language server.
    bool served;
};

struct json cli_lsp_capabilities(bool utf8);
struct cli_lsp_result cli_lsp_run(struct slice cwd, bool json);
#endif
