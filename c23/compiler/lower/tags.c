// contract/lower/src/tags.rs
#include "lower.h"

static const struct slice TAGS_HEAD_FIELDS_1[] = {
    TEXT("title"),  TEXT("description"), TEXT("image"),  TEXT("canonical"),
    TEXT("robots"), TEXT("status"),      TEXT("edited"),
};
const struct slice_list TAGS_HEAD_FIELDS = {(void *)TAGS_HEAD_FIELDS_1, 7, 0};
static const struct generated_style_id_slice_pair TAGS_COLUMN_1[] = {
    {GENERATED_STYLE_ID_DISPLAY, TEXT("flex")},
    {GENERATED_STYLE_ID_FLEX_DIRECTION, TEXT("column")},
};
const struct generated_style_id_slice_pair_list TAGS_COLUMN = {(void *)TAGS_COLUMN_1, 2, 0};

static const struct generated_style_id_slice_pair_list NO_STYLES = {};
static const struct generated_prop_id_slice_pair_list NO_PROPS = {};

static struct tag_option some_tag(struct tag t) {
    return (struct tag_option){true, t};
}

static struct tag tags_view(struct generated_style_id_slice_pair_list styles,
                            struct generated_prop_id_slice_pair_list props) {
    return (struct tag){.node_type = GENERATED_NODE_TYPE_VIEW, .fixed_styles = styles, .fixed_props = props};
}

static struct tag tags_bare(enum generated_node_type node_type) {
    return (struct tag){.node_type = node_type, .fixed_styles = NO_STYLES, .fixed_props = NO_PROPS};
}

static struct generated_prop_id_slice_pair_list semantic_props(struct slice semantic) {
    return LIST_OF(struct generated_prop_id_slice_pair_list, {GENERATED_PROP_ID_SEMANTIC_TAG, semantic});
}

// A `View` whose only row is its `semanticTag`.
static struct tag semantic_view(struct slice semantic) {
    return tags_view(NO_STYLES, semantic_props(semantic));
}

// A `View` with a `semanticTag` and an accessibility role.
static struct tag semantic_role_view(struct slice semantic, struct slice role) {
    return tags_view(NO_STYLES, LIST_OF(struct generated_prop_id_slice_pair_list,
                                        {GENERATED_PROP_ID_SEMANTIC_TAG, semantic},
                                        {GENERATED_PROP_ID_ACCESSIBILITY_ROLE, role}));
}

// An `fe` primitive: a `SvgFe` whose `fe` prop is its own name.
static struct tag fe_tag(struct slice kind) {
    return (struct tag){.node_type = GENERATED_NODE_TYPE_SVG_FE,
                        .fixed_styles = NO_STYLES,
                        .fixed_props =
                            LIST_OF(struct generated_prop_id_slice_pair_list, {GENERATED_PROP_ID_FE, kind})};
}

// The overflow rows of a box that clips its children.
#define CLIPPED                                                                                              \
    LIST_OF(struct generated_style_id_slice_pair_list, {GENERATED_STYLE_ID_OVERFLOW_X, TEXT("hidden")},      \
            {GENERATED_STYLE_ID_OVERFLOW_Y, TEXT("hidden")})

