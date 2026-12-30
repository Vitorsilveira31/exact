// web/src/binding-styles.rs, mode.rs and window_mode.rs
#include "live-styles.h"
#include "editor.h"
#include "asset-flow.h"
#include "height-drag.h"
#include "styles-caption.h"
#include "paint-parts.h"
#include "choices.h"
#include "emit-expr.h"
#include "address-check.h"
#include "../base/css.h"

static bool quote_value(struct builder *out, struct slice text, struct slice *error) {
    return web_emit_value((struct plan_value){PLAN_VALUE_STR, .str = text}, out, error);
}

static struct slice mode_expr(const struct web_projection *context) {
    return context->depth < context->mode_js.count ? context->mode_js.at[context->depth] : (struct slice){};
}

static bool varies(const struct plan *plan, struct slice text) {
    EACH (row, plan->theme) {
        if (!row->slices.len)
            continue;
        struct slice role = plan_str(plan, row->role);
        if (slice_contains(text, plan_str(plan, row->name)) || (role.length && slice_contains(text, role)))
            return true;
    }
    return false;
}

bool web_style_follows(struct web_projection *context, const struct bindings_row *binding) {
    if (binding->kind != BINDING_KIND_STYLE
        || (web_look_part(binding->id).some && !web_changing_hint(context->plan, binding)
            && !web_changing_press(context->plan, binding))
        || !mode_expr(context).length
        || !context->plan->theme_slices.count)
        return false;
    struct slice_option literal = native_tables_literal_string(context->plan, binding->expr);
    if (literal.some)
        return varies(context->plan, literal.value);
    struct plan_value value;
    struct slice error = {};
    if (!web_evaluate(context, binding->expr, &value, &error))
        return false;
    if (value.kind == PLAN_VALUE_OPTION && value.option)
        value = *value.option;
    return value.kind == PLAN_VALUE_STR && varies(context->plan, value.str);
}

bool web_command_mode(struct web_projection *context, struct plan_code code, uint32_t start, uint32_t end,
                      uint32_t locals, struct bytecode_instruction command, struct builder *out,
                      struct slice *error) {
    const struct plan *plan = context->plan;
    struct slice name = plan_str(plan, (struct str_id){(uint32_t)command.args.at[0]});
    if (!slice_is(name, "setMode") || command.args.at[1] != 2) {
        *error = format("Use the full web publisher for command {}", name);
        return false;
    }
    // Unknown axes have no effect, but their arguments still participate in the turn.
    put(out, context->window_mode ? TEXT("w.mode=chooseMode(w.mode,...") : TEXT("void("));
    TRY(web_emit_arguments(context, code, start, end, locals, 2, out, error));
    put(out, TEXT(");"));
    return true;
}

struct slice web_window_words(const struct web_projection *context, uint32_t tuple) {
    struct builder words = {};
    for (uint32_t i = 0; i < context->axis_values.count; i++) {
        if (i)
            put_byte(&words, ' ');
        struct slice_list axis = context->axis_values.at[i];
        uint32_t value = tuple / context->axis_steps.at[i] % axis.count;
        put_format(&words, "{}={}", plan_str(context->plan, context->plan->axes.at[i].name), axis.at[value]);
    }
    return built(&words);
}

