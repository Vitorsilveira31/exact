// session/verify/src/properties.rs; no process-wide mutable state.
#ifndef EXACT_VERIFY_PROPERTIES_EVAL_H
#define EXACT_VERIFY_PROPERTIES_EVAL_H
#include "../cli-verify.h"
#include "../cli-verify-exact-state.h"
#include "../../syntax/syntax.h"

enum verify_property_value_kind : uint8_t {
    VERIFY_PROPERTY_INVALID, VERIFY_PROPERTY_BOOL, VERIFY_PROPERTY_NUMBER,
    VERIFY_PROPERTY_STRING, VERIFY_PROPERTY_NONE,
};
struct verify_property_value {
    enum verify_property_value_kind kind;
    union { bool boolean; double number; struct slice string; };
};
struct verify_property_eval { bool known; struct verify_property_value value; struct slice why; };
struct verify_property_context {
    // Component whose derive declarations are visible at this property site.
    const struct ast_component *component;
};
struct verify_property_eval verify_property_expr(const struct expr *, const struct verify_state *,
                                                  const struct verify_state *, uint32_t);
struct verify_property_eval verify_property_expr_with_context(
    const struct expr *, const struct verify_state *, const struct verify_state *,
    const struct verify_property_context *, uint32_t);
#endif
