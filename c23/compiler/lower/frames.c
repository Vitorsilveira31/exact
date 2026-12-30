// contract/lower/src/frames.rs
#include "lower.h"

static const struct slice FRAME_ONLY_1[] = {
    TEXT("partition"),
    TEXT("messageOrigins"),
    TEXT("zoom"),
    TEXT("currententrychange"),
    TEXT("navigatesuccess"),
    TEXT("navigateerror"),
    TEXT("newwindow"),
    TEXT("download"),
    TEXT("capture"),
    TEXT("userpromptopened"),
    TEXT("apple.allowsBackForwardNavigationGestures"),
    TEXT("apple.allowsMagnification"),
    TEXT("apple.inactiveSchedulingPolicy"),
};
static const struct slice_list FRAME_ONLY = {(void *)FRAME_ONLY_1, 13, 0};
static const struct slice SCHEDULING_1[] = {TEXT("suspend"), TEXT("throttle"), TEXT("none")};
static const struct slice_list SCHEDULING = {(void *)SCHEDULING_1, 3, 0};

static bool frames_web_page(struct slice src);
static struct slice_bool_map_option frames_frame_ids(struct ast_node_list view);
static bool frames_is_frame_command(struct slice name, struct expr_list args);

// The first attribute named `name`, or null.
static const struct ast_attr *frames_find_attr(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs) {
        if (slice_equal(a->name, name))
            return a;
    }
    return nullptr;
}

// The value of the last attribute named `name`, or null.
static const struct expr *frames_last_attr_value(struct ast_attr_list attrs, struct slice name) {
    EACH_BACK (a, attrs) {
        if (slice_equal(a->name, name))
            return &a->value;
    }
    return nullptr;
}

// Whether `url` names a host under `scheme`, which is a prefix followed by at least one character.
static bool frames_has_host(struct slice url, struct slice scheme) {
    return slice_starts(url, scheme) && url.length > scheme.length;
}

// frames.rs:33-40
// Whether `src` is a source a partitioned frame shows: an http(s) URL or `about:blank`.
static bool frames_web_page(struct slice src) {
    struct slice lower = slice_ascii_lower(src);
    return slice_is(lower, "about:blank") || slice_starts(lower, TEXT("//"))
           || frames_has_host(lower, TEXT("http://")) || frames_has_host(lower, TEXT("https://"));
}

// frames.rs:42-100
bool frames_check(struct slice tag, struct expr_list positional, struct ast_attr_list attrs,
                  struct lower_error *error) {
    if (!slice_is(tag, "iframe")) {
        EACH (a, attrs) {
            if (slice_list_has(FRAME_ONLY, a->name))
                return error_err(TEXT("lower-attr-tag"),
                                 format("`{}` belongs to `iframe`, not `{}`", a->name, tag), a->span, error);
        }
        return true;
    }
    const struct ast_attr *policy = frames_find_attr(attrs, TEXT("apple.inactiveSchedulingPolicy"));
    if (policy && policy->value.kind == EXPR_STR && !slice_list_has(SCHEDULING, policy->value.str.text))
        return error_err(
            TEXT("lower-attr-value"),
            format("`apple.inactiveSchedulingPolicy` is `WKPreferences.InactiveSchedulingPolicy`'s: "
                   "\"suspend\", \"throttle\" or \"none\", not {:?}",
                   policy->value.str.text),
            policy->span, error);
    if (!frames_find_attr(attrs, TEXT("partition")))
        return true;
    const struct ast_attr *sandbox = frames_find_attr(attrs, TEXT("sandbox"));
    if (sandbox)
        return error_err(
            TEXT("lower-iframe-partition-sandbox"),
            TEXT("an `iframe` with a `partition` takes no `sandbox`: its guest is a top-level page, "
                 "which WebKit cannot sandbox; drop one of the two"),
            sandbox->span, error);
    bool origins = frames_find_attr(attrs, TEXT("messageOrigins")) != nullptr;
    const struct ast_attr *message = origins ? nullptr : frames_find_attr(attrs, TEXT("message"));
    if (message)
        return error_err(
            TEXT("lower-iframe-partition-message"),
            TEXT("an `iframe` with a `partition` hears only the origins that the app trusts: name them, "
                 "as in `messageOrigins=\"https://pay.example.com\"`, or remove `message`"),
            message->span, error);
    const struct expr *src = nullptr;
    const struct ast_attr *src_attr = frames_find_attr(attrs, TEXT("src"));
    if (src_attr)
        src = &src_attr->value;
    else if (positional.count)
        src = positional.at;
    if (src && src->kind == EXPR_STR && !frames_web_page(src->str.text))
        return error_err(
            TEXT("lower-iframe-partition-src"),
            format("an `iframe` with a `partition` shows web pages: {:?} is not an http, https or "
                   "about:blank URL (a bundled or `app:/` page is the app's own; frame it without "
                   "`partition`)",
                   src->str.text),
            src->str.span, error);
    return true;
}

