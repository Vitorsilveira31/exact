// contract/lower/src/grouped/count.rs
#include "../lower.h"

static const struct slice COUNT_HOSTS_1[] = {TEXT("web"), TEXT("android")};
const struct slice_list COUNT_HOSTS = {(void *)COUNT_HOSTS_1, 2, 0};

// count.rs:16-19
bool count_text(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT)
        return false;
    EACH (a, node->element.attrs) {
        if (slice_equal(a->name, ROW_LOOK) && a->value.kind == EXPR_STR
            && slice_is(a->value.str.text, "count"))
            return true;
    }
    return false;
}

// count.rs:22-36
bool count_is(const struct ast_node *node) {
    if (node->kind != AST_NODE_WHEN && node->kind != AST_NODE_MATCH && node->kind != AST_NODE_MATCH_ARMS)
        return count_text(node);
    bool any = false;
    struct ast_node_list_list arms = ast_node_child_lists(node);
    EACH (arm, arms) {
        const struct ast_node *first = nullptr;
        bool more = false;
        EACH (c, *arm) {
            if (inputs_hidden(c))
                continue;
            if (first)
                more = true;
            else
                first = c;
        }
        if (!first)
            continue;
        if (more || !count_is(first))
            return false;
        any = true;
    }
    return any;
}

// count.rs:39-45
struct ast_attr_x3 count_cut(struct syntax_span span) {
    return (struct ast_attr_x3){{
        grouped_s(TEXT("white-space"), TEXT("nowrap"), span),
        grouped_s(TEXT("overflow"), TEXT("hidden"), span),
        grouped_s(TEXT("text-overflow"), TEXT("ellipsis"), span),
    }};
}

// The chevron test that `actions::chevron(None)` gives.
static bool count_chevron(void *context, const struct ast_node *node) {
    return actions_chevron(context, node);
}

// Whether `span` is the call of a refusal already in `refused`.
static bool count_refused(struct lower_error_list refused, struct syntax_span span) {
    EACH (r, refused) {
        if (syntax_span_equal(r->span, span))
            return true;
    }
    return false;
}

// count.rs:50-79
// Each `Count` that `host` does not place, or that is not the last part of a link's row, at
// its call. An arm of `exactPage().platform` counts only on the hosts that show it. Without a
// host the place must be right on each of them.
struct lower_error_list count_refusals(const struct expanded *ex, const struct ast_file *file,
                                       struct slice_option host) {
    bool any = false;
    struct ast_node_ref_list nodes = ast_node_walk(ex->root.view);
    EACH (n, nodes) {
        if (count_text(*n)) {
            any = true;
            break;
        }
    }
    if (!any)
        return (struct lower_error_list){};
    const bool elsewhere = host.some && !slice_list_has(COUNT_HOSTS, host.value);
    struct slice_list one = {&host.value, 1, 1};
    struct slice_list hosts = PLATFORMS;
    if (host.some)
        hosts = one;
    struct lower_error_list out = {};
    EACH (h, hosts) {
        struct ast_node_list view = platform_arms_platform_view(file, &ex->root, *h, PLATFORMS);
        struct u32_bool_map found = {};
        count_walk(view, COUNT_AT_PAGE, file->styles, &found);
        EACH (e, found) {
            const bool placed = e->value;
            struct syntax_span span = ex->instances.at[e->key].call;
            if ((placed && !elsewhere) || count_refused(out, span))
                continue;
            struct slice message = placed ? TEXT("`Count` works on web and Android. For this host write the "
                                                 "number as a `text` in the `link`, "
                                                 "inside `if unread > 0:`, and `image "
                                                 "\"symbol:forward-chevron\" alt=\"\"` after it.")
                                          : TEXT("Put `Count` directly in a `link` that is a row of a `list` "
                                                 "with a grouped `listStyle`, after "
                                                 "the title. Only `image \"symbol:forward-chevron\"` can "
                                                 "follow it. Elsewhere write a `text`.");
            PUSH(&out, ((struct lower_error){TEXT("lower-count"), message, span}));
        }
    }
    return out;
}

// The swipe's row, kept for the walk.
static struct ast_node count_collect_row(void *context, const struct ast_node *row) {
    struct ast_node_list *content = context;
    PUSH(content, ast_node_clone(row));
    return ast_node_clone(row);
}

// count.rs:89-136
// Collects each count's instance, and whether its place is right.
void count_walk(struct ast_node_list nodes, enum count_at at, struct style_decl_list styles,
                struct u32_bool_map *found) {
    EACH (node, nodes) {
        if (node->kind != AST_NODE_ELEMENT) {
            struct ast_node_list_list lists = ast_node_child_lists(node);
            EACH (list, lists)
                count_walk(*list, at, styles, found);
            continue;
        }
        const struct slice tag = node->element.tag;
        if (count_text(node))
            u32_bool_map_entry(found, node->element.instance, nullptr);
        struct ast_attr_list rows = warnings_class_rows(node->element.attrs, styles);
        struct slice_option style = {};
        struct lower_error error = {};
        enum count_at inside = COUNT_AT_PAGE;
        if (slice_is(tag, "list") && grouped_style(tag, rows, &style, &error) && style.some)
            inside = COUNT_AT_SECTIONS;
        else if (slice_is(tag, "section") && at == COUNT_AT_SECTIONS)
            inside = COUNT_AT_ROWS;
        const bool row = at == COUNT_AT_ROWS && slice_is(tag, "link") && !cell_own_layout(rows).some;
        const struct ast_node *count = row ? count_placed(node->element.children) : nullptr;
        struct ast_node_list children = node->element.children;
        if (count) {
            const uint32_t at_count = (uint32_t)(count - children.at);
            struct ast_node_list just_count = {&children.at[at_count], 1, 1};
            struct ast_node_ref_list counts = ast_node_walk(just_count);
            EACH (n, counts) {
                if (count_text(*n))
                    u32_bool_map_put(found, (*n)->element.instance, true);
            }
            EACH (c, children) {
                if (c != count)
                    count_walk((struct ast_node_list){c, 1, 1}, inside, styles, found);
            }
        } else {
            count_walk(children, inside, styles, found);
        }
        if (at == COUNT_AT_ROWS) {
            // The link that a hand-written swipe holds is the row.
            struct ast_node_list content = {};
            (void)swipe_rows_written(node, count_collect_row, &content);
            count_walk(content, at, styles, found);
        }
    }
}

// count.rs:139-148
// The count after the title in a link's row, where only a chevron follows it.
const struct ast_node *count_placed(struct ast_node_list children) {
    const struct ast_node *last = nullptr;
    const struct ast_node *before = nullptr;
    uint32_t shown = 0;
    EACH (c, children) {
        if (inputs_hidden(c))
            continue;
        before = last;
        last = c;
        shown++;
    }
    if (shown >= 3 && count_is(before) && actions_ends_in(last, count_chevron, nullptr))
        return before;
    if (shown >= 2 && count_is(last))
        return last;
    return nullptr;
}