bool web_mode_helpers(struct web_projection *context, struct builder *out, struct slice *error) {
    if (context->page.motion_css) {
        // Motion keeps the author's units. The caller assigns a single property with setProperty.
        put(out, TEXT("function motionCss(v,u){if(v==null||v==='')return '';"
                      "const s=u&&typeof v==='number'?v+u:String(v);"
                      "return s.length>256||/[\\\\;{}<>]|[\\x00-\\x1f\\x7f]|url\\s*\\(|image-set\\s*\\("
                      "|@import|expression\\s*\\(|javascript:|data:|\\/\\*/i.test(s)?'':s}"));
    }
    if (context->page.local_accent) {
        put(out, TEXT("function localAccent(style,x,scheme){const auto=x==='auto',"
                      "again=x==='unset'||(!x&&scheme),own=x&&!auto&&!again&&!x.includes('--exact-accent');"
                      "style.setProperty('accent-color',again?'var(--exact-accent,auto)':x);"
                      "style.setProperty('--exact-accent',auto?'initial':own?x:'');"
                      "style.setProperty('--exact-accent-text',auto?'initial':own?"));
        TRY(quote_value(out, WEB_ACCENT_TEXT, error));
        put(out, TEXT(":'')}"));
    }
    if (!context->window_mode && !context->page.mode_helpers)
        return true;
    put(out, TEXT("const axes=["));
    for (uint32_t i = 0; i < context->axis_values.count; ++i) {
        if (i)
            put_byte(out, ',');
        put_byte(out, '[');
        TRY(quote_value(out, plan_str(context->plan, context->plan->axes.at[i].name), error));
        put_format(out, ",{},[", context->axis_steps.at[i]);
        struct slice_list choices = context->axis_values.at[i];
        EACH (choice, choices) {
            if (choice != choices.at)
                put_byte(out, ',');
            TRY(quote_value(out, *choice, error));
        }
        put(out, TEXT("]]"));
    }
    put(out, TEXT("];function chooseMode(m,k,v,strict){const a=axes.find(t=>t[0]===k),i=a?a[2].indexOf(v):-1;"
                  "if(i<0){if(strict)throw RangeError('unknown mode');return m}"
                  "const step=a[1];return m+(i-Math.floor(m/step)%a[2].length)*step}"));
    if (context->page.mode_helpers)
        put(out, TEXT("function pinMode(m,text){const seen=new Set;for(const p of text.split(/[ ,]+/)){"
                      "if(!p)continue;const i=p.indexOf('='),k=p.slice(0,i);"
                      "if(i<1||seen.has(k))throw RangeError('invalid mode pin');seen.add(k);"
                      "m=chooseMode(m,k,p.slice(i+1),true)}if(!seen.size)throw RangeError('empty pin');return m}"));
    return true;
}

static bool choice(struct web_projection *context, const struct nodes_row *node,
                   const struct bindings_row *binding, struct plan_value leaf, struct builder *out,
                   struct slice *error) {
    if (leaf.kind == PLAN_VALUE_OPTION)
        return quote_value(out, TEXT(""), error);
    if (binding->id == GENERATED_STYLE_ID_TEXT_COLOR && !binding->written && leaf.kind == PLAN_VALUE_STR
        && slice_is(leaf.str, "inherit"))
        return quote_value(out, leaf.str, error);
    if (binding->id == GENERATED_STYLE_ID_TRANSLATE && (leaf.kind != PLAN_VALUE_STR
        || slice_split_whitespace(leaf.str).count > 2)) {
        *error = TEXT("Use one or two lengths or percentages for translate");
        return false;
    }
    struct slice mode = mode_expr(context);
    bool slots = binding->id == GENERATED_STYLE_ID_TEXT_COLOR && context->ink
                 && context->ink[node - context->plan->nodes.at].slots;
    uint32_t count = (slots || mode.length) && leaf.kind == PLAN_VALUE_STR && varies(context->plan, leaf.str)
                         ? context->tuples : 1;
    uint32_t at = context->depth < context->mode_at_depth.count ? context->mode_at_depth.at[context->depth] : 0;
    struct slice_list values = {};
    bool same = true;
    bool press = web_changing_press(context->plan, binding);
    for (uint32_t i = 0; i < count; i++) {
        struct slice text;
        if (press)
            TRY(web_press_choice(context, node, *binding, leaf, count > 1 ? i : at, &text, error));
        else
            TRY(web_style_value(context, node, *binding, leaf, count > 1 ? i : at, &text, error));
        if (node->node_type == GENERATED_NODE_TYPE_CONTROL) {
            struct builder extra = {};
            text = web_caption_place(web_button_caption(context, node), binding->id, text, &extra);
        }
        if (binding->id == GENERATED_STYLE_ID_PLACEHOLDER_COLOR && slice_is(text, "unset"))
            text = TEXT("");
        if (binding->id == GENERATED_STYLE_ID_CONTENT_VISIBILITY && slice_in(text, "visible", "unset"))
            text = TEXT("");
        if (binding->id == GENERATED_STYLE_ID_CONTAIN_INTRINSIC_HEIGHT)
            text = slice_in(text, "auto", "unset") ? TEXT("") : format("auto {}", text);
        text = web_editor_padding(context, node, binding->id, text);
        same &= !i || slice_equal(values.at[0], text);
        PUSH(&values, text);
    }
    if (binding->id == GENERATED_STYLE_ID_TRANSITION) {
        uint32_t site = (uint32_t)(node - context->plan->nodes.at);
        if (web_height_varying(&context->page, site))
            return web_height_choice(&context->page, site, values.at[0], true, out, error);
    }
    if (same)
        return quote_value(out, values.at[0], error);
    put_byte(out, '[');
    EACH (v, values) {
        if (v != values.at)
            put_byte(out, ',');
        TRY(quote_value(out, *v, error));
    }
    put_byte(out, ']');
    if (!slots)
        put_format(out, "[{}]", mode);
    return true;
}

