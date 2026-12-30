// contract/lower/src/warnings/names.rs
#include "../lower.h"

static const struct slice WIDGETS_1[] = {
    TEXT("button"),        TEXT("checkbox"),   TEXT("gridcell"),
    TEXT("link"),          TEXT("menuitem"),   TEXT("menuitemcheckbox"),
    TEXT("menuitemradio"), TEXT("option"),     TEXT("radio"),
    TEXT("row"),           TEXT("scrollbar"),  TEXT("searchbox"),
    TEXT("slider"),        TEXT("spinbutton"), TEXT("switch"),
    TEXT("tab"),           TEXT("textbox"),    TEXT("treeitem"),
};
const struct slice_list WIDGETS = {(void *)WIDGETS_1, 18, 0};
static const struct slice FROM_CONTENT_1[] = {
    TEXT("button"),           TEXT("checkbox"),      TEXT("gridcell"), TEXT("link"),  TEXT("menuitem"),
    TEXT("menuitemcheckbox"), TEXT("menuitemradio"), TEXT("option"),   TEXT("radio"), TEXT("row"),
    TEXT("switch"),           TEXT("tab"),           TEXT("treeitem"),
};
static const struct slice_list FROM_CONTENT = {(void *)FROM_CONTENT_1, 13, 0};

static bool names_hidden_mark(struct slice tag, struct ast_attr_list attrs);
static bool call_blank_in(const struct call *self, const struct expr *value,
                          struct slice_bool_pair_list *lets);

// The last attribute written with `name`, or null.
static const struct ast_attr *names_last_attr(struct ast_attr_list attrs, struct slice name) {
    EACH_BACK (attr, attrs) {
        if (slice_equal(attr->name, name))
            return attr;
    }
    return nullptr;
}

// The smaller of two results, where None is smaller than every `Some`.
static struct names_unnamed_option names_unnamed_min(struct names_unnamed_option a,
                                                     struct names_unnamed_option b) {
    if (!a.some || !b.some)
        return (struct names_unnamed_option){};
    return b.value < a.value ? b : a;
}

// names.rs:79-81
struct slice_bool_pair_option names_kind(struct slice tag, struct ast_attr_list attrs) {
    struct slice_bool_pair kind = {};
    struct slice_option error = {};
    if (!names_classify(tag, attrs, &kind, &error))
        return (struct slice_bool_pair_option){};
    return (struct slice_bool_pair_option){true, kind};
}

// names.rs:83-111
bool names_classify(struct slice tag, struct ast_attr_list attrs, struct slice_bool_pair *out,
                    struct slice_option *error) {
    if (slice_is(tag, "button")) {
        *out = (struct slice_bool_pair){TEXT("button"), true};
        return true;
    }
    if (slice_is(tag, "link")) {
        *out = (struct slice_bool_pair){TEXT("link"), true};
        return true;
    }
    if (slice_is(tag, "summary")) {
        *out = (struct slice_bool_pair){TEXT("disclosure"), true};
        return true;
    }
    if (slice_is(tag, "option")) {
        *out = (struct slice_bool_pair){TEXT("picker row"), true};
        return true;
    }
    if (slice_is(tag, "textarea")) {
        *out = (struct slice_bool_pair){TEXT("text field"), false};
        return true;
    }
    if (slice_is(tag, "select")) {
        *out = (struct slice_bool_pair){TEXT("picker"), false};
        return true;
    }
    if (slice_is(tag, "input")) {
        // A hidden input is no control: nothing shows it or reads it.
        struct slice_option type = warnings_literal(attrs, TEXT("type"));
        if (type.some && slice_equal_ignore_case(type.value, TEXT("hidden"))) {
            *error = (struct slice_option){};
            return false;
        }
        struct slice_option control = controls_input_control(tag, attrs);
        if (!control.some) {
            *out = (struct slice_bool_pair){TEXT("text field"), false};
        } else if (slice_is(control.value, "checkbox")) {
            *out = (struct slice_bool_pair){TEXT("checkbox or switch"), false};
        } else if (slice_is(control.value, "radio")) {
            *out = (struct slice_bool_pair){TEXT("radio button"), false};
        } else if (slice_is(control.value, "range") && controls_stepper(attrs)) {
            *out = (struct slice_bool_pair){TEXT("stepper"), false};
        } else if (slice_is(control.value, "range")) {
            *out = (struct slice_bool_pair){TEXT("slider"), false};
        } else if (slice_is(control.value, "file")) {
            *out = (struct slice_bool_pair){TEXT("file picker"), false};
        } else {
            *out = (struct slice_bool_pair){TEXT("date or time picker"), false};
        }
        return true;
    }
    return names_widget(attrs, out, error);
}

