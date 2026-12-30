// contract/lower/src/dataset.rs
#include "lower.h"
#include "dataset.h"

#define PAN_KEY TEXT("exact-pan")
static const struct slice HOST_WORDS_1[] = {
    TEXT("accept"),
    TEXT("accessibilitybusy"),
    TEXT("accessibilitydisabled"),
    TEXT("accessibilitymodal"),
    TEXT("accessibilityvaluetext"),
    TEXT("action"),
    TEXT("activate"),
    TEXT("agent-part"),
    TEXT("agent-view"),
    TEXT("alertpart"),
    TEXT("app-poster"),
    TEXT("app-src"),
    TEXT("atom-faces"),
    TEXT("atom-styles"),
    TEXT("atomfaces"),
    TEXT("atoms"),
    TEXT("atomstyles"),
    TEXT("audio-session"),
    TEXT("autofocus"),
    TEXT("bitmapheight"),
    TEXT("bitmapwidth"),
    TEXT("boot"),
    TEXT("boot-ms"),
    TEXT("button-style"),
    TEXT("carry-type"),
    TEXT("color-space"),
    TEXT("color-type"),
    TEXT("colorspace"),
    TEXT("colortype"),
    TEXT("context-preview"),
    TEXT("dataset"),
    TEXT("decorations"),
    TEXT("decoration-styles"),
    TEXT("decorationstyles"),
    TEXT("defaultsurface"),
    TEXT("disabledstyled"),
    TEXT("depth"),
    TEXT("destructive"),
    TEXT("digest"),
    TEXT("done"),
    TEXT("error"),
    TEXT("estimateditemheight"),
    TEXT("estimateditemwidth"),
    TEXT("exiting"),
    TEXT("fetchpriority"),
    TEXT("flow-fragment"),
    TEXT("flow-hold"),
    TEXT("focusable"),
    TEXT("fontshorthand"),
    TEXT("frame-callback-ms"),
    TEXT("gpu-input"),
    TEXT("gpu-ms"),
    TEXT("gpu-refusal"),
    TEXT("groupedrowseparator"),
    TEXT("hatch"),
    TEXT("headcanonical"),
    TEXT("headdescription"),
    TEXT("headedited"),
    TEXT("headimage"),
    TEXT("headrobots"),
    TEXT("headstatus"),
    TEXT("headtitle"),
    TEXT("heightdragfor"),
    TEXT("hyphen"),
    TEXT("initialitemcount"),
    TEXT("intersectmargin"),
    TEXT("keepmounted"),
    TEXT("keyboarddismissmode"),
    TEXT("listitemkey"),
    TEXT("listrows"),
    TEXT("liststyle"),
    TEXT("loading"),
    TEXT("module"),
    TEXT("module-ready"),
    TEXT("multiple"),
    TEXT("native"),
    TEXT("nativeid"),
    TEXT("nativeviewmodulename"),
    TEXT("nativeviewprops"),
    TEXT("navigationbar"),
    TEXT("navigationdetent"),
    TEXT("navigationgrabber"),
    TEXT("navigationhistory"),
    TEXT("navigationinitialdetent"),
    TEXT("navigationscroll"),
    TEXT("num"),
    TEXT("paragraph-dirs"),
    TEXT("pressed"),
    TEXT("quote"),
    TEXT("reachmargin"),
    TEXT("refreshing"),
    TEXT("reorderfor"),
    TEXT("reordergroup"),
    TEXT("returnpresses"),
    TEXT("scroll"),
    TEXT("scrolldocument"),
    TEXT("scrolllocked"),
    TEXT("scrollrestoration"),
    TEXT("scrollstart"),
    TEXT("selectable"),
    TEXT("seq"),
    TEXT("shared-element"),
    TEXT("showsscrollindicator"),
    TEXT("site"),
    TEXT("surface"),
    TEXT("svgrelativefontweight"),
    TEXT("symbol-fill"),
    TEXT("symbol-path"),
    TEXT("symboleffectvalue"),
    TEXT("testid"),
    TEXT("time-end"),
    TEXT("time-format"),
    TEXT("time-reservation"),
    TEXT("time-shown"),
    TEXT("time-start"),
    TEXT("toolbarplacement"),
    TEXT("transformdragfor"),
    TEXT("view"),
    TEXT("virtualized"),
    TEXT("wasm"),
    TEXT("wrap-flow"),
    TEXT("x-accent"),
    TEXT("x-b"),
    TEXT("x-modes"),
    TEXT("x-pin"),
    TEXT("x-scrub"),
};
static const struct slice_list HOST_WORDS = {(void *)HOST_WORDS_1, 126, 0};
static const struct slice_slice_slice_triple PAINT_PARTS_1[] = {
    {TEXT("frame-sizing"), TEXT("exact-frame-sizing"), TEXT("frame-sizing")},
    {TEXT("-exact-block-handles"), TEXT("exact-block-handles"), TEXT("-exact-block-handles")},
    {TEXT("-exact-pan-start"), TEXT("exact-pan-start"), TEXT("-exact-pan-start")},
    {TEXT("::slider-track height"), TEXT("exact-slider-track-height"), TEXT("height")},
    {TEXT("::slider-track background-color"), TEXT("exact-slider-track-color"), TEXT("background-color")},
    {TEXT("::slider-fill background-color"), TEXT("exact-slider-fill"), TEXT("background-color")},
    {TEXT("::slider-thumb box-shadow"), TEXT("exact-slider-thumb-shadow"), TEXT("box-shadow")},
    {TEXT(":hover::slider-thumb box-shadow"), TEXT("exact-slider-thumb-hover-shadow"), TEXT("box-shadow")},
    {TEXT(":active::slider-thumb box-shadow"), TEXT("exact-slider-thumb-active-shadow"), TEXT("box-shadow")},
    {TEXT("::slider-thumb transition"), TEXT("exact-slider-thumb-transition"), TEXT("transition")},
    {TEXT("::slider-thumb width"), TEXT("exact-slider-thumb-size"), TEXT("width")},
    {TEXT("::slider-thumb background-color"), TEXT("exact-slider-thumb-color"), TEXT("background-color")},
    {TEXT("::color-swatch border-width"), TEXT("exact-swatch-border"), TEXT("border-width")},
    {TEXT("::color-swatch border-radius"), TEXT("exact-swatch-radius"), TEXT("border-radius")},
    {TEXT("::backdrop backdrop-filter"), TEXT("exact-backdrop-filter"), TEXT("backdrop-filter")},
};
static const struct slice_slice_slice_triple_list PAINT_PARTS = {(void *)PAINT_PARTS_1, 15, 0};

