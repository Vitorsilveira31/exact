// contract/lower/src/routes.rs
#include "lower.h"

struct target_code {
    size_t target;
    struct plan_code code;
};
LIST(route_target_code_list, struct target_code);
LIST(route_label_list, struct label);

static void lower_lowerer_guard_segment(struct lower_lowerer *self, struct asm_ *asm_, uint16_t base,
                                        uint16_t value, struct size_slice_pair_list_list rows);

// The identifier written as `pending=` among the fields: the first such field that names a word.
static struct slice_option pending_field(struct ast_attr_list fields) {
    for (uint32_t i = 0; i < fields.count; i++)
        if (slice_is(fields.at[i].name, "pending") && fields.at[i].value.kind == EXPR_IDENT)
            return (struct slice_option){true, fields.at[i].value.ident.name};
    return (struct slice_option){};
}

static bool pattern_has_parameter(struct slice pattern) {
    struct slice_list parts = slice_split(pattern, TEXT("/"));
    for (uint32_t i = 0; i < parts.count; i++)
        if (slice_starts(parts.at[i], TEXT(":")))
            return true;
    return false;
}

static bool compile_path_refusal(struct type_error refusal, struct lower_error *error) {
    *error = (struct lower_error){refusal.id, refusal.message, refusal.span};
    return false;
}

// routes.rs:472-575
bool lower_lowerer_compile_route_guards(struct lower_lowerer *self, const struct ast_file *file,
                                        const struct types_scope *scope, struct lower_error *error) {
    if (!file->routes.some)
        return true;
    const struct routes_decl *routes = &file->routes.value;
    struct slice_option default_found = pending_field(routes->fields);
    struct slice default_pending = default_found.some ? default_found.value : (struct slice){};
    struct u32_option hold_slot = {};
    for (uint32_t i = 0; i < self->slots.count && !hold_slot.some; i++) {
        const struct plan *plan = plan_builder_plan(&self->b);
        if (slice_equal(plan_str(plan, plan_slot(plan, self->slots.at[i])->name), ROUTE_HOLD_SLOT))
            hold_slot = (struct u32_option){true, self->slots.at[i]};
    }
    for (uint32_t idx = 0; idx < routes->rows.count; idx++) {
        const struct route_decl *row = &routes->rows.at[idx];
        // Propagate ancestor guards outermost -> innermost (`LLP 1212.001` D1).
        struct size_list chain = {};
        struct size_option cur = {true, idx};
        while (cur.some) {
            PUSH(&chain, cur.value);
            cur = routes->rows.at[cur.value].parent;
        }
        REVERSE(&chain);
        struct slice_option found = pending_field(row->fields);
        struct slice route_pending = found.some ? found.value : default_pending;
        struct route_target_code_list emitted = {};
        for (uint32_t c = 0; c < chain.count; c++) {
            size_t ci = chain.at[c];
            if (!routes->rows.at[ci].guard.some)
                continue;
            const struct route_guard_decl *guard = &routes->rows.at[ci].guard.value;
            struct size_option target = {};
            for (uint32_t t = 0; t < routes->rows.count && !target.some; t++)
                if (!routes->rows.at[t].notfound && slice_equal(routes->rows.at[t].name, guard->redirect_to))
                    target = (struct size_option){true, t};
            if (!target.some)
                continue;
            struct plan_code code;
            TRY(lower_lowerer_expr_code(self, &guard->condition, scope, 0, &code, error));
            bool duplicate = false;
            for (uint32_t e = 0; e < emitted.count && !duplicate; e++)
                duplicate = emitted.at[e].target == target.value && plan_code_equal(emitted.at[e].code, code);
            if (duplicate)
                continue;
            PUSH(&emitted, {target.value, code});
            const struct expr *condition = &guard->condition;
            struct slice slot_name = {};
            if (condition->kind == EXPR_IDENT)
                slot_name = condition->ident.name;
            else if (condition->kind == EXPR_UNARY && condition->unary.op == UN_OP_NOT
                     && condition->unary.operand->kind == EXPR_IDENT)
                slot_name = format("!{}", condition->unary.operand->ident.name);
            struct slice_list res_names = routes_guard_root_resources(file, condition);
            struct u32_list res_indices = {};
            for (uint32_t r = 0; r < res_names.count; r++) {
                const struct plan *plan = plan_builder_plan(&self->b);
                for (uint32_t i = 0; i < plan->resources.count; i++)
                    if (slice_equal(plan_str(plan, plan->resources.at[i].name), res_names.at[r])) {
                        PUSH(&res_indices, i);
                        break;
                    }
            }
            SORT(&res_indices, u32_order);
            DEDUP(&res_indices, u32_order);
            struct u32_option guard_hold = res_indices.count ? hold_slot : (struct u32_option){};
            struct slice pending = res_indices.count ? route_pending : (struct slice){};
            plan_builder_route_guard_full(&self->b, idx, code, target.value, slot_name, res_indices, pending,
                                          guard_hold);
        }
    }
    return true;
}