// tags.rs:57-404
struct tag_option tags_tag(struct slice name) {
    if (slice_in(name, "view", "box"))
        return some_tag(tags_view(NO_STYLES, NO_PROPS));
    // @ref LLP 1210.000 D1/D2/D4.1/D5.1 — host-contained FirstParty (`X3RS`) and
    // Sandboxed (`X3WD`) reactive-document slots clip overflowing children.
    if (slice_is(name, "remote-surface"))
        return some_tag(tags_view(CLIPPED, semantic_props(TEXT("remote-surface"))));
    if (slice_is(name, "widget-surface"))
        return some_tag(tags_view(CLIPPED, semantic_props(TEXT("widget-surface"))));
    if (slice_is(name, "column"))
        return some_tag(tags_view(TAGS_COLUMN, NO_PROPS));
    if (slice_is(name, "row"))
        return some_tag(tags_view(LIST_OF(struct generated_style_id_slice_pair_list,
                                          {GENERATED_STYLE_ID_DISPLAY, TEXT("flex")},
                                          {GENERATED_STYLE_ID_FLEX_DIRECTION, TEXT("row")}),
                                  NO_PROPS));
    if (slice_is(name, "dialog"))
        return some_tag(tags_view(LIST_OF(struct generated_style_id_slice_pair_list,
                                          {GENERATED_STYLE_ID_POSITION_TYPE, TEXT("absolute")}),
                                  semantic_props(TEXT("dialog"))));
    // @ref LLP 1021 D1 — HTML's separator, one hairline (LLP 1115.000
    // D10.3); void.
    if (slice_is(name, "hr"))
        return some_tag(tags_view(HR, semantic_props(TEXT("hr"))));
    if (slice_in(name, "label", "main", "header", "nav", "section", "fieldset", "legend", "details", "footer",
                 "article", "aside"))
        return some_tag(semantic_view(name));
    if (slice_is(name, "summary"))
        return some_tag((struct tag){.node_type = GENERATED_NODE_TYPE_PRESSABLE,
                                     .fixed_styles = NO_STYLES,
                                     .fixed_props = semantic_props(TEXT("summary"))});
    if (slice_is(name, "list"))
        return some_tag(
            (struct tag){.node_type = GENERATED_NODE_TYPE_LIST,
                         .fixed_styles = NO_STYLES,
                         .fixed_props = LIST_OF(struct generated_prop_id_slice_pair_list,
                                                {GENERATED_PROP_ID_ACCESSIBILITY_ROLE, TEXT("list")})});
    if (slice_is(name, "scroll"))
        return some_tag(tags_bare(GENERATED_NODE_TYPE_SCROLL_VIEW));
    if (slice_is(name, "time"))
        return some_tag((struct tag){.node_type = GENERATED_NODE_TYPE_TEXT,
                                     .fixed_styles = NO_STYLES,
                                     .fixed_props = semantic_props(TEXT("time"))});
    if (slice_in(name, "text", "p"))
        return some_tag((struct tag){
            .node_type = GENERATED_NODE_TYPE_TEXT,
            .fixed_styles = NO_STYLES,
            .fixed_props = slice_is(name, "p")
                               ? LIST_OF(struct generated_prop_id_slice_pair_list,
                                         {GENERATED_PROP_ID_ACCESSIBILITY_ROLE, TEXT("paragraph")})
                               : NO_PROPS,
            .positional = {true, GENERATED_PROP_ID_TEXT}});
    if (slice_is(name, "strong"))
        return some_tag((struct tag){.node_type = GENERATED_NODE_TYPE_TEXT,
                                     .fixed_styles = LIST_OF(struct generated_style_id_slice_pair_list,
                                                             {GENERATED_STYLE_ID_FONT_WEIGHT, TEXT("700")}),
                                     .fixed_props = semantic_props(TEXT("strong")),
                                     .positional = {true, GENERATED_PROP_ID_TEXT}});
    if (slice_is(name, "em"))
        return some_tag((struct tag){.node_type = GENERATED_NODE_TYPE_TEXT,
                                     .fixed_styles = LIST_OF(struct generated_style_id_slice_pair_list,
                                                             {GENERATED_STYLE_ID_FONT_STYLE, TEXT("italic")}),
                                     .fixed_props = semantic_props(TEXT("em")),
                                     .positional = {true, GENERATED_PROP_ID_TEXT}});
    if (slice_is(name, "blockquote"))
        return some_tag(
            tags_view(NO_STYLES, LIST_OF(struct generated_prop_id_slice_pair_list,
                                         {GENERATED_PROP_ID_ACCESSIBILITY_ROLE, TEXT("blockquote")})));
    if (slice_is(name, "ul"))
        return some_tag(semantic_role_view(TEXT("ul"), TEXT("list")));
    if (slice_is(name, "ol"))
        return some_tag(semantic_role_view(TEXT("ol"), TEXT("list")));
    if (slice_is(name, "li"))
        return some_tag(semantic_role_view(TEXT("li"), TEXT("listitem")));
    // Chrome's `<button>`: a block whose content the kernel centres as HTML's anonymous
    // button box does, with the UA sheet's `text-align: center`. An authored `display`
    // makes it a flex or grid container, as in Chrome. @ref LLP 1104 D1, D2 — lowering
    // chooses native or bare from the author's rows and face; the tag has no fixed
    // appearance.
    if (slice_is(name, "button"))
        return some_tag(
            (struct tag){.node_type = GENERATED_NODE_TYPE_PRESSABLE,
                         .fixed_styles = LIST_OF(struct generated_style_id_slice_pair_list,
                                                 {GENERATED_STYLE_ID_TEXT_ALIGN, TEXT("center")}),
                         .fixed_props = LIST_OF(struct generated_prop_id_slice_pair_list,
                                                {GENERATED_PROP_ID_ACCESSIBILITY_ROLE, TEXT("button")})});
    if (slice_is(name, "link"))
        return some_tag(
            (struct tag){.node_type = GENERATED_NODE_TYPE_PRESSABLE,
                         .fixed_styles = NO_STYLES,
                         .fixed_props = LIST_OF(struct generated_prop_id_slice_pair_list,
                                                {GENERATED_PROP_ID_ACCESSIBILITY_ROLE, TEXT("link")})});
    if (slice_is(name, "textarea"))
        return some_tag(
            (struct tag){.node_type = GENERATED_NODE_TYPE_TEXT_INPUT,
                         .fixed_styles = LIST_OF(struct generated_style_id_slice_pair_list,
                                                 {GENERATED_STYLE_ID_WHITE_SPACE, TEXT("pre-wrap")},
                                                 {GENERATED_STYLE_ID_OVERFLOW_WRAP, TEXT("break-word")}),
                         .fixed_props = semantic_props(TEXT("textarea"))});
    if (slice_is(name, "input"))
        return some_tag(tags_bare(GENERATED_NODE_TYPE_TEXT_INPUT));
    // A bare <canvas> is 300×150 on the web: its natural size, which the
    // kernel gives it (a replaced element, not authored rows).
    if (slice_is(name, "canvas"))
        return some_tag(tags_bare(GENERATED_NODE_TYPE_CANVAS));
    // @ref LLP 1020 D1 — a bare <iframe> is a 300×150 replaced element:
    // the default object size, which the kernel gives it.
    if (slice_is(name, "iframe"))
        return some_tag((struct tag){.node_type = GENERATED_NODE_TYPE_WEB_VIEW,
                                     .fixed_styles = NO_STYLES,
                                     .fixed_props = NO_PROPS,
                                     .positional = {true, GENERATED_PROP_ID_SRC}});
    if (slice_is(name, "video"))
        return some_tag(
            (struct tag){.node_type = GENERATED_NODE_TYPE_VIDEO,
                         .fixed_styles = LIST_OF(struct generated_style_id_slice_pair_list,
                                                 {GENERATED_STYLE_ID_OBJECT_FIT, TEXT("contain")}),
                         .fixed_props = NO_PROPS,
                         .positional = {true, GENERATED_PROP_ID_SRC}});
    if (slice_is(name, "audio"))
        return some_tag(LOWER_MEDIA_AUDIO);
    if (slice_is(name, "source"))
        return some_tag(MEDIA_SOURCE);
    if (slice_is(name, "image"))
        return some_tag((struct tag){.node_type = GENERATED_NODE_TYPE_IMAGE,
                                     .fixed_styles = NO_STYLES,
                                     .fixed_props = NO_PROPS,
                                     .positional = {true, GENERATED_PROP_ID_IMAGE_SOURCE}});
    // @ref LLP 1055 D1/D3 — inline SVG: a 300×150 replaced box that
    // clips, as the UA's `svg:not(:root) { overflow: hidden }` does.
    if (slice_is(name, "svg"))
        return some_tag((struct tag){
            .node_type = GENERATED_NODE_TYPE_SVG, .fixed_styles = CLIPPED, .fixed_props = NO_PROPS});
    // @ref LLP 1055.000 D7/D8 — definitions and references; a `symbol`
    // clips, as the UA's `symbol { overflow: hidden }` does.
    if (slice_is(name, "symbol"))
        return some_tag((struct tag){
            .node_type = GENERATED_NODE_TYPE_SVG_SYMBOL, .fixed_styles = CLIPPED, .fixed_props = NO_PROPS});
    // @ref LLP 1055.000 D9 — a marker clips to its viewport, as the UA's
    // `marker { overflow: hidden }` does.
    if (slice_is(name, "marker"))
        return some_tag((struct tag){
            .node_type = GENERATED_NODE_TYPE_SVG_MARKER, .fixed_styles = CLIPPED, .fixed_props = NO_PROPS});
    // @ref LLP 1055.000 D7/D10 — a mask and a pattern render only where
    // they are referenced; a pattern's tile clips its content, which the hosts do (no row says so).
    if (slice_is(name, "mask"))
        return some_tag(tags_bare(GENERATED_NODE_TYPE_SVG_MASK));
    if (slice_is(name, "pattern"))
        return some_tag(tags_bare(GENERATED_NODE_TYPE_SVG_PATTERN));
    // @ref LLP 1055.000 D13, §8 — HTML inside an `svg`: its children are boxes.
    // The web draws it; native hosts refuse it by name at run time (one plan serves every
    // host).
    if (slice_is(name, "foreignObject"))
        return some_tag(tags_bare(GENERATED_NODE_TYPE_SVG_FOREIGN_OBJECT));
    // @ref LLP 1055.000 D14 — a filter and its primitives; a primitive's
    // tag is its `fe` prop.
    if (slice_is(name, "filter"))
        return some_tag(tags_bare(GENERATED_NODE_TYPE_SVG_FILTER));
    if (slice_in(name, "feBlend", "feColorMatrix", "feComponentTransfer", "feComposite", "feConvolveMatrix",
                 "feDiffuseLighting", "feDisplacementMap", "feDropShadow", "feFlood", "feFuncR", "feFuncG",
                 "feFuncB", "feFuncA", "feGaussianBlur", "feMerge", "feMergeNode", "feMorphology", "feOffset",
                 "feSpecularLighting", "feTile", "feTurbulence", "feDistantLight", "fePointLight",
                 "feSpotLight"))
        return some_tag(fe_tag(name));
    // @ref LLP 1055.000 D11 — a run of SVG text, its string positional.
    if (slice_is(name, "tspan"))
        return some_tag((struct tag){.node_type = GENERATED_NODE_TYPE_SVG_T_SPAN,
                                     .fixed_styles = NO_STYLES,
                                     .fixed_props = NO_PROPS,
                                     .positional = {true, GENERATED_PROP_ID_TEXT}});
    if (slice_is(name, "defs"))
        return some_tag(tags_bare(GENERATED_NODE_TYPE_SVG_DEFS));
    if (slice_is(name, "linearGradient"))
        return some_tag(tags_bare(GENERATED_NODE_TYPE_SVG_LINEAR_GRADIENT));
    if (slice_is(name, "radialGradient"))
        return some_tag(tags_bare(GENERATED_NODE_TYPE_SVG_RADIAL_GRADIENT));
    if (slice_is(name, "stop"))
        return some_tag(tags_bare(GENERATED_NODE_TYPE_SVG_STOP));
    if (slice_is(name, "clipPath"))
        return some_tag(tags_bare(GENERATED_NODE_TYPE_SVG_CLIP_PATH));
    if (slice_is(name, "use"))
        return some_tag(tags_bare(GENERATED_NODE_TYPE_SVG_USE));
    if (slice_is(name, "g"))
        return some_tag(tags_bare(GENERATED_NODE_TYPE_SVG_GROUP));
    if (slice_is(name, "path"))
        return some_tag(tags_bare(GENERATED_NODE_TYPE_SVG_PATH));
    if (slice_is(name, "polyline"))
        return some_tag(tags_bare(GENERATED_NODE_TYPE_SVG_POLYLINE));
    if (slice_is(name, "polygon"))
        return some_tag(tags_bare(GENERATED_NODE_TYPE_SVG_POLYGON));
    if (slice_is(name, "circle"))
        return some_tag(tags_bare(GENERATED_NODE_TYPE_SVG_CIRCLE));
    if (slice_is(name, "ellipse"))
        return some_tag(tags_bare(GENERATED_NODE_TYPE_SVG_ELLIPSE));
    if (slice_is(name, "line"))
        return some_tag(tags_bare(GENERATED_NODE_TYPE_SVG_LINE));
    if (slice_is(name, "rect"))
        return some_tag(tags_bare(GENERATED_NODE_TYPE_SVG_RECT));
    // @ref LLP 1069.001 D1, D2 — HTML's `select`: the platform's pop-up
    // control, its options its children. ARIA's role for a one-line
    // select is `combobox`. @ref LLP 1115.000 D10.4 — no wider than what
    // holds it: the web sizes a select to its longest option, which can
    // outgrow a phone, where a pop-up button never runs past its
    // container. Implied, so an authored `max-width` replaces it.
    if (slice_is(name, "select"))
        return some_tag(
            (struct tag){.node_type = GENERATED_NODE_TYPE_CONTROL,
                         .fixed_styles = CONTAINED,
                         .fixed_props = LIST_OF(struct generated_prop_id_slice_pair_list,
                                                {GENERATED_PROP_ID_TYPE, TEXT("select")},
                                                {GENERATED_PROP_ID_ACCESSIBILITY_ROLE, TEXT("combobox")})});
    // @ref LLP 1069.001 — HTML's `progress` with no
    // `value`, indeterminate: the platform's activity indicator, a
    // measured leaf (20 × 20 until sized); the lowering adds `aria-busy`.
    // @ref LLP 1116 D8 — with a `value` (and `max`, strings as a
    // range's), the determinate bar, sized by HTML's UA sheet. ARIA's
    // role is `progressbar` either way.
    if (slice_is(name, "progress"))
        return some_tag((struct tag){
            .node_type = GENERATED_NODE_TYPE_CONTROL,
            .fixed_styles = NO_STYLES,
            .fixed_props =
                LIST_OF(struct generated_prop_id_slice_pair_list, {GENERATED_PROP_ID_TYPE, TEXT("progress")},
                        {GENERATED_PROP_ID_ACCESSIBILITY_ROLE, TEXT("progressbar")})});
    // An option is a paragraph a closed select never lays out: HTML's
    // `option` shows only in the menu the host builds from it.
    if (slice_is(name, "option"))
        return some_tag((struct tag){.node_type = GENERATED_NODE_TYPE_TEXT,
                                     .fixed_styles = LIST_OF(struct generated_style_id_slice_pair_list,
                                                             {GENERATED_STYLE_ID_DISPLAY, TEXT("none")}),
                                     .fixed_props = semantic_props(TEXT("option")),
                                     .positional = {true, GENERATED_PROP_ID_TEXT}});
    // HTML's `optgroup`: options under a heading in the menu, laid out no more than they are.
    // Its `label` is its accessible name (`attrs.rs`).
    if (slice_is(name, "optgroup"))
        return some_tag(tags_view(
            LIST_OF(struct generated_style_id_slice_pair_list, {GENERATED_STYLE_ID_DISPLAY, TEXT("none")}),
            semantic_props(TEXT("optgroup"))));
    // HTML's `datalist`: the options that an `input` names with `list`. It shows nothing.
    if (slice_is(name, "datalist"))
        return some_tag(tags_view(
            LIST_OF(struct generated_style_id_slice_pair_list, {GENERATED_STYLE_ID_DISPLAY, TEXT("none")}),
            semantic_props(TEXT("datalist"))));
    // @ref LLP 1048.003 D1 — the document's metadata: no space, no children.
    if (slice_is(name, "head"))
        return some_tag(tags_bare(GENERATED_NODE_TYPE_HEAD));
    // @ref LLP 1153 D7 — HTML's table and description list (`tables.rs`).
    if (slice_in(name, "table", "caption", "thead", "tbody", "tfoot", "tr", "th", "td", "dl", "dt", "dd"))
        return some_tag(tables_tag(name));
    return (struct tag_option){};
}