const struct slice_slice_slice_triple *dataset_part_for_key(struct slice key) {
    EACH (part, PAINT_PARTS)
        if (slice_equal(part->second, key))
            return part;
    return nullptr;
}

static bool dataset_check_custom_literals(struct slice name, const struct expr *value, struct slice *error);
static struct slice_syntax_span_pair_list dataset_attr_words(
    const struct ast_file *file, struct slice_option (*pick)(void *context, const struct ast_attr *),
    void *context);
static struct gesture_error_option dataset_gesture_error(const struct expr *value, bool choice);
static bool dataset_pan_start_band(struct slice value);

// dataset.rs:153-155
struct slice_option dataset_word(struct slice name) {
    struct slice rest;
    if (!slice_strip_prefix(name, TEXT("data-"), &rest))
        return (struct slice_option){};
    return (struct slice_option){true, rest};
}

// dataset.rs:158-160
bool dataset_custom(struct slice tag, struct slice name) {
    return slice_starts(name, TEXT("--")) && !tags_style(name) && !native_is_module_tag(tag);
}

// dataset.rs:162-164
bool dataset_authored(struct slice tag, struct slice name) {
    return dataset_word(name).some || dataset_custom(tag, name);
}

// dataset.rs:167-195
// The web publisher also checks keys before writing a declaration into HTML.
bool dataset_custom_name(struct slice name, struct slice *error) {
    if (slice_starts(name, TEXT("--exact-")) || slice_starts(name, TEXT("--x-"))
        || slice_in(name, "--route-width", "--sheet-width", "--sheet-height", "--sheet-side", "--sheet-end",
                    "--sheet-clear")) {
        *error =
            format("`{}` is reserved for Exact. Choose a different name, such as `--slider-progress`", name);
        return false;
    }
    struct slice tail = {};
    bool valid = slice_strip_prefix(name, TEXT("--"), &tail) && tail.length > 0;
    for (uint32_t i = 0; valid && i < tail.length; i++) {
        uint32_t b = (unsigned char)tail.at[i];
        valid = is_ascii_lower(b) || is_ascii_digit(b) || b == '-';
    }
    if (!valid) {
        *error = format("Use `--` followed by lowercase letters, digits or hyphens for `{}`", name);
        return false;
    }
    return true;
}

