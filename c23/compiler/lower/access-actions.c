// contract/lower/src/access_actions.rs
#include "lower.h"

const struct access_actions_names ACCESS_ACTIONS_ACTIONS = {.attr = TEXT("aria-actions"),
                                                            .targets = TEXT("button"),
                                                            .target = TEXT("`button` with `press`"),
                                                            .example = TEXT("play share"),
                                                            .one = false};
static const struct access_actions_names DETAILS = {.attr = TEXT("aria-details"),
                                                    .targets = TEXT("list"),
                                                    .target = TEXT("`dl`"),
                                                    .example = TEXT("history"),
                                                    .one = false};
static const struct access_actions_names SUGGESTIONS = {.attr = TEXT("list"),
                                                        .targets = TEXT("datalist"),
                                                        .target = TEXT("`datalist`"),
                                                        .example = TEXT("goals"),
                                                        .one = true};

LIST(access_actions_target_list, struct access_actions_target);
LIST(access_actions_owner_list, struct access_actions_owner);

struct access_actions_reference {
    uint32_t instance;
    struct slice value;
    struct syntax_span span;
};
LIST(access_actions_reference_list, struct access_actions_reference);

struct access_actions_pending {
    const struct ast_node *node;
    struct access_actions_branch_list path;
    bool inside;
};
LIST(access_actions_pending_list, struct access_actions_pending);

struct access_actions_key {
    uint32_t instance;
    struct slice id;
};
static int access_actions_key_order(const void *a, const void *b) {
    const struct access_actions_key *x = a, *y = b;
    if (x->instance != y->instance)
        return x->instance < y->instance ? -1 : 1;
    return slice_compare(x->id, y->id);
}
MAP(access_actions_targets, struct access_actions_key, struct access_actions_target_list,
    access_actions_key_order);

static bool branch_equal(const struct access_actions_branch *a, const struct access_actions_branch *b) {
    return syntax_span_equal(a->at, b->at) && a->arm == b->arm && a->repeats == b->repeats;
}

static bool branch_prefix(struct access_actions_branch_list path, struct access_actions_branch_list prefix) {
    if (prefix.count > path.count)
        return false;
    for (uint32_t i = 0; i < prefix.count; i++)
        if (!branch_equal(&path.at[i], &prefix.at[i]))
            return false;
    return true;
}

// Whether the element's target is reached from `path`: the conditions up to its last loop are shared.
static bool reachable(const struct access_actions_target *t, struct slice written,
                      struct access_actions_branch_list path) {
    uint32_t rows = 0;
    for (uint32_t i = t->path.count; i-- > 0;) {
        if (t->path.at[i].repeats) {
            rows = i + 1;
            break;
        }
    }
    struct access_actions_branch_list prefix = {t->path.at, rows, rows};
    return t->of.some && slice_equal(t->of.value, written) && branch_prefix(path, prefix);
}

static struct slice_option target_of(struct slice tag, bool presses) {
    if (slice_is(tag, "dl"))
        return (struct slice_option){true, DETAILS.attr};
    if (slice_is(tag, "datalist"))
        return (struct slice_option){true, SUGGESTIONS.attr};
    return presses ? (struct slice_option){true, ACCESS_ACTIONS_ACTIONS.attr} : (struct slice_option){};
}

static const struct ast_attr *find_attr(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

static const struct ast_attr *find_suggests(struct slice tag, struct ast_attr_list attrs) {
    EACH (a, attrs)
        if (access_actions_suggests(tag, a))
            return a;
    return nullptr;
}

static bool has_press(struct ast_attr_list attrs) {
    EACH (a, attrs)
        if (slice_is(a->name, "press"))
            return true;
    return false;
}

static bool unwritten_aria_label(struct ast_attr_list attrs) {
    EACH (a, attrs)
        if (slice_is(a->name, "aria-label") && !a->written)
            return true;
    return false;
}

static bool has_word(struct slice words, struct slice word) {
    EACH (w, slice_split_ascii_whitespace(words))
        if (slice_equal(*w, word))
            return true;
    return false;
}

static bool names_attr_node(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT)
        return false;
    EACH (a, node->element.attrs)
        if (slice_equal(a->name, ACCESS_ACTIONS_ACTIONS.attr) || slice_equal(a->name, DETAILS.attr)
            || access_actions_suggests(node->element.tag, a))
            return true;
    return false;
}