// routes.rs:577-639
bool lower_lowerer_compile_path(struct lower_lowerer *self, struct asm_ *asm_, struct expr_list args,
                                struct syntax_span span, const struct types_scope *scope, uint16_t *locals,
                                struct types_ty *out, struct lower_error *error) {
    struct path_part_list parts = {};
    struct type_error refusal;
    if (!params_expand_absolute_path(args, span, scope, &self->types->shapes, &parts, &refusal))
        return compile_path_refusal(refusal, error);
    struct size_slice_pair_list_list reservations = {};
    if (self->cx.reserve_literals) {
        if (!self->types->shapes.routes.some)
            UNREACHABLE("reserved literals need a route table");
        if (!reserved_reservations(&self->types->shapes.routes.value, args, span, &reservations, &refusal))
            return compile_path_refusal(refusal, error);
    }
    uint16_t base = *locals;
    for (uint32_t i = 0; i < parts.count; i++) {
        const struct path_part *part = &parts.at[i];
        if (part->kind == PATH_PART_TEXT) {
            asm__str(asm_, plan_builder_str(&self->b, part->text));
        } else {
            const struct expr *arg = part->kind == PATH_PART_SEGMENT ? part->segment : part->query;
            struct types_ty ty;
            TRY(expr_compile(self, asm_, arg, scope, locals, &ty, error));
            if (!types_ty_is_string(&ty) && !(ty.kind == TYPES_TY_ID && ty.id.carrier == ID_CARRIER_STRING))
                asm__call(asm_, STDLIB_TO_STRING);
            if (part->kind == PATH_PART_SEGMENT) {
                if (reservations.count) {
                    uint16_t value;
                    TRY(error_next_local(locals, span, &value, error));
                    asm__bind_local(asm_);
                    lower_lowerer_guard_segment(self, asm_, base, value, reservations);
                }
                asm__call(asm_, STDLIB_ENCODE_ROUTE_SEGMENT);
            } else {
                asm__call(asm_, STDLIB_ENCODE_URI_COMPONENT);
            }
        }
        if (i != 0)
            asm__simple(asm_, OPCODE_CONCAT);
    }
    while (*locals > base) {
        asm__drop_local(asm_);
        *locals -= 1;
    }
    *out = (struct types_ty){TYPES_TY_STRING};
    return true;
}

// routes.rs:643-688
// Check each conjunction at its last argument. Bound values let multiple
// reservations inspect the same argument without evaluating it again.
static void lower_lowerer_guard_segment(struct lower_lowerer *self, struct asm_ *asm_, uint16_t base,
                                        uint16_t value, struct size_slice_pair_list_list rows) {
    struct route_label_list ends = {};
    for (uint32_t r = 0; r < rows.count; r++) {
        const struct size_slice_pair_list *row = &rows.at[r];
        const struct size_slice_pair *last = LAST(*row);
        if (!last || last->first != (size_t)(value - base))
            continue;
        struct route_label_list conditions = {};
        for (uint32_t i = 0; i < row->count; i++) {
            const struct size_slice_pair *literal = &row->at[i];
            uint16_t slot = base + (uint16_t)literal->first;
            asm__load_local(asm_, slot);
            asm__str(asm_, plan_builder_str(&self->b, literal->second));
            asm__simple(asm_, OPCODE_EQ);
            if (slot != value) {
                struct label no = asm__label(asm_);
                asm__jump_if_false(asm_, no);
                PUSH(&conditions, no);
            }
        }
        for (uint32_t c = conditions.count; c-- > 0;) {
            struct label end = asm__label(asm_);
            asm__jump(asm_, end);
            asm__place(asm_, conditions.at[c]);
            asm__bool(asm_, false);
            asm__place(asm_, end);
        }
        // Empty has no URL spelling. The normal segment encoder
        // refuses the call before any navigation.
        struct label free = asm__label(asm_);
        struct label end = asm__label(asm_);
        asm__jump_if_false(asm_, free);
        asm__str(asm_, plan_builder_str(&self->b, TEXT("")));
        asm__jump(asm_, end);
        asm__place(asm_, free);
        PUSH(&ends, end);
    }
    asm__load_local(asm_, value);
    for (uint32_t e = ends.count; e-- > 0;)
        asm__place(asm_, ends.at[e]);
}