static bool numeric(struct web_projection *context, const struct nodes_row *node,
                    const struct bindings_row *binding, struct builder *out, struct slice *error) {
    enum generated_style_id id = binding->id;
    struct slice unit = TEXT("px");
    bool nonnegative = false;
    switch (id) {
    case GENERATED_STYLE_ID_WIDTH:
    case GENERATED_STYLE_ID_HEIGHT:
    case GENERATED_STYLE_ID_MIN_WIDTH:
    case GENERATED_STYLE_ID_MIN_HEIGHT:
    case GENERATED_STYLE_ID_MAX_WIDTH:
    case GENERATED_STYLE_ID_MAX_HEIGHT:
    case GENERATED_STYLE_ID_FONT_SIZE:
    case GENERATED_STYLE_ID_FLEX_BASIS:
    case GENERATED_STYLE_ID_ROW_GAP:
    case GENERATED_STYLE_ID_COLUMN_GAP:
    case GENERATED_STYLE_ID_PADDING_TOP:
    case GENERATED_STYLE_ID_PADDING_RIGHT:
    case GENERATED_STYLE_ID_PADDING_BOTTOM:
    case GENERATED_STYLE_ID_PADDING_LEFT:
    case GENERATED_STYLE_ID_PADDING_INLINE_START:
    case GENERATED_STYLE_ID_PADDING_INLINE_END:
    case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_RIGHT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT:
    case GENERATED_STYLE_ID_RX:
    case GENERATED_STYLE_ID_RY:
    case GENERATED_STYLE_ID_R:
        nonnegative = true;
        break;
    case GENERATED_STYLE_ID_X:
    case GENERATED_STYLE_ID_Y:
    case GENERATED_STYLE_ID_CX:
    case GENERATED_STYLE_ID_CY:
    case GENERATED_STYLE_ID_TOP:
    case GENERATED_STYLE_ID_LEFT:
    case GENERATED_STYLE_ID_BOTTOM:
    case GENERATED_STYLE_ID_RIGHT:
        break;
    case GENERATED_STYLE_ID_ROTATE:
        unit = TEXT("deg");
        break;
    case GENERATED_STYLE_ID_FLEX_GROW:
    case GENERATED_STYLE_ID_FLEX_SHRINK:
    case GENERATED_STYLE_ID_LINE_HEIGHT:
        nonnegative = true;
        unit = TEXT("");
        break;
    case GENERATED_STYLE_ID_OPACITY:
    case GENERATED_STYLE_ID_SCALE:
        unit = TEXT("");
        break;
    default:
        *error = format("Use a finite choice for the changing {} style", generated_style_id_name(id));
        return false;
    }
    if (web_svg_region(node, id) && node->node_type != GENERATED_NODE_TYPE_SVG_PATTERN)
        unit = TEXT("");
    put(out, TEXT("(x=>{if(!Number.isFinite(x)||!Number.isFinite(Math.fround(x))"));
    if (nonnegative)
        put(out, TEXT("||x<0"));
    bool gutter = web_editor_gutter(context->plan, node, id);
    put(out, TEXT(")throw RangeError('invalid style number');return "));
    if (gutter)
        put(out, TEXT("'max('+"));
    put(out, TEXT("String(Math.fround(x))"));
    if (unit.length)
        put_format(out, "+'{}'", unit);
    if (gutter)
        put_format(out, "+',var(--exact-{},0px))'", context->css_names[id]);
    put(out, TEXT("})("));
    TRY(web_emit_expr(context, binding->expr, out, error));
    put_byte(out, ')');
    return true;
}

