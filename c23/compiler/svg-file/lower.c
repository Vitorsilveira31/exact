// host/svg-file/src/lower.rs
#include "svg-file.h"

static bool svg_file_lower_lowerer_read_sheets(struct svg_file_lower_lowerer *self, struct event_list events,
                                               struct svg_file_error *error);

// lower.rs:21-88
bool lower(struct event_list events,
           void (*observe)(void *context, uint32_t, enum generated_style_id, const struct style_value *),
           void *context, struct document *out, struct svg_file_error *error) {
    struct svg_file_lower_lowerer l = {
        .observe = observe,
        .observe_context = context,
        .next = 1,
        .sheet = css_sheet_default(),
        .style_work = MAX_STYLE_WORK,
        .style_applied = MAX_STYLE_APPLIED_BYTES,
    };
    // The sheet applies to every element, those before it too: read the
    // whole document's `style` elements first.
    TRY(svg_file_lower_lowerer_read_sheets(&l, events, error));
    size_t i = 0;
    bool has_root = false;
    uint32_t svg = 0;
    struct natural natural = {};
    while (i < events.count) {
        struct event *e = &events.at[i];
        if (e->kind == EVENT_START) {
            if (has_root) {
                *error = svg_file_error_at(e->start.line, TEXT("a second root element"));
                return false;
            }
            if (!slice_is(lower_local(e->start.name), "svg")) {
                *error = svg_file_error_at(e->start.line,
                                           format("the root element is `<{}>`, not `<svg>`", e->start.name));
                return false;
            }
            struct natural root_natural = natural_read(e->start.attrs);
            struct u32_bool_pair pair;
            TRY(svg_file_lower_lowerer_element(&l, events, &i, (struct slice_option){}, 0, 400, &pair,
                                               error));
            svg = pair.first;
            natural = root_natural;
            has_root = true;
        } else if (e->kind == EVENT_END) {
            *error = svg_file_error_at(e->end.line, TEXT("an end tag at the root"));
            return false;
        } else {
            i++;
        }
    }
    if (!has_root) {
        *error = svg_file_error_at(1, TEXT("no `<svg>` element"));
        return false;
    }
    // The svg under a view, the shape every plan has (the kernel's root).
    uint32_t view = l.next;
    struct u32_list children = {};
    PUSH(&children, svg);
    PUSH(&l.ops,
         ((struct svg_op){.kind = SVG_OP_CREATE_VIEW, .create_view = {view, GENERATED_NODE_TYPE_VIEW}}));
    PUSH(&l.ops, ((struct svg_op){.kind = SVG_OP_SET_CHILDREN, .set_children = {view, children}}));
    PUSH(&l.ops, ((struct svg_op){.kind = SVG_OP_ATTACH_ROOT, .attach_root = {view}}));
    *out = (struct document){
        .ops = l.ops,
        .root = view,
        .svg = svg,
        .natural = natural,
        .warnings = l.warnings,
        .text = l.text,
        .fonts = l.fonts,
    };
    return true;
}

// lower.rs:92-98
struct slice lower_local(struct slice name) {
    struct slice before, after;
    if (!slice_split_once(name, TEXT(":"), &before, &after))
        return name;
    if (slice_is(before, "svg"))
        return after;
    return (struct slice){};
}

// Refuse a tag with the reason to warn, or with none (the element is skipped silently).
static bool node_type_refused(struct slice_option *error, struct slice why) {
    *error = (struct slice_option){true, why};
    return false;
}