// dataset.rs:199-232
// The appended semicolon must be the first top-level terminator. An open string, block, escape or
// comment would consume it, including at EOF.
bool dataset_custom_value(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++)
        if (text.at[i] == '<' || text.at[i] == '\0')
            return false;
    struct slice terminated = format("{};", text);
    struct css_parser p = css_parser_new(terminated);
    // One token at a time, each read by a fresh parser (no block is skipped), so the parser cannot
    // skip an entire block and hide a mismatched delimiter inside it.
    char closes[66];
    uint32_t depth = 0;
    for (;;) {
        p.at_start_of = CSS_NO_BLOCK;
        struct css_token token;
        struct css_error ignored;
        if (!css_next_including_whitespace_and_comments(&p, &token, &ignored))
            return false;
        switch (token.kind) {
        case CSS_FUNCTION:
        case CSS_PARENTHESIS_BLOCK:
            closes[depth++] = ')';
            break;
        case CSS_SQUARE_BRACKET_BLOCK:
            closes[depth++] = ']';
            break;
        case CSS_CURLY_BRACKET_BLOCK:
            closes[depth++] = '}';
            break;
        case CSS_CLOSE_PARENTHESIS:
        case CSS_CLOSE_SQUARE_BRACKET:
        case CSS_CLOSE_CURLY_BRACKET: {
            char want = token.kind == CSS_CLOSE_PARENTHESIS      ? ')'
                        : token.kind == CSS_CLOSE_SQUARE_BRACKET ? ']'
                                                                 : '}';
            if (!depth || closes[depth - 1] != want)
                return false;
            depth--;
            break;
        }
        case CSS_SEMICOLON:
            if (!depth)
                return css_position(&p) == terminated.length;
            break;
        case CSS_DELIM:
            if (!depth && token.delim == '!')
                return false;
            break;
        case CSS_BAD_URL:
        case CSS_BAD_STRING:
            return false;
        default:
            break;
        }
        if (depth > 64)
            return false;
    }
}

// dataset.rs:234-238
struct slice dataset_custom_type_error(struct slice name) {
    return format("`{}` takes a string, number or option of either. Convert a bool with `value ? 1 : 0`",
                  name);
}

// dataset.rs:240-256
static bool dataset_check_custom_literals(struct slice name, const struct expr *value, struct slice *error) {
    switch (value->kind) {
    case EXPR_TERNARY:
        return dataset_check_custom_literals(name, value->ternary.yes, error)
               && dataset_check_custom_literals(name, value->ternary.no, error);
    case EXPR_MATCH:
        return dataset_check_custom_literals(name, value->match.some, error)
               && dataset_check_custom_literals(name, value->match.none, error);
    case EXPR_ENUM_MATCH:
        EACH (arm, value->enum_match.arms)
            if (!dataset_check_custom_literals(name, &arm->body, error))
                return false;
        return true;
    case EXPR_LET:
        return dataset_check_custom_literals(name, value->let.body, error);
    case EXPR_SOME:
        return dataset_check_custom_literals(name, value->some.value, error);
    case EXPR_TYPED:
        return dataset_check_custom_literals(name, value->typed.value, error);
    case EXPR_BOOL:
        *error = dataset_custom_type_error(name);
        return false;
    default: {
        struct slice_option text = values_constant_text(value);
        if (text.some && !dataset_custom_value(text.value)) {
            *error = format("Give `{}` one CSS value. Close quotes and brackets, nest at most 64 levels, "
                            "omit `<` and keep `;`, `}}` and `!` out of the top level",
                            name);
            return false;
        }
        return true;
    }
    }
}

