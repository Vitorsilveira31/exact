// contract/lower/src/lib.rs
#include "lower.h"

static bool lower_lowerer_lower_element_node(struct lower_lowerer *self, const struct ast_node *n,
                                             struct u32_option parent, struct u32_option arm, uint32_t order,
                                             const struct types_scope *scope, uint16_t locals,
                                             struct slice_option parent_tag, struct lower_error *error);
static struct unit_lower_error_result_option lower_lowerer_lower_hoisted(
    struct lower_lowerer *self, const struct ast_node *n, struct u32_option parent, struct u32_option arm,
    uint32_t order, const struct types_scope *scope, uint16_t locals, struct slice_option parent_tag);
static void lower_lowerer_swap_inside(struct lower_lowerer *self, struct inside *inside);

// lib.rs:1113-1174
bool lower_lowerer_ty_id(struct lower_lowerer *self, const struct types_ty *t, uint32_t *out,
                         struct lower_error *error) {
    switch (t->kind) {
    case TYPES_TY_NUMBER:
        *out = plan_builder_primitive(&self->b, TYPE_KIND_NUMBER);
        return true;
    case TYPES_TY_STRING:
        *out = plan_builder_primitive(&self->b, TYPE_KIND_STRING);
        return true;
    case TYPES_TY_ENUM:
        *out = plan_builder_string_enum(&self->b, t->enum_);
        return true;
    case TYPES_TY_ID:
        *out = plan_builder_primitive(&self->b, t->id.carrier == ID_CARRIER_NUMBER ? TYPE_KIND_NUMBER
                                                                                   : TYPE_KIND_STRING);
        return true;
    case TYPES_TY_TAGGED_ENUM:
        return tagged_enums_enum_ty_id(self, t->tagged_enum, out, error);
    case TYPES_TY_BOOL:
        *out = plan_builder_primitive(&self->b, TYPE_KIND_BOOL);
        return true;
    case TYPES_TY_UNIT:
        *out = plan_builder_primitive(&self->b, TYPE_KIND_UNIT);
        return true;
    case TYPES_TY_OPTION: {
        uint32_t elem;
        if (!lower_lowerer_ty_id(self, t->option, &elem, error))
            return false;
        *out = plan_builder_option(&self->b, elem);
        return true;
    }
    case TYPES_TY_LIST:
    case TYPES_TY_BOUNDED_LIST: {
        uint32_t elem;
        const struct types_ty *item = t->kind == TYPES_TY_LIST ? t->list : t->bounded_list.item;
        if (!lower_lowerer_ty_id(self, item, &elem, error))
            return false;
        // A zero maximum is no maximum: the Rust side builds it with `NonZeroU32`.
        struct u32_option maximum = types_ty_list_maximum(t);
        if (maximum.some && !maximum.value)
            maximum = (struct u32_option){};
        *out = plan_builder_list_with_maximum(&self->b, elem, maximum);
        return true;
    }
    case TYPES_TY_RECORD: {
        uint32_t *cached = slice_u32_map_get(self->ty_ids, t->record);
        if (cached) {
            *out = *cached;
            return true;
        }
        struct slice_types_ty_pair_list *shape =
            slice_slice_types_ty_pair_list_map_get(self->types->shapes.map, t->record);
        struct slice_types_ty_pair_list fields =
            shape ? slice_types_ty_pair_list_clone(*shape) : (struct slice_types_ty_pair_list){};
        if (slice_is(t->record, "ClipboardEvent") && !functions_reads_paste_html(self->file, self->types))
            RETAIN(field, &fields, !slice_is(field->first, "html"));
        struct slice_u32_pair_list resolved = {};
        EACH (field, fields) {
            uint32_t field_ty;
            if (!lower_lowerer_ty_id(self, &field->second, &field_ty, error))
                return false;
            PUSH(&resolved, {field->first, field_ty});
        }
        uint32_t id = plan_builder_record(&self->b, t->record, resolved);
        struct slice_slice_pair_field_default_map defaults = self->field_defaults.value;
        if (self->field_defaults.some && defaults.count) {
            struct fields_range ids = plan_builder_plan(&self->b)->types.at[id].fields;
            for (uint32_t i = 0; i < ids.len && i < fields.count; i++) {
                struct slice_slice_pair key = {t->record, fields.at[i].first};
                struct field_default *def = slice_slice_pair_field_default_map_get(defaults, key);
                if (!def)
                    continue;
                enum type_kind kind = TYPE_KIND_OPTION;
                struct slice text = TEXT("");
                switch (def->literal.kind) {
                case FIELD_LITERAL_BOOL:
                    kind = TYPE_KIND_BOOL;
                    text = def->literal.bool_ ? TEXT("true") : TEXT("false");
                    break;
                case FIELD_LITERAL_NUMBER:
                    kind = TYPE_KIND_NUMBER;
                    text = def->literal.number.second;
                    break;
                case FIELD_LITERAL_STRING:
                    kind = TYPE_KIND_STRING;
                    text = def->literal.string;
                    break;
                case FIELD_LITERAL_NONE:
                    kind = TYPE_KIND_OPTION;
                    break;
                case FIELD_LITERAL_EMPTY_LIST:
                    kind = TYPE_KIND_LIST;
                    break;
                }
                plan_builder_field_default(&self->b, ids.start + i, kind, text);
            }
        }
        slice_u32_map_put(&self->ty_ids, t->record, id);
        *out = id;
        return true;
    }
    case TYPES_TY_ACTION:
    case TYPES_TY_UNKNOWN:
        return error_err(TEXT("lower-unlowerable-type"), format("`{}` has no plan type", types_ty_text(t)),
                         (struct syntax_span){}, error);
    }
    UNREACHABLE("lower_lowerer_ty_id: unknown type kind");
}

