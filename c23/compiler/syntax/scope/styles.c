// contract/syntax/src/scope/styles.rs
#include "../syntax.h"

// styles.rs:6-27
bool rewriter_style_list(struct rewriter *self, struct expr *value, struct syntax_error *error) {
    switch (value->kind) {
    case EXPR_LIST:
        EACH (item, value->list.items) {
            if (!rewriter_style_list(self, item, error))
                return false;
        }
        return true;
    case EXPR_IDENT:
        return syntax_scope_scope_rename(self->scope, SCOPE_KIND_STYLE, &value->ident.name, value->ident.span,
                                         error);
    case EXPR_CALL:
        if (!syntax_scope_scope_rename(self->scope, SCOPE_KIND_STYLE, &value->call.name, value->call.span,
                                       error))
            return false;
        return rewriter_exprs(self, &value->call.args, error);
    case EXPR_TERNARY:
        if (!rewriter_expr(self, value->ternary.condition, error))
            return false;
        if (!rewriter_style_list(self, value->ternary.yes, error))
            return false;
        return rewriter_style_list(self, value->ternary.no, error);
    case EXPR_NONE:
        return true;
    default:
        return rewriter_expr(self, value, error);
    }
}