// frames.rs:105-143
// The view's iframes, by literal id: whether each is partitioned. `None` when one's id is
// computed, or a node is not expanded: then any id may name a frame, and the host refuses a
// missing one into its log.
static struct slice_bool_map_option frames_frame_ids(struct ast_node_list view) {
    LIST(frames_node_stack, const struct ast_node *);
    struct frames_node_stack stack = {};
    struct slice_bool_map ids = {};
    EACH (node, view)
        PUSH(&stack, node);
    while (stack.count) {
        const struct ast_node *node = *POP(&stack);
        if (node->kind == AST_NODE_USE || node->kind == AST_NODE_CHILDREN)
            return (struct slice_bool_map_option){};
        if (node->kind != AST_NODE_ELEMENT) {
            struct ast_node_list_list lists = ast_node_child_lists(node);
            EACH (group, lists) {
                EACH (child, *group)
                    PUSH(&stack, child);
            }
            continue;
        }
        if (slice_is(node->element.tag, "iframe")) {
            bool partitioned = frames_find_attr(node->element.attrs, TEXT("partition")) != nullptr;
            const struct expr *id = frames_last_attr_value(node->element.attrs, TEXT("id"));
            if (id) {
                if (id->kind != EXPR_STR)
                    return (struct slice_bool_map_option){};
                slice_bool_map_put(&ids, id->str.text, partitioned);
            }
        }
        EACH (child, node->element.children)
            PUSH(&stack, child);
    }
    return (struct slice_bool_map_option){true, ids};
}

// frames.rs:147-157
// The frame commands (@ref LLP 1020.002 D3), whose first argument is an iframe's `id`; `reload`
// only with one (bare, it is the app's reload).
static bool frames_is_frame_command(struct slice name, struct expr_list args) {
    return slice_in(name, "navigate", "traverseHistory", "stopLoading", "captureScreenshot", "openDevTools",
                    "openFind")
           || (slice_is(name, "reload") && args.count > 0);
}

// frames.rs:162-170
bool frames_app_file(struct slice path) {
    struct slice rest, root, tail;
    if (!slice_strip_prefix(path, TEXT("app:/"), &rest) || !slice_split_once(rest, TEXT("/"), &root, &tail))
        return false;
    if (!slice_in(root, "data", "cache", "tmp"))
        return false;
    EACH (part, slice_split(tail, TEXT("/"))) {
        if (!part->length || slice_is(*part, ".") || slice_is(*part, ".."))
            return false;
    }
    return true;
}

// frames.rs:174-215
bool frames_check_command(struct ast_node_list view, struct slice name, struct expr_list args,
                          struct lower_error *error) {
    const struct expr *second = args.count > 1 ? &args.at[1] : nullptr;
    if (slice_is(name, "captureScreenshot") && second && second->kind == EXPR_STR
        && !frames_app_file(second->str.text))
        return error_err(
            TEXT("lower-frame-capture-path"),
            format("`captureScreenshot` writes the app's own files: an `app:/data/…`, `app:/cache/…` "
                   "or `app:/tmp/…` path, not {:?}",
                   second->str.text),
            second->str.span, error);
    const struct expr *target;
    if (slice_is(name, "postMessage"))
        target = second;
    else if (frames_is_frame_command(name, args))
        target = args.count ? args.at : nullptr;
    else
        return true;
    if (!target || target->kind != EXPR_STR)
        return true;
    struct slice_bool_map_option ids = frames_frame_ids(view);
    if (!ids.some)
        return true;
    const bool *partitioned = slice_bool_map_get(ids.value, target->str.text);
    if (slice_is(name, "postMessage")) {
        if (partitioned && *partitioned)
            return error_err(
                TEXT("lower-iframe-partition-message"),
                format("`postMessage` to \"{}\": that `iframe` has a `partition`, and a partitioned "
                       "guest has no message bridge",
                       target->str.text),
                target->str.span, error);
        return true;
    }
    if (!partitioned)
        return error_err(TEXT("lower-frame-command"),
                         format("`{}(\"{}\", …)` names no iframe: nothing in the view is an `iframe` with "
                                "`id=\"{}\"`",
                                name, target->str.text, target->str.text),
                         target->str.span, error);
    return true;
}
