// contract/lower/src/icon_svg.rs
#include "lower.h"

#define FIX_SHAPE                                                                                            \
    TEXT("convert it to a `<path>` (an editor's Object to Path; `<rect x=\"2\" y=\"2\" width=\"20\" "        \
         "height=\"20\"/>` is `<path d=\"M2 2h20v20H2Z\"/>`)")
#define FIX_STYLE                                                                                            \
    TEXT("write the paint as attributes (`fill=\"currentColor\"`, `fill-rule=\"evenodd\"`) and drop the "    \
         "`style` attribute or the `<style>` block: a template reads neither")
#define FIX_PLAIN                                                                                            \
    TEXT("remove it: a template is plain SVG, its elements and attributes unprefixed in the root's default " \
         "namespace (`xmlns=\"http://www.w3.org/2000/svg\"`), with no CDATA or DOCTYPE")
#define FIX_VALUE                                                                                            \
    TEXT("write `fill` as `currentColor`, `none`, `#rgb` or `#rrggbb`, and `fill-rule` as `nonzero` or "     \
         "`evenodd`, exactly")
#define FIX_COLOR                                                                                            \
    TEXT("remove `color`: a template is drawn in the host's colour; write `fill=\"currentColor\"`")

// The `Open` of the stack: what an element passes its children.
struct icon_svg_open {
    struct slice_option fill, stroke, color, rule;
    bool in_defs;
};
LIST(icon_svg_open_list, struct icon_svg_open);

// A property's winning declaration so far, `Option<(bool, String)>`.
struct icon_svg_won {
    bool some, important;
    struct slice value;
};

static struct slice icon_svg_fix_lost(struct slice property);
static struct slice_slice_pair_option icon_svg_attribute_refused(struct slice_slice_pair_list attrs);
static bool icon_svg_path_data(struct slice d);

// Trim the ASCII whitespace of `trim_matches(|c| c.is_ascii_whitespace())`.
static struct slice icon_svg_trim_ascii(struct slice a) {
    return slice_trim_of(a, TEXT(" \t\n\f\r"));
}

static bool icon_svg_ascii(struct slice a) {
    for (uint32_t i = 0; i < a.length; i++)
        if ((uint8_t)a.at[i] >= 0x80)
            return false;
    return true;
}

// Three or six hexadecimal digits.
static bool icon_svg_hex(struct slice h) {
    if (h.length != 3 && h.length != 6)
        return false;
    for (uint32_t i = 0; i < h.length; i++)
        if (!is_ascii_hex((uint8_t)h.at[i]))
            return false;
    return true;
}

// The value of the first attribute called `name`, raw.
static struct slice_option icon_svg_attr(struct slice_slice_pair_list attrs, struct slice name) {
    EACH (attr, attrs) {
        if (slice_equal(attr->first, name))
            return (struct slice_option){true, attr->second};
    }
    return (struct slice_option){};
}

static struct slice_option icon_svg_or(struct slice_option a, struct slice_option b) {
    return a.some ? a : b;
}

// The text of a length without the `px` units it may end with, as `trim_end_matches("px")`.
static struct slice icon_svg_without_px(struct slice length) {
    struct slice rest = {};
    while (slice_strip_suffix(length, TEXT("px"), &rest))
        length = rest;
    return length;
}

// icon_svg.rs:29-37
// The fix for a property a template loses.
static struct slice icon_svg_fix_lost(struct slice property) {
    if (slice_is(property, "transform"))
        return TEXT(
            "apply the transform to the path's coordinates and remove it (an editor's Object to Path, "
            "or SVGO's `convertTransform`, does)");
    if (slice_is(property, "fill-rule"))
        return TEXT(
            "write `nonzero` or `evenodd`, the same on every path: a template fills its paths by one rule "
            "(for nonzero, a hole is drawn in the opposite direction to its outline; an editor's path union "
            "or Combine makes it so)");
    if (slice_in(property, "opacity", "fill-opacity"))
        return TEXT("remove it: the host paints the shape opaque, in the text's colour");
    if (slice_in(property, "display", "visibility"))
        return TEXT("delete the hidden element");
    return TEXT("remove it, cutting the shape itself instead (an editor's Intersect or Difference)");
}