// The state of one scan of a `role` value, which a visitor below fills.
struct names_widget_scan {
    bool computed;
    bool pressed;
    struct slice_bool_pair_option kind;
    struct slice_option cleared;
};

// Judges one role a `role` value gives. A computed role on a pressed element can also clear the
// role in one state.
static bool names_widget_visit(void *context, struct slice_option text, struct syntax_span span,
                               struct slice_option *error) {
    (void)span;
    struct names_widget_scan *scan = context;
    struct slice role;
    bool by_content;
    if (!text.some) {
        role = TEXT("control");
        by_content = true;
    } else {
        struct slice_option applied = roles_applied(text.value);
        if (scan->computed
            && (slice_trim(text.value).length == 0 || (applied.some && slice_is(applied.value, "none")))) {
            scan->cleared = text;
            return true;
        }
        if (!applied.some || !slice_list_has(WIDGETS, applied.value)
            || (slice_is(applied.value, "row") && !scan->pressed)) {
            *error = (struct slice_option){true, text.value};
            return false;
        }
        role = applied.value;
        by_content = slice_list_has(FROM_CONTENT, role);
    }
    // One result that content cannot name asks for a written name.
    if (!scan->kind.some || (scan->kind.value.second && !by_content))
        scan->kind = (struct slice_bool_pair_option){true, {role, by_content}};
    return true;
}

// names.rs:115-150
// A row can be purely structural. A computed role on a pressed element
// can also clear the role in one state. Check every arm we can see.
bool names_widget(struct ast_attr_list attrs, struct slice_bool_pair *out, struct slice_option *error) {
    const struct ast_attr *role = names_last_attr(attrs, TEXT("role"));
    if (!role) {
        *error = (struct slice_option){};
        return false;
    }
    const struct expr *value = &role->value;
    bool pressed = warnings_has(attrs, TEXT("press"));
    bool computed = value->kind != EXPR_STR;
    if (computed && !pressed) {
        *error = (struct slice_option){};
        return false;
    }
    struct names_widget_scan scan = {computed, pressed, {}, {}};
    if (!roles_literals_slice_option(value, names_widget_visit, &scan, error))
        return false;
    if (!scan.kind.some) {
        *error = scan.cleared;
        return false;
    }
    *out = scan.kind.value;
    return true;
}

// names.rs:152-163
static bool names_hidden_mark(struct slice tag, struct ast_attr_list attrs) {
    if (slice_in(tag, "input", "svg") || svg_is_element(tag))
        return false;
    const struct ast_attr *hidden = names_last_attr(attrs, TEXT("aria-hidden"));
    return hidden
           && ((hidden->value.kind == EXPR_BOOL && hidden->value.bool_.value)
               || (hidden->value.kind == EXPR_STR && slice_is(hidden->value.str.text, "true")));
}

// names.rs:182-191
struct call call_below(const struct call *self, const struct ast_node *node, struct binds binds) {
    struct call call = call_clone(self);
    RETAIN(name, &call.blank, !binds_contains(binds, *name));
    if (node->kind == AST_NODE_LET && call_blank(self, &node->let.value))
        slice_set_add(&call.blank, node->let.name);
    call.labelled |= node->kind == AST_NODE_ELEMENT && slice_is(node->element.tag, "label");
    return call;
}

// names.rs:194-196
// Whether a value is the empty string, or only white space, as written.
bool call_blank(const struct call *self, const struct expr *value) {
    struct slice_bool_pair_list lets = {};
    return call_blank_in(self, value, &lets);
}

