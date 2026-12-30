// contract/lower/src/warnings/transform.rs
#include "../lower.h"

LIST(transform_eligible_list, struct size_list_option);

// The loop a name reads from, and the row of it that a guard is tested on.
struct transform_pick {
    const struct repetition *loop;
    size_t index;
};

static struct expr_option transform_no_name(void *context, struct slice name) {
    (void)context;
    (void)name;
    return (struct expr_option){};
}

static struct expr_option transform_pick_name(void *context, struct slice name) {
    const struct transform_pick *pick = context;
    const struct repetition *loop = pick->loop;
    if (slice_equal(name, loop->var)) {
        if (!loop->items.some)
            return (struct expr_option){};
        return (struct expr_option){true, expr_clone(&loop->items.value.at[pick->index])};
    }
    if (loop->index.some && slice_equal(loop->index.value, name))
        return (struct expr_option){true, {.kind = EXPR_NUMBER, .number = {(double)pick->index, {}}}};
    return (struct expr_option){};
}

// Whether row `index` of a loop can still show the arm `arm` of the guard.
static bool transform_loop_keeps(const struct repetition *loop, const struct expr *guard,
                                 enum transform_test test, bool arm, size_t index) {
    struct transform_pick pick = {loop, index};
    struct bool_option taken = transform_taken(test, transform_read(guard, transform_pick_name, &pick));
    return !(taken.some && taken.value == !arm);
}

static bool transform_is_true(const struct ast_attr *attr) {
    return attr && attr->value.kind == EXPR_BOOL && attr->value.bool_.value;
}

// Whether some choice of `binding` and some choice of `other` name the same thing with other arms.
static bool transform_conflicts(const struct transform_binding *binding,
                                const struct transform_binding *other) {
    EACH (choice, binding->choices) {
        EACH (other_choice, other->choices) {
            if (transform_choice_equal(&other_choice->first, &choice->first)
                && other_choice->second != choice->second)
                return true;
        }
    }
    return false;
}

// The reason a binding may compete with another target's.
static struct slice transform_why(bool repeated) {
    return repeated ? TEXT("this target is repeated by a `for` template and may compete across rows")
                    : TEXT("this binding can coexist with a binding to another target");
}

// transform.rs:59-61
bool repetition_multiple(const struct repetition *self) {
    return !self->eligible.some || self->eligible.value.count > 1;
}

// transform.rs:77-119
void transform_owners(const struct types_checked *checked, struct lower_error_list *out) {
    struct transform_walk walk = {};
    walk.styles = checked->file->styles;
    const struct ast_binding_list states = checked->expanded.root.states;
    const struct inline_owner_list owners = checked->expanded.owners;
    for (uint32_t i = 0; i < states.count && i < owners.count; i++) {
        const struct inline_owner *owner = &owners.at[i];
        if (owner->kind == INLINE_OWNER_ARM)
            PUSH(&walk.scoped, ((struct slice_u32_pair){states.at[i].name, owner->arm.tag}));
    }
    transform_walk_nodes(&walk, checked->expanded.root.view);
    struct syntax_span_set seen = {};
    EACH (binding, walk.bindings) {
        bool competing = binding->repeated;
        EACH (other, walk.bindings) {
            if (!competing
                && (binding->target != other->target || !size_option_list_equal(binding->rows, other->rows))
                && !transform_conflicts(binding, other))
                competing = true;
        }
        if (!competing || !syntax_span_set_add(&seen, binding->span))
            continue;
        PUSH(out, ((struct lower_error){
                      .id = TEXT("lower-transform-drag-owners"),
                      .message = format(
                          "`transformDragFor`: {}; only the first valid target owns the transform drag, "
                          "and ownership is never stolen while it has a valid binding. Other targets' "
                          "handles stay inactive. Mount handles only for the active target",
                          transform_why(binding->repeated)),
                      .span = binding->span,
                  }));
    }
}

