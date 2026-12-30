// forma/src/check/inherit.rs
#include "../forma.h"

// inherit.rs:3-5
struct fold_error inherit_computed(struct slice name) {
    return (struct fold_error){
        TEXT("forma.inherit-computed"),
        format("`{}` inherits the platform's value, which cannot be computed from: author the dial, or use "
               "it directly",
               name),
    };
}

// inherit.rs:7-47
struct forma_measure_value_option_option check_checker_inherited_value(struct check_checker *self,
                                                                       size_t tuple,
                                                                       const struct syntax_at_slice *value,
                                                                       enum measure_kind kind) {
    if (!self->inherited)
        return (struct forma_measure_value_option_option){};
    struct item_list items = {};
    struct slice why = {};
    if (!css_parse(value->value, &items, &why))
        return (struct forma_measure_value_option_option){};
    if (items.count != 1 || items.at[0].kind != ITEM_IDENT)
        return (struct forma_measure_value_option_option){};
    struct slice name = items.at[0].ident;
    struct forma_scope_scope scope = {self, tuple};
    struct forma_measure_value_fold_error_result_option resolved = forma_scope_scope_declared(&scope, name);
    if (!resolved.some)
        return (struct forma_measure_value_option_option){};
    if (!resolved.value.ok) {
        if (resolved.value.error.id.length)
            check_checker_at_slice(self, value, resolved.value.error.id, resolved.value.error.message);
        return (struct forma_measure_value_option_option){true, {}};
    }
    if (resolved.value.value.kind != FORMA_MEASURE_VALUE_INHERITED)
        return (struct forma_measure_value_option_option){};
    enum measure_kind inherited = resolved.value.value.inherited;
    if (inherited == kind)
        return (struct forma_measure_value_option_option){true, {true, resolved.value.value}};
    check_checker_at_slice(self, value, TEXT("forma-kind"),
                           format("`{}` inherits a {}; use it directly in a {} token", name,
                                  measure_kind_name(inherited), measure_kind_name(inherited)));
    return (struct forma_measure_value_option_option){true, {}};
}