// names.rs:199-223
// The same inside `lets`, the names bound around the value and whether each is blank.
static bool call_blank_in(const struct call *self, const struct expr *value,
                          struct slice_bool_pair_list *lets) {
    if (value->kind == EXPR_STR)
        return slice_trim(value->str.text).length == 0;
    if (value->kind == EXPR_IDENT) {
        EACH_BACK (bound, *lets) {
            if (slice_equal(bound->first, value->ident.name))
                return bound->second;
        }
        return slice_set_has(self->blank, value->ident.name);
    }
    // The inliner gives an enum literal its type, and binds a derive that is read twice.
    if (value->kind == EXPR_TYPED)
        return call_blank_in(self, value->typed.value, lets);
    if (value->kind == EXPR_LET) {
        bool blank = call_blank_in(self, value->let.value, lets);
        PUSH(lets, {value->let.name, blank});
        blank = call_blank_in(self, value->let.body, lets);
        POP(lets);
        return blank;
    }
    if (value->kind == EXPR_TEMPLATE) {
        EACH (part, value->template.parts) {
            bool blank = part->kind == TEMPLATE_PART_TEXT ? slice_trim(part->text).length == 0
                                                          : call_blank_in(self, &part->expr, lets);
            if (!blank)
                return false;
        }
        return true;
    }
    return false;
}

// names.rs:226-228
// Whether the last written `name` is there and not blank.
bool call_given(const struct call *self, struct ast_attr_list attrs, struct slice name) {
    const struct ast_attr *attr = names_last_attr(attrs, name);
    return attr && !call_blank(self, &attr->value);
}

// names.rs:231-233
// Whether an element names itself.
bool call_own(const struct call *self, struct ast_attr_list attrs) {
    return call_given(self, attrs, TEXT("aria-labelledby")) || call_given(self, attrs, TEXT("aria-label"));
}

// names.rs:236-243
bool names_hidden(struct ast_attr_list attrs) {
    const struct ast_attr *hidden = names_last_attr(attrs, TEXT("aria-hidden"));
    if (!hidden)
        return false;
    if (hidden->value.kind == EXPR_BOOL)
        return hidden->value.bool_.value;
    if (hidden->value.kind == EXPR_STR)
        return !slice_is(hidden->value.str.text, "false");
    return true;
}

// names.rs:270-273
// The refusals of V11 over the expanded root and the calls left in it, once for each place an
// element is written, whichever use of it draws it so: a control with no name
// (`lower-control-unnamed`), one that shows only an image with no name
// (`lower-control-image-unnamed`), and `press` on an element that is no control
// (`lower-press-not-control`). Each names the edit. With them, the images and dialogs that
// nothing describes ([`super::described`]).
struct lower_error_list_lower_error_syntax_span_list_pair_list_pair names_refusals(
    const struct ast_file *file, const struct expanded *expanded) {
    struct names_names names = names_names_read(file, expanded);
    return (struct lower_error_list_lower_error_syntax_span_list_pair_list_pair){
        names.out, described_described_findings(names.described, expanded->instances)};
}

// names.rs:276-299
struct names_names names_names_read(const struct ast_file *file, const struct expanded *expanded) {
    struct names_names names = {.expanded = expanded};
    if (expanded->unexpanded.count) {
        names.drawing = ast_file_child_renderers(file);
        // The first component of a name is the one that a call means.
        EACH_BACK (c, file->components)
            slice_ast_component_ref_map_put(&names.components, c->name, c);
    }
    names_names_walk(&names, expanded->root.view, &(struct call){},
                     (struct u32_slice_call_pair_shared_pair){0, nullptr});
    return names;
}

