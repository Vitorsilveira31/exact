// contract/lower/src/child_looks.rs
#include "lower.h"

enum : size_t { LEVELS = 63 };
static const struct slice CHILD_LOOKS_WORDS_1[] = {
    TEXT("id"), TEXT("testId"), TEXT("aria-label"), TEXT("title"), TEXT("alt"), TEXT("placeholder"),
};
const struct slice_list CHILD_LOOKS_WORDS = {(void *)CHILD_LOOKS_WORDS_1, 6, 0};

static const struct slice CHILD_LOOKS_STATES[] = {TEXT("hover"), TEXT("focus-visible"), TEXT("active")};

struct said_count {
    struct slice name;
    size_t all;
};

// Whether a word of a text names `name`: the part after its last `#`, or the word itself.
static bool said_named(struct slice text, struct slice name) {
    struct slice_list words = slice_split_whitespace(text);
    EACH (word, words) {
        struct slice before, after, tail = *word;
        if (slice_rsplit_once(*word, TEXT("#"), &before, &after))
            tail = after;
        if (slice_equal(tail, name))
            return true;
    }
    return false;
}

static bool said_expr(const struct expr *e, struct slice name) {
    struct expr_ref_list walked = expr_walk(e);
    EACH (x, walked) {
        const struct expr *part = *x;
        if (part->kind == EXPR_STR && said_named(part->str.text, name))
            return true;
        if (part->kind == EXPR_TEMPLATE) {
            EACH (piece, part->template.parts)
                if (piece->kind == TEMPLATE_PART_TEXT && said_named(piece->text, name))
                    return true;
        }
    }
    return false;
}

static void said_count_visit(void *context, const struct expr *e) {
    struct said_count *count = context;
    count->all += said_expr(e, count->name);
}

// child_looks.rs:40-70
bool child_looks_said(const struct ast_file *file, struct slice name) {
    EACH (f, file->fns)
        if (said_expr(&f->body, name))
            return true;
    EACH (component, file->components) {
        struct said_count count = {name, 0};
        first_page_exprs(component, said_count_visit, &count);
        size_t words = 0;
        struct ast_node_ref_list nodes = ast_node_walk(component->view);
        EACH (n, nodes) {
            const struct ast_node *node = *n;
            if (node->kind != AST_NODE_ELEMENT)
                continue;
            EACH (a, node->element.attrs)
                if (slice_list_has(CHILD_LOOKS_WORDS, a->name) && said_expr(&a->value, name))
                    words++;
            EACH (e, node->element.positional)
                words += said_expr(e, name);
        }
        if (count.all > words)
            return true;
    }
    return false;
}

// child_looks.rs:73-94
bool child_looks_check(struct ast_attr_list rows, struct state_target_option target,
                       struct lower_error *error) {
    EACH (a, rows) {
        struct slice_slice_pair_option found = state_of(a->name);
        if (!found.some)
            UNREACHABLE("a named child's row");
        struct slice state = found.value.first;
        struct slice row = found.value.second;
        struct slice_option why = {};
        if (target.some && target.value == STATE_TARGET_LIST_ROW)
            why = states_refused_target(target.value, state, row);
        else if (target.some)
            why = (struct slice_option){
                .some = true,
                .value = TEXT("a native control's states are the platform's, so they restyle no "
                              "child: name the child in a box of your own, or in a `button` with "
                              "`appearance=\"none\"`")};
        if (why.some)
            return error_err(TEXT("lower-state-target"), why.value, a->span, error);
        struct ast_attr renamed = *a;
        renamed.name = row;
        struct lower_error_option refused = states_refusal(state, &renamed, true);
        if (!refused.some)
            refused = states_look_refusal(state, &renamed, true);
        if (refused.some) {
            *error = refused.value;
            return false;
        }
    }
    return true;
}

// child_looks.rs:97-102
struct syntax_span_slice_pair_list child_looks_pressed(struct ast_attr_list rows) {
    struct syntax_span_slice_pair_list out = {};
    EACH (a, rows) {
        struct slice_slice_pair_option found = state_of(a->name);
        if (found.some && slice_is(found.value.first, "active"))
            PUSH(&out, {a->span, found.value.second});
    }
    return out;
}

// child_looks.rs:105-107
bool naming_names(const struct naming *self, struct u32_option_u32_pair instance, struct slice id) {
    if (!u32_option_u32_pair_equal(self->instance, instance))
        return false;
    EACH (a, self->rows) {
        struct slice_option child = state_child_of(a->name);
        if (child.some && slice_equal(child.value, id))
            return true;
    }
    return false;
}

// child_looks.rs:113-141
struct split lower_lowerer_split_named(struct lower_lowerer *self, struct ast_attr_list attrs,
                                       uint32_t instance) {
    struct u32_option_u32_pair owner = {self->components.active_instance, instance};
    struct slice_option id = {};
    if (self->naming.count) {
        EACH (a, attrs)
            if (a->value.kind == EXPR_STR && slice_is(a->name, "id")) {
                id = (struct slice_option){.some = true, .value = a->value.str.text};
                break;
            }
        if (id.some) {
            bool names = false;
            EACH (n, self->naming)
                if (naming_names(n, owner, id.value)) {
                    names = true;
                    break;
                }
            if (!names)
                id = (struct slice_option){};
        }
    }
    bool once = !owner.first.some && owner.second == 0 && !self->fills.count;
    bool private_name = id.some && !once && !child_looks_said(self->file, id.value);
    bool has_child = false;
    EACH (a, attrs)
        if (state_child_of(a->name).some) {
            has_child = true;
            break;
        }
    if (!private_name && !has_child)
        return (struct split){.id = id};
    struct split out = {.id = id};
    out.own.some = true;
    EACH (a, attrs) {
        if (state_child_of(a->name).some)
            PUSH(&out.rows, *a);
        else
            PUSH(&out.own.value, *a);
    }
    RETAIN(a, &out.own.value, !private_name || !slice_is(a->name, "id"));
    return out;
}

