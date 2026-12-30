// location/src/declared.rs
#include "location.h"

struct canonical_context {
    struct declared_declared_list rows;
    struct slice_option raw;
};

static bool canonical_spell(void *context, const struct model_routes *table,
                            struct location_model_param_list_list param_defs, struct slice *out,
                            struct model_refusal *error) {
    struct canonical_context *c = context;
    if (!c->raw.some) {
        *out = (struct slice){};
        return true;
    }
    return declared_spell_url(table, c->rows, param_defs, false, c->raw.value, out, error);
}

// declared.rs:256-266
bool declared_canonical(struct declared_declared_list rows, struct slice_list params,
                        struct slice_list queries, struct slice_option raw, struct slice *out,
                        struct model_refusal *error) {
    struct canonical_context c = {rows, raw};
    return declared_with_table_typed(rows, params, queries, (struct declared_param_list){}, canonical_spell,
                                     &c, out, error);
}