// lower.rs:116-172
bool lower_node_type(struct slice tag, bool nested_svg, enum generated_node_type *out,
                     struct slice_option *error) {
    struct slice name;
    if (slice_is(tag, "svg"))
        name = nested_svg ? TEXT("SvgViewport") : TEXT("Svg");
    else if (slice_in(tag, "g", "a", "switch"))
        name = TEXT("SvgGroup");
    else if (slice_is(tag, "path"))
        name = TEXT("SvgPath");
    else if (slice_is(tag, "polyline"))
        name = TEXT("SvgPolyline");
    else if (slice_is(tag, "polygon"))
        name = TEXT("SvgPolygon");
    else if (slice_is(tag, "circle"))
        name = TEXT("SvgCircle");
    else if (slice_is(tag, "ellipse"))
        name = TEXT("SvgEllipse");
    else if (slice_is(tag, "line"))
        name = TEXT("SvgLine");
    else if (slice_is(tag, "rect"))
        name = TEXT("SvgRect");
    else if (slice_is(tag, "text"))
        name = TEXT("SvgText");
    else if (slice_is(tag, "tspan"))
        name = TEXT("SvgTSpan");
    else if (slice_is(tag, "defs"))
        name = TEXT("SvgDefs");
    else if (slice_is(tag, "linearGradient"))
        name = TEXT("SvgLinearGradient");
    else if (slice_is(tag, "radialGradient"))
        name = TEXT("SvgRadialGradient");
    else if (slice_is(tag, "stop"))
        name = TEXT("SvgStop");
    else if (slice_is(tag, "use"))
        name = TEXT("SvgUse");
    else if (slice_is(tag, "clipPath"))
        name = TEXT("SvgClipPath");
    else if (slice_is(tag, "mask"))
        name = TEXT("SvgMask");
    else if (slice_is(tag, "pattern"))
        name = TEXT("SvgPattern");
    else if (slice_is(tag, "symbol"))
        name = TEXT("SvgSymbol");
    else if (slice_is(tag, "marker"))
        name = TEXT("SvgMarker");
    else if (slice_is(tag, "filter"))
        name = TEXT("SvgFilter");
    else if (slice_starts(tag, TEXT("fe")))
        name = TEXT("SvgFe");
    // Read elsewhere, nothing a picture draws, or another namespace's:
    // silently skipped, as a browser skips them.
    else if (tag.length == 0 || slice_in(tag, "title", "desc", "metadata", "style")) {
        *error = (struct slice_option){};
        return false;
    } else if (slice_is(tag, "script"))
        return node_type_refused(error, TEXT("does not run in an image"));
    else if (slice_in(tag, "animate", "animateTransform", "animateMotion", "set", "mpath", "discard"))
        return node_type_refused(
            error, TEXT("animation inside an image is ignored (LLP 1011.001 §3): the still values draw"));
    else if (slice_is(tag, "image"))
        return node_type_refused(
            error, TEXT("is dropped from an SVG image (an external reference): the file still draws"));
    else if (slice_is(tag, "foreignObject"))
        return node_type_refused(error, TEXT("`foreignObject` renders on the web only (LLP 1055.000 D13)"));
    else if (slice_is(tag, "textPath"))
        return node_type_refused(error,
                                 TEXT("`textPath` in an SVG image is not read yet: its text is dropped"));
    else if (slice_in(tag, "font", "font-face", "glyph", "cursor", "view"))
        return node_type_refused(error, TEXT("has no place in a picture"));
    else
        return node_type_refused(error, TEXT("is not an SVG element this host draws"));
    struct generated_node_type_option found = generated_node_type_from_name(name);
    if (!found.some)
        panic(format("the kernel has no node type {}", name));
    *out = found.value;
    return true;
}

// lower.rs:175-179
void svg_file_lower_lowerer_warn(struct svg_file_lower_lowerer *self, struct slice (*message)(void *context),
                                 void *context) {
    if (self->warnings.count < CSS_MAX_WARNINGS)
        PUSH(&self->warnings, message(context));
}

static struct slice stylesheet_dropped_message(void *context) {
    const struct slice *selector = context;
    return format("the stylesheet's `{}` is not read: an SVG image takes type, class and id selectors with "
                  "no combinators",
                  *selector);
}

