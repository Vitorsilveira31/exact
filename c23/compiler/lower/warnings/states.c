// contract/lower/src/warnings/states.rs
#include "../lower.h"

static const struct slice STATES_READS_1[] = {TEXT("disabled")};
static const struct slice STATES_READS_2[] = {TEXT("checked"), TEXT("aria-checked"), TEXT("aria-selected"),
                                              TEXT("aria-pressed")};
static const struct slice STATES_READS_3[] = {TEXT("press")};
static const struct slice_slice_list_pair STATES_READS_4[] = {
    {TEXT("disabled"), {(void *)STATES_READS_1, 1, 0}},
    {TEXT("checked"), {(void *)STATES_READS_2, 4, 0}},
    {TEXT("active"), {(void *)STATES_READS_3, 1, 0}},
};
const struct slice_slice_list_pair_list STATES_READS = {(void *)STATES_READS_4, 3, 0};

static bool states_nameable(struct slice id);

// states.rs:29-32
bool states_says(struct ast_attr_list attrs, struct slice name, struct slice value) {
    EACH (a, attrs)
        if (slice_equal(a->name, name) && a->value.kind == EXPR_STR && slice_equal(a->value.str.text, value))
            return true;
    return false;
}

// states.rs:36-50
struct slice_u32_u32_triple_option states_around(struct slice_u32_u32_triple_option outer, struct slice tag,
                                                 struct ast_attr_list attrs, struct u32_u32_pair arg3) {
    struct tag_option t = tags_tag(tag);
    if (!t.some
        || (t.value.node_type != GENERATED_NODE_TYPE_VIEW
            && t.value.node_type != GENERATED_NODE_TYPE_PRESSABLE))
        return (struct slice_u32_u32_triple_option){};
    if (!warnings_has(attrs, TEXT("press")))
        return outer;
    if (slice_is(tag, "button") && !states_says(attrs, TEXT("appearance"), TEXT("none")))
        return (struct slice_u32_u32_triple_option){};
    return (struct slice_u32_u32_triple_option){true, {tag, arg3.first, arg3.second}};
}

// states.rs:53-59
// Whether `#id:` can be written in a state part.
static bool states_nameable(struct slice id) {
    if (!id.length || !(is_ascii_letter(id.at[0]) || id.at[0] == '_'))
        return false;
    for (uint32_t i = 0; i < id.length; i++)
        if (!(is_ascii_alphanumeric(id.at[i]) || id.at[i] == '_' || id.at[i] == '-'))
            return false;
    return !names_is_reserved(id);
}

// states.rs:64-87
struct slice_option states_remedy(struct slice_u32_u32_triple_option pressed, struct slice tag,
                                  struct ast_attr_list attrs, uint32_t instance) {
    if (!pressed.some || pressed.value.third != instance)
        return (struct slice_option){};
    struct tag_option t = tags_tag(tag);
    if (!t.some)
        return (struct slice_option){};
    enum generated_node_type kind = t.value.node_type;
    bool named = kind == GENERATED_NODE_TYPE_VIEW || kind == GENERATED_NODE_TYPE_TEXT
                 || kind == GENERATED_NODE_TYPE_IMAGE || kind == GENERATED_NODE_TYPE_SVG;
    if (!named)
        return (struct slice_option){};
    EACH (a, attrs) {
        struct slice_slice_pair_option s = state_of(a->name);
        bool literal =
            a->value.kind == EXPR_STR || a->value.kind == EXPR_NUMBER || a->value.kind == EXPR_BOOL;
        if (s.some && slice_is(s.value.first, "active") && !(literal && !state_child_of(a->name).some))
            return (struct slice_option){};
    }
    const struct ast_attr *id = nullptr;
    EACH (a, attrs)
        if (slice_is(a->name, "id")) {
            id = a;
            break;
        }
    struct slice owner = pressed.value.first;
    uint32_t line = pressed.value.second;
    struct slice place;
    if (id && id->value.kind == EXPR_STR && states_nameable(id->value.str.text))
        place = format("put them under `#{}:` in its `:active:` block", id->value.str.text);
    else if (id)
        return (struct slice_option){};
    else
        place = format(
            "name this element, as `{}#name`, and put them under `#name:` in the other's `:active:` block",
            tag);
    return (struct slice_option){
        true, format(". To show them while the `{}` on line {} is pressed, {}", owner, line, place)};
}

// states.rs:90-160
struct states_item {
    const struct ast_node *node;
    bool grouped;
    struct slice_u32_u32_triple_option pressed;
};
LIST(states_item_list, struct states_item);