// dataset.rs:261-268
bool dataset_is_word(struct slice word) {
    if (!word.length)
        return false;
    uint32_t start = 0;
    for (uint32_t i = 0; i <= word.length; i++) {
        if (i < word.length && word.at[i] != '-')
            continue;
        if (i == start || !is_ascii_lower((unsigned char)word.at[start]))
            return false;
        for (uint32_t j = start + 1; j < i; j++)
            if (!is_ascii_lower((unsigned char)word.at[j]) && !is_ascii_digit((unsigned char)word.at[j]))
                return false;
        start = i + 1;
    }
    return true;
}

// dataset.rs:272-275
bool dataset_reserved(struct slice word) {
    return slice_list_has(HOST_WORDS, word) || slice_is(word, "exact") || slice_starts(word, TEXT("exact-"))
           || slice_is(word, "bitmap") || slice_starts(word, TEXT("bitmap-")) || slice_is(word, "symbol")
           || slice_starts(word, TEXT("symbol-"));
}

// dataset.rs:278-309
struct lower_error_option dataset_refused(const struct ast_attr *a) {
    if (slice_starts(a->name, TEXT("--"))) {
        struct slice message = {};
        if (dataset_custom_name(a->name, &message)
            && dataset_check_custom_literals(a->name, &a->value, &message))
            return (struct lower_error_option){};
        return (struct lower_error_option){true, {TEXT("lower-attr-value"), message, a->span}};
    }
    struct slice_option word = dataset_word(a->name);
    if (!word.some)
        return (struct lower_error_option){};
    struct slice message = {};
    if (!dataset_is_word(word.value))
        message = format("`{}` is not a data attribute name: `data-` then lowercase words of letters and "
                         "digits joined by `-`",
                         a->name);
    else if (dataset_reserved(word.value))
        message = format(
            "`{}` is written by the web host on its own elements; give the app's word another name", a->name);
    else
        return (struct lower_error_option){};
    return (struct lower_error_option){true, {TEXT("lower-data-word"), message, a->span}};
}

static struct slice_option dataset_data_pick(void *context, const struct ast_attr *a) {
    (void)context;
    return dataset_word(a->name);
}

static struct slice_option dataset_hatch_pick(void *context, const struct ast_attr *a) {
    (void)context;
    if (a->value.kind == EXPR_STR && slice_is(a->name, "hatch"))
        return (struct slice_option){true, a->value.str.text};
    return (struct slice_option){};
}

// dataset.rs:313-315
struct slice_syntax_span_pair_list dataset_data_words(const struct ast_file *file) {
    return dataset_attr_words(file, dataset_data_pick, nullptr);
}

// dataset.rs:321-326
struct slice_syntax_span_pair_list dataset_hatch_words(const struct ast_file *file) {
    return dataset_attr_words(file, dataset_hatch_pick, nullptr);
}

static void dataset_attr_walk(struct ast_node_list nodes, struct slice_syntax_span_pair_list *out,
                              struct slice_option (*pick)(void *context, const struct ast_attr *),
                              void *context) {
    for (uint32_t i = 0; i < nodes.count; i++) {
        const struct ast_node *n = &nodes.at[i];
        if (n->kind == AST_NODE_ELEMENT) {
            for (uint32_t j = 0; j < n->element.attrs.count; j++) {
                const struct ast_attr *a = &n->element.attrs.at[j];
                struct slice_option w = pick(context, a);
                if (w.some)
                    PUSH(out, ((struct slice_syntax_span_pair){w.value, a->span}));
            }
            dataset_attr_walk(n->element.children, out, pick, context);
        } else {
            EACH (kids, ast_node_child_lists(n))
                dataset_attr_walk(*kids, out, pick, context);
        }
    }
}

// dataset.rs:328-355
static struct slice_syntax_span_pair_list dataset_attr_words(
    const struct ast_file *file, struct slice_option (*pick)(void *context, const struct ast_attr *),
    void *context) {
    struct slice_syntax_span_pair_list out = {};
    for (uint32_t i = 0; i < file->components.count; i++)
        dataset_attr_walk(file->components.at[i].view, &out, pick, context);
    return out;
}