// The properties a template loses when they are set, in the order the Rust looks for them.
static const struct slice LOST_PROPERTIES[] = {
    TEXT("transform"), TEXT("fill-rule"), TEXT("opacity"), TEXT("fill-opacity"), TEXT("clip-path"),
    TEXT("mask"),      TEXT("filter"),    TEXT("display"), TEXT("visibility"),
};

// Whether a property's value is one that a template loses.
static bool icon_svg_loses(struct slice property, struct slice v) {
    if (slice_is(property, "fill-rule"))
        return !slice_in(v, "nonzero", "evenodd", "inherit");
    if (slice_in(property, "opacity", "fill-opacity")) {
        double o = 0;
        return !slice_f64(v, &o) || o < 1.0;
    }
    if (slice_is(property, "display"))
        return slice_is(v, "none");
    if (slice_is(property, "visibility"))
        return !slice_is(v, "visible");
    return !slice_is(v, "none");
}

// The first of the lost properties that the element sets to a value a template loses.
static struct slice_option icon_svg_first_lost(struct slice_slice_pair_list attrs) {
    for (uint32_t i = 0; i < sizeof LOST_PROPERTIES / sizeof LOST_PROPERTIES[0]; i++) {
        struct slice_option value = icon_svg_property(attrs, LOST_PROPERTIES[i]);
        if (value.some && icon_svg_loses(LOST_PROPERTIES[i], value.value))
            return (struct slice_option){true, LOST_PROPERTIES[i]};
    }
    return (struct slice_option){};
}

// icon_svg.rs:74-96
// A presentation attribute a template reads, and its value refused unless it is one of the few a
// template takes, exactly (C2, closed): `fill` is `currentColor`, `none`, `#rgb` or `#rrggbb`;
// `fill-rule` is `nonzero` or `evenodd`; case as before, ASCII whitespace trimmed, no other
// character, keyword (`inherit`) or function. `color` is refused whatever it says. The survey
// behind the list: the repo's template SVGs write `fill` as `currentColor` or `none` (and an
// avatar picture `#999`), and no `fill-rule`, `color` or `black`.
static struct slice_slice_pair_option icon_svg_attribute_refused(struct slice_slice_pair_list attrs) {
    EACH (attr, attrs) {
        struct slice value = icon_svg_trim_ascii(attr->second);
        struct slice lower = slice_ascii_lower(value);
        if (slice_is(attr->first, "color"))
            return (struct slice_slice_pair_option){true,
                                                    {format("`color=\"{}\"`", attr->second), FIX_COLOR}};
        bool read = true;
        if (slice_is(attr->first, "fill")) {
            struct slice hex = {};
            read = icon_svg_ascii(value)
                   && (slice_in(lower, "currentcolor", "none")
                       || (slice_strip_prefix(lower, TEXT("#"), &hex) && icon_svg_hex(hex)));
        } else if (slice_is(attr->first, "fill-rule")) {
            read = icon_svg_ascii(value) && slice_in(lower, "nonzero", "evenodd");
        }
        if (!read)
            return (struct slice_slice_pair_option){
                true,
                {format("`{}=\"{}\"`, not a value a template reads", attr->first, attr->second), FIX_VALUE}};
    }
    return (struct slice_slice_pair_option){};
}

// icon_svg.rs:136-146
// Whether a declared value is `!important`, in any case and with space after the `!` as CSS
// reads it, and the value lowercase without it.
struct bool_slice_pair icon_svg_importance(struct slice v) {
    struct slice lower = slice_ascii_lower(slice_trim(v));
    struct slice before = {}, rest = {};
    if (slice_strip_suffix(lower, TEXT("important"), &before)
        && slice_strip_suffix(slice_trim_end(before), TEXT("!"), &rest))
        return (struct bool_slice_pair){true, slice_trim(rest)};
    return (struct bool_slice_pair){false, lower};
}