// The first use is the earliest span.
static void first_span(struct syntax_span_option *first, struct syntax_span span) {
    if (!first->some || syntax_span_compare(span, first->value) < 0)
        *first = (struct syntax_span_option){true, span};
}

// access_actions.rs:79-248
bool access_actions_check(struct ast_node_list view, struct hint_ids *ids, struct access_actions_uses *out,
                          struct lower_error *error) {
    *out = (struct access_actions_uses){};
    bool any_written = false;
    EACH (node, ast_node_walk(view)) {
        if (names_attr_node(*node)) {
            any_written = true;
            break;
        }
    }
    if (!any_written)
        return true;
    hint_ids_declare(ids, view);
    struct access_actions_targets targets = {};
    struct access_actions_reference_list references = {};
    struct access_actions_owner_list owners = {};
    struct access_actions_pending_list pending = {};
    EACH (node, view)
        PUSH(&pending, ((struct access_actions_pending){node, {}, false}));
    while (pending.count) {
        struct access_actions_pending item = *POP(&pending);
        const struct ast_node *node = item.node;
        bool spoken = item.inside;
        if (node->kind == AST_NODE_ELEMENT) {
            const struct slice tag = node->element.tag;
            const struct ast_attr_list attrs = node->element.attrs;
            const uint32_t instance = node->element.instance;
            struct tag_option kind = tags_tag(tag);
            bool text = kind.some && kind.value.node_type == GENERATED_NODE_TYPE_TEXT;
            struct slice_option id = menu_rows_literal(attrs, TEXT("id"));
            if (id.some) {
                bool presses = slice_is(tag, "button") && has_press(attrs);
                struct access_actions_target target = {item.path, target_of(tag, presses)};
                struct access_actions_key key = {instance, id.value};
                PUSH(access_actions_targets_entry(&targets, key, nullptr), target);
            }
            EACH (a, attrs)
                if (a->value.kind == EXPR_STR && menu_rows_names_ids(a->name))
                    PUSH(&references,
                         ((struct access_actions_reference){instance, a->value.str.text, a->span}));
            const struct access_actions_names *kinds[] = {&ACCESS_ACTIONS_ACTIONS, &DETAILS};
            for (size_t k = 0; k < 2; k++) {
                const struct access_actions_names *names = kinds[k];
                const struct ast_attr *attr = find_attr(attrs, names->attr);
                if (!attr)
                    continue;
                bool control =
                    !slice_in(tag, "input", "textarea", "select", "option") && names_kind(tag, attrs).some;
                // `a11y-merge` has given a group its label, and its texts are hidden.
                struct slice_option role = menu_rows_literal(attrs, TEXT("role"));
                bool merged = unwritten_aria_label(attrs) && role.some && slice_is(role.value, "group");
                if (item.inside || !(text || control || merged))
                    return error_err(
                        TEXT("lower-attr-tag"),
                        format(
                            "Put `{}` on a `text` that stands on its own, a `button`, a `link`, a box with "
                            "`role=\"group\" a11y-merge=true` or an element with a widget role such as "
                            "`role=\"spinbutton\"`. A screen reader does not stop on this element by itself.",
                            names->attr),
                        attr->span, error);
                PUSH(&owners, ((struct access_actions_owner){names, item.path, instance, attr}));
            }
            const struct ast_attr *sattr = find_suggests(tag, attrs);
            if (sattr) {
                struct slice_option control = controls_input_control(tag, attrs);
                const struct ast_attr *stepper = controls_stepper(attrs);
                struct slice_option stepped =
                    stepper ? (struct slice_option){true, TEXT("stepper")} : control;
                if (!controls_check_suggestions(tag, stepped, attrs, error))
                    return false;
                first_span(control.some ? &out->marks : &out->suggestions, sattr->span);
                PUSH(&owners, ((struct access_actions_owner){&SUGGESTIONS, item.path, instance, sattr}));
            }
            spoken |= text || slice_is(tag, "button") || slice_is(tag, "link");
        }
        bool branch = node->kind == AST_NODE_EACH || node->kind == AST_NODE_WHEN
                      || node->kind == AST_NODE_MATCH || node->kind == AST_NODE_MATCH_ARMS;
        bool repeats = node->kind == AST_NODE_EACH;
        struct syntax_span branch_at = ast_node_span(node);
        struct ast_node_list_list lists = ast_node_child_lists(node);
        for (uint32_t arm = 0; arm < lists.count; arm++) {
            struct access_actions_branch_list child = item.path;
            if (branch) {
                child = COPY(item.path);
                PUSH(&child, ((struct access_actions_branch){branch_at, arm, repeats}));
            }
            EACH (child_node, lists.at[arm])
                PUSH(&pending, ((struct access_actions_pending){child_node, child, spoken}));
        }
    }
    EACH (owner, owners) {
        const struct access_actions_names *names = owner->names;
        const struct slice written = names->attr;
        const struct slice kind = names->targets;
        const struct slice wanted = names->target;
        const struct slice example = names->example;
        struct slice words =
            owner->attr->value.kind == EXPR_STR ? owner->attr->value.str.text : (struct slice){};
        if (slice_trim(words).length == 0 || (names->one && slice_split_ascii_whitespace(words).count > 1)) {
            struct slice takes = names->one ? format("the literal id of one `{}`", kind)
                                            : format("one or more literal {} ids, separated by spaces", kind);
            return error_err(TEXT("lower-attr-value"),
                             format("`{}` takes {}, as in `{}=\"{}\"`.", written, takes, written, example),
                             owner->attr->span, error);
        }
        EACH (name, slice_split_ascii_whitespace(words)) {
            struct access_actions_key key = {owner->instance, *name};
            struct access_actions_target_list *list = access_actions_targets_get(targets, key);
            struct access_actions_target_list found = list ? *list : (struct access_actions_target_list){};
            bool all = found.count > 0;
            for (uint32_t i = 0; i < found.count && all; i++)
                all = reachable(&found.at[i], written, owner->path);
            if (!all)
                return error_err(
                    TEXT("lower-attr-value"),
                    format("`{}` names `{}`, and no {} has `id=\"{}\"` here. Put the {} in the same "
                           "component. A {} in a `for` has to share the row with this element.",
                           written, *name, wanted, *name, kind, kind),
                    owner->attr->span, error);
            bool together = false;
            for (uint32_t i = 0; i < found.count && !together; i++)
                for (uint32_t j = 0; j < i && !together; j++)
                    together = !access_actions_exclusive(found.at[i].path, found.at[j].path);
            if (together)
                return error_err(
                    TEXT("lower-attr-value"),
                    format("`{}` names `{}`, and two {}s can have that id at once. Give each its own id.",
                           written, *name, kind),
                    owner->attr->span, error);
            if (hint_ids_repeated(ids, *name)) {
                EACH (ref, references)
                    if (ref->instance == owner->instance && has_word(ref->value, *name))
                        hint_ids_qualify(ids, ref->span, *name, false);
            }
        }
        struct syntax_span_option *first = slice_is(written, "aria-actions")   ? &out->actions
                                           : slice_is(written, "aria-details") ? &out->details
                                                                               : nullptr;
        if (first)
            first_span(first, owner->attr->span);
    }
    return true;
}

// access_actions.rs:251-253
bool access_actions_suggests(struct slice tag, const struct ast_attr *a) {
    return slice_is(tag, "input") && slice_equal(a->name, SUGGESTIONS.attr);
}

// access_actions.rs:256-259
bool access_actions_exclusive(struct access_actions_branch_list a, struct access_actions_branch_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        if (!branch_equal(&a.at[i], &b.at[i]))
            return syntax_span_equal(a.at[i].at, b.at[i].at) && a.at[i].arm != b.at[i].arm;
    }
    return false;
}