// names.rs:301-369
void names_names_walk(struct names_names *self, struct ast_node_list nodes, const struct call *at,
                      struct u32_slice_call_pair_shared_pair place) {
    EACH (node, nodes) {
        struct u32_slice_call_pair_shared_pair inside = place;
        if (node->kind == AST_NODE_ELEMENT) {
            if (!place.second)
                inside.first = node->element.instance;
            // Nothing in a `datalist` shows by itself, and an `option` there can be only a value.
            if (slice_is(node->element.tag, "datalist"))
                continue;
            described_described_element(&self->described,
                                        (struct slice_ast_attr_list_syntax_span_triple){
                                            node->element.tag, node->element.attrs, node->element.span},
                                        at, inside);
            struct slice_slice_pair_option refused = {};
            struct slice_bool_pair control = {};
            struct slice_option error = {};
            if (names_classify(node->element.tag, node->element.attrs, &control, &error)) {
                if (!(at->labelled && controls_labelable(node->element.tag)))
                    refused = names_names_unnamed(self, control, node->element.positional,
                                                  node->element.attrs, node->element.children, at);
            } else if (!warnings_has(node->element.attrs, TEXT("press"))
                       || names_hidden_mark(node->element.tag, node->element.attrs)) {
                // Not refused.
            } else if (!error.some) {
                refused.some = true;
                refused.value.first = TEXT("lower-press-not-control");
                refused.value.second = format("`press` on a `{}`, which is no control: a screen reader is "
                                              "not told it can be pressed. Make it a `button` holding this "
                                              "content, with text inside it or an `aria-label` for its name",
                                              node->element.tag);
            } else {
                refused.some = true;
                refused.value.first = TEXT("lower-press-not-control");
                refused.value.second = format("`press` on a `{}` can have `role=\"{}\"`, which is no widget. "
                                              "Give it a widget role such as `option`, or use a `button`",
                                              node->element.tag, error.value);
            }
            if (refused.some && syntax_span_set_add(&self->seen, node->element.span))
                PUSH(&self->out, {refused.value.first, refused.value.second, node->element.span});
        }
        struct ast_component_ref_call_ast_node_list_triple_option called = names_names_call(self, node, at);
        if (called.some) {
            const struct ast_component *c = called.value.first;
            struct slice_call_pair *body = BOX(((struct slice_call_pair){c->name, called.value.second}));
            described_described_call(&self->described, body, ast_node_span(node), place);
            if (slice_call_pair_shared_set_add(&self->walked, body))
                names_names_walk(self, c->view, &body->second,
                                 (struct u32_slice_call_pair_shared_pair){0, body});
            if (slice_set_has(self->drawing, c->name)) {
                struct bool_bool_pair *covering =
                    slice_bool_bool_pair_map_entry(&self->covering, c->name, nullptr);
                bool hidden = covering->first;
                bool control = covering->second;
                struct call inner = call_clone(at);
                inner.hidden |= hidden;
                inner.control |= control;
                names_names_walk(self, called.value.third, &inner, place);
            }
            continue;
        }
        if (node->kind == AST_NODE_CHILDREN && place.second) {
            struct bool_bool_pair *covering =
                slice_bool_bool_pair_map_entry(&self->covering, place.second->first, nullptr);
            covering->first |= at->hidden;
            covering->second |= at->control;
        }
        struct ast_node_list_binds_pair_list lists = ast_node_scoped_child_lists(node);
        EACH (pair, lists) {
            struct call below = call_below(at, node, pair->second);
            names_names_cover(self, node, &below);
            names_names_walk(self, pair->first, &below, inside);
        }
    }
}