// dataset.rs:361-380
struct lower_error_option dataset_hatch_refusal(struct slice tag, const struct ast_attr *a) {
    if (native_is_module_tag(tag))
        return (struct lower_error_option){
            true,
            {TEXT("lower-hatch-module"),
             format("`{}` is a module view, already the module's own: it takes no `hatch`", tag), a->span}};
    if (a->value.kind == EXPR_STR) {
        struct slice w = a->value.str.text;
        if (dataset_is_word(w))
            return (struct lower_error_option){};
        return (struct lower_error_option){
            true,
            {TEXT("lower-hatch-word"),
             format("`hatch=\"{}\"` is not a word: lowercase words of letters and digits joined by `-`", w),
             a->span}};
    }
    return (struct lower_error_option){true,
                                       {TEXT("lower-hatch-value"),
                                        TEXT("`hatch` takes a literal word, never a binding: the build "
                                             "decides which nodes leave the fast path"),
                                        a->span}};
}

// dataset.rs:382-395
struct lower_error_option dataset_gesture_refusal(struct slice tag, const struct ast_attr *a) {
    if (slice_is(tag, "head"))
        return (struct lower_error_option){
            true, {TEXT("lower-attr-tag"), TEXT("`head` takes no `gesture` declaration"), a->span}};
    struct gesture_error_option e = dataset_gesture_error(&a->value, false);
    if (!e.some)
        return (struct lower_error_option){};
    return (struct lower_error_option){
        true,
        {TEXT("lower-gesture-spec"),
         format("`gesture` declaration refused: {}", gesture_error_text(&e.value)), a->span}};
}

// dataset.rs:399-412
// The first refusal among the literals that a gesture is or chooses from. A choice can be an
// empty text, which is no gesture.
static struct gesture_error_option dataset_gesture_error(const struct expr *value, bool choice) {
    switch (value->kind) {
    case EXPR_STR: {
        if (choice && !value->str.text.length)
            return (struct gesture_error_option){};
        struct gesture_dsl dsl = {};
        struct gesture_error error = {};
        if (dsl_parse_gesture_dsl(value->str.text, &dsl, &error))
            return (struct gesture_error_option){};
        return (struct gesture_error_option){true, error};
    }
    case EXPR_TERNARY: {
        struct gesture_error_option yes = dataset_gesture_error(value->ternary.yes, true);
        return yes.some ? yes : dataset_gesture_error(value->ternary.no, true);
    }
    case EXPR_MATCH: {
        struct gesture_error_option some = dataset_gesture_error(value->match.some, true);
        return some.some ? some : dataset_gesture_error(value->match.none, true);
    }
    case EXPR_ENUM_MATCH:
        EACH (arm, value->enum_match.arms) {
            struct gesture_error_option e = dataset_gesture_error(&arm->body, true);
            if (e.some)
                return e;
        }
        return (struct gesture_error_option){};
    default:
        return (struct gesture_error_option){};
    }
}

// dataset.rs:431-444
struct ast_attr_option dataset_pan_switch(const struct ast_attr *a) {
    struct expr_ref_handler_switch_option_pair handler = syntax_switched_handler(a->name, &a->value);
    if (!handler.second.some)
        return (struct ast_attr_option){};
    struct handler_switch sw = handler.second.value;
    struct expr off = {EXPR_STR, .str = {TEXT("none"), a->span}};
    struct expr on = {EXPR_NONE, .none = a->span};
    struct expr yes = sw.off ? off : on;
    struct expr no = sw.off ? on : off;
    struct ast_attr out = ast_attr_clone(a);
    out.value =
        (struct expr){EXPR_TERNARY, .ternary = {BOX(expr_clone(sw.condition)), BOX(yes), BOX(no), a->span}};
    return (struct ast_attr_option){true, out};
}

// dataset.rs:509-516
struct slice_option dataset_part_key(struct slice name) {
    struct slice_option key = part_colors_key(name);
    if (key.some)
        return key;
    for (uint32_t i = 0; i < PAINT_PARTS.count; i++)
        if (slice_equal(PAINT_PARTS.at[i].first, name))
            return (struct slice_option){true, PAINT_PARTS.at[i].second};
    return (struct slice_option){};
}