void states_dead(const struct types_checked *checked, struct lower_error_list *out) {
    const struct ast_component *root = &checked->expanded.root;
    struct states_item_list stack = {};
    EACH (node, root->view)
        PUSH(&stack, {node, false, {}});
    struct states_item *popped;
    while ((popped = POP(&stack))) {
        struct states_item item = *popped;
        const struct ast_node *node = item.node;
        bool grouped = item.grouped;
        struct slice_u32_u32_triple_option pressed = item.pressed;
        if (node->kind == AST_NODE_ELEMENT) {
            struct slice tag = node->element.tag;
            struct ast_attr_list attrs = node->element.attrs;
            EACH (r, STATES_READS) {
                struct slice state = r->first;
                struct slice_list reads = r->second;
                if (grouped && slice_is(state, "disabled") && fieldset_control(tag))
                    continue;
                // A pointer can change its cursor even when the node has no press action.
                const struct ast_attr *part = nullptr;
                EACH (a, attrs) {
                    struct slice_slice_pair_option s = state_of(a->name);
                    if (s.some && slice_equal(s.value.first, state)
                        && (!slice_is(state, "active") || !slice_is(s.value.second, "cursor"))) {
                        part = a;
                        break;
                    }
                }
                // A pressable link (`link`, `button`) with an `href` (bound, or a literal URL)
                // is pressed as CSS's `:active` holds on it; a `text` link is never pressed.
                bool link = false;
                if (slice_is(state, "active") && slice_in(tag, "link", "button")) {
                    EACH (a, attrs)
                        if (slice_is(a->name, "href")
                            && !(a->value.kind == EXPR_STR && !a->value.str.text.length)) {
                            link = true;
                            break;
                        }
                }
                if (part && slice_is(state, "disabled") && slice_is(tag, "button")
                    && states_pending(checked, attrs))
                    continue;
                bool reads_here = false;
                EACH (a, attrs)
                    if (slice_list_has(reads, a->name)) {
                        reads_here = true;
                        break;
                    }
                if (part && !link && !reads_here) {
                    struct slice_option remedy = {};
                    if (slice_is(state, "active"))
                        remedy = states_remedy(pressed, tag, attrs, node->element.instance);
                    struct slice_list quoted = {};
                    EACH (rd, reads)
                        PUSH(&quoted, format("`{}`", *rd));
                    PUSH(out, {.id = TEXT("lower-state-dead"),
                               .message = format(
                                   "`:{}` never holds here: the node writes no {}, so its rows never show{}",
                                   state, slice_join(quoted, TEXT(" or ")),
                                   remedy.some ? remedy.value : (struct slice){}),
                               .span = part->span});
                }
            }
            bool group = slice_is(tag, "fieldset") && warnings_has(attrs, TEXT("disabled"));
            pressed = states_around(pressed, tag, attrs,
                                    (struct u32_u32_pair){node->element.span.line, node->element.instance});
            struct ast_node_ref_bool_pair_list inner = fieldset_grouped(node->element.children, group);
            EACH (n, inner)
                PUSH(&stack, {n->first, grouped || n->second, pressed});
        } else {
            // A `for` makes many of a child, so an element outside it cannot name one.
            if (node->kind == AST_NODE_EACH)
                pressed = (struct slice_u32_u32_triple_option){};
            struct ast_node_list_list lists = ast_node_child_lists(node);
            EACH (list, lists)
                EACH (n, *list)
                    PUSH(&stack, {n, grouped, pressed});
        }
    }
}

// states.rs:162-181
bool states_pending(const struct types_checked *checked, struct ast_attr_list attrs) {
    const struct ast_attr *press = nullptr;
    EACH_BACK (a, attrs)
        if (slice_is(a->name, "press")) {
            press = a;
            break;
        }
    if (!press)
        return false;
    struct slice_expr_list_pair_option split = components_frames_split_action_arg(&press->value);
    if (!split.some)
        return false;
    struct slice name = split.value.first;
    const struct ast_action_list actions = checked->expanded.root.actions;
    const struct types_ty_list_list params = checked->types.components.at[0].actions;
    for (uint32_t i = 0; i < actions.count && i < params.count; i++) {
        const struct ast_action *action = &actions.at[i];
        const struct stmt *last = LAST(action->body);
        if (slice_equal(action->name, name) && types_ty_list_action(params.at[i]) && last
            && last->kind == STMT_SEND)
            return true;
    }
    return false;
}