static bool declares(const struct plan *plan, const struct nodes_row *row, enum generated_style_id id) {
    EACH (b, sites_node_bindings(plan, row))
        if (bindings_row_is_style(*b, id))
            return true;
    return false;
}

static bool motion_enabled(const struct plan *plan) {
    EACH (node, plan->nodes)
        if (presentation_may_have_gesture(plan, node))
            return true;
    EACH (binding, plan->bindings)
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_REORDER_FOR)
            || bindings_row_is_prop(*binding, GENERATED_PROP_ID_REORDER_GROUP))
            return true;
    EACH (handler, plan->handlers)
        if (handler->event == EVENT_KIND_PAN || handler->event == EVENT_KIND_PANRELEASE
            || handler->event == EVENT_KIND_REORDERDROP || handler->event == EVENT_KIND_TRANSFORMGEOMETRY
            || handler->event == EVENT_KIND_TRANSFORMRELEASE)
            return true;
    return false;
}

// web/src/expr_finite.rs. Only a six-digit hex colour can bypass the compiled choices.
static bool rgb_hex(struct slice text) {
    if (text.length != 7 || text.at[0] != '#')
        return false;
    for (uint32_t i = 1; i < text.length; i++)
        if (!is_ascii_hex(text.at[i]))
            return false;
    return true;
}

static bool swatch(struct web_projection *context, const struct nodes_row *node,
                   const struct bindings_row *binding, struct builder *out, struct slice *error) {
    const struct plan *plan = context->plan;
    struct slice_set names = {};
    web_color_sources(plan, binding->expr, node->arm, &names);
    EACH (op, bytecode_instructions(plan_code(plan, binding->expr))) {
        if (!op->ok || op->value.op != OPCODE_LOAD_SLOT)
            continue;
        const struct slots_row *slot = plan_slot(plan, (uint32_t)op->value.args.at[0]);
        const struct types_row *type = plan_type(plan, slot->ty);
        if (type->kind == TYPE_KIND_OPTION && type->elem.some)
            type = plan_type(plan, type->elem.value);
        if (type->kind != TYPE_KIND_STRING)
            continue;
        EACH (row, plan->theme) {
            struct theme_kind_option kind = theme_kind_of(row->kind);
            if (kind.some && kind.value == THEME_KIND_COLOR)
                slice_set_add(&names, plan_str(plan, row->name));
        }
        break;
    }
    put(out, TEXT("(x=>{if(x==null)return '';"));
    EACH (name, names) {
        if (rgb_hex(*name))
            continue;
        put(out, TEXT("if(x==="));
        TRY(quote_value(out, *name, error));
        put(out, TEXT(")return "));
        TRY(choice(context, node, binding, plan_value_str(*name), out, error));
        put_byte(out, ';');
    }
    put(out, TEXT("if(typeof x!=='string'||!/^#[0-9a-fA-F]{6}$/.test(x))"
                  "throw RangeError('Expected #RRGGBB');return x})("));
    TRY(web_emit_expr(context, binding->expr, out, error));
    put_byte(out, ')');
    return true;
}

struct scale_part {
    struct slice text;
    bool numeric;
};
LIST(scale_parts, struct scale_part);