// The text has none of the characters a declaration cannot hold, and no control character.
static bool dataset_plain_css(struct slice value) {
    uint32_t offset = 0;
    while (offset < value.length) {
        uint32_t code = next_code_point(value, &offset);
        if (code == '"' || code == '\\' || code == '<' || code == '>' || is_control(code))
            return false;
    }
    return true;
}

// dataset.rs:519-556
bool dataset_part_value(struct slice property, struct slice value) {
    if (slice_is(property, "-exact-block-handles"))
        return slice_is(value, "true");
    if (slice_is(property, "-exact-pan-start"))
        return slice_is(value, "auto") || dataset_pan_start_band(value);
    if (slice_is(property, "frame-sizing"))
        return slice_is(value, "auto") || slice_is(value, "content-height");
    if (slice_is(property, "transition")) {
        struct transitions transitions = {};
        struct parse_error ignored = {};
        if (!dataset_plain_css(value) || !transitions_parse(value, &transitions, &ignored))
            return false;
        return transitions.value.count == 1
               && transitions.value.at[0].property.kind == TRANSITION_PROPERTY_PROPERTY
               && transitions.value.at[0].property.property == PROPERTY_PROPERTY_BOX_SHADOW
               && transitions.value.at[0].timing.kind == TIMING_FUNCTION_EASING;
    }
    if (slice_is(property, "box-shadow")) {
        struct box_shadows shadows = {};
        struct slice ignored = {};
        return dataset_plain_css(value) && box_shadows_check(value, &shadows, &ignored);
    }
    if (slice_is(property, "background-color")) {
        if (!value.length || value.at[0] != '#' || (value.length != 7 && value.length != 9))
            return false;
        for (uint32_t i = 1; i < value.length; i++)
            if (!is_ascii_hex((unsigned char)value.at[i]))
                return false;
        return true;
    }
    if (slice_in(property, "border-width", "border-radius", "height", "width")) {
        struct slice pixels = value;
        (void)slice_strip_suffix(value, TEXT("px"), &pixels);
        if (!pixels.length)
            return false;
        uint32_t n = 0;
        for (uint32_t i = 0; i < pixels.length; i++) {
            uint32_t digit = (unsigned char)pixels.at[i];
            if (!is_ascii_digit(digit))
                return false;
            n = n * 10 + (digit - '0');
            if (n > UINT16_MAX)
                return false;
        }
        return true;
    }
    if (slice_is(property, "backdrop-filter")) {
        struct slice rest = {}, s = {};
        if (!slice_strip_prefix(value, TEXT("blur("), &rest) || !slice_strip_suffix(rest, TEXT("px)"), &s))
            return false;
        if (!s.length || s.at[s.length - 1] == '.')
            return false;
        for (uint32_t i = 0; i < s.length; i++)
            if (!is_ascii_digit((unsigned char)s.at[i]) && s.at[i] != '.')
                return false;
        float n = 0;
        struct parse_float_error error = {};
        if (!num_parse_f32(s, &n, &error))
            return false;
        return n >= 0.0f && n <= 64.0f;
    }
    return false;
}

// dataset.rs:559-571
// A side of the box, a space and a positive length in pixels.
static bool dataset_pan_start_band(struct slice value) {
    struct slice side = {}, length = {}, n = {};
    if (!slice_split_once(value, TEXT(" "), &side, &length))
        return false;
    if (!slice_in(side, "left", "right", "top", "bottom", "inline-start", "inline-end"))
        return false;
    if (!slice_strip_suffix(length, TEXT("px"), &n))
        return false;
    if (!n.length || !is_ascii_digit((unsigned char)n.at[0])
        || !is_ascii_digit((unsigned char)n.at[n.length - 1]))
        return false;
    for (uint32_t i = 0; i < n.length; i++)
        if (!is_ascii_digit((unsigned char)n.at[i]) && n.at[i] != '.')
            return false;
    float f = 0;
    struct parse_float_error error = {};
    return num_parse_f32(n, &f, &error) && f > 0 && isfinite(f);
}
