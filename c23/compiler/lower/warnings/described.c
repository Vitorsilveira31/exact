// contract/lower/src/warnings/described.rs
#include "../lower.h"

#define IMAGE TEXT("lower-image-unnamed")

LIST(described_place_list, struct u32_slice_call_pair_shared_pair);

struct slice_option described_image(struct slice tag, struct ast_attr_list attrs, const struct call *at);
bool described_dialog(struct slice tag, struct ast_attr_list attrs);
struct expr_option described_constant(struct ast_attr_list attrs, struct slice_list names);
struct bool_option described_hidden(struct ast_attr_list attrs);

// Whether the last written value of any of `names` is there and not blank.
static bool described_given_any(const struct call *at, struct ast_attr_list attrs, struct slice_list names) {
    EACH (name, names)
        if (call_given(at, attrs, *name))
            return true;
    return false;
}

// Whether any of `names` is written.
static bool described_has_any(struct ast_attr_list attrs, struct slice_list names) {
    EACH (name, names)
        if (warnings_has(attrs, *name))
            return true;
    return false;
}

// The widget check of `Names::cover`: a value of a computed role is a widget when it names one.
static bool described_widget(void *context, struct slice_option text, struct syntax_span span) {
    (void)context;
    (void)span;
    struct slice_option role = text.some ? roles_applied(text.value) : (struct slice_option){};
    return role.some && slice_list_has(WIDGETS, role.value);
}

// described.rs:21-27
// What a finding with this id is about: an `image` or a `dialog` that nothing describes.
// The last sentence of its message says what to write.
struct slice_option described_undescribed(struct slice id) {
    if (slice_equal(id, IMAGE))
        return (struct slice_option){true, TEXT("image")};
    if (slice_equal(id, DIALOG))
        return (struct slice_option){true, TEXT("dialog")};
    return (struct slice_option){};
}

// described.rs:31-33
// Whether these findings refuse a program for `target`, or only warn. This is the one place that
// decides. A program compiled for no target is not refused.
bool described_refuses(struct slice_option target) {
    return target.some && slice_is(target.value, "web");
}

// described.rs:52-55
void described_described_call(struct described_described *self, struct slice_call_pair *body,
                              struct syntax_span span, struct u32_slice_call_pair_shared_pair place) {
    struct syntax_span_u32_slice_call_pair_shared_pair_pair_set *calls =
        slice_call_pair_shared_syntax_span_u32_slice_call_pair_shared_pair_pair_set_map_entry(&self->calls,
                                                                                              body, NULL);
    syntax_span_u32_slice_call_pair_shared_pair_pair_set_add(
        calls, (struct syntax_span_u32_slice_call_pair_shared_pair_pair){span, place});
}

// described.rs:57-77
void described_described_element(struct described_described *self,
                                 struct slice_ast_attr_list_syntax_span_triple arg1, const struct call *at,
                                 struct u32_slice_call_pair_shared_pair place) {
    struct slice id, message;
    struct slice_option image_message = described_image(arg1.first, arg1.second, at);
    if (image_message.some) {
        id = IMAGE;
        message = image_message.value;
    } else if (described_dialog(arg1.first, arg1.second)
               && !described_given_any(
                   at, arg1.second,
                   LIST_OF(struct slice_list, TEXT("aria-label"), TEXT("aria-labelledby"), TEXT("title")))) {
        id = DIALOG;
        message =
            TEXT("This dialog has no accessible name. A heading alone does not name the dialog. "
                 "Give the heading id=\"dialog-title\" and the dialog aria-labelledby=\"dialog-title\", "
                 "or set aria-label on the dialog");
    } else {
        return;
    }
    struct lower_error error = {id, message, arg1.third};
    bool fresh = false;
    struct lower_error_u32_slice_call_pair_shared_pair_set_pair *found =
        syntax_span_lower_error_u32_slice_call_pair_shared_pair_set_pair_map_entry(&self->found, arg1.third,
                                                                                   &fresh);
    if (fresh)
        found->first = error;
    u32_slice_call_pair_shared_pair_set_add(&found->second, place);
}

// described.rs:79-102
struct lower_error_syntax_span_list_pair_list described_described_findings(struct described_described self,
                                                                           struct instance_list instances) {
    struct lower_error_syntax_span_list_pair_list out = {};
    EACH (found, self.found) {
        struct syntax_span_set spans = {};
        struct u32_slice_call_pair_shared_pair_set seen =
            u32_slice_call_pair_shared_pair_set_clone(found->value.second);
        struct described_place_list pending = {};
        EACH (place, found->value.second)
            PUSH(&pending, *place);
        while (pending.count) {
            struct u32_slice_call_pair_shared_pair top = *POP(&pending);
            const struct instance *above = top.first < instances.count ? &instances.at[top.first] : NULL;
            while (above && above->parent.some) {
                syntax_span_set_add(&spans, above->call);
                above = above->parent.value < instances.count ? &instances.at[above->parent.value] : NULL;
            }
            struct syntax_span_u32_slice_call_pair_shared_pair_pair_set *entries =
                top.second
                    ? slice_call_pair_shared_syntax_span_u32_slice_call_pair_shared_pair_pair_set_map_get(
                          self.calls, top.second)
                    : NULL;
            if (entries) {
                EACH (entry, *entries) {
                    syntax_span_set_add(&spans, entry->first);
                    if (u32_slice_call_pair_shared_pair_set_add(&seen, entry->second))
                        PUSH(&pending, entry->second);
                }
            }
        }
        struct syntax_span_list span_list = {};
        EACH (span, spans)
            PUSH(&span_list, *span);
        PUSH(&out, ((struct lower_error_syntax_span_list_pair){found->value.first, span_list}));
    }
    return out;
}

