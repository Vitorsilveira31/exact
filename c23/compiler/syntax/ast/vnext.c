// contract/syntax/src/ast/vnext.rs
#include "../syntax.h"

static bool ast_file_declares_data(struct data_decl_list decls, struct slice name) {
    EACH (decl, decls)
        if (slice_equal(decl->name, name))
            return true;
    return false;
}

// vnext.rs:18-27
void v_next_syntax_unmark_noops(struct v_next_syntax *self, struct slice owner,
                                struct syntax_ast_param_list props) {
    EACH (p, props) {
        if (!p->ty.some || p->ty.value.kind != TYPE_EXPR_NAMED)
            continue;
        struct expr *value =
            slice_slice_pair_expr_map_get(self->prop_defaults, (struct slice_slice_pair){owner, p->name});
        if (value && expr_is_noop(value))
            value->ident.name = TEXT("noop");
    }
}

// vnext.rs:32-34
bool expr_is_noop(const struct expr *self) {
    return self->kind == EXPR_IDENT && slice_starts(self->ident.name, NOOP);
}

// vnext.rs:39-41
bool ast_action_is_authored(const struct ast_action *self) {
    return !slice_starts(self->name, NOOP) && !dials_dial_word(self->name);
}

// vnext.rs:72-85
struct expr field_default_expression(const struct field_default *self) {
    struct expr scalar = {};
    switch (self->literal.kind) {
    case FIELD_LITERAL_BOOL:
        scalar = (struct expr){EXPR_BOOL, .bool_ = {self->literal.bool_, self->span}};
        break;
    case FIELD_LITERAL_NUMBER:
        scalar = (struct expr){EXPR_NUMBER, .number = {self->literal.number.first, self->span}};
        break;
    case FIELD_LITERAL_STRING:
        scalar = (struct expr){EXPR_STR, .str = {self->literal.string, self->span}};
        break;
    case FIELD_LITERAL_NONE:
        return (struct expr){EXPR_NONE, .none = self->span};
    case FIELD_LITERAL_EMPTY_LIST:
        scalar = (struct expr){EXPR_LIST, .list = {{}, self->span}};
        break;
    }
    if (!self->optional)
        return scalar;
    return (struct expr){EXPR_SOME, .some = {BOX(scalar), self->span}};
}

// vnext.rs:109-116
struct slice outcome_variant_as_str(enum outcome_variant self) {
    switch (self) {
    case OUTCOME_VARIANT_OK:
        return TEXT("Ok");
    case OUTCOME_VARIANT_PENDING:
        return TEXT("Pending");
    case OUTCOME_VARIANT_FAILED:
        return TEXT("Failed");
    case OUTCOME_VARIANT_IDLE:
        return TEXT("Idle");
    }
}

// vnext.rs:119-127
struct outcome_variant_option outcome_variant_from_name(struct slice name) {
    if (slice_is(name, "Ok"))
        return (struct outcome_variant_option){true, OUTCOME_VARIANT_OK};
    if (slice_is(name, "Pending"))
        return (struct outcome_variant_option){true, OUTCOME_VARIANT_PENDING};
    if (slice_is(name, "Failed"))
        return (struct outcome_variant_option){true, OUTCOME_VARIANT_FAILED};
    if (slice_is(name, "Idle"))
        return (struct outcome_variant_option){true, OUTCOME_VARIANT_IDLE};
    return (struct outcome_variant_option){};
}

// vnext.rs:161-166
struct slice_list match_pattern_bindings(const struct match_pattern *self) {
    if (self->kind == MATCH_PATTERN_VARIANT)
        return self->variant.bindings;
    return (struct slice_list){};
}

// vnext.rs:169-174
struct slice_option match_pattern_variant_name(const struct match_pattern *self) {
    if (self->kind == MATCH_PATTERN_VARIANT)
        return (struct slice_option){true, self->variant.variant};
    return (struct slice_option){};
}