// Only a number can fill a hole in a scale template. The surrounding literal
// decides whether the factor is a percentage, and where the next factor starts.
static bool scale_template(const struct plan *plan, struct plan_code code) {
    struct scale_parts stack = {};
    EACH (step, bytecode_instructions(plan_code(plan, code))) {
        if (!step->ok)
            return false;
        struct bytecode_instruction op = step->value;
        if (op.op == OPCODE_RETURN)
            break;
        uint32_t id = (uint32_t)op.args.at[0], arity;
        bool produces;
        if (!address_stack_effect(plan, op, &arity, &produces) || !produces || arity > stack.count)
            return false;
        stack.count -= arity;
        struct scale_part part = {};
        switch (op.op) {
        case OPCODE_STR:
            part.text = plan_str(plan, (struct str_id){id});
            if (slice_contains(part.text, TEXT("#")))
                return false;
            break;
        case OPCODE_CONCAT: {
            const struct scale_part *args = stack.at + stack.count;
            if (args[0].numeric || args[1].numeric)
                return false;
            part.text = format("{}{}", args[0].text, args[1].text);
            break;
        }
        case OPCODE_CALL: {
            struct stdlib_option fn = stdlib_from_wire(id);
            if (!fn.some || fn.value != STDLIB_TO_STRING || !stack.at[stack.count].numeric)
                return false;
            part.text = TEXT("#");
            break;
        }
        case OPCODE_LOAD_SLOT:
            if (plan_type(plan, plan_slot(plan, id)->ty)->kind != TYPE_KIND_NUMBER)
                return false;
            part.numeric = true;
            break;
        case OPCODE_NUMBER:
        case OPCODE_NEG:
        case OPCODE_ADD:
        case OPCODE_SUB:
        case OPCODE_MUL:
        case OPCODE_DIV:
        case OPCODE_REM:
            part.numeric = true;
            break;
        default:
            return false;
        }
        PUSH(&stack, part);
    }
    if (stack.count != 1 || !slice_contains(stack.at[0].text, TEXT("#")))
        return false;
    struct slice_list parts = slice_split_ascii_whitespace(stack.at[0].text);
    if (parts.count < 1 || parts.count > 2)
        return false;
    EACH (part, parts) {
        struct slice number = *part;
        slice_strip_suffix(*part, TEXT("%"), &number);
        if (slice_is(number, "#"))
            continue;
        struct css_parser parser = css_parser_new(number);
        struct css_error error;
        float value;
        if (!css_expect_number(&parser, &value, &error) || !isfinite(value) || !css_is_exhausted(&parser))
            return false;
    }
    return true;
}

static bool changing_measure(struct web_projection *context, const struct nodes_row *row,
                             const struct bindings_row *binding, struct builder *out, struct slice *error) {
    // A drag can produce a new length at every event, including templates with a unit on each axis.
    enum generated_style_id id = binding->id;
    if ((context->depth && id == GENERATED_STYLE_ID_BACKGROUND_COLOR)
        || id == GENERATED_STYLE_ID_PLACEHOLDER_COLOR
        || (context->depth && id == GENERATED_STYLE_ID_TEXT_COLOR && row->node_type == GENERATED_NODE_TYPE_IMAGE))
        return swatch(context, row, binding, out, error);
    bool motion = id == GENERATED_STYLE_ID_TRANSLATE || id == GENERATED_STYLE_ID_HEIGHT
                  || (id == GENERATED_STYLE_ID_WIDTH && presentation_may_have_gesture(context->plan, row))
                  || id == GENERATED_STYLE_ID_SCALE || id == GENERATED_STYLE_ID_ROTATE
                  || id == GENERATED_STYLE_ID_OPACITY;
    if (motion && (context->page.motion_css || motion_enabled(context->plan))) {
        context->page.motion_css = true;
        put(out, TEXT("motionCss("));
        TRY(web_emit_expr(context, binding->expr, out, error));
        if (id == GENERATED_STYLE_ID_HEIGHT || id == GENERATED_STYLE_ID_WIDTH)
            put(out, TEXT(",'px'"));
        if (id == GENERATED_STYLE_ID_ROTATE)
            put(out, TEXT(",'deg'"));
        put_byte(out, ')');
        return true;
    }
    struct plan_value initial;
    TRY(web_evaluate(context, binding->expr, &initial, error));
    if (id == GENERATED_STYLE_ID_SCALE && initial.kind == PLAN_VALUE_STR
        && scale_template(context->plan, binding->expr)) {
        put(out, TEXT("(x=>{if(x.trim().split(/\\s+/).some(n=>!Number.isFinite(+n.replace(/%$/,''))))"
                      "throw RangeError('Invalid scale');return x})("));
        TRY(web_emit_expr(context, binding->expr, out, error));
        put_byte(out, ')');
        return true;
    }
    if (initial.kind != PLAN_VALUE_NUMBER) {
        *error = format("Use literal choices for changing {}", generated_style_id_name(id));
        return false;
    }
    return numeric(context, row, binding, out, error);
}

