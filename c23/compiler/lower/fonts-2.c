// contract/lower/src/fonts.rs
#include "lower.h"

static bool lower_lowerer_check_runtime_names(struct lower_lowerer *self, struct slice value,
                                              struct syntax_span span, struct lower_error *error);
static bool fonts_family_clear(struct slice s);
bool lower_lowerer_replace_arms(struct lower_lowerer *self, struct expr *e, struct lower_error *error);

// The type of `e` in `scope`, its error as a lowering error.
static bool fonts_infer(const struct lower_lowerer *self, const struct expr *e,
                        const struct types_scope *scope, struct types_ty *out, struct lower_error *error) {
    struct type_error infer_error = {};
    if (inference_infer(e, scope, &self->types->shapes, out, &infer_error))
        return true;
    *error = (struct lower_error){infer_error.id, infer_error.message, infer_error.span};
    return false;
}

// fonts.rs:274-329
// An enum paired with an ordinary string widens to `string`. Check
// each arm in its own scope while its members are still known.
bool lower_lowerer_check_runtime_family(struct lower_lowerer *self, const struct expr *e,
                                        const struct types_scope *scope, struct types_ty_option ty,
                                        struct lower_error *error) {
    switch (e->kind) {
    case EXPR_STR:
        return lower_lowerer_check_runtime_names(self, e->str.text, e->str.span, error);
    case EXPR_TERNARY:
        TRY(lower_lowerer_check_runtime_family(self, e->ternary.yes, scope, (struct types_ty_option){},
                                               error));
        return lower_lowerer_check_runtime_family(self, e->ternary.no, scope, (struct types_ty_option){},
                                                  error);
    case EXPR_MATCH: {
        struct types_scope inner = types_scope_clone(scope);
        struct types_ty subject;
        TRY(fonts_infer(self, e->match.subject, scope, &subject, error));
        types_scope_push_some_of(&inner, e->match.var, subject);
        TRY(lower_lowerer_check_runtime_family(self, e->match.some, &inner, (struct types_ty_option){},
                                               error));
        return lower_lowerer_check_runtime_family(self, e->match.none, scope, (struct types_ty_option){},
                                                  error);
    }
    case EXPR_LET: {
        struct types_scope inner = types_scope_clone(scope);
        struct types_ty value;
        TRY(fonts_infer(self, e->let.value, scope, &value, error));
        types_scope_push_let(&inner, e->let.name, 0, value);
        return lower_lowerer_check_runtime_family(self, e->let.body, &inner, (struct types_ty_option){},
                                                  error);
    }
    default:
        break;
    }
    struct types_ty found;
    if (ty.some)
        found = ty.value;
    else
        TRY(fonts_infer(self, e, scope, &found, error));
    if (found.kind == TYPES_TY_OPTION)
        found = *found.option;
    if (found.kind == TYPES_TY_ENUM) {
        EACH (member, found.enum_)
            TRY(lower_lowerer_check_runtime_names(self, *member, expr_span(e), error));
    }
    return true;
}

// fonts.rs:331-346
static bool lower_lowerer_check_runtime_names(struct lower_lowerer *self, struct slice value,
                                              struct syntax_span span, struct lower_error *error) {
    struct slice_list names = {};
    TRY(fonts_family_names(value, span, &names, error));
    EACH (name, names)
        EACH (declared, self->declared_fonts)
            if (slice_equal_ignore_case(declared->key, *name))
                return error_err(
                    TEXT("lower-font-runtime-bundled"),
                    TEXT("a runtime `font-family` string may name installed or generic families only; "
                         "use a literal choice for a bundled font"),
                    span, error);
    return true;
}

// fonts.rs:348-356
bool lower_lowerer_literal_arms(const struct expr *e) {
    switch (e->kind) {
    case EXPR_STR:
    case EXPR_NONE:
        return true;
    case EXPR_TERNARY:
        return lower_lowerer_literal_arms(e->ternary.yes) && lower_lowerer_literal_arms(e->ternary.no);
    case EXPR_MATCH:
        return lower_lowerer_literal_arms(e->match.some) && lower_lowerer_literal_arms(e->match.none);
    case EXPR_LET:
        return lower_lowerer_literal_arms(e->let.body);
    default:
        return false;
    }
}