// lib.rs:1176-1188
struct plan_code lower_lowerer_fixed(struct lower_lowerer *self, bool style, struct slice value) {
    struct bool_slice_pair key = {style, value};
    struct plan_code *cached = bool_slice_pair_plan_code_map_get(self->fixed, key);
    if (cached)
        return *cached;
    // A fixed style is an enum's name or a number in points.
    double number;
    struct plan_value v = plan_value_str(value);
    if (style && slice_f64(value, &number))
        v = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = number};
    struct plan_code code = plan_builder_constant(&self->b, &v);
    bool_slice_pair_plan_code_map_put(&self->fixed, key, code);
    return code;
}

// lib.rs:1190-1197
bool lower_lowerer_expr_code(struct lower_lowerer *self, const struct expr *e,
                             const struct types_scope *scope, uint16_t locals, struct plan_code *out,
                             struct lower_error *error) {
    struct plan_code_types_ty_pair typed;
    if (!lower_lowerer_typed_code(self, e, scope, locals, &typed, error))
        return false;
    *out = typed.first;
    return true;
}

// lib.rs:1200-1207
bool lower_lowerer_typed_code(struct lower_lowerer *self, const struct expr *e,
                              const struct types_scope *scope, uint16_t locals,
                              struct plan_code_types_ty_pair *out, struct lower_error *error) {
    return lower_lowerer_typed_value(self, e, scope, locals, false, out, error);
}

// lib.rs:1209-1219
bool lower_lowerer_typed_value(struct lower_lowerer *self, const struct expr *e,
                               const struct types_scope *scope, uint16_t locals, bool motion,
                               struct plan_code_types_ty_pair *out, struct lower_error *error) {
    struct asm_ asm_ = asm__new();
    struct types_ty ty;
    if (!expr_compile_value(self, &asm_, e, scope, &locals, motion, &ty, error))
        return false;
    struct plan_code code = plan_builder_code(&self->b, asm_);
    *out = (struct plan_code_types_ty_pair){code, ty};
    return true;
}

// lib.rs:1224-1245
bool lower_lowerer_node(struct lower_lowerer *self, const struct ast_node *n, struct u32_option parent,
                        struct u32_option arm, uint32_t order, const struct types_scope *scope,
                        uint16_t locals, struct slice_option parent_tag,
                        struct keyframes_limit_option svg_limit, struct lower_error *error) {
    if (n->kind == AST_NODE_ELEMENT) {
        struct types_scope *inner = NULL;
        if (!lower_lowerer_property_scope(self, n->element.tag, n->element.attrs, scope, arm, locals, &inner,
                                          error))
            return false;
        if (inner)
            scope = inner;
        bool result =
            lower_lowerer_lower_element_node(self, n, parent, arm, order, scope, locals, parent_tag, error);
        if (inner)
            lower_lowerer_pop_properties(self);
        return result;
    }
    return lower_lowerer_lower_other_node(self, n, parent, arm, order, scope, locals, parent_tag, svg_limit,
                                          error);
}

// lib.rs:1249-1288
static bool lower_lowerer_lower_element_node(struct lower_lowerer *self, const struct ast_node *n,
                                             struct u32_option parent, struct u32_option arm, uint32_t order,
                                             const struct types_scope *scope, uint16_t locals,
                                             struct slice_option parent_tag, struct lower_error *error) {
    // One nesting level of a page costs this frame, so what is not needed while the
    // children lower stays in functions of its own.
    if (self->svg_depth == 0) {
        struct unit_lower_error_result_option done =
            lower_lowerer_lower_hoisted(self, n, parent, arm, order, scope, locals, parent_tag);
        if (done.some) {
            if (!done.value.ok)
                *error = done.value.error;
            return done.value.ok;
        }
    }
    struct element_step_inside_pair entered;
    if (!lower_lowerer_enter(self, n, parent, arm, order, scope, locals, parent_tag, &entered, error))
        return false;
    struct element_step *step = &entered.first;
    struct inside inside = entered.second;
    lower_lowerer_swap_inside(self, &inside);
    size_t next = 0;
    struct ast_node_list_types_scope_ref_pair_list parts = fieldset_parts(step->children, scope, step->group);
    EACH (part, parts)
        lower_lowerer_nodes_ordered(self, part->first, (struct u32_option){true, step->id}, arm, &next,
                                    part->second, locals, (struct slice_option){true, step->tag});
    lower_lowerer_swap_inside(self, &inside);
    lower_lowerer_leave_children(self, step->id);
    return true;
}