// lower.rs:183-213
// The sheet from every `<style>` element's text, whose bytes the tokenizer has bounded already.
static bool svg_file_lower_lowerer_read_sheets(struct svg_file_lower_lowerer *self, struct event_list events,
                                               struct svg_file_error *error) {
    size_t i = 0;
    while (i < events.count) {
        struct event *e = &events.at[i];
        if (e->kind == EVENT_START && !e->start.empty && slice_is(lower_local(e->start.name), "style")) {
            struct builder text = {};
            size_t j = i + 1;
            while (j < events.count && events.at[j].kind == EVENT_TEXT) {
                put(&text, events.at[j].text);
                j++;
            }
            struct slice_list dropped = {};
            enum css_limit limit = {};
            if (!css_sheet_parse(&self->sheet, built(&text), &dropped, &limit)) {
                *error = svg_file_error_at(e->start.line, css_limit_text(limit));
                return false;
            }
            EACH (selector, dropped)
                svg_file_lower_lowerer_warn(self, stylesheet_dropped_message, selector);
        }
        i++;
    }
    return true;
}

// lower.rs:216-236
void svg_file_lower_lowerer_skip(struct event_list events, size_t *i) {
    size_t depth = 0;
    for (;;) {
        struct event *e = &events.at[*i];
        if (e->kind == EVENT_START) {
            (*i)++;
            if (!e->start.empty)
                depth++;
        } else if (e->kind == EVENT_END) {
            (*i)++;
            depth--;
        } else {
            (*i)++;
        }
        if (depth == 0)
            return;
    }
}

// The warning of an element that a node type refuses (lower.rs:240-392).
struct element_warning {
    size_t line;
    struct slice name;
    struct slice why;
};

static struct slice element_warning_message(void *context) {
    const struct element_warning *w = context;
    return format("line {}: `<{}>` {}", w->line, w->name, w->why);
}

// Whether an element with this node type has conditional attributes (`requiredExtensions`,
// `systemLanguage`) that can exclude it.
static bool takes_conditions(enum generated_node_type type) {
    switch (type) {
    case GENERATED_NODE_TYPE_SVG:
    case GENERATED_NODE_TYPE_SVG_VIEWPORT:
    case GENERATED_NODE_TYPE_SVG_GROUP:
    case GENERATED_NODE_TYPE_SVG_PATH:
    case GENERATED_NODE_TYPE_SVG_POLYLINE:
    case GENERATED_NODE_TYPE_SVG_POLYGON:
    case GENERATED_NODE_TYPE_SVG_CIRCLE:
    case GENERATED_NODE_TYPE_SVG_ELLIPSE:
    case GENERATED_NODE_TYPE_SVG_LINE:
    case GENERATED_NODE_TYPE_SVG_RECT:
    case GENERATED_NODE_TYPE_SVG_TEXT:
    case GENERATED_NODE_TYPE_SVG_T_SPAN:
    case GENERATED_NODE_TYPE_SVG_DEFS:
    case GENERATED_NODE_TYPE_SVG_USE:
    case GENERATED_NODE_TYPE_SVG_MASK:
    case GENERATED_NODE_TYPE_SVG_PATTERN:
    case GENERATED_NODE_TYPE_SVG_SYMBOL:
        return true;
    default:
        return false;
    }
}

// Whether an element has an attribute of this name.
static bool has_attribute(struct slice_slice_pair_list attrs, struct slice name) {
    EACH (attr, attrs)
        if (slice_equal(attr->first, name))
            return true;
    return false;
}

