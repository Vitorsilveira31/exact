// host/svg-file/src/lower.rs
#include "svg-file.h"

// What the text of an attribute warning is built from (lower.rs:524-577).
struct attribute_warning {
    struct slice tag;
    struct slice name;
    struct style_value value;
};

static struct slice font_family_warning(void *context) {
    const struct attribute_warning *w = context;
    return format("`font-family=\"{}\"` on `<{}>` is not a font family list", lower_clip(&w->value), w->tag);
}

static struct slice value_not_taken_warning(void *context) {
    const struct attribute_warning *w = context;
    return format("`{}=\"{}\"` on `<{}>` is not a value the row takes", w->name, lower_clip(&w->value),
                  w->tag);
}

static struct slice external_reference_warning(void *context) {
    const struct attribute_warning *w = context;
    return format("`{}` on `<{}>` is an external reference and is dropped from an SVG image", w->name,
                  w->tag);
}

static struct slice unknown_attribute_warning(void *context) {
    const struct attribute_warning *w = context;
    return format("`{}` on `<{}>` is not an attribute this host draws", w->name, w->tag);
}

// Sets `name` to `value` in `merged`: an earlier entry of the same name keeps its place and takes the new value.
static void merge_put(struct slice_slice_pair_list *merged, struct slice name, struct slice value) {
    EACH (pair, *merged)
        if (slice_equal(pair->first, name)) {
            pair->second = value;
            return;
        }
    PUSH(merged, ((struct slice_slice_pair){name, value}));
}

// The presentation attributes, the sheet's matching rules and `style=""`, each later one overriding, into
// `merged` (lower.rs:418-489).
static bool cascade_attributes(struct svg_file_lower_lowerer *self, struct slice tag,
                               struct slice_slice_pair_list attrs, size_t line,
                               struct slice_slice_pair_list *merged, struct svg_file_error *error) {
    struct slice_option style_attr = {};
    struct slice_option class = {};
    struct slice_option element_id = {};
    bool plain_href = false;
    EACH (attr, attrs)
        plain_href = plain_href || slice_is(attr->first, "href");
    EACH (attr, attrs) {
        struct slice name = attr->first;
        struct slice value = attr->second;
        struct slice key = name;
        // A plain `href` wins over `xlink:href` (SVG 2 §16.1.6).
        if (slice_is(name, "xlink:href")) {
            if (plain_href)
                continue;
            key = TEXT("href");
        } else if (slice_starts(name, TEXT("xmlns")) || slice_in(name, "xml:space", "xml:lang", "xml:base")) {
            continue;
        } else if (slice_contains(name, TEXT(":"))) {
            continue;
        }
        if (slice_is(key, "style")) {
            style_attr = (struct slice_option){true, value};
        } else if (slice_is(key, "class")) {
            class = (struct slice_option){true, value};
        } else if (slice_is(key, "id")) {
            element_id = (struct slice_option){true, value};
            merge_put(merged, TEXT("id"), value);
        } else {
            merge_put(merged, key, value);
        }
    }
    struct slice_list classes = {};
    if (class.some)
        classes = slice_split_whitespace(class.value);
    struct size_slice_pair_list matched = {};
    enum css_limit limit = {};
    if (!css_sheet_matching(&self->sheet, tag, element_id, classes, &self->style_work, &matched, &limit)) {
        *error = svg_file_error_at(line, css_limit_text(limit));
        return false;
    }
    struct slice_slice_pair_list winners = css_sheet_winners(&self->sheet, matched);
    if (!css_charge_applied(winners, &self->style_applied, &limit)) {
        *error = svg_file_error_at(line, css_limit_text(limit));
        return false;
    }
    EACH (pair, winners)
        merge_put(merged, pair->first, pair->second);
    if (style_attr.some) {
        struct slice_slice_pair_list declarations = css_declarations(style_attr.value);
        EACH (pair, declarations)
            merge_put(merged, pair->first, pair->second);
    }
    return true;
}