// child_looks.rs:143-149
void lower_lowerer_name_children(struct lower_lowerer *self, uint32_t node, uint32_t instance,
                                 struct ast_attr_list rows) {
    PUSH(&self->naming, {node, {self->components.active_instance, instance}, rows});
}

// child_looks.rs:151-153
void lower_lowerer_leave_children(struct lower_lowerer *self, uint32_t node) {
    struct naming *last = LAST(self->naming);
    if (last && last->node == node)
        POP(&self->naming);
}

// child_looks.rs:159-246
bool lower_lowerer_child_looks(struct lower_lowerer *self, struct slice tag, const struct split *split,
                               struct u32_option_u32_option_pair arg3, uint32_t instance,
                               struct state_target_option_bool_pair arg5, const struct types_scope *scope,
                               uint16_t locals, struct u8_bindings_row_list_pair_list *out,
                               struct lower_error *error) {
    if (!child_looks_check(split->rows, arg5.first, error))
        return false;
    struct u8_bindings_row_list_pair_list looks = {};
    if (!split->id.some) {
        *out = looks;
        return true;
    }
    struct slice id = split->id.value;
    struct u32_option_u32_pair owner = {self->components.active_instance, instance};
    for (uint32_t at = 0; at < self->naming.count; at++) {
        const struct naming *naming = &self->naming.at[at];
        if (!naming_names(naming, owner, id))
            continue;
        struct ast_attr_list rows = {};
        EACH (a, naming->rows) {
            struct slice_option child = state_child_of(a->name);
            if (child.some && slice_equal(child.value, id))
                PUSH(&rows, *a);
        }
        struct slice why = {};
        bool kept = true;
        if (arg5.second)
            why = TEXT("a run inside a paragraph");
        else if (self->svg_depth > 0)
            why = TEXT("a shape in an `svg`");
        else if (arg5.first.some && arg5.first.value == STATE_TARGET_LIST_ROW)
            why = TEXT("a list's row");
        else if (arg5.first.some)
            why = TEXT("a native control");
        else
            kept = false;
        if (kept)
            return error_err(TEXT("lower-state-target"),
                             format("`#{}` is {}, which a state of the element around it cannot restyle: put "
                                    "it in a `view` with that name",
                                    id, why),
                             rows.at[0].span, error);
        struct u32_list above = lower_lowerer_ancestors(self, arg3.first, arg3.second);
        bool found = false;
        uint32_t up = 0;
        for (uint32_t i = 0; i < above.count; i++) {
            if (above.at[i] == naming->node) {
                found = true;
                up = i + 1;
                break;
            }
        }
        if (!found || up > LEVELS)
            return error_err(
                TEXT("lower-state-target"),
                format(
                    "`#{}` is more than {} elements inside the one that names it: name a child nearer to it",
                    id, LEVELS),
                rows.at[0].span, error);
        for (uint8_t k = 0; k < 3; k++) {
            uint8_t kind = k + 1;
            struct slice state = CHILD_LOOKS_STATES[k];
            struct ast_attr_list last = {};
            EACH (a, rows) {
                struct slice_slice_pair_option found_state = state_of(a->name);
                if (!found_state.some || !slice_equal(found_state.value.first, state))
                    continue;
                struct ast_attr row = *a;
                row.name = found_state.value.second;
                struct slice_expr_pair_list pairs = {};
                if (!states_longhands(&row, &pairs, error))
                    return false;
                EACH (pair, pairs) {
                    RETAIN(r, &last, !slice_equal(r->name, pair->first));
                    struct ast_attr longhand = row;
                    longhand.name = pair->first;
                    longhand.value = pair->second;
                    PUSH(&last, longhand);
                }
            }
            struct bindings_row_list bindings = {};
            EACH (a, last) {
                struct event_kind_u32_plan_code_list_triple_list handlers = {};
                struct u32_option surface = {};
                if (!lower_lowerer_attr(self, tag, (struct slice_option){},
                                        (struct ast_attr_ref_ast_attr_list_pair){a, last}, scope, locals,
                                        &bindings, &handlers, &surface, (struct u32_option){},
                                        (struct font_use_list){}, error))
                    return false;
            }
            if (bindings.count)
                PUSH(&looks, {(uint8_t)(kind | (up << 2)), bindings});
        }
    }
    *out = looks;
    return true;
}

// child_looks.rs:249-265
struct u32_list lower_lowerer_ancestors(struct lower_lowerer *self, struct u32_option parent,
                                        struct u32_option arm) {
    const struct plan *plan = plan_builder_plan(&self->b);
    struct u32_list above = {};
    while (true) {
        if (parent.some) {
            PUSH(&above, parent.value);
            struct nodes_row node = plan_node(plan, parent.value);
            parent = node.parent;
            arm = node.arm;
        } else if (arm.some) {
            const struct regions_row *region = plan_region(plan, plan_arm(plan, arm.value)->region);
            const struct u32_u32_option_u32_option_pair_pair *fill = nullptr;
            EACH (f, self->fills)
                if (f->first == arm.value) {
                    fill = f;
                    break;
                }
            if (fill) {
                parent = fill->second.first;
                arm = fill->second.second;
            } else {
                parent = region->parent;
                arm = region->arm;
            }
        } else {
            return above;
        }
    }
}
