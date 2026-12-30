// contract/lower/src/attrs.rs
#include "lower.h"

// The first attribute of `attrs` named `name`, or null.
static const struct ast_attr *attr_find(struct ast_attr_list attrs, struct slice name) {
    EACH (attr, attrs) {
        if (slice_equal(attr->name, name))
            return attr;
    }
    return nullptr;
}

static bool attr_prop_listed(struct generated_prop_id_list list, enum generated_prop_id prop) {
    EACH (listed, list) {
        if (*listed == prop)
            return true;
    }
    return false;
}

// A site is recorded at its first use.
static void attr_first_site(struct syntax_span_option *site, struct syntax_span span) {
    if (!site->some)
        *site = (struct syntax_span_option){true, span};
}

static bool attr_regular_to_medium([[maybe_unused]] void *context, struct expr *value,
                                   [[maybe_unused]] struct lower_error *error) {
    if (value->kind == EXPR_STR && slice_is(value->str.text, "regular"))
        value->str.text = TEXT("medium");
    return true;
}

struct attr_shortcut_arms {
    struct slice_option command, host;
    // The command key, when a shortcut is computed rather than written.
    struct slice_option computed;
};

static bool attr_shortcut_arm(void *context, struct expr *value, struct lower_error *error) {
    struct attr_shortcut_arms *arms = context;
    if (value->kind != EXPR_STR && value->kind != EXPR_NONE)
        arms->computed = arms->command;
    return menus_shortcut(value, arms->command, arms->host, error);
}

static const struct expr *attr_fn_body(void *context, struct slice name) {
    const struct slice_fn_decl_ref_expr_ref_pair_map *fns = context;
    struct fn_decl_ref_expr_ref_pair *pair = slice_fn_decl_ref_expr_ref_pair_map_get(*fns, name);
    return pair ? pair->second : nullptr;
}

