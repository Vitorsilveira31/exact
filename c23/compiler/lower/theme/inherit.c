// contract/lower/src/theme/inherit.rs
#include "../lower.h"

static struct measure_kind_option inherit_dial_kind(struct slice name,
                                                    struct slice_measure_kind_pair_list dials);

// inherit.rs:9-19
struct slice_measure_kind_pair_list inherit_dials(struct theme_entry_list entries) {
    struct slice_measure_kind_pair_list out = {};
    EACH (entry, entries)
        if (entry->inherited)
            PUSH(&out, {entry->name, entry->kind});
    return out;
}

// inherit.rs:21-30
static struct measure_kind_option inherit_dial_kind(struct slice name,
                                                    struct slice_measure_kind_pair_list dials) {
    EACH (dial, dials)
        if (slice_equal(dial->first, name))
            return (struct measure_kind_option){true, dial->second};
    return (struct measure_kind_option){};
}

// inherit.rs:32-54
bool inherit_unsaid(struct slice_measure_kind_pair_list dials, const struct ast_attr *attr) {
    if (attr->value.kind != EXPR_STR)
        return false;
    struct measure_kind_option kind = inherit_dial_kind(attr->value.str.text, dials);
    return kind.some && inherit_unsaid_kind(kind.value, attr);
}

// inherit.rs:56-65
bool inherit_unsaid_kind(enum measure_kind kind, const struct ast_attr *attr) {
    struct theme_kind_option theme = theme_kernel_kind(kind);
    if (!theme.some)
        return false;
    struct generated_style_id_list rows = valued_rows(attr);
    if (!rows.count)
        return false;
    EACH (row, rows)
        if (!theme_admits(theme.value, *row))
            return false;
    return true;
}

// inherit.rs:68-84
bool lower_lowerer_inherited_attr(struct lower_lowerer *self, const struct ast_attr *attr) {
    return inherit_unsaid(self->inherited_dials, attr);
}

// inherit.rs:85-103
struct ast_attr_list_option lower_lowerer_without_inherited(struct lower_lowerer *self,
                                                            struct ast_attr_list attrs) {
    if (!self->inherited_dials.count)
        return (struct ast_attr_list_option){};
    bool any = false;
    EACH (a, attrs)
        if (lower_lowerer_inherited_attr(self, a)) {
            any = true;
            break;
        }
    if (!any)
        return (struct ast_attr_list_option){};
    struct ast_attr_list kept = {};
    EACH (a, attrs)
        if (!lower_lowerer_inherited_attr(self, a))
            PUSH(&kept, ast_attr_clone(a));
    return (struct ast_attr_list_option){true, kept};
}

// inherit.rs:104-124
struct ast_attr_list_ast_attr_list_pair lower_lowerer_partition_inherited(struct lower_lowerer *self,
                                                                          struct ast_attr_list attrs,
                                                                          bool keep_omitted) {
    if (!self->inherited_dials.count)
        return (struct ast_attr_list_ast_attr_list_pair){ast_attr_list_clone(attrs), {}};
    struct ast_attr_list kept = {};
    struct ast_attr_list omitted = {};
    EACH (a, attrs) {
        if (!lower_lowerer_inherited_attr(self, a)) {
            PUSH(&kept, ast_attr_clone(a));
        } else if (keep_omitted) {
            PUSH(&omitted, ast_attr_clone(a));
        }
    }
    return (struct ast_attr_list_ast_attr_list_pair){kept, omitted};
}