// fonts.rs:358-362
bool lower_lowerer_literal_family_arms(const struct expr *e) {
    struct expr folded = expr_clone(e);
    fonts_fold_constant_families(&folded);
    return lower_lowerer_literal_arms(&folded);
}

// fonts.rs:367-369
// A literal family's stack, declared as `font-family`'s are: `e`, a
// string, becomes the stack's number (stage 6 C's type and family
// tokens).
bool lower_lowerer_replace_family(struct lower_lowerer *self, struct expr *e, struct lower_error *error) {
    return lower_lowerer_replace_arms(self, e, error);
}

// fonts.rs:371-429
bool lower_lowerer_replace_arms(struct lower_lowerer *self, struct expr *e, struct lower_error *error) {
    switch (e->kind) {
    // A missing class row leaves the inherited family in effect.
    case EXPR_NONE:
        break;
    // A clear stays a string so the runner retains its written bit.
    case EXPR_STR: {
        if (fonts_family_clear(e->str.text))
            break;
        struct slice name = e->str.text;
        struct syntax_span span = e->str.span;
        // A quoted comma belongs to one family, not a cached list.
        struct builder key = {};
        put_byte(&key, '\0');
        put(&key, name);
        struct slice cache_key = built(&key);
        uint32_t stack;
        uint32_t *cached = slice_u32_map_get(self->font_stacks, cache_key);
        if (cached) {
            stack = *cached;
        } else {
            struct slice_list names = {};
            TRY(fonts_family_names(name, span, &names, error));
            struct stack_member_kind_u32_option_pair_list members = {};
            uint32_t single_stack = 0;
            EACH (family_name, names) {
                uint32_t single;
                const uint32_t *found = nullptr;
                EACH (entry, self->font_stacks)
                    if (slice_equal_ignore_case(entry->key, *family_name)) {
                        found = &entry->value;
                        break;
                    }
                if (found) {
                    single = *found;
                } else {
                    uint32_t family = plan_builder_font_family(
                        &self->b, slice_trim_of(*family_name, TEXT("\"")), (struct builder_face_list){});
                    single = plan_builder_font_stack(&self->b,
                                                     LIST_OF(struct stack_member_kind_u32_option_pair_list,
                                                             ((struct stack_member_kind_u32_option_pair){
                                                                 STACK_MEMBER_KIND_FAMILY, {true, family}})));
                    slice_u32_map_put(&self->font_stacks, *family_name, single);
                }
                single_stack = single;
                const struct plan *plan = plan_builder_plan(&self->b);
                const struct stacks_row *row = plan_stack(plan, single);
                const struct stack_members_row *member = plan_stack_member(plan, row->members.start);
                PUSH(&members, ((struct stack_member_kind_u32_option_pair){member->kind, member->family}));
            }
            stack = members.count == 1 ? single_stack : plan_builder_font_stack(&self->b, members);
            slice_u32_map_put(&self->font_stacks, cache_key, stack);
        }
        *e = (struct expr){EXPR_NUMBER, .number = {(double)stack, span}};
        break;
    }
    case EXPR_TERNARY:
        TRY(lower_lowerer_replace_arms(self, e->ternary.yes, error));
        TRY(lower_lowerer_replace_arms(self, e->ternary.no, error));
        break;
    case EXPR_MATCH:
        TRY(lower_lowerer_replace_arms(self, e->match.some, error));
        TRY(lower_lowerer_replace_arms(self, e->match.none, error));
        break;
    case EXPR_LET:
        TRY(lower_lowerer_replace_arms(self, e->let.body, error));
        break;
    default:
        UNREACHABLE("literal_arms admitted only these");
    }
    return true;
}

// The theme's measured values of a name, for `fonts_font_use`.
static struct measure_kind_slice_list_pair_option fonts_theme_values(void *context, struct slice name) {
    return theme_measure_values(context, name);
}

// The declared font of a name, ignoring ASCII case, for `fonts_font_use`.
static struct declared_font_option fonts_declared_in(void *context, struct slice name) {
    const struct slice_declared_font_map *declared = context;
    EACH (entry, *declared)
        if (slice_equal_ignore_case(entry->key, name))
            return (struct declared_font_option){true, entry->value};
    return (struct declared_font_option){};
}