// Sets a finite text that reads as a number on the row, as a unitless length, and gives the number (lower.rs:548-562).
static bool unitless_number(struct style_props *patch, enum generated_style_id row, struct style_value value,
                            double *out) {
    double n = 0;
    struct parse_float_error parse = {};
    if (value.kind != STYLE_VALUE_TEXT || !num_parse_f64(value.text, &n, &parse) || !isfinite(n))
        return false;
    struct style_value number = {.kind = STYLE_VALUE_NUMBER, .number = n};
    struct style_value_error refused = {};
    if (!style_props_set_dynamic(patch, row, &number, &refused))
        return false;
    *out = n;
    return true;
}

// lower.rs:394-414
bool svg_file_lower_lowerer_text_child(struct svg_file_lower_lowerer *self, struct slice text, size_t line,
                                       uint32_t *out, struct svg_file_error *error) {
    self->elements++;
    if (self->elements > MAX_ELEMENTS) {
        *error = svg_file_error_at(line, format("more than {} elements", (size_t)MAX_ELEMENTS));
        return false;
    }
    uint32_t id = self->next;
    self->next++;
    PUSH(&self->ops,
         ((struct svg_op){.kind = SVG_OP_CREATE_VIEW, .create_view = {id, GENERATED_NODE_TYPE_SVG_T_SPAN}}));
    PUSH(&self->ops,
         ((struct svg_op){.kind = SVG_OP_SET_PROP,
                          .set_prop = {id, GENERATED_PROP_ID_TEXT, {.kind = PROP_VALUE_STR, .str = text}}}));
    *out = id;
    return true;
}

// lower.rs:418-604
bool svg_file_lower_lowerer_attributes(struct svg_file_lower_lowerer *self, uint32_t id, struct slice tag,
                                       struct slice_slice_pair_list attrs, uint16_t inherited_weight,
                                       size_t line, uint16_t *out, struct svg_file_error *error) {
    struct slice_slice_pair_list merged = {};
    if (!cascade_attributes(self, tag, attrs, line, &merged, error))
        return false;
    struct style_props patch = {};
    bool styled = false;
    EACH (pair, merged) {
        struct slice name = pair->first;
        if (slice_is(name, "font-weight")) {
            struct slice keyword = slice_ascii_lower(slice_trim(pair->second));
            if (slice_in(keyword, "bolder", "lighter")) {
                struct svg_op op = {.kind = SVG_OP_SET_PROP,
                                    .set_prop = {id,
                                                 GENERATED_PROP_ID_SVG_RELATIVE_FONT_WEIGHT,
                                                 {.kind = PROP_VALUE_STR, .str = keyword}}};
                PUSH(&self->ops, op);
            }
        }
        struct slice value = values_presentation(name, pair->second, inherited_weight);
        if (slice_is(name, "font-family")) {
            struct bool_slice_pair_list_option family = values_families(value);
            if (family.some) {
                bool fresh = false;
                uint16_t *slot = bool_slice_pair_list_u16_map_entry(
                    &self->font_ids, bool_slice_pair_list_clone(family.value), &fresh);
                if (fresh) {
                    *slot = (uint16_t)(self->fonts.count + 8);
                    PUSH(&self->fonts, family.value);
                }
                struct style_value index = {.kind = STYLE_VALUE_NUMBER, .number = *slot};
                struct style_value_error refused = {};
                style_props_set_dynamic(&patch, GENERATED_STYLE_ID_FONT_FAMILY, &index, &refused);
                styled = true;
                continue;
            }
            struct style_value text = {.kind = STYLE_VALUE_TEXT, .text = value};
            if (!style_value_text_unsets(value, GENERATED_STYLE_ID_FONT_FAMILY)
                && !slice_is_ignore_case(value, "initial")) {
                struct attribute_warning warning = {tag, name, text};
                svg_file_lower_lowerer_warn(self, font_family_warning, &warning);
                continue;
            }
        }
        struct lower_attr attr = svg_file_lower_lowerer_attribute(
            self, tag, name, value, slice_in(tag, "text", "tspan"), slice_starts(tag, TEXT("fe")));
        switch (attr.kind) {
        case LOWER_ATTR_PROP: {
            struct svg_op op = {.kind = SVG_OP_SET_PROP, .set_prop = {id, attr.prop.id, attr.prop.value}};
            PUSH(&self->ops, op);
            break;
        }
        case LOWER_ATTR_STYLE: {
            struct style_value_error refused = {};
            double number = 0;
            if (style_props_set_dynamic(&patch, attr.style.id, &attr.style.value, &refused)) {
                self->observe(self->observe_context, id, attr.style.id, &attr.style.value);
                styled = true;
            } else if (unitless_number(&patch, attr.style.id, attr.style.value, &number)) {
                struct style_value as_number = {.kind = STYLE_VALUE_NUMBER, .number = number};
                self->observe(self->observe_context, id, attr.style.id, &as_number);
                styled = true;
            } else {
                struct attribute_warning warning = {tag, name, attr.style.value};
                svg_file_lower_lowerer_warn(self, value_not_taken_warning, &warning);
            }
            break;
        }
        case LOWER_ATTR_IGNORED:
            break;
        case LOWER_ATTR_EXTERNAL_REFERENCE: {
            struct attribute_warning warning = {tag, name, {}};
            svg_file_lower_lowerer_warn(self, external_reference_warning, &warning);
            break;
        }
        case LOWER_ATTR_UNKNOWN: {
            struct attribute_warning warning = {tag, name, {}};
            svg_file_lower_lowerer_warn(self, unknown_attribute_warning, &warning);
            break;
        }
        }
    }
    if (slice_in(tag, "svg", "symbol", "marker")) {
        // The tag's fixed rows, as the compiler sets them: these viewports clip to their box.
        struct style_value hidden = {.kind = STYLE_VALUE_TEXT, .text = TEXT("hidden")};
        struct style_value_error refused = {};
        style_props_set_dynamic(&patch, GENERATED_STYLE_ID_OVERFLOW_X, &hidden, &refused);
        style_props_set_dynamic(&patch, GENERATED_STYLE_ID_OVERFLOW_Y, &hidden, &refused);
        styled = true;
    }
    uint16_t weight = style_mask_has(patch.mask, GENERATED_STYLE_ID_FONT_WEIGHT)
                          ? style_props_deref(&patch)->font_weight
                          : inherited_weight;
    if (styled) {
        struct svg_op op = {.kind = SVG_OP_SET_STYLE, .set_style = {id, BOX(patch)}};
        PUSH(&self->ops, op);
    }
    *out = weight;
    return true;
}