// vnext.rs:178-200
void match_pattern_put(struct builder *b, const struct match_pattern *self) {
    switch (self->kind) {
    case MATCH_PATTERN_VARIANT:
        if (self->variant.qualifier.some)
            put_format(b, "{}.", self->variant.qualifier.value);
        put(b, self->variant.variant);
        if (self->variant.bindings.count)
            put_format(b, "({})", slice_join(self->variant.bindings, TEXT(", ")));
        return;
    case MATCH_PATTERN_STR_LITS:
        EACH (value, self->str_lits) {
            if (value != self->str_lits.at)
                put(b, TEXT(" | "));
            put_text_debug(b, *value);
        }
        return;
    case MATCH_PATTERN_WILDCARD:
        put(b, TEXT("_"));
        return;
    }
}

// vnext.rs:336-338
bool external_paths_is_empty(const struct external_paths *self) {
    return self->prefixes.count == 0 && self->exact.count == 0;
}

// vnext.rs:344-351
void v_next_syntax_declare_slot(struct v_next_syntax *self, struct slice component, struct slice name,
                                bool required) {
    struct named_slot_list *slots = slice_named_slot_list_map_entry(&self->named_slots, component, nullptr);
    EACH (slot, *slots)
        if (slice_equal(slot->name, name)) {
            slot->required |= required;
            return;
        }
    PUSH(slots, ((struct named_slot){name, required}));
}

// vnext.rs:354-376
void v_next_syntax_extend(struct v_next_syntax *self, struct v_next_syntax other) {
    self->element_media |= other.element_media;
    EACH (e, other.prop_defaults)
        slice_slice_pair_expr_map_put(&self->prop_defaults, e->key, e->value);
    EACH (e, other.field_defaults)
        slice_slice_pair_field_default_map_put(&self->field_defaults, e->key, e->value);
    EACH (e, other.byte_bounds)
        slice_slice_pair_u32_map_put(&self->byte_bounds, e->key, e->value);
    EACH (e, other.enum_vocabs)
        slice_enum_vocab_map_put(&self->enum_vocabs, e->key, e->value);
    EXTEND(&self->refinements, other.refinements);
    EACH (e, other.fragments)
        slice_slice_pair_fragment_decl_map_put(&self->fragments, e->key, e->value);
    EACH (e, other.named_slots)
        slice_named_slot_list_map_put(&self->named_slots, e->key, e->value);
    EACH (e, other.chrome)
        slice_chrome_decl_map_put(&self->chrome, e->key, e->value);
    EXTEND(&self->asserts, other.asserts);
    EXTEND(&self->assert_scenarios, other.assert_scenarios);
    EXTEND(&self->previews, other.previews);
    if (!self->app.some)
        self->app = other.app;
    EXTEND(&self->holes, other.holes);
    EXTEND(&self->api_settings, other.api_settings);
    EACH (e, other.api_aliases)
        slice_slice_pair_slice_map_put(&self->api_aliases, e->key, e->value);
    EACH (e, other.source_shapes)
        slice_type_expr_map_put(&self->source_shapes, e->key, e->value);
    EXTEND(&self->data_decls, other.data_decls);
    EACH (e, other.route_static_pages)
        slice_slice_list_map_put(&self->route_static_pages, e->key, e->value);
}

// vnext.rs:485-499
struct slice refinement_target_describe(const struct refinement_target *self) {
    switch (self->kind) {
    case REFINEMENT_TARGET_SHAPE_FIELD:
        return format("{}.{}", self->shape_field.shape, self->shape_field.field);
    case REFINEMENT_TARGET_PROP:
        return format("{}.{}", self->prop.component, self->prop.prop);
    case REFINEMENT_TARGET_STATE:
        return format("{}.{}", self->state.component, self->state.state);
    case REFINEMENT_TARGET_FN_PARAM:
        return format("fn {}({})", self->fn_param.func, self->fn_param.param);
    case REFINEMENT_TARGET_FN_RET:
        return format("fn {}() return", self->fn_ret.func);
    case REFINEMENT_TARGET_ACTION_PARAM:
        return format("{}.{}({})", self->action_param.component, self->action_param.action,
                      self->action_param.param);
    case REFINEMENT_TARGET_DATA:
        return format("data {}", self->data.name);
    }
}