// fonts.rs:436-451
// The families of `declared` a node's `font-family` (in `attrs`, its
// rows as lowered) can name, for the face checks: one for a literal, one
// per declared arm for a choice, each tuple's for a token. The design
// server's write check calls this too (`theme::rows`).
bool fonts_font_use(struct lower_cx *cx, struct slice_declared_font_map declared, struct ast_attr_list attrs,
                    struct font_use_list *out, struct lower_error *error) {
    return fonts_font_uses_declared_font(attrs, fonts_theme_values, cx, fonts_declared_in, &declared, out, error);
}

// The families a node's `font-family` names, and its `font-style` italic. `italic` is `None`
// when `font-style` computes and the compiler cannot inspect it.
static bool fonts_font_names(struct ast_attr_list attrs,
                             struct measure_kind_slice_list_pair_option (*token_values)(void *context,
                                                                                        struct slice),
                             void *token_values_context, struct slice_list *names, struct bool_option *italic,
                             struct lower_error *error) {
    const struct ast_attr *family = nullptr;
    EACH (attr, attrs)
        if (slice_is(attr->name, "font-family")) {
            family = attr;
            break;
        }
    if (!family)
        return true;
    // A family token's name is no family (stage 6 C): the families of
    // its stack, each tuple's, are what the node uses.
    struct expr_ref_list leaves = {};
    struct slice_expr_ref_pair_list bound = {};
    theme_leaves(&family->value, &bound, &leaves);
    struct slice_list result = {};
    EACH (leaf, leaves) {
        struct expr folded = expr_clone(*leaf);
        fonts_fold_constant_families(&folded);
        if (folded.kind != EXPR_STR)
            continue;
        struct measure_kind_slice_list_pair_option values =
            token_values(token_values_context, folded.str.text);
        if (values.some) {
            EACH (stack, values.value.second) {
                struct bool_slice_pair_list members = typeface_family_members(*stack);
                EACH (member, members)
                    if (member->first)
                        PUSH(&result, member->second);
            }
        } else {
            struct slice_list family_list = {};
            TRY(fonts_family_names(folded.str.text, folded.str.span, &family_list, error));
            EXTEND(&result, family_list);
        }
    }
    *names = result;
    struct ast_attr *style = nullptr;
    EACH (attr, attrs)
        if (slice_is(attr->name, "font-style")) {
            style = attr;
            break;
        }
    if (!style)
        *italic = (struct bool_option){true, false};
    // Any other text is not italic; the kernel parser names the invalid value.
    else if (style->value.kind == EXPR_STR)
        *italic = (struct bool_option){true, slice_is(style->value.str.text, "italic")};
    else
        *italic = (struct bool_option){};
    return true;
}

// fonts.rs:453-499
bool fonts_font_uses_declared_font(
    struct ast_attr_list attrs,
    struct measure_kind_slice_list_pair_option (*token_values)(void *context, struct slice),
    void *token_values_context, struct declared_font_option (*declared)(void *context, struct slice),
    void *declared_context, struct font_use_list *out, struct lower_error *error) {
    struct slice_list names = {};
    struct bool_option italic = {};
    TRY(fonts_font_names(attrs, token_values, token_values_context, &names, &italic, error));
    struct font_use_list result = {};
    EACH (name, names) {
        struct declared_font_option font = declared(declared_context, *name);
        if (font.some)
            PUSH(&result, ((struct font_use){font.value, italic}));
    }
    *out = result;
    return true;
}

// fonts.rs:453-499
bool fonts_font_uses_unit(struct ast_attr_list attrs,
                          struct measure_kind_slice_list_pair_option (*token_values)(void *context,
                                                                                     struct slice),
                          void *token_values_context, bool (*declared)(void *context, struct slice),
                          void *declared_context, struct font_use_unit_list *out, struct lower_error *error) {
    struct slice_list names = {};
    struct bool_option italic = {};
    TRY(fonts_font_names(attrs, token_values, token_values_context, &names, &italic, error));
    struct font_use_unit_list result = {};
    EACH (name, names)
        if (declared(declared_context, *name))
            PUSH(&result, ((struct font_use_unit){italic}));
    *out = result;
    return true;
}

// fonts.rs:502-505
// An empty family, `inherit` or `unset` clears the row but keeps its written bit (LLP 1104 D4).
static bool fonts_family_clear(struct slice s) {
    s = slice_trim(s);
    return !s.length || slice_equal_ignore_case(s, TEXT("inherit"))
           || slice_equal_ignore_case(s, TEXT("unset"));
}