// icon_svg.rs:129-132
// A paint's value, lowercase, without `!important`.
struct slice icon_svg_clean(struct slice v) {
    return icon_svg_importance(v).second;
}

// icon_svg.rs:101-127
// A property's value on an element: its `style` declaration first, else its presentation
// attribute (SVG's cascade). A declaration's `!important` is CSS's; a presentation attribute
// takes no `!important` (`fill-rule="evenodd !important"` is invalid), so its value is kept whole.
struct slice_option icon_svg_property(struct slice_slice_pair_list attrs, struct slice name) {
    // The last declaration wins, an `!important` one over any other.
    struct icon_svg_won won = {};
    struct slice_option style = icon_svg_attr(attrs, TEXT("style"));
    if (style.some) {
        struct slice_list declarations = slice_split(style.value, TEXT(";"));
        EACH (declaration, declarations) {
            struct slice key = {}, value = {};
            if (!slice_split_once(*declaration, TEXT(":"), &key, &value))
                continue;
            // A property's name in any case, as CSS reads it.
            if (!slice_equal_ignore_case(slice_trim(key), name))
                continue;
            struct bool_slice_pair declared = icon_svg_importance(value);
            if (won.some && won.important && !declared.first)
                continue;
            won = (struct icon_svg_won){true, declared.first, declared.second};
        }
    }
    if (won.some)
        return (struct slice_option){true, won.value};
    struct slice_option attr = icon_svg_attr(attrs, name);
    if (!attr.some)
        return (struct slice_option){};
    return (struct slice_option){true, slice_ascii_lower(slice_trim(attr.value))};
}

// icon_svg.rs:148-153
// Whether `d` is path data alone, so it travels in the source form.
static bool icon_svg_path_data(struct slice d) {
    for (uint32_t i = 0; i < d.length; i++) {
        uint8_t c = d.at[i];
        bool path_byte =
            is_ascii_digit(c) || is_ascii_space(c)
            || slice_contains(TEXT("MmZzLlHhVvCcSsQqTtAaEe.,+-"), (struct slice){(const char *)&c, 1});
        if (!path_byte)
            return false;
    }
    return true;
}

// The reason held in `context`, for `icon_svg_note`.
static struct slice_slice_pair icon_svg_reason_of(void *context) {
    return *(struct slice_slice_pair *)context;
}

// icon_svg.rs:159-164
// Add a reason to `why`, once.
void icon_svg_note(struct slice_slice_pair_list *why, struct slice_slice_pair (*reason)(void *context),
                   void *context) {
    struct slice_slice_pair said = reason(context);
    EACH (r, *why) {
        if (slice_equal(r->first, said.first))
            return;
    }
    PUSH(why, said);
}

// Add a reason whose text is built already, with its fix.
static void icon_svg_say(struct slice_slice_pair_list *why, struct slice said, struct slice fix) {
    struct slice_slice_pair reason = {said, fix};
    icon_svg_note(why, icon_svg_reason_of, &reason);
}

// The pieces of a viewBox between spaces and commas, without the empty ones.
static struct slice_list icon_svg_split_numbers(struct slice text) {
    struct slice_list pieces = {};
    uint32_t start = 0;
    for (uint32_t i = 0; i <= text.length; i++) {
        if (i < text.length && text.at[i] != ' ' && text.at[i] != ',')
            continue;
        if (i > start)
            PUSH(&pieces, slice_range(text, start, i));
        start = i + 1;
    }
    return pieces;
}