// lower.rs:607-712
struct lower_attr svg_file_lower_lowerer_attribute(const struct svg_file_lower_lowerer *self,
                                                   struct slice tag, struct slice name, struct slice value,
                                                   bool in_text, bool is_fe) {
    (void)self;
    value = slice_trim(value);
    // The compiler's renames: a text's positions and a primitive's own numbers are props under other names,
    // since the plain names are rows.
    if (in_text) {
        if (slice_is(name, "x"))
            name = TEXT("textX");
        else if (slice_is(name, "y"))
            name = TEXT("textY");
        else if (slice_is(name, "dx"))
            name = TEXT("textDx");
        else if (slice_is(name, "dy"))
            name = TEXT("textDy");
    } else if (is_fe) {
        bool light = slice_ends(tag, TEXT("Light"));
        if (slice_is(name, "dx"))
            name = TEXT("feDx");
        else if (slice_is(name, "dy"))
            name = TEXT("feDy");
        else if (slice_is(name, "scale"))
            name = TEXT("feScale");
        else if (slice_is(name, "radius"))
            name = TEXT("feRadius");
        else if (slice_is(name, "order"))
            name = TEXT("feOrder");
        else if (light && slice_is(name, "x"))
            name = TEXT("lightX");
        else if (light && slice_is(name, "y"))
            name = TEXT("lightY");
        else if (light && slice_is(name, "z"))
            name = TEXT("lightZ");
    }
    if (slice_in(name, "requiredExtensions", "requiredFeatures", "systemLanguage", "version", "baseProfile",
                 "xml:space", "lang", "tabindex", "role", "focusable", "aria-hidden", "aria-label",
                 "data-name", "externalResourcesRequired", "class"))
        return (struct lower_attr){.kind = LOWER_ATTR_IGNORED};
    if (slice_is(name, "href")) {
        // A reference into this file; anything else is external and dropped, as a browser drops it from a picture.
        if (slice_starts(value, TEXT("#")))
            return (struct lower_attr){
                .kind = LOWER_ATTR_PROP,
                .prop = {GENERATED_PROP_ID_HREF, {.kind = PROP_VALUE_STR, .str = value}}};
        if (value.length == 0)
            return (struct lower_attr){.kind = LOWER_ATTR_IGNORED};
        return (struct lower_attr){.kind = LOWER_ATTR_EXTERNAL_REFERENCE};
    }
    struct generated_prop_id_option prop = generated_prop_id_from_name(name);
    if (prop.some) {
        struct prop_value typed = {};
        switch (generated_prop_id_kind(prop.value)) {
        case PROP_KIND_STR:
            typed = (struct prop_value){.kind = PROP_VALUE_STR, .str = value};
            break;
        case PROP_KIND_FLOAT: {
            double n = 0;
            struct parse_float_error parse = {};
            if (!num_parse_f64(value, &n, &parse) || !isfinite(n))
                return (struct lower_attr){.kind = LOWER_ATTR_UNKNOWN};
            typed = (struct prop_value){.kind = PROP_VALUE_FLOAT, .float_ = n};
            break;
        }
        case PROP_KIND_INT: {
            int64_t n = 0;
            if (!slice_i64(value, &n))
                return (struct lower_attr){.kind = LOWER_ATTR_UNKNOWN};
            typed = (struct prop_value){.kind = PROP_VALUE_INT, .int_ = n};
            break;
        }
        case PROP_KIND_BOOL:
            typed = (struct prop_value){.kind = PROP_VALUE_BOOL, .bool_ = slice_is(value, "true")};
            break;
        }
        return (struct lower_attr){.kind = LOWER_ATTR_PROP, .prop = {prop.value, typed}};
    }
    struct slice field = {};
    if (slice_is(name, "color"))
        field = TEXT("text_color");
    else if (slice_is(name, "mask"))
        field = TEXT("svg_mask");
    else
        field = slice_replace(name, TEXT("-"), TEXT("_"));
    struct generated_style_id_option row = generated_style_id_from_name(field);
    if (!row.some)
        return (struct lower_attr){.kind = LOWER_ATTR_UNKNOWN};
    // A geometry attribute is a unitless number (`y="46"`), which the row's CSS grammar would refuse; a
    // percentage is its own value.
    bool geometry = slice_in(name, "x", "y", "rx", "ry", "cx", "cy", "r", "width", "height");
    if (geometry) {
        double n = 0;
        struct parse_float_error parse = {};
        if (num_parse_f64(value, &n, &parse) && isfinite(n))
            return (struct lower_attr){.kind = LOWER_ATTR_STYLE,
                                       .style = {row.value, {.kind = STYLE_VALUE_NUMBER, .number = n}}};
        struct slice percent = {};
        if (slice_strip_suffix(value, TEXT("%"), &percent) && num_parse_f64(slice_trim(percent), &n, &parse))
            return (struct lower_attr){.kind = LOWER_ATTR_STYLE,
                                       .style = {row.value, {.kind = STYLE_VALUE_PERCENT, .percent = n}}};
    }
    return (struct lower_attr){.kind = LOWER_ATTR_STYLE,
                               .style = {row.value, {.kind = STYLE_VALUE_TEXT, .text = value}}};
}

// lower.rs:723-728
struct slice lower_value_text(const struct style_value *value) {
    if (value->kind == STYLE_VALUE_TEXT)
        return value->text;
    return (struct slice){};
}

// lower.rs:730-744
struct slice lower_clip(const struct style_value *value) {
    struct slice text = {};
    switch (value->kind) {
    case STYLE_VALUE_TEXT:
        text = value->text;
        break;
    case STYLE_VALUE_NUMBER:
        text = format("{}", value->number);
        break;
    case STYLE_VALUE_PERCENT:
        text = format("{}%", value->percent);
        break;
    case STYLE_VALUE_AUTO:
        text = TEXT("auto");
        break;
    case STYLE_VALUE_VEC2:
        text = format("{} {}", value->vec2.x, value->vec2.y);
        break;
    }
    // By characters: a byte slice inside one (a CJK family name) would split it.
    uint32_t offset = 0;
    for (size_t n = 0; offset < text.length; n++) {
        uint32_t start = offset;
        next_code_point(text, &offset);
        if (n == 40)
            return format("{}…", slice_to(text, start));
    }
    return text;
}