// names.rs:374-417
// The component that `node` calls, what the call decides there and the children it passes.
// The type pass keeps only calls of components without a computed attribute, a role or a
// default, so their bodies read here as they do expanded.
struct ast_component_ref_call_ast_node_list_triple_option names_names_call(struct names_names *self,
                                                                           const struct ast_node *node,
                                                                           const struct call *at) {
    if (node->kind != AST_NODE_USE)
        return (struct ast_component_ref_call_ast_node_list_triple_option){};
    const struct ast_component **found = slice_ast_component_ref_map_get(self->components, node->use.name);
    if (!found)
        return (struct ast_component_ref_call_ast_node_list_triple_option){};
    const struct ast_component *c = *found;
    // The children of one call can end in a copy of the body.
    struct ast_node_list fill = node->use.children;
    const struct ast_node *last = LAST(node->use.children);
    if (last && last->kind == AST_NODE_ELEMENT && u32_set_has(self->expanded->bodies, last->element.instance))
        fill.count--;
    struct slice_set blank = {};
    EACH (arg, node->use.args) {
        if (call_blank(at, &arg->value))
            slice_set_add(&blank, arg->name);
    }
    struct call inner = {};
    inner.blank = blank;
    inner.fill = names_names_fill(self, fill, at);
    inner.labelled = at->labelled;
    inner.hidden = at->hidden;
    inner.control = at->control;
    // A derive can read a later one.
    for (;;) {
        uint32_t known = inner.blank.count;
        struct slice_list pending = {};
        EACH (derive, c->derives) {
            if (call_blank(&inner, &derive->expr))
                PUSH(&pending, derive->name);
        }
        EACH (name, pending)
            slice_set_add(&inner.blank, *name);
        if (inner.blank.count == known)
            break;
    }
    return (struct ast_component_ref_call_ast_node_list_triple_option){true, {c, inner, fill}};
}

// names.rs:420-431
// What the children of a call give as content, read once however deep the calls nest.
struct names_unnamed_option names_names_fill(struct names_names *self, struct ast_node_list nodes,
                                             const struct call *at) {
    if (!nodes.count)
        return (struct names_unnamed_option){true, NAMES_UNNAMED_NOTHING};
    struct ast_node_ref_call_pair key = {nodes.at, call_clone(at)};
    struct names_unnamed_option *known =
        ast_node_ref_call_pair_names_unnamed_option_map_get(self->fills, key);
    if (known)
        return *known;
    struct names_unnamed_option gives = names_names_content(self, nodes, false, at);
    ast_node_ref_call_pair_names_unnamed_option_map_put(&self->fills, key, gives);
    return gives;
}

// names.rs:436-445
// Why `nodes` give no name as content, or `None` when one of them does. An `if`, `for` or
// `match` gives what its best arm does; a slot and an element this walk does not know are
// given the benefit of the doubt.
struct names_unnamed_option names_names_content(struct names_names *self, struct ast_node_list nodes,
                                                bool in_svg, const struct call *at) {
    struct names_unnamed_option least = {true, NAMES_UNNAMED_NOTHING};
    EACH (node, nodes)
        least = names_unnamed_min(least, names_names_gives(self, node, in_svg, at));
    return least;
}

// names.rs:447-488
struct names_unnamed_option names_names_gives(struct names_names *self, const struct ast_node *node,
                                              bool in_svg, const struct call *at) {
    if (node->kind == AST_NODE_ELEMENT) {
        struct slice tag = node->element.tag;
        if (call_own(at, node->element.attrs))
            return (struct names_unnamed_option){};
        if (slice_in(tag, "text", "p", "strong", "em", "tspan")) {
            const struct expr *first = FIRST(node->element.positional);
            if (first) {
                if (call_blank(at, first))
                    return (struct names_unnamed_option){true, NAMES_UNNAMED_NOTHING};
                return (struct names_unnamed_option){};
            }
            return names_names_content(self, node->element.children, in_svg, at);
        }
        if (slice_is(tag, "image")) {
            if (call_given(at, node->element.attrs, TEXT("alt")))
                return (struct names_unnamed_option){};
            return (struct names_unnamed_option){true, NAMES_UNNAMED_IMAGE};
        }
        // An `svg`'s shapes are drawn and read as nothing; its `text` is words.
        if (slice_is(tag, "svg"))
            return names_unnamed_min(names_names_content(self, node->element.children, true, at),
                                     (struct names_unnamed_option){true, NAMES_UNNAMED_IMAGE});
        if (slice_in(tag, "blockquote", "ul", "ol", "li") || slice_list_has(WARNINGS_BOXES, tag) || in_svg)
            return names_names_content(self, node->element.children, in_svg, at);
        return (struct names_unnamed_option){};
    }
    if (node->kind == AST_NODE_USE) {
        struct ast_component_ref_call_ast_node_list_triple_option called = names_names_call(self, node, at);
        if (!called.some)
            return (struct names_unnamed_option){};
        struct slice_call_pair key = {called.value.first->name, called.value.second};
        struct names_unnamed_option *known =
            slice_call_pair_names_unnamed_option_map_get(self->contents, key);
        if (known)
            return *known;
        struct names_unnamed_option gives =
            names_names_content(self, called.value.first->view, in_svg, &key.second);
        slice_call_pair_names_unnamed_option_map_put(&self->contents, key, gives);
        return gives;
    }
    if (node->kind == AST_NODE_CHILDREN)
        return at->fill;
    struct names_unnamed_option least = {true, NAMES_UNNAMED_NOTHING};
    struct ast_node_list_binds_pair_list lists = ast_node_scoped_child_lists(node);
    EACH (pair, lists) {
        struct call below = call_below(at, node, pair->second);
        least = names_unnamed_min(least, names_names_content(self, pair->first, in_svg, &below));
    }
    return least;
}

