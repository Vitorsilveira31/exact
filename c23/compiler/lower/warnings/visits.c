// contract/lower/src/warnings/visits.rs
#include "../lower.h"

bool visits_takes_all(const struct expr *e);
static bool visits_is_visits(const struct expr *e);

// Sets `found` when `e` takes every retained visit.
static void visits_note(void *found, const struct expr *e) {
    *(bool *)found |= visits_takes_all(e);
}

// The number that argument `i` is, when there is one and it is a literal.
static struct f64_option visits_number(struct expr_list args, uint32_t i) {
    return i < args.count ? expr_numeric_literal(&args.at[i]) : (struct f64_option){};
}

// Whether the app's own code takes every retained visit. It does when it reads `stack(nav)`
// or a tab's `stack` for more than its length, one visit or a slice with a limit. An
// `outlet` is not the app's own code.
// visits.rs:9-23
bool visits_walks_visits(const struct ast_file *file) {
    bool found = false;
    EACH (component, file->components)
        first_page_exprs(component, visits_note, &found);
    EACH (f, file->fns)
        visits_note(&found, &f->body);
    if (file->routes.some) {
        const struct routes_decl *routes = &file->routes.value;
        EACH (row, routes->rows)
            EACH (f, row->fields)
                visits_note(&found, &f->value);
        EACH (f, routes->fields)
            visits_note(&found, &f->value);
        EACH (row, routes->rows)
            if (row->guard.some)
                visits_note(&found, &row->guard.value.condition);
    }
    return found;
}

// visits.rs:25-41
bool visits_takes_all(const struct expr *e) {
    bool limited = false;
    if (e->kind == EXPR_CALL && e->call.args.count && visits_is_visits(&e->call.args.at[0])) {
        struct slice name = e->call.name;
        if (slice_in(name, "length", "at", "first", "last")) {
            limited = true;
        } else if (slice_is(name, "slice")) {
            struct f64_option start = visits_number(e->call.args, 1);
            struct f64_option end = visits_number(e->call.args, 2);
            limited = (start.some && start.value < 0.0) || (end.some && end.value >= 0.0);
        }
    } else if (e->kind == EXPR_MEMBER) {
        limited = slice_is(e->member.field, "length") && visits_is_visits(e->member.base);
    }
    // What follows the visits, such as the position in `at`, can take them all itself.
    struct expr_ref_list operands = expr_operands(e);
    for (uint32_t i = limited ? 1 : 0; i < operands.count; i++)
        if (visits_takes_all(operands.at[i]))
            return true;
    return !limited && visits_is_visits(e);
}

// visits.rs:43-49
static bool visits_is_visits(const struct expr *e) {
    if (e->kind == EXPR_CALL)
        return slice_is(e->call.name, "stack");
    return e->kind == EXPR_MEMBER && slice_is(e->member.field, "stack");
}