// The 1-based places of the paths whose fill rule is `odd`, joined by `, `.
static struct slice icon_svg_places(struct bool_list rules, bool odd) {
    struct slice_list places = {};
    for (uint32_t i = 0; i < rules.count; i++)
        if (rules.at[i] == odd)
            PUSH(&places, format("{}", i + 1));
    return slice_join(places, TEXT(", "));
}

// icon_svg.rs:167-438
// Read `text` as an icon's SVG, or why it is none.
bool icon_svg_read(struct slice text, struct svg *out, struct slice *error) {
    // Every reason it is no template, so one build names each fix.
    struct slice_option view_box = {};
    struct slice_option fill = {};
    struct slice_slice_pair_list why = {};
    struct slice_list paths = {};
    // Each path's fill rule after the cascade, in order: `true` even-odd.
    struct bool_list rules = {};
    struct icon_svg_open_list stack = {};
    struct xml_tokens tokens = {};
    struct svg_file_error xml_error = {};
    if (!xml_tokenize(text, &tokens, &xml_error)) {
        struct builder b = {};
        svg_file_error_put(&b, &xml_error);
        *error = built(&b);
        return false;
    }
    if (tokens.has_cdata)
        icon_svg_say(&why, TEXT("it has a CDATA section"), FIX_PLAIN);
    if (tokens.has_doctype)
        icon_svg_say(&why, TEXT("it has a DOCTYPE"), FIX_PLAIN);
    EACH (event, tokens.events) {
        if (event->kind == EVENT_END) {
            POP(&stack);
            continue;
        }
        if (event->kind == EVENT_TEXT)
            continue;
        struct slice name = event->start.name;
        struct slice_slice_pair_list attrs = event->start.attrs;
        bool empty = event->start.empty;
        // Namespaces (C2, the last gaps): a prefixed element or attribute,
        // or any namespace declaration but the root's default SVG one, is no
        // template (`<s:style xmlns:s=…>`, `<g xmlns="…xhtml">`). No repo
        // template uses another (none writes `xlink`).
        if (slice_contains(name, TEXT(":")))
            icon_svg_say(&why, format("its `<{}>` has a namespace prefix", name), FIX_PLAIN);
        EACH (attr, attrs) {
            struct slice k = attr->first, v = attr->second;
            bool root_svg = stack.count == 0 && slice_is(name, "svg") && slice_is(k, "xmlns")
                            && slice_is(v, "http://www.w3.org/2000/svg");
            if ((slice_is(k, "xmlns") || slice_starts(k, TEXT("xmlns:"))) && !root_svg) {
                icon_svg_say(&why, format("its `<{}>` declares `{}=\"{}\"`", name, k, v), FIX_PLAIN);
            } else if (slice_contains(k, TEXT(":")) && !slice_starts(k, TEXT("xmlns:"))) {
                icon_svg_say(&why, format("its `<{}>` has `{}`, a namespaced attribute", name, k), FIX_PLAIN);
            }
        }
        struct icon_svg_open inherited = stack.count ? *LAST(stack) : (struct icon_svg_open){};
        struct slice_option fill_here = icon_svg_or(icon_svg_property(attrs, TEXT("fill")), inherited.fill);
        struct slice_option stroke_here =
            icon_svg_or(icon_svg_property(attrs, TEXT("stroke")), inherited.stroke);
        // What `currentColor` is here: the nearest `color`; `inherit` and `currentColor` keep
        // the parent's.
        struct slice_option color_own = icon_svg_property(attrs, TEXT("color"));
        if (color_own.some
            && (slice_is(color_own.value, "inherit") || slice_is(color_own.value, "currentcolor")))
            color_own = (struct slice_option){};
        struct slice_option color_here = icon_svg_or(color_own, inherited.color);
        // Its fill rule (stage 14 C2): its own, or its parent's (`inherit`
        // keeps the parent's, as CSS reads it); nonzero at the root.
        struct slice_option rule_own = icon_svg_property(attrs, TEXT("fill-rule"));
        if (rule_own.some && slice_is(rule_own.value, "inherit"))
            rule_own = (struct slice_option){};
        struct slice_option rule_here = icon_svg_or(rule_own, inherited.rule);
        bool in_defs = inherited.in_defs || slice_in(name, "defs", "symbol", "clipPath", "mask", "pattern");
        // A `<style>` block, or a `style` attribute holding more than plain declarations,
        // anywhere (in `<defs>` too: an exporter's class rules live there), is no template.
        if (slice_is(name, "style"))
            icon_svg_say(&why, TEXT("it has a `<style>` block"), FIX_STYLE);
        // Any `style` attribute, anywhere: a template reads only its
        // presentation attributes (C2, closed).
        if (icon_svg_attr(attrs, TEXT("style")).some)
            icon_svg_say(&why, format("its `<{}>` has a `style`", name), FIX_STYLE);
        // A presentation value a template reads, exactly.
        if (!in_defs) {
            struct slice_slice_pair_option refused = icon_svg_attribute_refused(attrs);
            if (refused.some)
                icon_svg_say(&why, format("its `<{}>` has {}", name, refused.value.first),
                             refused.value.second);
        }
        // What a template drawn filled, by one rule, at full opacity would lose.
        if (!in_defs) {
            struct slice_option lost = icon_svg_first_lost(attrs);
            if (lost.some)
                icon_svg_say(&why, format("its `<{}>` has a `{}`", name, lost.value),
                             icon_svg_fix_lost(lost.value));
        }
        if (slice_is(name, "svg") && stack.count) {
            // A nested viewport places and scales what it holds.
            icon_svg_say(
                &why, TEXT("it nests an `<svg>`"),
                TEXT(
                    "move the inner `<svg>`'s paths into the outer one, in the outer viewBox's coordinates"));
        } else if (slice_is(name, "svg")) {
            struct slice_option found = icon_svg_attr(attrs, TEXT("viewBox"));
            if (!found.some) {
                struct slice_option width = icon_svg_attr(attrs, TEXT("width"));
                struct slice_option height = icon_svg_attr(attrs, TEXT("height"));
                if (width.some && height.some)
                    found = (struct slice_option){true, format("0 0 {} {}", icon_svg_without_px(width.value),
                                                               icon_svg_without_px(height.value))};
            }
            view_box = found;
        } else if (slice_is(name, "path") && !in_defs) {
            struct slice_option raw = icon_svg_attr(attrs, TEXT("d"));
            struct slice d = raw.some ? slice_trim(raw.value) : (struct slice){};
            if (!d.length) {
                *error = TEXT("a `<path>` has no `d`");
                return false;
            }
            if (!icon_svg_path_data(d)) {
                *error = TEXT("a `<path>`'s `d` is not path data");
                return false;
            }
            struct slice painted = fill_here.some ? fill_here.value : TEXT("black");
            // `currentColor` paints the element's `color`: two under two colours are two,
            // one under red is red as an explicit red fill is; with no `color` set, the
            // host's colour, as on main.
            if (slice_is(painted, "currentcolor") && color_here.some)
                painted = color_here.value;
            if (slice_starts(painted, TEXT("url(")))
                icon_svg_say(&why, TEXT("it fills with a gradient or a pattern"),
                             TEXT("fill every path with `fill=\"currentColor\"`: the host paints it in the "
                                  "text's colour"));
            // A colour with its own alpha (`rgba()`, `#rrggbbaa`) is no opaque template.
            struct slice hex_text = {};
            uint32_t hex = slice_strip_prefix(painted, TEXT("#"), &hex_text) ? hex_text.length : 0;
            if (slice_contains(painted, TEXT("/")) || slice_starts(painted, TEXT("rgba"))
                || slice_starts(painted, TEXT("hsla")) || slice_is(painted, "transparent") || hex == 4
                || hex == 8)
                icon_svg_say(&why, TEXT("it fills in a translucent colour"),
                             TEXT("fill with `fill=\"currentColor\"`: the host paints it in the text's "
                                  "colour, opaque"));
            // An outline icon: its lines are strokes, which a template does not draw.
            struct slice outline =
                TEXT("outline the stroke into a filled path and remove the `stroke` "
                     "(Inkscape's Path > Stroke to Path, Figma's and Illustrator's Outline Stroke)");
            if (stroke_here.some && !slice_is(stroke_here.value, "none"))
                icon_svg_say(&why, TEXT("it has a stroke"), outline);
            if (slice_is(painted, "none")) {
                icon_svg_say(&why, TEXT("a path is not filled"), outline);
            } else if (fill.some && !slice_equal(fill.value, painted)) {
                icon_svg_say(
                    &why, TEXT("it fills in more than one colour"),
                    TEXT("fill every path in the same colour: the host paints the whole shape in one"));
            } else {
                fill = (struct slice_option){true, painted};
            }
            PUSH(&paths, d);
            PUSH(&rules, rule_here.some && slice_is(rule_here.value, "evenodd"));
        } else if (slice_in(name, "path", "g", "title", "desc", "defs", "metadata", "style") || in_defs) {
            // Nothing to draw here.
        } else {
            icon_svg_say(&why, format("it has a `<{}>`, not only paths", name), FIX_SHAPE);
        }
        if (!empty)
            PUSH(&stack, ((struct icon_svg_open){fill_here, stroke_here, color_here, rule_here, in_defs}));
    }
    if (!view_box.some) {
        *error = TEXT("it has no `<svg>` with a viewBox (or a width and height)");
        return false;
    }
    struct f64_list numbers = {};
    EACH (piece, icon_svg_split_numbers(view_box.value)) {
        double n = 0;
        if (!slice_f64(*piece, &n)) {
            *error = format("its viewBox `{}` is not four numbers", view_box.value);
            return false;
        }
        PUSH(&numbers, n);
    }
    if (numbers.count != 4 || numbers.at[2] <= 0.0 || numbers.at[3] <= 0.0) {
        *error = format("its viewBox `{}` is not four numbers, a positive size", view_box.value);
        return false;
    }
    if (paths.count == 0 && why.count == 0) {
        *error = TEXT("it has no `<path>`");
        return false;
    }
    // One rule for the icon: paths that mix them are named, by their place in the file.
    bool even_odd = rules.count ? rules.at[0] : false;
    bool mixed = false;
    for (uint32_t i = 0; i < rules.count; i++)
        mixed |= rules.at[i] != even_odd;
    if (mixed) {
        struct slice odd = icon_svg_places(rules, true);
        struct slice nonzero = icon_svg_places(rules, false);
        // Numbered among the drawn paths, excluding those inside `<defs>`.
        icon_svg_say(
            &why,
            format("its paths mix fill rules (evenodd: drawn path {}; nonzero: drawn path {})", odd, nonzero),
            TEXT("give every path the same `fill-rule`, or none (nonzero): a template fills its paths by one "
                 "rule"));
    }
    struct slice_list fixes = {};
    for (uint32_t i = 0; i < why.count; i++) {
        if (!slice_list_has(fixes, why.at[i].second))
            PUSH(&fixes, why.at[i].second);
    }
    struct slice_list shown = {};
    for (uint32_t i = 0; i < numbers.count; i++)
        PUSH(&shown, shortest_text((struct shortest){numbers.at[i]}));
    struct slice_list reasons = {};
    for (uint32_t i = 0; i < why.count; i++)
        PUSH(&reasons, why.at[i].first);
    *out = (struct svg){
        .view_box = slice_join(shown, TEXT(" ")),
        .path = slice_join(paths, TEXT(";")),
        .even_odd = even_odd,
        .fix = slice_join(fixes, TEXT("; ")),
        .not_template = why.count ? (struct slice_option){true, slice_join(reasons, TEXT("; "))}
                                  : (struct slice_option){},
    };
    return true;
}