// transform.rs:122-283
void transform_walk_nodes(struct transform_walk *self, struct ast_node_list nodes) {
    EACH (node, nodes) {
        switch (node->kind) {
        case AST_NODE_ELEMENT: {
            struct ast_attr_list attrs = node->element.attrs;
            struct ast_attr_ref_list rows = {};
            struct ast_attr_ref_list_option styled = width_rows(attrs, self->styles);
            if (styled.some) {
                rows = styled.value;
            } else {
                EACH (attr, attrs)
                    PUSH(&rows, attr);
            }
            const struct ast_attr *display = width_last(rows, TEXT("display"));
            if ((display && display->value.kind == EXPR_STR && slice_is(display->value.str.text, "none"))
                || transform_is_true(transform_attr(attrs, TEXT("inert")))
                || transform_is_true(transform_attr(attrs, TEXT("disabled"))))
                continue;
            if (warnings_has(attrs, TEXT("transformgeometry"))
                && warnings_has(attrs, TEXT("transformrelease"))) {
                const struct ast_attr *drag = transform_attr(attrs, TEXT("transformDragFor"));
                const struct ancestor *target = drag ? transform_walk_target(self, &drag->value) : nullptr;
                if (target) {
                    struct size_option_list target_rows = {};
                    EACH (tag, target->loops) {
                        struct size_option row = {};
                        EACH (loop, self->loops) {
                            if (loop->tag == *tag) {
                                if (loop->eligible.some && loop->eligible.value.count)
                                    row = (struct size_option){true, loop->eligible.value.at[0]};
                                break;
                            }
                        }
                        PUSH(&target_rows, row);
                    }
                    bool repeated = false;
                    EACH (tag, target->loops) {
                        if (!repeated)
                            repeated = transform_walk_multiple(self, *tag);
                    }
                    struct transform_binding binding = {
                        .target = target->target,
                        .rows = target_rows,
                        .span = drag->span,
                        .repeated = repeated,
                        .choices = transform_choice_bool_pair_list_clone(self->choices),
                    };
                    PUSH(&self->bindings, binding);
                }
            }
            const struct ast_attr *id = transform_attr(attrs, TEXT("id"));
            if (id) {
                struct u32_list loops = {};
                EACH (loop, self->loops)
                    PUSH(&loops, loop->tag);
                PUSH(&self->ancestors, ((struct ancestor){
                                           .target = self->next,
                                           .name = transform_walk_name(self, &id->value),
                                           .loops = loops,
                                       }));
                self->next++;
            }
            transform_walk_nodes(self, node->element.children);
            if (id)
                POP(&self->ancestors);
            break;
        }
        case AST_NODE_WHEN: {
            bool exclusive = !transform_walk_varies(self, &node->when.cond);
            struct expr_option cond = transform_walk_read(self, &node->when.cond);
            struct transform_test_expr_ref_pair_option guard = {};
            if (cond.some)
                guard =
                    (struct transform_test_expr_ref_pair_option){true, {TRANSFORM_TEST_COND, &cond.value}};
            transform_walk_arm(self, node->when.tag, false, node->when.then, exclusive, guard);
            transform_walk_arm(self, node->when.tag, true, node->when.otherwise, exclusive, guard);
            break;
        }
        case AST_NODE_MATCH: {
            bool exclusive = !transform_walk_varies(self, &node->match.subject);
            struct expr_option read = transform_walk_read(self, &node->match.subject);
            struct transform_test_expr_ref_pair_option guard = {};
            if (read.some)
                guard =
                    (struct transform_test_expr_ref_pair_option){true, {TRANSFORM_TEST_SUBJECT, &read.value}};
            uint32_t count = self->locals.count;
            struct bool_option known_arm = transform_match_arm(&node->match.subject);
            if (!known_arm.some || !known_arm.value) {
                transform_walk_bind(self, node->match.some.first, node->match.tag,
                                    transform_walk_dependencies(self, &node->match.subject));
                transform_walk_arm(self, node->match.tag, false, node->match.some.second, exclusive, guard);
            }
            self->locals.count = count;
            if (!known_arm.some || known_arm.value)
                transform_walk_arm(self, node->match.tag, true, node->match.none, exclusive, guard);
            break;
        }
        case AST_NODE_EACH: {
            struct expr_list_option items = {};
            if (node->each.list.kind == EXPR_LIST) {
                items.some = true;
                EACH (item, node->each.list.list.items) {
                    struct expr_option read = transform_walk_read(self, item);
                    PUSH(&items.value, read.some ? read.value : expr_clone(item));
                }
            }
            if (items.some && !items.value.count)
                continue;
            uint32_t count = self->locals.count;
            struct u32_set dependencies = transform_walk_dependencies(self, &node->each.list);
            u32_set_add(&dependencies, node->each.tag);
            struct slice var = transform_walk_bind(self, node->each.var, node->each.tag, dependencies);
            struct slice_option index = {};
            if (node->each.index.some) {
                struct u32_set own = {};
                u32_set_add(&own, node->each.tag);
                index = (struct slice_option){
                    true, transform_walk_bind(self, node->each.index.value, node->each.tag, own)};
            }
            struct repetition loop = {.tag = node->each.tag, .items = items, .var = var, .index = index};
            if (items.some) {
                loop.eligible.some = true;
                for (uint32_t i = 0; i < items.value.count; i++)
                    PUSH(&loop.eligible.value, (size_t)i);
            }
            PUSH(&self->loops, loop);
            transform_walk_arm(self, node->each.tag, false, node->each.body, false,
                               (struct transform_test_expr_ref_pair_option){});
            POP(&self->loops);
            self->locals.count = count;
            break;
        }
        case AST_NODE_MATCH_ARMS: {
            struct u32_set deps = transform_walk_dependencies(self, &node->match_arms.subject);
            EACH (arm, node->match_arms.arms) {
                uint32_t count = self->locals.count;
                struct slice_list names = match_pattern_bindings(&arm->pattern);
                EACH (name, names) {
                    if (!slice_is(*name, "_"))
                        transform_walk_bind(self, *name, node->match_arms.tag, u32_set_clone(deps));
                }
                transform_walk_arm(self, node->match_arms.tag, false, arm->body, false,
                                   (struct transform_test_expr_ref_pair_option){});
                self->locals.count = count;
            }
            break;
        }
        case AST_NODE_LET: {
            uint32_t count = self->locals.count;
            struct u32_set deps = transform_walk_dependencies(self, &node->let.value);
            transform_walk_bind(self, node->let.name, 0, deps);
            transform_walk_nodes(self, node->let.body);
            self->locals.count = count;
            break;
        }
        case AST_NODE_WITH_STYLE:
            transform_walk_nodes(self, node->with_style.body);
            break;
        case AST_NODE_SECTION:
            transform_walk_nodes(self, node->section.body);
            break;
        case AST_NODE_USE:
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
    }
}

// transform.rs:285-345
void transform_walk_arm(struct transform_walk *self, uint32_t tag, bool arm, struct ast_node_list nodes,
                        bool exclusive, struct transform_test_expr_ref_pair_option guard) {
    struct transform_eligible_list saved = {};
    EACH (loop, self->loops)
        PUSH(&saved, size_list_option_clone(loop->eligible));
    if (guard.some) {
        enum transform_test test = guard.value.first;
        const struct expr *value = guard.value.second;
        struct bool_option taken = transform_taken(test, transform_read(value, transform_no_name, nullptr));
        if (taken.some && taken.value == !arm)
            return;
        EACH (loop, self->loops) {
            if (!loop->eligible.some) {
                struct size_option only = transform_unique_index(value, loop->index, arm);
                if (only.some) {
                    loop->eligible.some = true;
                    loop->eligible.value = (struct size_list){};
                    PUSH(&loop->eligible.value, only.value);
                }
            }
            if (loop->eligible.some)
                RETAIN(i, &loop->eligible.value, transform_loop_keeps(loop, value, test, arm, *i));
        }
    }
    bool unreachable = false;
    EACH (loop, self->loops) {
        if (loop->eligible.some && !loop->eligible.value.count)
            unreachable = true;
    }
    if (exclusive) {
        struct transform_choice choice = {.kind = TRANSFORM_CHOICE_REGION, .region = tag};
        bool choice_arm = arm;
        if (guard.some && guard.value.first == TRANSFORM_TEST_COND) {
            struct expr_bool_pair polarity = transform_polarity(guard.value.second, arm);
            choice = (struct transform_choice){.kind = TRANSFORM_CHOICE_READ,
                                               .read = {TRANSFORM_TEST_COND, polarity.first}};
            choice_arm = polarity.second;
        } else if (guard.some) {
            choice = (struct transform_choice){.kind = TRANSFORM_CHOICE_READ,
                                               .read = {guard.value.first, expr_clone(guard.value.second)}};
        }
        PUSH(&self->choices, ((struct transform_choice_bool_pair){choice, choice_arm}));
    }
    struct u32_set loop_tags = {};
    EACH (loop, self->loops)
        u32_set_add(&loop_tags, loop->tag);
    PUSH(&self->regions, ((struct u32_u32_set_pair){tag, loop_tags}));
    if (!unreachable)
        transform_walk_nodes(self, nodes);
    POP(&self->regions);
    if (exclusive)
        POP(&self->choices);
    for (uint32_t i = 0; i < self->loops.count && i < saved.count; i++)
        self->loops.at[i].eligible = saved.at[i];
}

// transform.rs:347-349
bool transform_walk_multiple(const struct transform_walk *self, uint32_t tag) {
    EACH (loop, self->loops) {
        if (loop->tag == tag && repetition_multiple(loop))
            return true;
    }
    return false;
}

// transform.rs:351-359
struct slice transform_walk_bind(struct transform_walk *self, struct slice name, uint32_t tag,
                                 struct u32_set dependencies) {
    struct slice symbol = format("{}@transform:{}", name, tag);
    PUSH(&self->locals, ((struct transform_local){name, symbol, dependencies}));
    return symbol;
}