// names.rs:491-527
// The refusal for a `tag` element that is a control with no name.
struct slice_slice_pair_option names_names_unnamed(struct names_names *self, struct slice_bool_pair kind,
                                                   struct expr_list positional, struct ast_attr_list attrs,
                                                   struct ast_node_list children, const struct call *at) {
    struct slice kind_name = kind.first;
    bool from_content = kind.second;
    // HTML requires text in an `option`, which every host's menu shows. A name is not shown.
    bool shown = slice_is(kind_name, "picker row") && !names_hidden(attrs);
    // The host names a button that has a system role.
    if (names_hidden(attrs) || (call_own(at, attrs) && !shown) || warnings_has(attrs, BUTTON_ROLE))
        return (struct slice_slice_pair_option){};
    enum names_unnamed why = NAMES_UNNAMED_NOTHING;
    if (!from_content) {
        why = NAMES_UNNAMED_NOTHING;
    } else if (positional.count && !call_blank(at, &positional.at[0])) {
        return (struct slice_slice_pair_option){};
    } else {
        struct names_unnamed_option content = names_names_content(self, children, false, at);
        if (!content.some)
            return (struct slice_slice_pair_option){};
        why = content.value;
    }
    if (why == NAMES_UNNAMED_IMAGE) {
        struct slice message = format(
            "this {} shows only an image with no name: the web reads it as just \"{}\", and VoiceOver by the "
            "symbol's own name, not what it does. Name it: `aria-label=\"Add\"` on it, beside its `image`",
            kind_name, kind_name);
        return (struct slice_slice_pair_option){true, {TEXT("lower-control-image-unnamed"), message}};
    }
    if (shown)
        return (struct slice_slice_pair_option){
            true,
            {TEXT("lower-control-unnamed"),
             TEXT("this picker row shows no text, and the menu draws nothing else of it: an `aria-label` "
                  "only replaces the text for a screen reader. Give it text (`option \"Archived\" "
                  "value=\"archived\"`)")}};
    if (from_content) {
        struct slice message = format("this {} has no name: it holds no text and writes no `aria-label`, so "
                                      "it is blank to a person and just \"{}\" to VoiceOver. Give it text (a "
                                      "`text \"Save\"` inside it), or `aria-label=\"Save\"`",
                                      kind_name, kind_name);
        return (struct slice_slice_pair_option){true, {TEXT("lower-control-unnamed"), message}};
    }
    struct slice placeholder = call_given(at, attrs, TEXT("placeholder"))
                                   ? TEXT(" (a `placeholder` is no name: it is gone once the field holds "
                                          "text, and VoiceOver does not read it as the label)")
                                   : TEXT("");
    struct slice message =
        format("this {} has no name: nothing labels it{}, so VoiceOver reads just \"{}\" and a person on a "
               "screen reader cannot tell what it sets. Give it `aria-label=\"…\"` saying what it sets "
               "(`aria-label=\"Email\"`), or `aria-labelledby` with the `id` of the `text` that labels it",
               kind_name, placeholder, kind_name);
    return (struct slice_slice_pair_option){true, {TEXT("lower-control-unnamed"), message}};
}