// fonts.rs:507-542
void fonts_fold_constant_families(struct expr *value) {
    const struct expr *input = style_syntax_enum_argument(value);
    if (input)
        *value = expr_clone(input);
    switch (value->kind) {
    case EXPR_TEMPLATE: {
        bool constant = true;
        EACH (part, value->template.parts)
            if (part->kind == TEMPLATE_PART_EXPR && part->expr.kind != EXPR_STR)
                constant = false;
        if (constant) {
            struct syntax_span span = value->template.span;
            struct builder text = {};
            EACH (part, value->template.parts)
                put(&text, part->kind == TEMPLATE_PART_TEXT ? part->text : part->expr.str.text);
            *value = (struct expr){EXPR_STR, .str = {built(&text), span}};
        }
        break;
    }
    case EXPR_TERNARY:
        fonts_fold_constant_families(value->ternary.yes);
        fonts_fold_constant_families(value->ternary.no);
        break;
    case EXPR_MATCH:
        fonts_fold_constant_families(value->match.some);
        fonts_fold_constant_families(value->match.none);
        break;
    case EXPR_LET:
        fonts_fold_constant_families(value->let.body);
        break;
    default:
        break;
    }
}

// fonts.rs:544-553
bool fonts_family_names(struct slice value, struct syntax_span span, struct slice_list *out,
                        struct lower_error *error) {
    if (fonts_family_clear(value)) {
        *out = (struct slice_list){};
        return true;
    }
    struct fold_error fold = {};
    struct slice_list names = {};
    if (!typeface_family_names(value, &names, &fold)) {
        *error = (struct lower_error){fold.id, fold.message, span};
        return false;
    }
    *out = names;
    return true;
}

// Whether the face `i` is one of the pinned weights: a variable file's face at one weight.
static bool fonts_pinned(struct bool_list variable, uint32_t i, const struct builder_face *face) {
    return variable.at[i] && face->weight.at[0] == face->weight.at[1];
}

static bool fonts_in_group(struct u32_list group, uint32_t k) {
    EACH (index, group)
        if (*index == k)
            return true;
    return false;
}

// fonts.rs:562-600
// Several pinned weights of one variable file become one face over their
// span, so the web declares one `@font-face` and fetches the file once.
// Every host draws a request inside a range at its own `wght` (LLP 1019
// D2), so a weight between two of them is drawn as asked rather than at
// the nearer one; the declared weights draw as before. A span another face
// of the same style overlaps stays apart, since matching would then choose
// between them.
void fonts_join_pinned_weights(struct builder_face_list *faces, struct bool_list variable) {
    struct bool_list keep = {};
    for (uint32_t i = 0; i < faces->count; i++)
        PUSH(&keep, true);
    for (uint32_t i = 0; i < faces->count; i++) {
        struct builder_face *face = &faces->at[i];
        if (!keep.at[i] || !fonts_pinned(variable, i, face))
            continue;
        struct u32_list group = {};
        for (uint32_t j = i; j < faces->count; j++) {
            const struct builder_face *other = &faces->at[j];
            if (keep.at[j] && fonts_pinned(variable, j, other) && slice_equal(other->source, face->source)
                && other->italic == face->italic)
                PUSH(&group, j);
        }
        if (group.count < 2)
            continue;
        uint16_t low = UINT16_MAX, high = 0;
        for (uint32_t g = 0; g < group.count; g++) {
            const struct builder_face *member = &faces->at[group.at[g]];
            if (member->weight.at[0] < low)
                low = member->weight.at[0];
            if (member->weight.at[1] > high)
                high = member->weight.at[1];
        }
        bool overlapped = false;
        for (uint32_t k = 0; k < faces->count && !overlapped; k++) {
            const struct builder_face *other = &faces->at[k];
            overlapped = !fonts_in_group(group, k) && keep.at[k] && other->italic == face->italic
                         && other->weight.at[0] <= high && other->weight.at[1] >= low;
        }
        if (overlapped)
            continue;
        face->weight = (struct u16_x2){.at = {low, high}};
        for (uint32_t g = 1; g < group.count; g++)
            keep.at[group.at[g]] = false;
    }
    uint32_t kept = 0;
    for (uint32_t i = 0; i < faces->count; i++)
        if (keep.at[i])
            faces->at[kept++] = faces->at[i];
    faces->count = kept;
}