// routes.rs:695-813
// A route's policy fields (LLP 1048.003 D5): `render=client|build|cached|
// request`, undeclared `client`; `activate=idle|never|interaction`, inferred when
// undeclared; `paint=settled|boot` (LLP 1048.005), undeclared `settled`. Each
// value is a word, read by its spelling.
bool routes_route_policy(const struct route_decl *row,
                         struct render_policy_activate_policy_paint_policy_triple *out,
                         struct lower_error *error) {
    enum render_policy render = RENDER_POLICY_CLIENT;
    enum activate_policy activate = ACTIVATE_POLICY_INFERRED;
    enum paint_policy paint = PAINT_POLICY_SETTLED;
    for (uint32_t i = 0; i < row->fields.count; i++) {
        const struct ast_attr *field = &row->fields.at[i];
        struct slice word = field->value.kind == EXPR_IDENT ? field->value.ident.name : (struct slice){};
        struct slice refusal = {};
        if (slice_is(field->name, "render")) {
            if (slice_is(word, "client"))
                render = RENDER_POLICY_CLIENT;
            else if (slice_is(word, "build"))
                render = RENDER_POLICY_BUILD;
            else if (slice_is(word, "cached"))
                render = RENDER_POLICY_CACHED;
            else if (slice_is(word, "request"))
                render = RENDER_POLICY_REQUEST;
            else
                refusal = TEXT("`render` is a word: client, build, cached or request");
        } else if (slice_is(field->name, "activate")) {
            if (slice_is(word, "idle"))
                activate = ACTIVATE_POLICY_IDLE;
            else if (slice_is(word, "never"))
                activate = ACTIVATE_POLICY_NEVER;
            else if (slice_is(word, "interaction"))
                activate = ACTIVATE_POLICY_INTERACTION;
            else
                refusal = TEXT("`activate` is a word: idle, never or interaction");
        } else if (slice_is(field->name, "paint")) {
            if (slice_is(word, "settled"))
                paint = PAINT_POLICY_SETTLED;
            else if (slice_is(word, "boot"))
                paint = PAINT_POLICY_BOOT;
            else
                refusal = TEXT("`paint` is a word: settled or boot");
        } else if (slice_in(field->name, "pages", "scroll", "detents", "sizing", "undimmed", "edgeAttached",
                            "scrollExpands", "widthFollowsPreferredContentSize", "width", "minWidth",
                            "minPane", "maxPane", "empty", "pending", "window")
                   || slice_equal(field->name, ANDROID_DETENTS)) {
            // Checked by types (`pages=`, `width=`, `minWidth=`, `minPane=`, `maxPane=`,
            // `empty=`, `pending=`, `window=`, `detents=`, `android.detents=`) or `scroll=`.
        } else {
            refusal =
                format("a route has no field `{}`: it takes `render=`, `activate=`, `paint=`, `pages=`, "
                       "`scroll=`, `detents=`, `{}=`, `sizing=`, `undimmed=`, `edgeAttached=`, "
                       "`scrollExpands=`, `widthFollowsPreferredContentSize=`, `width=`, `minWidth=`, "
                       "`minPane=`, `maxPane=`, `empty=`, `pending=`, or `window=`",
                       field->name, ANDROID_DETENTS);
        }
        if (!refusal.length)
            continue;
        return error_err(TEXT("lower-route-field"), format("{} (route `{}`)", refusal, row->name),
                         field->span, error);
    }
    // A parameterized route renders at build only the pages `pages=` lists
    // (LLP 1048.000 D2); `pages=` names pages a build or a server renders.
    bool listed = false;
    for (uint32_t i = 0; i < row->fields.count && !listed; i++)
        listed = slice_is(row->fields.at[i].name, "pages");
    if (render == RENDER_POLICY_BUILD && !listed && pattern_has_parameter(row->pattern))
        return error_err(
            TEXT("lower-route-field"),
            format("route `{}` has parameters, so it renders at build only the pages `pages=source()` "
                   "lists",
                   row->name),
            row->span, error);
    if (listed && render == RENDER_POLICY_CLIENT)
        return error_err(
            TEXT("lower-route-field"),
            format("route `{}` renders on the client, so it has no pages to list: `pages=` goes with "
                   "`render=build`, `cached` or `request`",
                   row->name),
            row->span, error);
    // A boot document is sent while a served page waits on its answers; a
    // page made at build, or on the client, waits on nothing a reader sees.
    if (paint == PAINT_POLICY_BOOT && render != RENDER_POLICY_CACHED && render != RENDER_POLICY_REQUEST)
        return error_err(
            TEXT("lower-route-field"),
            format("route `{}` is not rendered per request, so it has no boot document to paint first: "
                   "`paint=boot` goes with `render=cached` or `request`",
                   row->name),
            row->span, error);
    *out = (struct render_policy_activate_policy_paint_policy_triple){render, activate, paint};
    return true;
}

// routes.rs:816-828
// A picker can return only to an action declared by this use of its screen.
struct size_option routes_receiver(const struct expanded *ex, size_t caller, const struct expr *value) {
    if (value->kind != EXPR_IDENT)
        return (struct size_option){};
    uint32_t owner = ex->action_instances.at[caller];
    for (uint32_t i = 0; i < ex->root.actions.count; i++)
        if (ex->action_instances.at[i] == owner
            && slice_equal(calls_shown(ex->root.actions.at[i].name), value->ident.name))
            return (struct size_option){true, i};
    return (struct size_option){};
}
