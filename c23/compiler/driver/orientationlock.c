// contract/cli/src/orientationlock.rs
#include "driver.h"

static void orientationlock_walk(struct ast_node_list nodes, bool boxed,
                                 struct expr_ref_syntax_span_bool_triple_list *out);
static struct compile_error orientationlock_refusal(struct slice id, struct slice message,
                                                    struct syntax_span span);

// orientationlock.rs:15-45
struct expr_ref_syntax_span_bool_triple_list orientationlock_locks(const struct ast_file *file) {
    struct expr_ref_syntax_span_bool_triple_list out = {};
    EACH (c, file->components)
        orientationlock_walk(c->view, false, &out);
    return out;
}

// orientationlock.rs:16-39
static void orientationlock_walk(struct ast_node_list nodes, bool boxed,
                                 struct expr_ref_syntax_span_bool_triple_list *out) {
    EACH (n, nodes) {
        if (n->kind == AST_NODE_ELEMENT) {
            bool inside = boxed || slice_is(n->element.tag, "dialog");
            EACH (a, n->element.attrs) {
                if (slice_is(a->name, "popover")) {
                    inside = true;
                    break;
                }
            }
            EACH (a, n->element.attrs)
                if (slice_is(a->name, "orientationlock"))
                    PUSH(out, {&a->value, a->span, inside});
            orientationlock_walk(n->element.children, inside, out);
        } else {
            struct ast_node_list_list lists = ast_node_child_lists(n);
            EACH (child, lists)
                orientationlock_walk(*child, boxed, out);
        }
    }
}

// orientationlock.rs:50-53
struct u8_slice_pair_option orientationlock_bound(const struct manifest *manifest) {
    const struct json *word = json_get(&manifest->json, TEXT("orientation"));
    struct slice text;
    if (!word || !json_is_text(word, &text))
        return (struct u8_slice_pair_option){};
    struct u8_option set = orientation_types(text);
    if (!set.some)
        return (struct u8_slice_pair_option){};
    return (struct u8_slice_pair_option){true, {set.value, text}};
}

static struct compile_error orientationlock_refusal(struct slice id, struct slice message,
                                                    struct syntax_span span) {
    return (struct compile_error){.pass = TEXT("bake"), .id = id, .message = message, .span = span};
}

// orientationlock.rs:57-97
bool orientationlock_check_manifest(const struct ast_file *file, const struct manifest *manifest,
                                    struct compile_error_list *error) {
    struct expr_ref_syntax_span_bool_triple_list found = orientationlock_locks(file);
    if (!found.count)
        return true;
    struct u8_slice_pair_option bound = orientationlock_bound(manifest);
    struct compile_error_list errors = {};
    EACH (f, found) {
        if (f->third) {
            struct compile_error e =
                orientationlock_refusal(TEXT("orientationlock-in-top-layer"),
                                        TEXT("`orientationlock` inside a `dialog` or popover holds nothing "
                                             "on any host: whether the box is open "
                                             "is the host's state, not the tree's. A dialog over a locked "
                                             "screen leaves its lock as it is; put "
                                             "the lock on the screen's content"),
                                        f->second);
            PUSH(&errors, e);
            continue;
        }
        if (f->first->kind != EXPR_STR || !bound.some)
            continue;
        struct slice word = f->first->str.text;
        struct slice said = bound.value.second;
        uint8_t allowed = bound.value.first;
        struct u8_option set = orientation_types(word);
        if (set.some && set.value != ORIENTATION_ALL && (set.value & allowed) == 0) {
            struct compile_error e =
                orientationlock_refusal(TEXT("orientationlock-outside-manifest"),
                                        format("`orientationlock=\"{}\"` shares no orientation with the "
                                               "manifest's `\"orientation\": \"{}\"`, "
                                               "and a lock narrows the manifest, never widens it (iOS "
                                               "refuses a screen outside the app's "
                                               "Info.plist). Widen the manifest's `orientation` (to "
                                               "`\"any\"`) and lock the screens that need "
                                               "{} with `orientationlock=\"{}\"`",
                                               word, said, said, said),
                                        f->second);
            PUSH(&errors, e);
        }
    }
    if (!errors.count)
        return true;
    *error = errors;
    return false;
}