// vnext.rs:648-650
bool syntax_ast_param_is_authored(const struct syntax_ast_param *self) {
    return !slice_starts(self->name, TEXT("@")) && !dials_dial_word(self->name);
}

// vnext.rs:655-657
const struct v_next_syntax *name_spans_vnext(const struct name_spans *self) {
    return self->vnext;
}

// vnext.rs:660-662
struct v_next_syntax *name_spans_vnext_mut(struct name_spans *self) {
    if (!self->vnext)
        self->vnext = NEW(struct v_next_syntax);
    return self->vnext;
}

// vnext.rs:671-673
struct slice vnext_data_name(struct slice name) {
    struct slice rest;
    return slice_strip_suffix(name, TEXT("@"), &rest) ? rest : name;
}

// vnext.rs:677-679
const struct v_next_syntax *ast_file_vnext(const struct ast_file *self) {
    return name_spans_vnext(&self->names);
}

// vnext.rs:682-690
struct size_resource_decl_ref_pair_option ast_file_media_viewport(const struct ast_file *self) {
    const struct v_next_syntax *vnext = ast_file_vnext(self);
    if (!vnext || !vnext->media_viewport.some || !self->components.count)
        return (struct size_resource_decl_ref_pair_option){};
    struct resource_decl_list resources = self->components.at[0].resources;
    for (uint32_t i = 0; i < resources.count; i++)
        if (slice_equal(resources.at[i].name, vnext->media_viewport.value))
            return (struct size_resource_decl_ref_pair_option){true, {i, &resources.at[i]}};
    return (struct size_resource_decl_ref_pair_option){};
}

// vnext.rs:693-695
struct assert_decl_list ast_file_asserts(const struct ast_file *self) {
    const struct v_next_syntax *vnext = ast_file_vnext(self);
    return vnext ? vnext->asserts : (struct assert_decl_list){};
}

// vnext.rs:698-700
struct assert_scenario_decl_list ast_file_assert_scenarios(const struct ast_file *self) {
    const struct v_next_syntax *vnext = ast_file_vnext(self);
    return vnext ? vnext->assert_scenarios : (struct assert_scenario_decl_list){};
}

// vnext.rs:703-705
struct preview_decl_list ast_file_previews(const struct ast_file *self) {
    const struct v_next_syntax *vnext = ast_file_vnext(self);
    return vnext ? vnext->previews : (struct preview_decl_list){};
}

// vnext.rs:708-710
const struct app_decl *ast_file_app_decl(const struct ast_file *self) {
    const struct v_next_syntax *vnext = ast_file_vnext(self);
    return vnext && vnext->app.some ? &vnext->app.value : nullptr;
}

// vnext.rs:713-717
struct named_slot_list ast_file_named_slots(const struct ast_file *self, struct slice component) {
    const struct v_next_syntax *vnext = ast_file_vnext(self);
    if (!vnext)
        return (struct named_slot_list){};
    const struct named_slot_list *slots = slice_named_slot_list_map_get(vnext->named_slots, component);
    return slots ? *slots : (struct named_slot_list){};
}

// vnext.rs:720-722
struct syntax_span_list ast_file_typed_holes(const struct ast_file *self) {
    const struct v_next_syntax *vnext = ast_file_vnext(self);
    return vnext ? vnext->holes : (struct syntax_span_list){};
}