bool web_style_merged(const struct plan *plan, const struct nodes_row *row, const struct bindings_row *binding) {
    enum generated_style_id id = binding->id;
    struct slice_option tag = sites_literal_text(plan, row, GENERATED_PROP_ID_SEMANTIC_TAG);
    if (!web_keep_style(tag.value, binding))
        return true;
    // A transform's companion rows read the same expression. One CSS property carries all of them.
    if (id == GENERATED_STYLE_ID_TRANSLATE_PERCENT || id == GENERATED_STYLE_ID_ROTATE_AXIS
        || id == GENERATED_STYLE_ID_TRANSLATE_Z) {
        enum generated_style_id main = id == GENERATED_STYLE_ID_ROTATE_AXIS
                                           ? GENERATED_STYLE_ID_ROTATE : GENERATED_STYLE_ID_TRANSLATE;
        EACH (other, sites_node_bindings(plan, row))
            if (bindings_row_is_style(*other, main) && plan_code_equal(other->expr, binding->expr))
                return true;
    }
    return false;
}

bool web_style_writer(struct web_projection *context, uint32_t site, const struct bindings_row *binding,
                      uint32_t node, uint32_t value, struct builder *values, struct builder *updates,
                      struct slice *error) {
    const struct nodes_row *row = &context->plan->nodes.at[site];
    enum generated_style_id id = binding->id;
    if (id == GENERATED_STYLE_ID_TRANSLATE_PERCENT || id == GENERATED_STYLE_ID_ROTATE_AXIS
        || id == GENERATED_STYLE_ID_TRANSLATE_Z) {
        *error = TEXT("Keep the transform axis with its changing value");
        return false;
    }
    bool press = web_changing_press(context->plan, binding);
    struct slice name = press ? format("data-exact-press-{}", id) : context->css_names[id];
    if (!name.length || (web_look_part(id).some && id != GENERATED_STYLE_ID_PLACEHOLDER_COLOR && !press)
        || id == GENERATED_STYLE_ID_LINE_CLAMP
        || (id == GENERATED_STYLE_ID_TINT_COLOR && declares(context->plan, row, GENERATED_STYLE_ID_TEXT_COLOR))
        || (id == GENERATED_STYLE_ID_TEXT_COLOR && declares(context->plan, row, GENERATED_STYLE_ID_TINT_COLOR))) {
        *error = format("Use the full web publisher for changing {}", generated_style_id_name(id));
        return false;
    }
    struct plan_value_list choices = {};
    if (!web_finite_choices(context->plan, binding->expr, &choices)) {
        TRY(changing_measure(context, row, binding, values, error));
    } else if (choices.count == 1 && unsettled_is_literal(context->plan,
                                                                plan_code(context->plan, binding->expr))) {
        TRY(choice(context, row, binding, choices.at[0], values, error));
    } else {
        put(values, TEXT("(x=>{switch(x){"));
        EACH (leaf, choices) {
            put(values, TEXT("case "));
            TRY(web_emit_value(*leaf, values, error));
            put(values, TEXT(":return "));
            TRY(choice(context, row, binding, *leaf, values, error));
            put_byte(values, ';');
        }
        put(values, TEXT("default:throw RangeError('invalid style choice')}})("));
        TRY(web_emit_expr(context, binding->expr, values, error));
        put_byte(values, ')');
    }
    if (id == GENERATED_STYLE_ID_TRANSITION && web_height_varying(&context->page, site)) {
        put_format(updates, "{{const t=n{}.style,v=v{};t.transition=v[0];"
                            "t.setProperty('--exact-height-choice',v[1]);"
                            "t.setProperty('--exact-height-hold',v[2])}}", node, value);
    } else if (id == GENERATED_STYLE_ID_ACCENT_COLOR && context->theme_css.length) {
        context->page.local_accent = true;
        bool scheme = declares(context->plan, row, GENERATED_STYLE_ID_COLOR_SCHEME);
        put_format(updates, "localAccent(n{}.style,v{},{});", node, value, scheme ? TEXT("true") : TEXT("false"));
    } else if (id == GENERATED_STYLE_ID_TINT_COLOR) {
        put_format(updates, "{{const a=n{}.style,x=v{},c=x==='unset'||x.toLowerCase()==='currentcolor'?'':x;",
                   node, value);
        put(updates, TEXT("a.setProperty('color',c);"));
        if (context->style_template)
            put(updates, TEXT("a.setProperty('--exact-original',x?'none':'');"
                              "a.setProperty('--exact-template',x?(c||'currentColor'):'');"
                              "a.setProperty('--exact-mask-size',x?'contain':'');"));
        put_byte(updates, '}');
    } else if (id == GENERATED_STYLE_ID_TRANSLATE && presentation_may_have_gesture(context->plan, row)) {
        // The runtime distinguishes a page write from a drag by the spelling of the style attribute.
        // The page can choose the exact position under the finger, leaving CSSOM's value unchanged.
        put_format(updates, "{{const el=n{},x=v{};if(el.$pageTranslate!==x){{el.$pageTranslate=x;"
                            "el.style.translate=x;el.setAttribute('style',el.style.cssText.replace(': ',':'))}}}}",
                   node, value);
    } else if (press || web_svg_region(row, id)) {
        put_format(updates, "if(v{})n{}.setAttribute('{}',v{});else n{}.removeAttribute('{}');", value, node,
                   name, value, node, name);
    } else if (id == GENERATED_STYLE_ID_TEXT_COLOR && context->ink
               && (context->ink[site].carries || context->ink[site].reads)) {
        put_format(updates, "{{const a=n{}.style,c=v{};", node, value);
        if (context->ink[site].slots) {
            struct slice mode = mode_expr(context);
            if (!mode.length)
                mode = format("{}", context->mode_at_depth.at[context->depth]);
            put_format(updates, "const many=Array.isArray(c),x=many?c[{}]:c;", mode);
        } else
            put(updates, TEXT("const x=c;"));
        put(updates, TEXT("const inherits=!x||x==='inherit'||x==='unset'||x.toLowerCase()==='currentcolor';"));
        if (context->ink[site].slots)
            put_format(updates, "for(let i=0;i<{};i++)a.setProperty('--exact-mode-c-'+i,inherits?'':many?c[i]:c);",
                       context->tuples);
        if (context->ink[site].carries)
            put(updates, TEXT("a.setProperty('--exact-mode-c',inherits?'':x);"));
        put_format(updates, "a.color=inherits?{}:{}}}",
                   context->ink[site].reads ? TEXT("'var(--exact-mode-c,inherit)'") : TEXT("x"),
                   context->ink[site].carries ? TEXT("'var(--exact-mode-c)'") : TEXT("x"));
    } else {
        put_format(updates, "n{}.style.setProperty('{}',v{});", node, name, value);
        if (id == GENERATED_STYLE_ID_TEXT_ALIGN && row->node_type == GENERATED_NODE_TYPE_CONTROL) {
            struct web_caption caption = web_button_caption(context, row);
            struct slice side = web_caption_side(caption);
            if (side.length) {
                put_format(updates, "{{const x=v{};n{}.style.setProperty('{}',", value, node, side);
                if (caption.kind == WEB_CAPTION_COLUMN)
                    put(updates, TEXT("x==='left'?'start':x==='right'?'end':"));
                put(updates, TEXT("['left','right','center','start','end'].includes(x)?x:'center');}"));
            }
        }
        if (id == GENERATED_STYLE_ID_USER_SELECT)
            put_format(updates, "n{}.style.setProperty('-webkit-user-select',v{});", node, value);
        if (id == GENERATED_STYLE_ID_FONT_SMOOTHING)
            put_format(updates, "n{}.style.setProperty('-moz-osx-font-smoothing',v{}==='antialiased'?'grayscale':v{});",
                       node, value, value);
    }
    return true;
}