// described.rs:106-113
// The value of an attribute that lowering reads as a constant.
struct expr_option described_constant(struct ast_attr_list attrs, struct slice_list names) {
    const struct ast_attr *attr = NULL;
    EACH_BACK (a, attrs)
        if (slice_list_has(names, a->name)) {
            attr = a;
            break;
        }
    if (!attr)
        return (struct expr_option){};
    const struct expr *value = &attr->value;
    while (value->kind == EXPR_TYPED)
        value = value->typed.value;
    return (struct expr_option){true, expr_clone(value)};
}

// described.rs:115-121
struct bool_option described_hidden(struct ast_attr_list attrs) {
    struct expr_option value = described_constant(attrs, LIST_OF(struct slice_list, TEXT("aria-hidden")));
    if (!value.some)
        return (struct bool_option){};
    switch (value.value.kind) {
    case EXPR_BOOL:
        return (struct bool_option){true, value.value.bool_.value};
    case EXPR_STR:
        return (struct bool_option){true, slice_is(value.value.str.text, "true")};
    default:
        return (struct bool_option){};
    }
}

// described.rs:123-162
struct slice_option described_image(struct slice tag, struct ast_attr_list attrs, const struct call *at) {
    if (!slice_is(tag, "image"))
        return (struct slice_option){};
    struct expr_option label =
        described_constant(attrs, LIST_OF(struct slice_list, TEXT("alt"), TEXT("aria-label")));
    if (label.some) {
        if (label.value.kind != EXPR_STR)
            return (struct slice_option){};
        struct slice text = label.value.str.text;
        if (text.length) {
            if (slice_trim(text).length == 0)
                return (struct slice_option){true,
                                             TEXT("This image alternative contains only whitespace. "
                                                  "Describe the image or remove the whitespace to write "
                                                  "`alt=\"\"` for decoration")};
            return (struct slice_option){};
        }
        struct slice conflict;
        struct bool_option hidden = described_hidden(attrs);
        struct slice_option role = warnings_literal(attrs, TEXT("role"));
        if (warnings_has(attrs, TEXT("tabindex")))
            conflict = TEXT("tabindex");
        else if (role.some && slice_is(role.value, "img"))
            conflict = TEXT("role");
        else if (hidden.some && !hidden.value)
            conflict = TEXT("aria-hidden");
        else
            return (struct slice_option){};
        return (struct slice_option){
            true,
            format("An empty image alternative conflicts with `{}`. Remove `{}` for decoration or describe "
                   "the image with a nonempty `alt`",
                   conflict, conflict)};
    }
    // The web publisher hides an image from the control around it only when it has none of these.
    struct slice_list own = LIST_OF(struct slice_list, TEXT("role"), TEXT("tabindex"), TEXT("aria-hidden"),
                                    TEXT("aria-labelledby"), TEXT("title"));
    bool covered = at->hidden || (at->control && !described_has_any(attrs, own));
    struct bool_option hidden = described_hidden(attrs);
    if (covered || (hidden.some && hidden.value) || call_given(at, attrs, TEXT("aria-labelledby")))
        return (struct slice_option){};
    return (struct slice_option){
        true, TEXT("This image has no text alternative. Describe the image with `alt=\"…\"` "
                   "or mark it as decorative with `alt=\"\"`")};
}

// described.rs:164-167
bool described_dialog(struct slice tag, struct ast_attr_list attrs) {
    struct slice_option written = warnings_literal(attrs, TEXT("role"));
    struct slice_option role = written.some ? roles_applied(written.value) : (struct slice_option){};
    return slice_is(tag, "dialog")
           || (role.some && (slice_is(role.value, "dialog") || slice_is(role.value, "alertdialog")));
}

// described.rs:171-196
// What the contents of an element inherit from it, with `at` the call inside it.
void names_names_cover(struct names_names *self, const struct ast_node *node, struct call *at) {
    if (node->kind != AST_NODE_ELEMENT)
        return;
    struct slice tag = node->element.tag;
    struct ast_attr_list attrs = node->element.attrs;
    struct ast_node_list children = node->element.children;
    struct bool_option hidden = described_hidden(attrs);
    at->hidden = at->hidden || (hidden.some && hidden.value);
    bool control = false;
    struct slice_bool_pair classes = {};
    struct slice_option error = {};
    if (names_classify(tag, attrs, &classes, &error)) {
        control = true;
    } else if (!error.some && warnings_has(attrs, TEXT("role"))) {
        // A computed role covers the contents only when each of its values is a widget.
        struct ast_attr *role = NULL;
        EACH_BACK (a, attrs)
            if (slice_is(a->name, "role")) {
                role = a;
                break;
            }
        control = roles_literals_unit(&role->value, described_widget, NULL)
                  && (call_own(at, attrs) || !names_names_content(self, children, false, at).some);
    }
    at->control = at->control || control;
}