// vnext.rs:725-736
struct slice_list ast_file_prop_names(const struct ast_file *self, const struct ast_component *component) {
    const struct v_next_syntax *vnext = ast_file_vnext(self);
    bool sized = vnext && slice_syntax_span_map_has(vnext->sized, component->name);
    struct slice_list names = {};
    EACH (prop, component->props)
        if (syntax_ast_param_is_authored(prop))
            PUSH(&names, prop->name);
    if (sized)
        PUSH(&names, TEXT("style"));
    return names;
}

// vnext.rs:739-743
bool ast_file_is_preview_fallback(const struct ast_file *self, const struct ast_binding *b) {
    const struct v_next_syntax *vnext = ast_file_vnext(self);
    if (!vnext)
        return false;
    if (!self->components.count)
        panic(TEXT("index out of bounds: the len is 0 but the index is 0"));
    struct ast_binding_list provides = self->components.at[0].provides;
    struct size_range range = vnext->preview_fallbacks;
    if (range.start > range.end || range.end > provides.count)
        return false;
    for (size_t i = range.start; i < range.end; i++)
        if (ast_binding_equal(&provides.at[i], b))
            return true;
    return false;
}

// vnext.rs:746-752
const struct expr *ast_file_prop_default(const struct ast_file *self, struct slice component,
                                         struct slice prop) {
    const struct v_next_syntax *vnext = ast_file_vnext(self);
    if (!vnext || !vnext->prop_defaults.count)
        return nullptr;
    return slice_slice_pair_expr_map_get(vnext->prop_defaults, (struct slice_slice_pair){component, prop});
}

// vnext.rs:755-758
struct expr_option ast_file_filled_default(const struct ast_file *self, struct slice component,
                                           struct slice prop) {
    const struct expr *value = ast_file_prop_default(self, component, prop);
    if (!value)
        return (struct expr_option){};
    struct expr copy = expr_clone(value);
    return (struct expr_option){true, ast_file_bind_data(self, copy, nullptr)};
}

// vnext.rs:760-769
bool ast_file_shadows_data(const struct ast_file *self, const struct ast_component *c, struct slice name) {
    EACH (declared, members_declared(c))
        if (slice_equal(declared->first, name))
            return true;
    if (!self->routes.some)
        return false;
    bool root = self->components.count && slice_equal(self->components.at[0].name, c->name);
    return slice_equal(self->routes.value.slot, name)
           && routes_decl_visible_in(&self->routes.value, c->name, root);
}

// vnext.rs:773-791
struct expr ast_file_bind_data(const struct ast_file *self, struct expr expr,
                               const struct ast_component *owner) {
    struct data_decl_list decls = ast_file_data_decls(self);
    if (!decls.count)
        return expr;
    struct slice_expr_map data = {};
    EACH (node, expr_walk(&expr)) {
        const struct expr *e = *node;
        if (e->kind != EXPR_IDENT || !ast_file_declares_data(decls, e->ident.name))
            continue;
        if (owner && ast_file_shadows_data(self, owner, e->ident.name))
            continue;
        slice_expr_map_put(&data, e->ident.name,
                           (struct expr){EXPR_IDENT, .ident = {format("{}@", e->ident.name), e->ident.span}});
    }
    if (!data.count)
        return expr;
    return subst_values(&expr, data);
}

// vnext.rs:794-796
struct data_decl_list ast_file_data_decls(const struct ast_file *self) {
    const struct v_next_syntax *vnext = ast_file_vnext(self);
    return vnext ? vnext->data_decls : (struct data_decl_list){};
}

// vnext.rs:799-804
struct slice_list_option ast_file_route_static_pages(const struct ast_file *self, struct slice route_name) {
    const struct v_next_syntax *vnext = ast_file_vnext(self);
    if (!vnext)
        return (struct slice_list_option){};
    const struct slice_list *pages = slice_slice_list_map_get(vnext->route_static_pages, route_name);
    return pages ? (struct slice_list_option){true, *pages} : (struct slice_list_option){};
}