// lower.rs:240-392
bool svg_file_lower_lowerer_element(struct svg_file_lower_lowerer *self, struct event_list events, size_t *i,
                                    struct slice_option parent, size_t depth, uint16_t inherited_weight,
                                    struct u32_bool_pair *out, struct svg_file_error *error) {
    struct event *e = &events.at[*i];
    if (e->kind != EVENT_START)
        UNREACHABLE("element starts at a start event");
    struct slice name = e->start.name;
    struct slice_slice_pair_list attrs = e->start.attrs;
    bool empty = e->start.empty;
    size_t line = e->start.line;
    if (depth > LOWER_MAX_DEPTH) {
        *error = svg_file_error_at(line, format("elements nested deeper than {}", (size_t)LOWER_MAX_DEPTH));
        return false;
    }
    self->elements++;
    if (self->elements > MAX_ELEMENTS) {
        *error = svg_file_error_at(line, format("more than {} elements", (size_t)MAX_ELEMENTS));
        return false;
    }
    struct slice tag = lower_local(name);
    bool nested_svg = slice_is(tag, "svg") && parent.some;
    enum generated_node_type node_type;
    struct slice_option why = {};
    if (!lower_node_type(tag, nested_svg, &node_type, &why)) {
        if (why.some) {
            struct element_warning warning = {line, name, why.value};
            svg_file_lower_lowerer_warn(self, element_warning_message, &warning);
        }
        svg_file_lower_lowerer_skip(events, i);
        *out = (struct u32_bool_pair){0, false};
        return true;
    }
    // No user languages reach this loader, so `systemLanguage` cannot match.
    bool conditional = takes_conditions(node_type);
    bool excluded =
        conditional
        && (has_attribute(attrs, TEXT("requiredExtensions")) || has_attribute(attrs, TEXT("systemLanguage")));
    uint32_t id = self->next;
    self->next++;
    // Keep excluded subtrees as definitions so their descendants remain
    // reference targets without inheriting the ancestor's condition.
    if (excluded && parent.some)
        node_type = GENERATED_NODE_TYPE_SVG_DEFS;
    PUSH(&self->ops, ((struct svg_op){.kind = SVG_OP_CREATE_VIEW, .create_view = {id, node_type}}));
    if (excluded && !parent.some) {
        // Nothing in this image can draw, but its natural size still applies.
        svg_file_lower_lowerer_skip(events, i);
        *out = (struct u32_bool_pair){id, false};
        return true;
    }
    if (slice_in(tag, "text", "tspan"))
        self->text = true;
    bool in_text = slice_in(tag, "text", "tspan");
    bool is_fe = slice_starts(tag, TEXT("fe"));
    uint16_t weight;
    TRY(svg_file_lower_lowerer_attributes(self, id, tag, attrs, inherited_weight, line, &weight, error));
    if (is_fe)
        PUSH(&self->ops, ((struct svg_op){.kind = SVG_OP_SET_PROP,
                                          .set_prop = {id,
                                                       generated_prop_id_from_name(TEXT("fe")).value,
                                                       {.kind = PROP_VALUE_STR, .str = tag}}}));
    *i += 1;
    struct u32_list children = {};
    struct builder text = {};
    if (!empty) {
        bool switched = slice_is(tag, "switch");
        bool taken = false;
        for (;;) {
            struct event *child = &events.at[*i];
            if (child->kind == EVENT_END) {
                *i += 1;
                break;
            }
            if (child->kind == EVENT_TEXT) {
                if (in_text)
                    put(&text, child->text);
                *i += 1;
                continue;
            }
            // `switch`: the first child whose conditions pass
            // draws (SVG 2 §5.6). Feature requirements cannot be
            // evaluated here, so they select the fallback.
            if (switched && (taken || has_attribute(child->start.attrs, TEXT("requiredFeatures")))) {
                svg_file_lower_lowerer_skip(events, i);
                continue;
            }
            if (text.length) {
                struct slice run = built(&text);
                text = (struct builder){};
                uint32_t text_node;
                TRY(svg_file_lower_lowerer_text_child(self, run, line, &text_node, error));
                PUSH(&children, text_node);
            }
            struct u32_bool_pair pair;
            TRY(svg_file_lower_lowerer_element(self, events, i, (struct slice_option){true, tag}, depth + 1,
                                               weight, &pair, error));
            if (pair.first) {
                PUSH(&children, pair.first);
                taken |= pair.second;
            }
        }
    }
    if (text.length) {
        if (!children.count) {
            PUSH(&self->ops, ((struct svg_op){.kind = SVG_OP_SET_PROP,
                                              .set_prop = {id,
                                                           GENERATED_PROP_ID_TEXT,
                                                           {.kind = PROP_VALUE_STR, .str = built(&text)}}}));
        } else {
            uint32_t text_node;
            TRY(svg_file_lower_lowerer_text_child(self, built(&text), line, &text_node, error));
            PUSH(&children, text_node);
        }
    }
    if (children.count)
        PUSH(&self->ops, ((struct svg_op){.kind = SVG_OP_SET_CHILDREN, .set_children = {id, children}}));
    *out = (struct u32_bool_pair){id, !excluded};
    return true;
}
