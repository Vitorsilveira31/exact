// contract/lower/src/warnings/borders.rs
#include "../lower.h"

static bool border_styled(struct slice name) {
    return !(slice_ends(name, TEXT("-width")) || slice_ends(name, TEXT("-color"))
             || slice_ends(name, TEXT("-radius")));
}

// borders.rs:10-41
void borders_check(struct ast_node_list nodes, struct style_decl_list styles, struct lower_error_list *out) {
    EACH (n, nodes) {
        const struct ast_node *node = n;
        if (node->kind == AST_NODE_ELEMENT) {
            struct lower_control_roles_rows rows = lower_control_roles_rows_of(node->element.attrs, styles);
            struct ast_attr_ref_list all = lower_control_roles_rows_all(&rows);
            struct ast_attr_ref_list borders = {};
            EACH (a, all) {
                if (slice_starts((*a)->name, TEXT("border")))
                    PUSH(&borders, *a);
            }
            const struct ast_attr *width = nullptr;
            EACH (a, borders) {
                if (slice_ends((*a)->name, TEXT("-width")) && borders_thick(&(*a)->value)) {
                    width = *a;
                    break;
                }
            }
            bool styled = false;
            EACH (a, borders) {
                if (border_styled((*a)->name)) {
                    styled = true;
                    break;
                }
            }
            if (width && !styled) {
                PUSH(out,
                     ((struct lower_error){
                         .id = TEXT("lower-border-no-style"),
                         .message = format(
                             "this `{}` has a `{}` and no `border-style`, so no border is drawn: as in CSS, "
                             "`border-style` starts as `none`. Add `border-style=\"solid\"`",
                             node->element.tag, width->name),
                         .span = width->span,
                     }));
            }
        }
        struct ast_node_list_list lists = ast_node_child_lists(node);
        EACH (list, lists)
            borders_check(*list, styles, out);
    }
}

// borders.rs:43-50
bool borders_thick(const struct expr *width) {
    switch (width->kind) {
    case EXPR_NUMBER:
        return width->number.value > 0.0;
    case EXPR_STR:
        return width->str.text.length > 0 && width->str.text.at[0] >= '1' && width->str.text.at[0] <= '9';
    case EXPR_TERNARY:
        return borders_thick(width->ternary.yes) || borders_thick(width->ternary.no);
    default:
        return false;
    }
}