// lib.rs:1295-1312
// LLP 1254.001 D2: if a top-level `<svg>` has a single non-constant conditional child whose arms
// are plain SVG geometry, distribute `<svg>` over the arms so each arm lowers and bakes as a
// static vector node.
static struct unit_lower_error_result_option lower_lowerer_lower_hoisted(
    struct lower_lowerer *self, const struct ast_node *n, struct u32_option parent, struct u32_option arm,
    uint32_t order, const struct types_scope *scope, uint16_t locals, struct slice_option parent_tag) {
    struct ast_node_option hoisted =
        svg_fold_hoist_svg(&self->sharing.svg_fold, n, self->fns, self->sharing.svg_arm_owners);
    if (!hoisted.some)
        return (struct unit_lower_error_result_option){};
    struct lower_error error = {};
    bool ok = lower_lowerer_node(self, &hoisted.value, parent, arm, order, scope, locals, parent_tag,
                                 (struct keyframes_limit_option){}, &error);
    struct unit_lower_error_result result = {.ok = ok};
    if (!ok)
        result.error = error;
    return (struct unit_lower_error_result_option){true, result};
}

// lib.rs:1317-1357
bool lower_lowerer_enter(struct lower_lowerer *self, const struct ast_node *n, struct u32_option parent,
                         struct u32_option arm, uint32_t order, const struct types_scope *scope,
                         uint16_t locals, struct slice_option parent_tag,
                         struct element_step_inside_pair *out, struct lower_error *error) {
    struct ast_attr_bool_pair_option sizing_titles = ast_attr_bool_pair_option_clone(self->sizing_titles);
    struct element_step step;
    struct lower_error prepare_error = {};
    if (!lower_lowerer_prepare_element(self, n, parent, arm, order, scope, locals, parent_tag, &step,
                                       &prepare_error)) {
        *error = native_name_the_fix(n, prepare_error);
        return false;
    }
    if (self->sizing_titles.some && slice_is(step.tag, "button") && n->kind == AST_NODE_ELEMENT)
        self->sizing_titles.value.second = buttons_known_face(n->element.attrs, step.children);
    struct inside inside = {};
    inside.svg_depth = self->svg_depth + step.enters;
    inside.positioned = step.positioned;
    inside.button_context = step.button_context.some ? step.button_context : self->button_context;
    inside.sizing_titles = REPLACE(&self->sizing_titles, sizing_titles);
    inside.menu_parent = step.menu_parent;
    inside.parents = step.parents;
    inside.nav_place = TAKE(&step.nav_place);
    inside.horizontal_flex = step.horizontal_flex;
    if (step.rows == 0 && self->row_depth == 2 && !slice_is(step.tag, "column"))
        inside.row_depth = 0;
    else if (step.rows == 0)
        inside.row_depth = self->row_depth > 0 ? self->row_depth - 1 : 0;
    else
        inside.row_depth = step.rows;
    inside.site_parent = (struct u32_option){true, step.id};
    inside.in_dl_group = parent_tag.some && slice_is(parent_tag.value, "dl") && tables_is_div(step.tag);
    inside.in_header = self->in_header || slice_is(step.tag, "header");
    inside.in_bottom_toolbar = self->in_bottom_toolbar || button_spinner_bottom_toolbar(n);
    inside.route_entry_var = (struct slice_option){};
    out->first = step;
    out->second = inside;
    return true;
}

// lib.rs:1361-1380
// Enters an element's children, and leaves them when called again with the same value.
static void lower_lowerer_swap_inside(struct lower_lowerer *self, struct inside *inside) {
    SWAP(&self->svg_depth, &inside->svg_depth);
    SWAP(&self->parent_positioned, &inside->positioned);
    SWAP(&self->button_context, &inside->button_context);
    SWAP(&self->sizing_titles, &inside->sizing_titles);
    SWAP(&self->menu_parent, &inside->menu_parent);
    SWAP(&self->parents, &inside->parents);
    SWAP(&self->nav_place, &inside->nav_place);
    SWAP(&self->parent_horizontal_flex, &inside->horizontal_flex);
    SWAP(&self->row_depth, &inside->row_depth);
    SWAP(&self->site_parent, &inside->site_parent);
    SWAP(&self->in_dl_group, &inside->in_dl_group);
    SWAP(&self->in_header, &inside->in_header);
    SWAP(&self->in_bottom_toolbar, &inside->in_bottom_toolbar);
    SWAP(&self->route_entry_var, &inside->route_entry_var);
}
