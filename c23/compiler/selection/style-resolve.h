// contract/cli/src/sources.rs and resolved_use.rs: source and mounted-view resolution.
#ifndef EXACT_SELECTION_STYLE_RESOLVE_H
#define EXACT_SELECTION_STYLE_RESOLVE_H
#include "../lower/lower.h"

enum style_resolve_kind : uint8_t {
    STYLE_RESOLVE_NONE,
    STYLE_RESOLVE_UNIQUE,
    STYLE_RESOLVE_AMBIGUOUS,
    STYLE_RESOLVE_COMPUTED_ID,
    STYLE_RESOLVE_UNRESOLVED_IMPORT,
};

struct style_resolved_target {
    enum style_resolve_kind kind;
    uint32_t source;
    const struct ast_node *node;
    struct slice path;
    struct slice requested;
    uint32_t matches;
    uint32_t start;
    uint32_t end;
    struct slice message;
};

// Load and compile the source graph rooted at `entry`, then locate one authored testId and its
// exact byte range. Requires the caller's compilation arena to be open; result slices and AST
// pointers live until that arena ends. Paths in the result are canonical filesystem paths.
struct style_resolved_target style_resolve_test_id_in(struct slice entry, struct slice test_id);

// Prove a component argument is a literal suitable for a parameter-backed style row.
struct slice_option style_resolve_literal_argument(const struct ast_component *callee,
                                                   const struct ast_node *use,
                                                   struct slice parameter);

#endif