// attrs.rs:350-1085
bool lower_lowerer_attr(struct lower_lowerer *self, struct slice tag, struct slice_option control,
                        struct ast_attr_ref_ast_attr_list_pair arg3, const struct types_scope *scope,
                        uint16_t locals, struct bindings_row_list *bindings,
                        struct event_kind_u32_plan_code_list_triple_list *handlers,
                        struct u32_option *surface, struct u32_option surface_instance,
                        struct font_use_list font, struct lower_error *error) {
    const struct ast_attr *a = arg3.first;
    struct ast_attr_list siblings = arg3.second;

    if (slice_is(a->name, "decorations"))
        return lower_lowerer_bind_decorations(self, a, scope, locals, bindings, error);
    if (slice_is(a->name, "markup") && slice_is(tag, "textarea") && attr_find(siblings, TEXT("atoms"))
        && a->value.kind == EXPR_STR && slice_is(a->value.str.text, "none"))
        return true;
    if (slice_is(a->name, "atoms"))
        return lower_lowerer_bind_atoms(self, a, scope, locals, bindings, error);
    if (slice_is(a->name, "atomFaces"))
        return lower_lowerer_bind_atom_faces(self, a, scope, locals, bindings, error);
    if (slice_is(a->name, "bind") && slice_is(tag, "list")) {
        uint32_t selection;
        TRY(lower_lowerer_bind_selection(self, a, &selection, error));
        PUSH(handlers, (struct event_kind_u32_plan_code_list_triple){EVENT_KIND_CHANGE, selection, {}});
        return true;
    }
    if (slice_is(a->name, "delete") && slice_is(tag, "list")) {
        const struct ast_attr *own = attr_find(siblings, TEXT("aria-selected"));
        if (own)
            return error_err(
                TEXT("lower-attr-tag"),
                TEXT("The `bind` of this list says which rows are selected. Remove `aria-selected`."),
                own->span, error);
        struct expr held = {};
        TRY(lower_lowerer_holds_selection(self, a, siblings, scope, &held, error));
        struct plan_code_types_ty_pair held_code = {};
        TRY(lower_lowerer_typed_code(self, &held, scope, locals, &held_code, error));
        PUSH(bindings, lower_prop_row(GENERATED_PROP_ID_ACCESSIBILITY_SELECTED, held_code.first, IMPLIED));
        return lower_lowerer_handler(self, tag, TEXT("delete"), (struct slice_option){}, a, scope, locals,
                                     handlers, error);
    }
    if (slice_is(a->name, "keep-mounted"))
        return lower_lowerer_bind_keep_mounted(self, a, scope, locals, bindings, error);
    if (slice_is(a->name, "-exact-sizing-titles")) {
        self->sizing_titles = (struct ast_attr_bool_pair_option){true, {ast_attr_clone(a), false}};
        return true;
    }
    if (slice_is(a->name, "navigationTabAccessory")) {
        // Bind `navigationTabAccessory=true` (or dynamic bool expression) onto the carried
        // `ToolbarPlacement` string prop (`"tab-accessory"` vs `""`) without altering the
        // kernel `SCHEMA_DIGEST` (LLP 1212).
        struct expr value = {};
        if (a->value.kind == EXPR_BOOL) {
            value = (struct expr){
                .kind = EXPR_STR,
                .str = {a->value.bool_.value ? TEXT("tab-accessory") : TEXT(""), a->value.bool_.span}};
        } else if (a->value.kind == EXPR_STR) {
            struct slice s = a->value.str.text;
            if (!(slice_is(s, "tab-accessory") || slice_is(s, "bottom") || s.length == 0))
                return error_err(
                    TEXT("lower-attr-value"),
                    format("`navigationTabAccessory` takes a bool, \"tab-accessory\", \"bottom\", or \"\"; "
                           "given \"{}\"",
                           s),
                    a->value.str.span, error);
            value =
                (struct expr){.kind = EXPR_STR,
                              .str = {s.length == 0 ? TEXT("") : TEXT("tab-accessory"), a->value.str.span}};
        } else if (a->value.kind == EXPR_NUMBER) {
            return error_err(TEXT("lower-attr-value"),
                             TEXT("`navigationTabAccessory` takes a bool expression or \"tab-accessory\""),
                             a->value.number.span, error);
        } else {
            struct plan_code_types_ty_pair other = {};
            TRY(lower_lowerer_typed_code(self, &a->value, scope, locals, &other, error));
            if (other.second.kind != TYPES_TY_BOOL)
                return error_err(TEXT("lower-attr-type"),
                                 format("`navigationTabAccessory` expects a bool expression, got `{}`",
                                        types_ty_text(&other.second)),
                                 a->span, error);
            value = (struct expr){
                .kind = EXPR_TERNARY,
                .ternary = {BOX(expr_clone(&a->value)),
                            BOX((struct expr){.kind = EXPR_STR, .str = {TEXT("tab-accessory"), a->span}}),
                            BOX((struct expr){.kind = EXPR_STR, .str = {TEXT(""), a->span}}), a->span}};
        }
        struct plan_code_types_ty_pair done = {};
        TRY(lower_lowerer_typed_code(self, &value, scope, locals, &done, error));
        PUSH(bindings, lower_prop_row(GENERATED_PROP_ID_TOOLBAR_PLACEMENT, done.first, a->written));
        return true;
    }
    if (slice_is(a->name, "window") && slice_is(tag, "link")) {
        struct slice sentinel;
        if (a->value.kind == EXPR_STR && slice_is(a->value.str.text, "auto"))
            sentinel = TEXT("_exact_auto");
        else if (a->value.kind == EXPR_STR && slice_is(a->value.str.text, "reuse"))
            sentinel = TEXT("_exact_reuse");
        else if (a->value.kind == EXPR_STR && slice_is(a->value.str.text, "new"))
            sentinel = TEXT("_exact_new");
        else
            return error_err(TEXT("lower-attr-value"),
                             TEXT("`window` on `link` accepts \"auto\", \"reuse\", or \"new\""), a->span,
                             error);
        struct expr value = {.kind = EXPR_STR, .str = {sentinel, a->span}};
        struct plan_code_types_ty_pair done = {};
        TRY(lower_lowerer_typed_code(self, &value, scope, locals, &done, error));
        PUSH(bindings, lower_prop_row(GENERATED_PROP_ID_TARGET, done.first, a->written));
        return true;
    }

    // HTML's names: an `optgroup`'s heading, and an `option`'s state that CSS calls `:checked`.
    bool has_own = true;
    enum generated_prop_id own_prop = GENERATED_PROP_ID_ACCESSIBILITY_LABEL;
    if (slice_is(tag, "optgroup") && slice_is(a->name, "label"))
        own_prop = GENERATED_PROP_ID_ACCESSIBILITY_LABEL;
    else if (slice_is(tag, "option") && slice_is(a->name, "selected"))
        own_prop = GENERATED_PROP_ID_CHECKED;
    else
        has_own = false;
    struct attr_target_option known = {};
    if (has_own)
        known = (struct attr_target_option){true, {.kind = ATTR_TARGET_PROP, .prop = own_prop}};
    else
        known = valued_attr_valued(a->name, &a->value);
    if (!known.some) {
        *error = lint_unknown_attr(tag, a);
        return false;
    }
    struct attr_target target = known.value;
    // A reset that writes no row (`tags::attr_valued`).
    if (target.kind == ATTR_TARGET_STYLES && target.styles.count == 0)
        return true;
    if (lower_lowerer_inherited_attr(self, a))
        return true;
    TRY(var_tokens_carried(&self->cx, a, error));
    struct ast_attr placed = {};
    if (slice_is(a->name, "-exact-menu")) {
        TRY(menus_menu_placement(tag, a, self->cx.shortcut_platform, &placed, error));
        a = &placed;
    }
    // HTML's global `title` on any element but `head`: advisory text, the platform's
    // tooltip; `head`'s is the document's.
    if (slice_is(a->name, "title") && !slice_is(tag, "head"))
        target = (struct attr_target){.kind = ATTR_TARGET_PROP, .prop = GENERATED_PROP_ID_TITLE};
    // @ref LLP 1024 D1 — `load` and `message` are a module's too.
    bool module = native_is_module_tag(tag) && !slice_is(a->name, "sandbox");
    if ((!slice_is(tag, "iframe") && slice_in(a->name, "sandbox", "load", "message")
         && !(slice_is(tag, "canvas") && slice_is(a->name, "message"))
         && !(slice_is(tag, "image") && slice_is(a->name, "load")) && !module)
        || (!slice_in(tag, "iframe", "video", "audio", "source") && slice_is(a->name, "src"))) {
        // HTML's `img src`: an `image`'s source is its argument.
        if (slice_is(tag, "image") && slice_is(a->name, "src"))
            return error_err(
                TEXT("lower-attr-tag"),
                TEXT(
                    "write the source as the image's first argument, `image url`: an `image` takes no `src`"),
                a->span, error);
        struct slice where;
        if (slice_is(a->name, "message"))
            where = TEXT("`iframe` or `canvas`");
        else if (slice_is(a->name, "load"))
            where = TEXT("`iframe`, `image` or a native module");
        else
            where = TEXT("`iframe`");
        return error_err(TEXT("lower-attr-tag"), format("`{}` belongs to {}, not `{}`", a->name, where, tag),
                         a->span, error);
    }
    // An SVG element's own attribute (a filter primitive's `mode`, `in`,
    // `values`…) does nothing on a box: refused by name rather than kept
    // as a prop no host reads.
    bool svg_tag = svg_is_element(tag) || slice_in(tag, "svg", "text", "tspan");
    if (!svg_tag && !module && svg_only_prop(a->name)) {
        struct slice_option react = lint_react_native(a->name);
        return error_err(TEXT("lower-attr-tag"),
                         format("`{}` is an SVG element's attribute; it does nothing on `{}`{}", a->name, tag,
                                react.some ? react.value : (struct slice){}),
                         a->span, error);
    }
    struct slice_option why = shorthands_text_box_trim_refusal(a->name, tag, module);
    if (!why.some)
        why = fields_placeholder_refusal(a->name, tag, control);
    if (why.some)
        return error_err(TEXT("lower-attr-tag"), why.value, a->span, error);
    if (slice_is(a->name, "alt") && !slice_is(tag, "image"))
        return error_err(
            TEXT("lower-attr-tag"),
            format("`alt` belongs to `image`, not `{}`; another element's accessible name is `aria-label`",
                   tag),
            a->span, error);
    if (!svg_tag && !module && slice_is(a->name, "mask"))
        return error_err(TEXT("lower-attr-tag"),
                         TEXT("`mask` masks SVG elements so far; a box takes `mask-image` (a gradient)"),
                         a->span, error);
    // @ref LLP 1048.003 D1 — a document's metadata, and nothing else.
    bool head_field =
        slice_list_has(TAGS_HEAD_FIELDS, a->name) && !(slice_is(a->name, "title") && !slice_is(tag, "head"));
    if (head_field != slice_is(tag, "head")) {
        struct slice message;
        if (head_field)
            message = format("`{}` belongs to `head`, not `{}`", a->name, tag);
        else
            message = format("`head` takes only {}; `{}` is not one",
                             slice_join(TAGS_HEAD_FIELDS, TEXT(", ")), a->name);
        return error_err(TEXT("lower-attr-tag"), message, a->span, error);
    }
    if (target.kind == ATTR_TARGET_PROP) {
        enum generated_prop_id prop = target.prop;
        bool scroll = attr_prop_listed(SCROLL_PROPERTIES, prop);
        if (scroll || attr_prop_listed(MARGIN_PROPERTIES, prop)
            || prop == GENERATED_PROP_ID_RESPECTS_SYSTEM_MINIMUM_LAYOUT_MARGINS) {
            if (scroll && !slice_in(tag, "scroll", "list"))
                return error_err(TEXT("lower-attr-tag"), format("`{}` belongs to a scroll port", a->name),
                                 a->span, error);
            if (a->value.kind == EXPR_STR && !safe_area_inset_value(prop, a->value.str.text).some) {
                struct slice expected;
                if (prop == GENERATED_PROP_ID_SCROLL_INSET_ADJUSTMENT)
                    expected = TEXT("automatic, scrollable-axes, always or never");
                else if (prop == GENERATED_PROP_ID_SCROLL_INDICATOR_ADJUSTMENT)
                    expected = TEXT("auto or none");
                else if (prop == GENERATED_PROP_ID_LAYOUT_MARGINS
                         || prop == GENERATED_PROP_ID_DIRECTIONAL_LAYOUT_MARGINS)
                    expected = TEXT("one to four point or px lengths");
                else if (!scroll)
                    expected = TEXT("true or false");
                else
                    expected = TEXT("one to four signed px lengths or zero");
                return error_err(TEXT("lower-attr-value"),
                                 format("`{}` takes {}, or unset", a->name, expected), a->span, error);
            }
        }
    }
    if (slice_is(a->name, "document") && !slice_is(tag, "scroll"))
        return error_err(TEXT("lower-attr-tag"), format("`document` belongs to `scroll`, not `{}`", tag),
                         a->span, error);
    // The page's HTTP status, known at compile time: a not-found view's
    // 404 or 410, or a view of failed data's 503 (LLP 1048.003 D1, LLP
    // 1048.000 D11).
    if (slice_is(a->name, "status")
        && !(a->value.kind == EXPR_NUMBER
             && (a->value.number.value == 404.0 || a->value.number.value == 410.0
                 || a->value.number.value == 503.0)))
        return error_err(TEXT("lower-attr-value"),
                         TEXT("`status` is 404, 410 or 503, as a literal: the page answers with it"), a->span,
                         error);
    // @ref LLP 1064 D6 — a native field shows its value as typed.
    if (slice_is(a->name, "text-transform") && slice_in(tag, "input", "textarea"))
        return error_err(
            TEXT("lower-attr-tag"),
            format("`text-transform` does not apply to `{}`: a field shows what was typed on every host "
                   "(the web's form controls reset it too); transform the value instead",
                   tag),
            a->span, error);
    if (slice_is(a->name, "selectionchange") && !tags_paragraph(tag) && !slice_in(tag, "input", "textarea")) {
        const struct ast_attr *source = nullptr;
        EACH_BACK (attr, siblings) {
            if (slice_is(tag, "column") && slice_is(attr->name, "data-markdown-source")) {
                source = attr;
                break;
            }
        }
        if (!source)
            return error_err(
                TEXT("lower-attr-tag"),
                format("For `selectionchange` on `{}`, use a text field, a `text` paragraph or a web "
                       "preview `column` with `data-markdown-source`",
                       tag),
                a->span, error);
        if (!self->cx.web_target || self->profile == PROFILE_TERMINAL)
            return error_err(
                TEXT("lower-attr-tag"),
                TEXT("Only the web reports `selectionchange` across a `column` with `data-markdown-source`. "
                     "Remove the column handler or use a web entry for this preview."),
                source->span, error);
        struct types_ty source_ty = {};
        struct type_error infer_error = {};
        bool inferred =
            inference_infer(&source->value, scope, &self->types->shapes, &source_ty, &infer_error);
        if (!(inferred && (source_ty.kind == TYPES_TY_STRING || source_ty.kind == TYPES_TY_ENUM)))
            return error_err(
                TEXT("lower-attr-type"),
                TEXT("Give `data-markdown-source` the full Markdown string for `selectionchange`"),
                source->span, error);
    }
    // @ref LLP 1045 D3 — `none` or `markdown`, styling a `text`'s or a
    // `textarea`'s own string; another word did nothing.
    if (slice_is(a->name, "markup")) {
        if (!tags_paragraph(tag) && !slice_is(tag, "textarea"))
            return error_err(
                TEXT("lower-attr-tag"),
                format("`markup` belongs to `text` (the reader) or `textarea` (the editor), not `{}`", tag),
                a->span, error);
    }
    switch (target.kind) {
    case ATTR_TARGET_SHORTHAND:
        TRY(lower_lowerer_bind_shorthand(self, a, scope, locals, font, bindings, error));
        break;
    case ATTR_TARGET_FLEX: {
        enum generated_style_id rows[] = {GENERATED_STYLE_ID_FLEX_GROW, GENERATED_STYLE_ID_FLEX_SHRINK,
                                          GENERATED_STYLE_ID_FLEX_BASIS};
        for (uint32_t index = 0; index < 3; index++) {
            struct expr value = {};
            TRY(values_flex_component(&a->value, index, &value, error));
            struct ast_attr component = ast_attr_clone(a);
            component.value = value;
            struct plan_code_types_ty_pair typed = {};
            TRY(lower_lowerer_typed_code(self, &component.value, scope, locals, &typed, error));
            if (index < 2 && types_ty_is_string(&typed.second))
                return error_err(
                    TEXT("lower-attr-type"),
                    TEXT("a computed `flex` must be a number, a literal CSS shorthand or a choice of literal "
                         "shorthands; for a computed basis write the longhands, as in `flex-grow=1 "
                         "flex-shrink=1 flex-basis=w`"),
                    a->span, error);
            struct lower_error check_error = {};
            if (!lower_lowerer_check_style(self, &component,
                                           LIST_OF(struct generated_style_id_list, rows[index]),
                                           &typed.second, font, scope, &check_error)) {
                *error = theme_shorthand_error(a, &component, check_error);
                return false;
            }
            PUSH(bindings, lower_style_row(rows[index], typed.first, a->written));
        }
        break;
    }
    case ATTR_TARGET_STYLES: {
        struct generated_style_id_list rows = target.styles;
        enum style_syntax syntax = style_syntax(&target);
        if (syntax == STYLE_SYNTAX_FONT_FAMILY) {
            bool handled = false;
            TRY(lower_lowerer_family_token(self, a, scope, locals, bindings, &handled, error));
            if (handled)
                return true;
            struct plan_code code = {};
            TRY(lower_lowerer_family_code(self, a, scope, locals, &code, error));
            PUSH(bindings, lower_style_row(GENERATED_STYLE_ID_FONT_FAMILY, code, a->written));
            return true;
        }
        // CSS's one-to-four-value box shorthands: a binding a side.
        if (syntax == STYLE_SYNTAX_SIDES) {
            TRY(shorthands_computed_list(a->name, &a->value, attr_fn_body, &self->fns, error));
            struct expr_list_option sides = {};
            TRY(shorthands_sides(a->name, &a->value, &sides, error));
            if (sides.some) {
                for (uint32_t i = 0; i < rows.count && i < sides.value.count; i++) {
                    struct ast_attr side = ast_attr_clone(a);
                    side.value = sides.value.at[i];
                    struct plan_code_types_ty_pair typed = {};
                    TRY(lower_lowerer_typed_code(self, &side.value, scope, locals, &typed, error));
                    struct lower_error check_error = {};
                    if (!lower_lowerer_check_style(self, &side,
                                                   LIST_OF(struct generated_style_id_list, rows.at[i]),
                                                   &typed.second, font, scope, &check_error)) {
                        *error = theme_shorthand_error(a, &side, check_error);
                        return false;
                    }
                    PUSH(bindings, lower_style_row(rows.at[i], typed.first, a->written));
                }
                return true;
            }
        }
        // @ref LLP 1121 D3 — a duration or easing token is written into its `transition` or
        // `animation` before the codec reads it (the loader wrote a literal's in; this is an
        // expansion's), and a length token into grid tracks.
        struct ast_attr_list_option written = {};
        if (syntax == STYLE_SYNTAX_MOTION) {
            written = motion_attrs(LIST_OF(struct ast_attr_list, *a), theme_motion_tokens(&self->cx));
        } else if (syntax == STYLE_SYNTAX_GRID) {
            struct ast_attr_option grid = style_syntax_grid_tokens(&self->cx, a);
            if (grid.some)
                written = (struct ast_attr_list_option){true, LIST_OF(struct ast_attr_list, grid.value)};
        } else if (rows.count == 1 && rows.at[0] == GENERATED_STYLE_ID_CONTROL_SIZE) {
            struct ast_attr attr = ast_attr_clone(a);
            TRY(attrs_result_arms(&attr.value, attr_regular_to_medium, nullptr, error));
            written = (struct ast_attr_list_option){true, LIST_OF(struct ast_attr_list, attr)};
        }
        if (written.some)
            a = &written.value.at[0];
        struct plan_code code = {};
        if (slice_is(a->name, "-exact-additional-safe-area")) {
            const struct ast_attr *ignore = attr_find(siblings, TEXT("-exact-safe-area-ignore"));
            struct expr_bool_pair_option waiver = {};
            if (ignore) {
                TRY(values_safe_area_ignore(&ignore->value, &waiver.value, error));
                waiver.some = true;
            }
            bool controller = attr_find(siblings, TEXT("navigationKey")) != nullptr;
            struct expr wire = {};
            TRY(style_syntax_additional(&a->value, waiver.some ? &waiver.value.first : nullptr, controller,
                                        &wire, error));
            struct plan_code_types_ty_pair typed = {};
            TRY(lower_lowerer_typed_code(self, &wire, scope, locals, &typed, error));
            code = typed.first;
        } else if (slice_is(a->name, "-exact-safe-area-padding")) {
            struct expr padding = {};
            TRY(style_syntax_safe_area_padding(&a->value, &padding, error));
            struct plan_code_types_ty_pair typed = {};
            TRY(lower_lowerer_typed_code(self, &padding, scope, locals, &typed, error));
            code = typed.first;
        } else if (slice_is(a->name, "-exact-safe-area-ignore")) {
            if (attr_find(siblings, TEXT("-exact-additional-safe-area")))
                return true;
            struct expr_bool_pair wire = {};
            TRY(values_safe_area_ignore(&a->value, &wire, error));
            struct plan_code_types_ty_pair typed = {};
            TRY(lower_lowerer_typed_code(self, &wire.first, scope, locals, &typed, error));
            code = typed.first;
        } else if (syntax == STYLE_SYNTAX_INTRINSIC_HEIGHT) {
            struct types_ty ty = {.kind = TYPES_TY_UNKNOWN};
            struct slice_syntax_span_pair probe_error = {};
            if (!types_scope_probe(scope, &a->value, &self->types->shapes, &ty, &probe_error))
                ty = (struct types_ty){.kind = TYPES_TY_UNKNOWN};
            TRY(lower_lowerer_check_style(self, a, rows, &ty, font, scope, error));
            struct expr wire_value = {};
            TRY(containment_contain_intrinsic_height_wire(&a->value, a->name, a->span, &wire_value, error));
            struct plan_code_types_ty_pair typed = {};
            TRY(lower_lowerer_typed_code(self, &wire_value, scope, locals, &typed, error));
            code = typed.first;
        } else {
            // Preserve a shared derive when it already supplies the whole binding.
            const struct expr *fallback = attrs_style_fallback(&a->value);
            const struct expr *value = nullptr;
            if (fallback) {
                struct u32_types_ty_pair_option shared = {};
                TRY(lower_lowerer_shared_expression(self, &a->value, scope, &shared, error));
                if (!shared.some)
                    value = fallback;
            }
            if (!value)
                value = style_syntax_style_binding(&a->value);
            bool motion = syntax == STYLE_SYNTAX_MOTION;
            if (motion && value->kind == EXPR_TERNARY && value->ternary.yes->kind == EXPR_STR
                && value->ternary.no->kind == EXPR_STR
                && slice_equal(value->ternary.yes->str.text, value->ternary.no->str.text))
                value = value->ternary.yes;
            struct plan_code_types_ty_pair typed = {};
            TRY(lower_lowerer_typed_value(self, value, scope, locals, motion, &typed, error));
            TRY(lower_lowerer_check_style(self, a, rows, &typed.second, font, scope, error));
            if (rows.count == 1 && rows.at[0] == GENERATED_STYLE_ID_SCALE)
                TRY(lower_lowerer_check_factors(self, a, &typed.second, siblings, scope, error));
            code = typed.first;
        }
        EACH (row, rows) {
            PUSH(bindings, lower_style_row(*row, code, a->written));
        }
        break;
    }
    case ATTR_TARGET_INVERTED_BOOL_PROP: {
        // `not value`, compiled from the value itself.
        enum generated_prop_id prop = target.inverted_bool_prop;
        struct asm_ body = asm__new();
        uint16_t depth = locals;
        struct types_ty ty = {};
        TRY(expr_compile(self, &body, &a->value, scope, &depth, &ty, error));
        asm__simple(&body, OPCODE_NOT);
        struct plan_code code = plan_builder_code(&self->b, body);
        TRY(prop_value_check_prop_value(&self->cx, a->name, &a->value, a->span, prop, &ty, error));
        PUSH(bindings, lower_prop_row(prop, code, a->written));
        break;
    }
    case ATTR_TARGET_PROP: {
        enum generated_prop_id prop = target.prop;
        if (self->sites) {
            if (slice_is(tag, "textarea") && prop == GENERATED_PROP_ID_KEYBOARD_DISMISS_MODE)
                attr_first_site(&self->sites->textarea_dismissal, a->span);
            if (prop == GENERATED_PROP_ID_ACCESSIBILITY_DEFAULT_FOCUS)
                attr_first_site(&self->sites->default_focus, a->span);
        }
        if (prop == GENERATED_PROP_ID_ACCESSIBILITY_SPEAK_AS) {
            struct tag_option t = tags_tag(tag);
            bool text = t.some && t.value.node_type == GENERATED_NODE_TYPE_TEXT;
            if (!text)
                return error_err(
                    TEXT("lower-attr-tag"),
                    format("`speak-as` says how the words of a `text` are read. Write it on the `text`, "
                           "not on `{}`.",
                           tag),
                    a->span, error);
            if (self->sites)
                attr_first_site(&self->sites->speak_as, a->span);
        }
        if (prop == GENERATED_PROP_ID_APP_REGION) {
            struct tag_option t = tags_tag(tag);
            bool boxed = t.some && t.value.node_type == GENERATED_NODE_TYPE_VIEW;
            // A label and a pressable box take every press on them.
            bool pressed = slice_is(tag, "label") || attr_find(siblings, TEXT("press"));
            if (!boxed || pressed || slice_is(tag, "dialog"))
                return error_err(
                    TEXT("lower-attr-tag"),
                    format("`app-region` moves the window by the empty space of a box, such as a `column`. "
                           "Write it on the box around `{}`. A control and selectable text keep their own "
                           "drag without it.",
                           tag),
                    a->span, error);
            if (self->sites)
                attr_first_site(&self->sites->app_region, a->span);
        }
        if (prop == GENERATED_PROP_ID_ACCESSIBILITY_ACTIVATION_POINT && self->sites)
            attr_first_site(&self->sites->activation_point, a->span);
        if (prop == GENERATED_PROP_ID_ACCESSIBILITY_INPUT_LABELS) {
            if (self->sites)
                attr_first_site(&self->sites->input_labels, a->span);
            struct plan_code code = {};
            TRY(lower_lowerer_input_labels(self, tag, a, scope, locals, &code, error));
            PUSH(bindings, lower_prop_row(prop, code, a->written));
            return true;
        }
        if (prop == GENERATED_PROP_ID_ACCESSIBILITY_VALUE_TEXT && attrs_is_button(tag, siblings))
            return error_err(
                TEXT("lower-attr-tag"),
                TEXT("ARIA gives a button no `aria-valuetext`. Write `-exact-accessibility-value` for iOS, "
                     "macOS and Android, or put the value into `aria-label`."),
                a->span, error);
        if (prop == GENERATED_PROP_ID_ACCESSIBILITY_VALUE) {
            if (!attrs_is_button(tag, siblings))
                return error_err(
                    TEXT("lower-attr-tag"),
                    TEXT("`-exact-accessibility-value` is the value of a `button`, or of an element with "
                         "`role=\"button\"`. A slider or a spinbutton takes `aria-valuetext`."),
                    a->span, error);
            if (self->sites)
                attr_first_site(&self->sites->button_value, a->span);
        }
        if (prop == GENERATED_PROP_ID_LANG && self->sites)
            attr_first_site(&self->sites->text_language, a->span);
        if (prop == GENERATED_PROP_ID_SCROLL_CLIP_MARGIN && self->sites)
            attr_first_site(&self->sites->scroll_clip_margin, a->span);
        if (prop == GENERATED_PROP_ID_MAX_ZOOM && self->sites)
            attr_first_site(&self->sites->max_zoom, a->span);
        if (prop == GENERATED_PROP_ID_NEUTRAL_VALUE && self->sites)
            attr_first_site(&self->sites->neutral_value, a->span);
        if (prop == GENERATED_PROP_ID_LIFT_INSET) {
            struct expr_expr_pair_option lift = attrs_lift_geometry(a);
            if (!lift.some)
                return error_err(TEXT("lower-attr-value"), TEXT("use inset(4px) or inset(-12px round 20px)"),
                                 a->span, error);
            enum generated_prop_id keys[2] = {prop, GENERATED_PROP_ID_LIFT_RADIUS};
            const struct expr *terms[2] = {&lift.value.first, &lift.value.second};
            for (uint32_t i = 0; i < 2; i++) {
                struct plan_code code = {};
                TRY(attrs_compile_positional_prop(self, a->name, terms[i], keys[i], scope, locals, &code,
                                                  error));
                PUSH(bindings, lower_prop_row(keys[i], code, a->written));
            }
            return true;
        }
        if (prop == GENERATED_PROP_ID_LIFT_BACKGROUND
            && !(a->value.kind == EXPR_STR
                 && slice_in(a->value.str.text, "auto", "transparent", "-exact-background",
                             "-exact-grouped-background", "-exact-secondary-grouped-background",
                             "-exact-tertiary-grouped-background")))
            return error_err(TEXT("lower-attr-value"),
                             TEXT("use auto, transparent or a supported background role"), a->span, error);
        if ((prop == GENERATED_PROP_ID_SMART_QUOTES || prop == GENERATED_PROP_ID_SMART_DASHES
             || prop == GENERATED_PROP_ID_TEXT_REPLACEMENT || prop == GENERATED_PROP_ID_WRITING_SUGGESTIONS)
            && !(control.some && slice_is(control.value, "field")) && !slice_is(tag, "textarea"))
            return error_err(TEXT("lower-attr-tag"),
                             format("`{}` belongs on a text input or textarea", a->name), a->span, error);
        if (prop == GENERATED_PROP_ID_ALPHA && !slice_is(tag, "video"))
            return error_err(TEXT("lower-attr-tag"),
                             TEXT("`alpha` belongs on a `source` in a `video`. For the opacity of an "
                                  "element, use `opacity`"),
                             a->span, error);
        struct slice_option command_key = shortcut_modifier(self->cx.shortcut_platform);
        struct slice_option shortcut_host = self->profile == PROFILE_TERMINAL
                                                ? (struct slice_option){true, TEXT("terminal")}
                                                : self->cx.shortcut_platform;
        struct attr_shortcut_arms arms = {.command = command_key, .host = shortcut_host};
        struct expr rewritten = {};
        bool has_rewrite = false;
        struct prop_syntax syntax = prop_syntax(a->name, prop);
        if (prop == GENERATED_PROP_ID_ACCESSIBILITY_KEY_SHORTCUTS) {
            rewritten = expr_clone(&a->value);
            TRY(attrs_result_arms(&rewritten, attr_shortcut_arm, &arms, error));
            has_rewrite = true;
        } else if (prop == GENERATED_PROP_ID_MENU_KEYS) {
            if (a->value.kind == EXPR_STR && command_key.some
                && slice_contains(a->value.str.text, TEXT("Mod+"))) {
                rewritten = (struct expr){
                    .kind = EXPR_STR,
                    .str = {slice_replace(a->value.str.text, TEXT("Mod+"), format("{}+", command_key.value)),
                            a->value.str.span}};
                has_rewrite = true;
            }
        } else if (syntax.kind == PROP_SYNTAX_GLASS_GROUP) {
            TRY(values_glass_group(&a->value, &rewritten, error));
            has_rewrite = true;
        } else if (syntax.kind == PROP_SYNTAX_INTERSECT_MARGIN) {
            TRY(intersect_margin(&a->value, a->span, &rewritten, error));
            has_rewrite = true;
        } else if (syntax.kind == PROP_SYNTAX_SPLIT_WIDTH) {
            struct expr_option width = values_split_width(&a->value);
            if (width.some) {
                rewritten = width.value;
                has_rewrite = true;
            }
        } else if (syntax.kind == PROP_SYNTAX_SYMBOL) {
            struct expr_option roles = symbols_roles(&self->cx, &a->value);
            if (roles.some) {
                rewritten = roles.value;
                has_rewrite = true;
            }
        } else if (syntax.kind == PROP_SYNTAX_ARIA_BOOL) {
            struct expr_option literal = prop_value_aria_bool_literal(&a->value);
            if (literal.some) {
                rewritten = literal.value;
                has_rewrite = true;
            }
        }
        const struct expr *value = has_rewrite ? &rewritten : &a->value;
        struct asm_ body = asm__new();
        uint16_t depth = locals;
        struct types_ty ty = {};
        TRY(expr_compile(self, &body, value, scope, &depth, &ty, error));
        if (prop == GENERATED_PROP_ID_DROP_REJECT) {
            TRY(lower_lowerer_encode_drag_list(self, a->name, a->span, &ty, &body, &depth, error));
            ty = (struct types_ty){.kind = TYPES_TY_STRING};
        }
        // @ref LLP 1125 D8 — `midiinputs=[…]` as the prop carries it, joined by newlines.
        if (prop == GENERATED_PROP_ID_MIDI_INPUTS
            && ((ty.kind == TYPES_TY_LIST
                 && (types_ty_is_string(ty.list) || ty.list->kind == TYPES_TY_UNKNOWN))
                || (ty.kind == TYPES_TY_BOUNDED_LIST
                    && (types_ty_is_string(ty.bounded_list.item)
                        || ty.bounded_list.item->kind == TYPES_TY_UNKNOWN)))) {
            asm__str(&body, plan_builder_str(&self->b, TEXT("\n")));
            asm__call(&body, STDLIB_JOIN);
            ty = (struct types_ty){.kind = TYPES_TY_STRING};
        }
        // A checked choice is a string to the host (LLP 1196 D2a).
        if (prop == GENERATED_PROP_ID_VALUE && (slice_is(tag, "select") || slice_is(tag, "option"))) {
            if (ty.kind == TYPES_TY_ID) {
                if (ty.id.carrier == ID_CARRIER_NUMBER)
                    asm__call(&body, STDLIB_TO_STRING);
                ty = (struct types_ty){.kind = TYPES_TY_STRING};
            }
        }
        TRY(prop_value_check_prop_value(&self->cx, a->name, value, a->span, prop, &ty, error));
        if (arms.computed.some)
            TRY(lower_lowerer_computed_shortcuts(self, &body, value, scope, depth, arms.computed.value,
                                                 error));
        // ARIA's word-valued states; a bool is written as `true`/`false`.
        struct slice_slice_list_pair_option aria = prop_value_aria_words(prop);
        if ((aria.some && prop_value_aria_takes_bool(aria.value.second) && ty.kind == TYPES_TY_BOOL)
            || ((prop == GENERATED_PROP_ID_TEXT || prop == GENERATED_PROP_ID_NAVIGATION_KEY)
                && ty.kind == TYPES_TY_NUMBER))
            asm__call(&body, STDLIB_TO_STRING);
        // An enumerated attribute whose IDL attribute is a bool takes one, as its
        // words.
        if (ty.kind == TYPES_TY_BOOL) {
            struct slice_slice_pair_option words_of = prop_value_bool_words(prop);
            if (words_of.some) {
                struct expr words = {
                    .kind = EXPR_TERNARY,
                    .ternary = {BOX(expr_clone(value)),
                                BOX((struct expr){.kind = EXPR_STR, .str = {words_of.value.first, a->span}}),
                                BOX((struct expr){.kind = EXPR_STR, .str = {words_of.value.second, a->span}}),
                                a->span}};
                body = asm__new();
                depth = locals;
                struct types_ty words_ty = {};
                TRY(expr_compile(self, &body, &words, scope, &depth, &words_ty, error));
            }
        }
        struct plan_code code = plan_builder_code(&self->b, body);
        PUSH(bindings, lower_prop_row(prop, code, a->written));
        break;
    }
    case ATTR_TARGET_SURFACE: {
        if (!slice_is(tag, "canvas"))
            return error_err(TEXT("lower-surface-tag"),
                             format("`surface` belongs to `canvas`, not `{}`", tag), a->span, error);
        uint32_t instance = 0;
        TRY(lower_lowerer_surface(self, &a->value, scope, locals, a->span, surface_instance, &instance,
                                  error));
        *surface = (struct u32_option){true, instance};
        break;
    }
    case ATTR_TARGET_HANDLER:
        TRY(lower_lowerer_handler(self, tag, target.handler, control, a, scope, locals, handlers, error));
        break;
    case ATTR_TARGET_DATA_TRANSFER:
        TRY(lower_lowerer_bind_transfer(self, a, scope, locals, bindings, error));
        break;
    case ATTR_TARGET_REQUIRED_LAYOUT:
        // `check_required_row` has read it, before the row's other attributes.
        break;
    case ATTR_TARGET_FALLBACK_TITLE:
        // `bar_words` has taken it from a header button.
        return error_err(TEXT("lower-attr-tag"), NEEDS_ROLE, a->span, error);
    case ATTR_TARGET_MEDIA_METADATA:
        TRY(lower_lowerer_media_metadata(self, a, scope, locals, bindings, error));
        break;
    }
    return true;
}
