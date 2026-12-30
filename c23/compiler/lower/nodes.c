// contract/lower/src/nodes.rs
#include "lower.h"

enum : uint8_t { GROUPED = 3 };

static bool has_name(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return true;
    return false;
}

static struct ast_attr *find_attr(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

static bool refused_transform(struct slice tag, const struct ast_attr *a) {
    return slice_is(a->name, "transform") && !native_leftover(tag, a);
}

// The `fn` body a call of `name` expands to (`fns` holds the file's declarations).
static const struct expr *element_fn_body(void *context, struct slice name) {
    const struct lower_lowerer *self = context;
    struct fn_decl_ref_expr_ref_pair *f = slice_fn_decl_ref_expr_ref_pair_map_get(self->fns, name);
    return f ? f->second : nullptr;
}

static struct ast_attr_list_option element_style(void *context, struct slice name) {
    const struct lower_lowerer *self = context;
    struct ast_attr_list *rows = slice_ast_attr_list_map_get(self->styles, name);
    return rows ? (struct ast_attr_list_option){true, *rows} : (struct ast_attr_list_option){};
}

// What the closure of an element's unwritten rows reads.
struct unwritten_rows {
    struct lower_lowerer *self;
    struct tag t;
    struct slice tag;
    struct slice_option parent_tag;
    struct ast_attr_list attrs;
    struct ast_node_list children;
    struct syntax_span span;
};

static void push_text_row(struct generated_style_id_expr_pair_list *out, enum generated_style_id id,
                          struct slice text, struct syntax_span span) {
    struct generated_style_id_expr_pair item = {id, {.kind = EXPR_STR, .str = {text, span}}};
    PUSH(out, item);
}

// The rows an element's tag fixes, a full-width control's and a link's colour, then a grouped
// list's space: what a `class` that sets none of them leaves as the node has them.
static struct generated_style_id_expr_pair_list element_unwritten(void *context) {
    const struct unwritten_rows *u = context;
    struct generated_style_id_expr_pair_list out = {};
    EACH (fixed, u->t.fixed_styles)
        push_text_row(&out, fixed->first, fixed->second, u->span);
    if (controls_full_width(u->tag, u->attrs))
        EACH (full, FULL_WIDTH)
            push_text_row(&out, full->first, full->second, u->span);
    struct expr_option link =
        lower_lowerer_link_colour(u->self, u->tag, u->parent_tag, u->attrs, u->children);
    if (link.some) {
        struct generated_style_id_expr_pair item = {GENERATED_STYLE_ID_TEXT_COLOR, link.value};
        PUSH(&out, item);
    }
    struct look_option look = {};
    struct lower_error ignored = {};
    if (grouped_looks(u->tag, u->attrs, &look, &ignored) && look.some) {
        struct generated_style_id_expr_pair_list space = inset_list_space(look.value, u->children, u->span);
        EXTEND(&out, space);
    }
    return out;
}

// The class rows of a card's node, as a swipe's card reads them: none when they do not resolve.
static struct ast_attr_list_option element_card_class(void *context, struct ast_attr_list attrs,
                                                      struct generated_style_id_expr_pair_list fixed) {
    struct slice_ast_attr_list_pair_option out = {};
    struct lower_error ignored = {};
    if (!lower_lowerer_class_rows_over(context, attrs, fixed, &out, &ignored) || !out.some)
        return (struct ast_attr_list_option){};
    return (struct ast_attr_list_option){true, out.value.second};
}

static struct ast_node swipe_cell_callback(void *context, const struct ast_node *node) {
    (void)context;
    return swipe_rows_cell(node);
}

static struct ast_node swipe_card_callback(void *context, const struct ast_node *node) {
    return swipe_rows_card(node, element_card_class, context);
}

struct may_hold_absolute {
    struct lower_lowerer *self;
    struct ast_node_list children;
};

static bool holds_nothing_callback(void *context) {
    const struct may_hold_absolute *m = context;
    return !lower_lowerer_may_hold_absolute(m->self, m->children);
}

// The choice each style row of an element takes, by row id.
MAP(row_choice_map, uint32_t, struct selection_choice, u32_order);

static struct sites_origin origin_tag(void) {
    return (struct sites_origin){.kind = SITES_ORIGIN_TAG};
}

static struct sites_origin origin_own(struct sites_written_option written) {
    return (struct sites_origin){.kind = SITES_ORIGIN_OWN, .own = written};
}

static struct sites_origin origin_class(struct slice label, struct sites_written_option written) {
    return (struct sites_origin){.kind = SITES_ORIGIN_CLASS, .class = {label, written}};
}

static bool size_list_has(struct size_list list, size_t item) {
    for (uint32_t i = 0; i < list.count; i++)
        if (list.at[i] == item)
            return true;
    return false;
}

static bool has_style_binding(struct bindings_row_list bindings, enum generated_style_id id) {
    for (uint32_t i = 0; i < bindings.count; i++)
        if (bindings.at[i].kind == BINDING_KIND_STYLE && bindings.at[i].id == id)
            return true;
    return false;
}

static void origins_resize(struct sites_origin_list *origins, size_t len, struct sites_origin origin) {
    if (origins->count > len)
        origins->count = len;
    while (origins->count < len)
        PUSH(origins, origin);
}

static struct plan_code lowerer_bool_constant(struct lower_lowerer *self, bool value) {
    struct plan_value v = {.kind = PLAN_VALUE_BOOL, .bool_ = value};
    return plan_builder_constant(&self->b, &v);
}

static struct plan_code lowerer_number_constant(struct lower_lowerer *self, double value) {
    struct plan_value v = {.kind = PLAN_VALUE_NUMBER, .number = value};
    return plan_builder_constant(&self->b, &v);
}

static bool host_state_attr(const struct ast_attr *a) {
    struct slice_slice_pair_option state = state_of(a->name);
    return state.some && slice_in(state.value.first, "active", "hover", "focus-visible");
}

static bool grouped_class_rows_cb(void *context, struct ast_attr_list attrs,
                                  struct slice_ast_attr_list_pair_option *out, struct lower_error *error) {
    return lower_lowerer_class_rows(context, attrs, out, error);
}

static struct ast_attr_list_option grouped_without_inherited_cb(void *context, struct ast_attr_list attrs) {
    return lower_lowerer_without_inherited(context, attrs);
}

// nodes.rs:33-1422
bool lower_lowerer_prepare_element(struct lower_lowerer *self, const struct ast_node *n,
                                   struct u32_option parent, struct u32_option arm, uint32_t order,
                                   const struct types_scope *scope, uint16_t locals,
                                   struct slice_option parent_tag, struct element_step *out,
                                   struct lower_error *error) {
    struct slice tag = n->element.tag;
    struct expr_list positional = n->element.positional;
    struct ast_attr_list attrs = n->element.attrs;
    struct ast_node_list children = n->element.children;
    struct syntax_span span = n->element.span;
    uint32_t instance = n->element.instance;

    struct tag_option found = tags_tag(tag);
    if (!found.some)
        found = native_tag(tag);
    if (!found.some) {
        *error = lint_unknown_tag(tag, span);
        return false;
    }
    struct tag t = found.value;
    if (slice_in(tag, "fieldset", "legend") && self->profile == PROFILE_TERMINAL)
        return error_err(TEXT("lower-attr-tag"),
                         format("This host does not support `{}`. Put `disabled` on each control and "
                                "combine conditions with `||`.",
                                tag),
                         span, error);
    if (slice_is(tag, "legend") && (!parent_tag.some || !slice_is(parent_tag.value, "fieldset")))
        return error_err(TEXT("lower-attr-tag"), TEXT("Place `legend` directly inside a `fieldset`."), span,
                         error);

    bool has_src = positional.count > 0;
    EACH (a, attrs)
        has_src |= slice_is(a->name, "src");
    struct ast_attr_list_ast_node_list_pair_option player = {};
    if (!media_sources((struct slice_slice_option_pair){tag, parent_tag}, has_src, attrs, children,
                       self->cx.shortcut_platform, span, &player, error))
        return false;
    if (player.some)
        attrs = player.value.first;
    struct ast_node_list written_children = children;
    if (player.some)
        children = player.value.second;
    bool capture_omissions = self->sites && self->sites->capture_omissions;
    struct generated_style_id_syntax_span_slice_triple_list omitted_readers = {};
    if (capture_omissions)
        EACH (a, attrs)
            if (lower_lowerer_inherited_attr(self, a)) {
                struct generated_style_id_syntax_span_slice_triple_list rows = class_omitted_style_rows(a);
                EXTEND(&omitted_readers, rows);
            }
    bool placed_row = false;
    EACH (a, attrs)
        placed_row |= slice_is(a->name, "ua:grouped-row");
    bool grouped_row = self->sites && placed_row;
    struct ast_attr_list_option omitted = lower_lowerer_without_inherited(self, attrs);
    if (omitted.some)
        attrs = omitted.value;
    struct split named = lower_lowerer_split_named(self, attrs, instance);
    if (named.own.some)
        attrs = named.own.value;
    struct ast_attr_list_ast_node_list_pair_option bar = {};
    if (!lower_lowerer_bar_words(self, (struct slice_slice_option_pair){tag, parent_tag}, attrs, children,
                                 scope, (struct syntax_span_u32_pair){span, instance}, &bar, error))
        return false;
    if (bar.some) {
        attrs = bar.value.first;
        children = bar.value.second;
    }
    // Two layout refusals the compiler can make without measuring
    // (LLP 1017 P1c; the measured ones are bake's). Conservative:
    // only the case nothing on the path can bound is refused.
    // `class=` expands its style's rows first; the node's own
    // attribute of the same name replaces the style's (LLP 1017 P6).
    // @ref LLP 1084 D7 — a grouped list's sheet, under its classes.
    struct slice_option button_context = {};
    struct bool_option separated = {};
    struct bool_option acting = {};
    struct bool_option part_card = {};
    struct ast_attr_list sheet = {};
    struct ast_attr_list_option unmarked = {};
    bool marked = false;
    EACH (a, attrs)
        marked |= slice_starts(a->name, TEXT("ua:")) || slice_starts(a->name, TEXT("$"));
    if (marked) {
        button_context = grouped_button_context(attrs);
        separated = grouped_row_separator(attrs);
        acting = actions_said(attrs);
        part_card = shadow_part(attrs);
        struct ast_attr_list_ast_attr_list_option_pair split_sheet = grouped_split(attrs);
        sheet = split_sheet.first;
        unmarked = split_sheet.second;
        RETAIN(a, &sheet, !shadow_part((struct ast_attr_list){.at = a, .count = 1}).some);
    }
    if (unmarked.some)
        attrs = unmarked.value;
    // A `delete=` that nothing expanded does nothing (`lower-delete-row`).
    struct ast_attr_list_option kept = swipe_rows_stray(tag, attrs);
    if (kept.some)
        attrs = kept.value;
    // The props the tag's package declares, written on the tag, are the
    // module's; nothing below sees them, so a class's rows of the same
    // names stay its box's (LLP 1024 D1).
    struct ast_attr_list_ast_attr_list_pair_option split = native_split_declared(self, tag, attrs);
    struct ast_attr_list declared = {};
    if (split.some) {
        declared = split.value.first;
        attrs = split.value.second;
    }
    struct ast_attr_list_option_slice_list_pair prepared_pair = {};
    if (!media_rows_declarations(attrs, scope, &self->types->shapes, element_fn_body, self, &prepared_pair,
                                 error))
        return false;
    struct ast_attr_list_option prepared = prepared_pair.first;
    struct slice_list optional = prepared_pair.second;
    if (prepared.some)
        attrs = prepared.value;
    bool primary = slice_is(tag, "scroll") && nav_place_primary_scroll(&self->nav_place, attrs);
    bool cover =
        (slice_is(tag, "list") || primary) && nav_place_may_cover(&self->nav_place, self->root->view);
    struct slice_selection_choice_map class_choices = {};
    struct unwritten_rows unwritten = {self, t, tag, parent_tag, attrs, children, span};
    struct slice_option class_label = {};
    struct ast_attr_list_option expanded_rows = {};
    if (has_name(attrs, TEXT("class"))) {
        struct generated_style_id_expr_pair_list now = element_unwritten(&unwritten);
        struct lower_lowerer_ref_slice_pair_option covering = {};
        if (cover)
            covering = (struct lower_lowerer_ref_slice_pair_option){true, {self, tag}};
        struct slice_ast_attr_list_pair_option rows = {};
        if (!class_rows_mapped(attrs, children, element_style, self, now, optional, covering,
                               self->sites ? &class_choices : nullptr, &rows, error))
            return false;
        if (rows.some) {
            class_label = (struct slice_option){true, rows.value.first};
            expanded_rows = (struct ast_attr_list_option){true, rows.value.second};
        }
    }
    struct ast_attr_list_option filled =
        media_rows_fill(&expanded_rows, attrs, element_unwritten, &unwritten, optional);
    if (filled.some)
        attrs = filled.value;
    if (primary && cover) {
        struct ast_attr_list scroll = class_scroll_sheet(
            attrs, expanded_rows.some ? expanded_rows.value : (struct ast_attr_list){}, span);
        EXTEND(&sheet, scroll);
    }
    if (expanded_rows.some && part_card.some)
        shadow_class_rows(&expanded_rows.value, part_card.value);
    // The class's rows by their places: a rewrite below (an animation's
    // longhands composed, a grouped list's rows inserted) moves rows
    // across `class_len`, never their spans (LLP 1122 D6's address).
    struct syntax_span_set class_spans = {};
    if (self->sites && expanded_rows.some)
        EACH (a, expanded_rows.value)
            if (a->written)
                syntax_span_set_add(&class_spans, a->span);
    if (capture_omissions && self->omitted_styles.count) {
        struct ast_attr *cls = find_attr(attrs, TEXT("class"));
        if (cls && cls->value.kind == EXPR_IDENT) {
            struct ast_attr_list *rows =
                slice_ast_attr_list_map_get(self->omitted_styles, cls->value.ident.name);
            if (rows) {
                struct generated_style_id_syntax_span_slice_triple_list shared = {};
                EACH (a, *rows)
                    if (a->written && !has_name(attrs, a->name)
                        && (!part_card.some || shadow_keeps(a, part_card.value))) {
                        struct generated_style_id_syntax_span_slice_triple_list more =
                            class_omitted_style_rows(a);
                        EXTEND(&shared, more);
                    }
                if (shared.count) {
                    // The table visits shared rows before the element's own rows, which win.
                    EXTEND(&shared, omitted_readers);
                    omitted_readers = shared;
                }
            }
        }
    }
    struct ast_attr_list class = expanded_rows.some ? expanded_rows.value : (struct ast_attr_list){};
    struct button_site_option button = {};
    if (!lower_lowerer_button_appearance(self, tag, class, attrs, children, button_context, span, &button,
                                         error))
        return false;
    bool native_button = button.some && button.value.native;
    struct ast_attr_option painted_group = {};
    if (!slice_is(tag, "list")
        && !lower_lowerer_painted_radio_group(self, attrs, class, children, span, &painted_group, error))
        return false;
    // A `button` part as the platform draws it (LLP 1139 D6).
    if (button.some)
        lower_lowerer_button_part(self, span, button.value.native, button.value.bare_reason);
    if (native_button) {
        if (!lower_lowerer_subtitle_site(self, class, attrs, children, error))
            return false;
        bool margins =
            native_margins_said(attrs) || (expanded_rows.some && native_margins_said(expanded_rows.value));
        native_rows(&sheet, margins);
    }
    // @ref LLP 1084 D7 — the platform's separator under a grouped row; a
    // native button row is the platform's control, under none.
    if (native_button)
        separated = (struct bool_option){};
    size_t sheet_len = sheet.count;
    size_t class_len = (expanded_rows.some ? expanded_rows.value.count : 0) + sheet_len;
    if (expanded_rows.some) {
        struct ast_attr_list rows = {};
        EXTEND(&rows, sheet);
        EXTEND(&rows, expanded_rows.value);
        EACH (a, attrs)
            if (!slice_equal(a->name, TEXT("class")))
                PUSH(&rows, *a);
        expanded_rows = (struct ast_attr_list_option){true, rows};
    } else if (sheet.count) {
        struct ast_attr_list rows = sheet;
        EXTEND(&rows, attrs);
        expanded_rows = (struct ast_attr_list_option){true, rows};
    }
    struct ast_attr_list expanded = expanded_rows.some ? expanded_rows.value : attrs;
    bool face_native = self->button_context.some && slice_is(self->button_context.value, "a native button");
    struct ast_attr_list inked =
        ink_symbol_ink(tag, positional, SUBLIST(expanded, sheet_len, expanded.count), face_native,
                       !slice_fn_decl_ref_expr_ref_pair_map_has(self->fns, TEXT("startsWith"))
                           && !records_is_record_call(TEXT("startsWith"), &self->types->shapes));
    if (!popover_surface_check_authored(expanded, error))
        return false;
    struct ast_attr_option surfaced = popover_surface_implied(attrs, span, element_style, self);
    struct ast_attr_list inherited_ws = lower_lowerer_with_style_defaults(self, tag, parent_tag, expanded);
    size_t extra_len =
        inked.count + (painted_group.some ? 1 : 0) + (surfaced.some ? 1 : 0) + inherited_ws.count;
    struct ast_attr_list merged = {};
    EXTEND(&merged, expanded);
    if (extra_len) {
        EXTEND(&merged, inked);
        if (painted_group.some)
            PUSH(&merged, painted_group.value);
        if (surfaced.some)
            PUSH(&merged, surfaced.value);
        EXTEND(&merged, inherited_ws);
    }
    expanded = merged;
    if (slice_is(tag, "dialog")) {
        struct ast_attr *bind = find_attr(expanded, TEXT("bind"));
        if (bind) {
            uint32_t pos = (uint32_t)(bind - expanded.at);
            struct ast_attr removed = *bind;
            REMOVE(&expanded, pos, 1);
            if (self->sites && !self->sites->dialog_bind.some)
                self->sites->dialog_bind = (struct syntax_span_option){true, removed.span};
            if (self->profile == PROFILE_TERMINAL
                || (self->cx.shortcut_platform.some && slice_is(self->cx.shortcut_platform.value, "tvos")))
                return error_err(TEXT("lower-attr-tag"),
                                 TEXT("This host does not support dialog `bind`. Use an explicit "
                                      "confirmation view."),
                                 removed.span, error);
            struct u32_option owner = arm;
            while (owner.some) {
                const struct plan *plan = plan_builder_plan(&self->b);
                const struct regions_row *region = plan_region(plan, plan_arm(plan, owner.value)->region);
                if (region->kind == REGION_KIND_EACH)
                    return error_err(TEXT("lower-attr-tag"),
                                     TEXT("Put the dialog with `bind` outside the repeated rows, beside "
                                          "their container."),
                                     removed.span, error);
                owner = region->arm;
            }
        }
    }
    struct types_scope *resolved = nullptr;
    if (!lower_lowerer_resolve_properties(self, tag, &expanded, scope, &resolved, error))
        return false;
    if (resolved)
        scope = resolved;
    struct ast_node_list_option actions = {};
    if (!swipe_rows_actions(tag, &expanded, children, &actions, error))
        return false;
    if (slice_in(tag, "column", "row", "view", "box")) {
        struct ast_attr *disabled = find_attr(expanded, TEXT("disabled"));
        if (disabled && lower_lowerer_has_form_controls(self, children))
            return error_err(TEXT("lower-attr-tag"),
                             format("A `{}` does not disable its controls. Use `fieldset disabled=…` to "
                                    "disable the group.",
                                    tag),
                             disabled->span, error);
    }
    struct ast_attr_list_option inherited =
        fieldset_inherit(self->cx.native_scene, tag, expanded, scope, span);
    if (inherited.some)
        expanded = inherited.value;
    struct ast_node_list_option disclosed = {};
    if (!lower_lowerer_disclosure(self, (struct slice_slice_option_pair){tag, parent_tag}, expanded, children,
                                  scope, (struct syntax_span_u32_pair){span, instance}, &disclosed, error))
        return false;
    struct syntax_span_option decorations = {};
    if (!decorations_check_field(tag, expanded, &decorations, error))
        return false;
    if (decorations.some && self->sites && slice_is(tag, "input") && !self->sites->input_decorations.some)
        self->sites->input_decorations = decorations;
    bool in_text = parent_tag.some && slice_in(parent_tag.value, "text", "p", "strong", "em", "time");
    struct syntax_span_option atoms = {};
    if (!atoms_check_field(tag, expanded, &atoms, error))
        return false;
    if (atoms.some && self->sites) {
        if (!self->sites->atoms.some)
            self->sites->atoms = atoms;
        if (!has_name(expanded, TEXT("atomFaces")) && !self->sites->undrawn_atoms.some)
            self->sites->undrawn_atoms = atoms;
        if ((in_text || slice_is(tag, "textarea")) && !self->sites->apple_atoms.some)
            self->sites->apple_atoms = atoms;
    }
    if (!values_check_paragraph_dirs(tag, expanded, error))
        return false;
    if (!menus_check_menu_remove(expanded, !parent_tag.some, error))
        return false;
    if (!menus_check_menu_keys(expanded, !parent_tag.some, error))
        return false;
    if (!anchors_record(&self->anchors, expanded, self->cx.shortcut_platform,
                        t.node_type != GENERATED_NODE_TYPE_HEAD, error))
        return false;
    if (!menus_check_invoker(tag, expanded, error))
        return false;
    if (!tips_check(&self->cx, expanded, span, error))
        return false;
    if (!alert_parts_check_authored(expanded, error))
        return false;
    if (!tags_check_exclusion(&t, expanded, self->parent_positioned, error))
        return false;
    // @ref LLP 1121 D3 — a motion token an expansion carried in (a
    // component's prop, a sheet) is written in before the longhands
    // compose with their shorthand.
    struct ast_attr_list_option timed = motion_attrs(expanded, theme_motion_tokens(&self->cx));
    if (timed.some)
        expanded = timed.value;
    struct ast_attr_list_option composed = {};
    if (!lower_lowerer_compose_animation(self, expanded, &composed, error))
        return false;
    if (composed.some)
        expanded = composed.value;
    if (part_card.some && !part_card.value && !shadow_check_animations(expanded, self->keyframes, error))
        return false;
    if (!lower_lowerer_check_required_row(self, n, attrs, expanded, placed_row, native_button, error))
        return false;
    bool in_svg = svg_in_svg(self->svg_depth > 0, parent_tag);
    if (!lengths_check_authored_names(tag, in_svg, expanded, error))
        return false;
    struct ast_attr_list_option lengths = lengths_coerce_lengths(tag, in_svg, expanded);
    if (lengths.some)
        expanded = lengths.value;
    if (!svg_check_svg_content(tag, in_svg, parent_tag, span, error))
        return false;
    // Keep a rejected transform out of the remaining attribute checks,
    // including containing-block validation, while preserving its refusal.
    struct ast_attr_list_option boxed = {};
    struct lower_error box_error = {};
    if (!box_transform_lower(tag, in_svg, expanded, lower_lowerer_animates_transform(self, expanded), &boxed,
                             &box_error)) {
        PUSH(&self->errors, native_name_the_fix(n, box_error));
        size_t removed = 0;
        for (size_t i = 0; i < class_len && i < expanded.count; i++)
            if (refused_transform(tag, &expanded.at[i]))
                removed++;
        struct ast_attr_list kept = {};
        EACH (a, expanded)
            if (!refused_transform(tag, a))
                PUSH(&kept, *a);
        boxed = (struct ast_attr_list_option){true, kept};
        class_len -= removed;
    }
    if (boxed.some) {
        expanded = boxed.value;
        EACH (a, expanded)
            if (slice_is(a->name, "transform")) {
                lower_lowerer_note_transform(self, &a->value, a->span);
                break;
            }
    }
    if (!lower_lowerer_check_svg(self, tag, parent_tag, expanded, error))
        return false;
    const struct ast_attr *vertical = nullptr;
    if (!shorthands_check_writing_mode(expanded, slice_is(tag, "text") && !in_text && !in_svg, &vertical,
                                       error))
        return false;
    if (vertical) {
        if (!shorthands_check_vertical_spacing(expanded, error))
            return false;
        // A class choice can already have split logical pairs into physical sides.
        const struct ast_attr *cls = find_attr(attrs, TEXT("class"));
        if (cls) {
            struct expr tree = class_fold_expr(&cls->value);
            struct slice_syntax_span_pair_list names = class_style_names(&tree);
            EACH (name, names) {
                struct ast_attr_list *rows = slice_ast_attr_list_map_get(self->styles, name->first);
                if (rows && !shorthands_check_vertical_spacing(*rows, error))
                    return false;
            }
        }
    }
    if (!shorthands_check_text_box(tag, parent_tag, expanded, vertical != nullptr, error))
        return false;
    // @ref LLP 1011.002 D3 — the one box `vertical-align` moves.
    bool inline_image = slice_is(tag, "image") && parent_tag.some && tags_paragraph(parent_tag.value);
    if (!images_check_tag(tag, expanded, error))
        return false;
    if (inline_image && !images_check_box_in_text(expanded, error))
        return false;
    struct ast_attr *valign = find_attr(expanded, TEXT("vertical-align"));
    if (valign && !inline_image && !slice_in(tag, "th", "td"))
        return error_err(TEXT("lower-attr-tag"),
                         format("`vertical-align` aligns an `image` in a paragraph's text or a table "
                                "cell's content, not `{}`",
                                tag),
                         valign->span, error);
    // @ref LLP 1034 §8 — an inline run paints in its paragraph's
    // scheme: no host gives a run an appearance of its own.
    if (in_text && slice_in(tag, "text", "strong", "em", "time")) {
        struct ast_attr *scheme = find_attr(expanded, TEXT("color-scheme"));
        if (scheme) {
            *error = (struct lower_error){
                TEXT("lower-attr-tag"),
                TEXT("`color-scheme` on an inline `text` run: a run paints in its paragraph's scheme; set "
                     "it on the paragraph or a box above"),
                scheme->span};
            return false;
        }
    }
    // @ref LLP 1055.000 D4 — an `svg` inside an `svg` is a viewport.
    // Inside an `svg`, `svg` is a viewport and `text` is SVG text
    // (LLP 1055.000 D4, D11).
    if (slice_is(tag, "svg") && svg_in_svg(self->svg_depth > 0, parent_tag))
        t.node_type = GENERATED_NODE_TYPE_SVG_VIEWPORT;
    else if (slice_is(tag, "text") && svg_in_svg(self->svg_depth > 0, parent_tag))
        t.node_type = GENERATED_NODE_TYPE_SVG_TEXT;
    // A native button is as wide as its label in a block, and a `summary` is as wide
    // as its `details`.
    else if (slice_is(tag, "details") && self->cx.native_scene)
        t.fixed_styles = TAGS_COLUMN;
    // @ref LLP 1069.001 D1 — `input`'s `type` is a literal: a text
    // type is a text field, `checkbox` a form control.
    struct ast_attr_list_option canonical_type = controls_canonical_type_attrs(tag, expanded);
    if (canonical_type.some)
        expanded = canonical_type.value;
    if (!controls_check_rel_and_tab_role(tag, in_text, expanded, error))
        return false;
    struct slice_option control = {};
    if (!controls_control(tag, expanded, button.some && button.value.native, &control, error))
        return false;
    struct ast_attr_list_syntax_span_pair_option stepper = {};
    if (!controls_stepper_attrs(control, expanded, &stepper, error))
        return false;
    if (stepper.some && self->sites && !self->sites->stepper.some)
        self->sites->stepper = (struct syntax_span_option){true, stepper.value.second};
    if (stepper.some)
        expanded = stepper.value.first;
    struct slice_option kind = control;
    if (stepper.some)
        kind = (struct slice_option){true, TEXT("stepper")};
    else if (controls_select_multiple(tag, expanded))
        kind = (struct slice_option){true, TEXT("select multiple")};
    if (kind.some)
        t = controls_tag(kind.value, t);
    if (!roles_check_widgets(tag, &t, expanded, error))
        return false;
    struct ast_node_list_option face = {};
    if (!lower_lowerer_control_children(self, tag, control, children, span, &face, error))
        return false;
    const struct ast_attr *indicator = find_attr(expanded, INDICATOR);
    if (indicator) {
        struct ast_node_list_option menu = {};
        if (!lower_lowerer_menu_indicator(self, indicator, expanded, native_button,
                                          face.some ? face.value : children, instance, &menu, error))
            return false;
        if (menu.some)
            face = menu;
    }
    struct ast_node_list authored_children = children;
    if (face.some)
        children = face.value;
    if (control.some && slice_is(control.value, "button") && self->sites && face.some) {
        bool any_progress = false;
        EACH (node, ast_node_walk(children))
            any_progress |= button_spinner_is_progress(*node);
        if (!any_progress) {
            const struct ast_node *spinner = nullptr;
            EACH (node, ast_node_walk(authored_children))
                if (button_spinner_is_progress(*node)) {
                    spinner = *node;
                    break;
                }
            if (!self->sites->button_spinner.some && spinner)
                self->sites->button_spinner = (struct syntax_span_option){true, ast_node_span(spinner)};
        }
    }
    if (!options_check_nesting(tag, parent_tag, span, error))
        return false;
    // As written: the refusal of a `class` names it, not the rows it expands to.
    if (!options_check_optgroup(tag, attrs, span, error))
        return false;
    if (!options_check_datalist(tag, parent_tag, positional, attrs, children, span, error))
        return false;
    if (!multiple_check_options(tag, expanded, children, error))
        return false;
    struct expr_bool_pair_option option_text = {};
    if (!options_held_text(tag, positional, attrs, children, span, &option_text, error))
        return false;
    if (option_text.some) {
        positional = (struct expr_list){.at = &option_text.value.first, .count = 1};
        children = (struct ast_node_list){};
    }
    if (!search_check_results(tag, parent_tag, expanded, error))
        return false;
    if (!search_check_placement(tag, self->in_header, expanded, error))
        return false;
    if (!search_check_scopes(tag, self->in_header, expanded, error))
        return false;
    if (!controls_check_neutral_value(kind, expanded, error))
        return false;
    if (!controls_check_suggestions(tag, kind, expanded, error))
        return false;
    if (!overflow_check_clip_margin(tag, expanded, error))
        return false;
    if (!controls_check_link_interactions(tag, t.node_type, expanded, error))
        return false;
    if (!lower_tables_check(tag, parent_tag, self->in_dl_group, expanded, children, span, error))
        return false;
    if (!controls_check_progress(tag, expanded, children, error))
        return false;
    if (!live_time_check(tag, expanded, span, error))
        return false;
    bool alert = false;
    if (!lower_lowerer_check_menu_shapes(self, tag, parent_tag, expanded, children, span, &alert, error))
        return false;
    struct ast_node_list_option parted =
        lower_lowerer_alert_parts(self, tag, expanded, children, alert, span, instance);
    // The page refers to a title that lowering marks. A native alert shows its first text as
    // its title, however the alert is laid out.
    if (parted.some || (alert && !described_refuses(self->cx.shortcut_platform)))
        syntax_span_set_add(&self->cx.titled_alerts, span);
    if (parted.some)
        children = parted.value;
    struct ast_attr_list_option closedby = menus_implied_closedby(tag, expanded, span, alert);
    if (closedby.some)
        expanded = closedby.value;
    struct ast_attr_list_option menu_only = {};
    if (!menus_menu_only(tag, expanded, span, self->cx.shortcut_platform, &menu_only, error))
        return false;
    if (menu_only.some)
        expanded = menu_only.value;
    struct ast_attr_list_option sheet_column = scroll_bounds_sheet_column(tag, expanded, children, span);
    if (sheet_column.some)
        expanded = sheet_column.value;
    struct ast_attr_list_option numeric = controls_range_attrs(tag, control, expanded);
    if (numeric.some)
        expanded = numeric.value;
    // @ref LLP 1084 D1, D3 — a grouped list's sheet, before its
    // author's rows, and its sections' shape.
    struct inset_sheet_option list = {};
    if (!inset_sheet(tag, expanded, &list, error))
        return false;
    struct ast_attr_list listed = {};
    struct ast_node_list_option sections = {};
    if (list.some) {
        struct ast_node_list_option reorder = {};
        if (!lower_lowerer_reorder_sections(self, expanded, children, scope, &reorder, error))
            return false;
        struct ast_node_list given = reorder.some ? reorder.value : children;
        listed = grouped_list_rows(list.value, span, cover, expanded, given);
        struct grouped_class_rows class_rows = {
            .rows = grouped_class_rows_cb,
            .rows_context = self,
            .inspect = self->sites != nullptr,
            .without_inherited = grouped_without_inherited_cb,
            .without_inherited_context = self,
            .cx = &self->cx,
            .follow = TITLE_FOLLOW_NEVER,
        };
        struct ast_node_list section_nodes = {};
        if (!grouped_sections(list.value, given, class_rows, self->declaration_arms, &section_nodes, error))
            return false;
        sections = (struct ast_node_list_option){true, section_nodes};
        if (self->sites) {
            struct slice_syntax_span_option_pair_x2 uses =
                look_uses(list.value.look, expanded, section_nodes);
            for (size_t i = 0; i < 2; i++) {
                struct slice_syntax_span_option_pair *use = &uses.at[i];
                if (use->second.some) {
                    bool fresh = false;
                    struct syntax_span *slot =
                        slice_syntax_span_map_entry(&self->sites->list_looks, use->first, &fresh);
                    if (fresh)
                        *slot = use->second.value;
                }
            }
        }
        expanded = listed;
        children = section_nodes;
    }
    struct ast_attr_list_option estimated = lower_lowerer_derived_estimate(self, tag, expanded, children);
    if (estimated.some)
        expanded = estimated.value;
    if (!tags_validate_list(tag, expanded, span, error))
        return false;
    bool grouped_list = list.some;
    if (!lower_lowerer_check_collection(self, tag, expanded, children, span, scope, grouped_list, error))
        return false;
    if (self->origin)
        origin_state_list_pitch(self->origin, expanded, children);
    // @ref LLP 1115.000 D16 — whether this list's rows are cells.
    bool cells = cells_rows(tag, expanded, children, grouped_list);
    // A cell's row is no state part's target (LLP 1121 D8).
    // @ref LLP 1116.020 D1 — a cell's `delete=`, its swipe.
    // A grouped list's section, and the column that holds the section's rows.
    bool holds_rows = self->row_depth == GROUPED || (self->row_depth == 2 && slice_is(tag, "column"));
    struct ast_node_list_option swiped = {};
    bool has_swipe = false;
    EACH (child, children)
        has_swipe |= swipe_rows_says(child);
    if (!has_swipe) {
        swiped = (struct ast_node_list_option){};
    } else if (cells) {
        swiped =
            (struct ast_node_list_option){true, swipe_rows_in_swipes(children, swipe_cell_callback, nullptr)};
    } else if (!holds_rows && cells_cards(tag, expanded)) {
        swiped =
            (struct ast_node_list_option){true, swipe_rows_in_swipes(children, swipe_card_callback, self)};
    }
    // A row list is a flex item of its column like any carousel;
    // CSS's own fix keeps its spacers' extent from widening that
    // column: `min-width: 0`, unless the author set one (LLP 1070
    // §3.1).
    bool virtualized = false;
    EACH (a, expanded)
        if (slice_is(a->name, "virtualized") && a->value.kind == EXPR_BOOL && a->value.bool_.value)
            virtualized = true;
    struct ast_attr_list_option row_list = {};
    if (slice_is(tag, "list") && collection_row_list(expanded) && virtualized
        && !has_name(expanded, TEXT("min-width"))) {
        struct ast_attr_list padded = {};
        EXTEND(&padded, expanded);
        struct ast_attr min_width = {
            TEXT("min-width"), {.kind = EXPR_NUMBER, .number = {0.0, span}}, span, IMPLIED};
        PUSH(&padded, min_width);
        row_list = (struct ast_attr_list_option){true, padded};
    }
    if (row_list.some)
        expanded = row_list.value;
    if (!media_check_session(tag, expanded, error))
        return false;
    if (!media_check_part(tag, expanded, error))
        return false;
    if (!frames_check(tag, positional, expanded, error))
        return false;
    struct ast_attr_list_option audio = {};
    if (!media_audio_rows(tag, expanded, span, &audio, error))
        return false;
    if (audio.some)
        expanded = audio.value;
    // @ref LLP 1074 T1 — a box that contains its absolutely positioned
    // descendants on every host is lowered `position: relative`.
    struct may_hold_absolute may_hold = {self, children};
    struct ast_attr_list_option relative = {};
    if (!contain_positioned(&t, expanded, in_svg, span,
                            syntax_span_u32_pair_set_has(self->host_transforms,
                                                         (struct syntax_span_u32_pair){span, instance}),
                            holds_nothing_callback, &may_hold, &relative, error))
        return false;
    if (relative.some)
        expanded = relative.value;
    bool first = !parent_tag.some && !arm.some && order == 0;
    struct ast_attr_list_option back = nav_place_unnamed(&self->nav_place, first, expanded, span);
    if (back.some)
        expanded = back.value;
    if (!controls_check_material_placement(tag, t.node_type, expanded, error))
        return false;
    if (has_name(expanded, TEXT("keyboardgeometrychange")) && !(first && slice_is(tag, "main")))
        return error_err(TEXT("lower-keyboardgeometrychange-root"),
                         TEXT("`keyboardgeometrychange` belongs to the root `main`"), span, error);
    if (slice_is(tag, "scroll")) {
        bool scroll_named = false;
        for (size_t i = 0; i < positional.count && !scroll_named; i++)
            scroll_named = controls_is_scroll_document(tag, &positional.at[i]);
        if (!scroll_bounds_check(expanded, scroll_named, self->parents, span, error))
            return false;
    }
    if (!scroll_zoom_check(tag, expanded, children, span, error))
        return false;
    if (!controls_check_zero_size(tag, expanded, children, span, error))
        return false;
    // The navigation rows as the author wrote them, before the rewrites below.
    bool navigation_key = has_name(expanded, TEXT("navigationKey"));
    bool navigation_back = has_name(expanded, TEXT("navigationBack"));
    static const struct slice NAVIGATION_NAMES[] = {TEXT("navigate"), TEXT("historyswipe"),
                                                    TEXT("navigationHistory")};
    bool navigation_rows[3];
    for (size_t i = 0; i < 3; i++)
        navigation_rows[i] = has_name(expanded, NAVIGATION_NAMES[i]);
    struct syntax_span_option *site = self->sites ? &self->sites->system_spacing : nullptr;
    struct ast_attr_list_option spaced = {};
    if (!system_spacing_lower(tag, expanded, site, &spaced, error))
        return false;
    if (spaced.some)
        expanded = spaced.value;
    // @ref LLP 1116.007 D5 — a route that scrolls a grouped list is on
    // the grouped background, unless its author said otherwise.
    struct ast_attr_list_option grouped_page =
        nav_place_grouped_page(&self->nav_place, tag, expanded, children, span);
    if (grouped_page.some)
        expanded = grouped_page.value;
    // @ref LLP 1116.009 D3 — and a sheet is never transparent.
    struct ast_attr_list_option sheet_page = nav_place_sheet_page(&self->nav_place, expanded, span);
    if (sheet_page.some)
        expanded = sheet_page.value;
    struct nav_place nav_place = {};
    if (!nav_place_enter(&self->nav_place, first, tag, expanded, children, span, &nav_place, error))
        return false;
    // @ref LLP 1038 D8 — only the first root selects navigation; an
    // iframe's `navigate` is its guest's (LLP 1020.002 D2). The history
    // swipe and the ways through history offered are the root's too
    // (LLP 1115.000 D5.5).
    bool elsewhere = parent_tag.some || arm.some || order != 0 || !navigation_key || !navigation_back;
    for (size_t i = 0; i < 3; i++) {
        struct slice name = NAVIGATION_NAMES[i];
        if ((!slice_is(tag, "iframe") || !slice_equal(name, TEXT("navigate"))) && navigation_rows[i]
            && elsewhere)
            return error_err(
                TEXT("lower-navigate-root"),
                format("`{}` belongs to the navigation root (the first root, with navigationKey)", name),
                span, error);
    }
    // @ref LLP 1121 D8 — the state parts, folded or recorded.
    struct state_target_option target = {};
    if (native_button)
        target = (struct state_target_option){true, STATE_TARGET_NATIVE_BUTTON};
    else if (control.some && slice_in(control.value, "select", "checkbox", "range"))
        target = (struct state_target_option){true, STATE_TARGET_NATIVE_FOCUS_OUTLINE};
    else if (control.some || t.node_type == GENERATED_NODE_TYPE_CONTROL)
        target = (struct state_target_option){true, STATE_TARGET_NATIVE_CONTROL};
    else if (self->row_depth == 1)
        target = (struct state_target_option){true, STATE_TARGET_LIST_ROW};
    struct tag_option parent_info = parent_tag.some ? tags_tag(parent_tag.value) : (struct tag_option){};
    bool run = t.node_type == GENERATED_NODE_TYPE_TEXT && parent_info.some
               && parent_info.value.node_type == GENERATED_NODE_TYPE_TEXT;
    struct u8_bindings_row_list_pair_list from_around = {};
    if (!lower_lowerer_child_looks(self, tag, &named, (struct u32_option_u32_option_pair){parent, arm},
                                   instance, (struct state_target_option_bool_pair){target, run}, scope,
                                   locals, &from_around, error))
        return false;
    bool has_state_part = false;
    EACH (a, expanded)
        has_state_part |= state_of(a->name).some;
    if (run && (has_state_part || named.rows.count)) {
        const struct ast_attr *hit = nullptr;
        EACH (a, expanded)
            if (host_state_attr(a)) {
                hit = a;
                break;
            }
        if (!hit)
            EACH (a, named.rows)
                if (host_state_attr(a)) {
                    hit = a;
                    break;
                }
        if (hit)
            return error_err(TEXT("lower-state-target"),
                             TEXT("a state part on a run inside a paragraph: a run's press, hover and focus "
                                  "are its paragraph's; put the part on the paragraph or make the run a box"),
                             hit->span, error);
    }
    // The press's absolute opacity is lowering's, from `:active`.
    EACH (a, expanded)
        if (slice_equal(a->name, PRESS_OPACITY_TO))
            return error_err(
                TEXT("lower-unknown-attr"),
                format("unknown attribute `{}`: the press's opacity is `opacity` in an `:active` "
                       "part, or `-exact-press-opacity`, a share of the node's own",
                       a->name),
                a->span, error);
    struct ast_attr_list_option disabled = {};
    if (slice_is(tag, "button") && self->list_actions.actions.count)
        disabled = lower_lowerer_list_disabled(self, expanded);
    if (disabled.some)
        expanded = disabled.value;
    struct states_folded_option states = {};
    if (has_state_part) {
        struct slice_expr_pair_list implied = {};
        EACH (fixed, t.fixed_styles) {
            struct slice_option row_name = states_row_name(fixed->first);
            if (row_name.some) {
                struct slice_expr_pair item = {row_name.value,
                                               {.kind = EXPR_STR, .str = {fixed->second, span}}};
                PUSH(&implied, item);
            }
        }
        struct expr_option link = lower_lowerer_link_colour(self, tag, parent_tag, expanded, children);
        if (link.some) {
            struct slice_expr_pair item = {TEXT("color"), link.value};
            PUSH(&implied, item);
        }
        if (!lower_lowerer_fold_states(self, expanded, target, implied, class_len, scope, locals,
                                       class_choices, &states, error))
            return false;
    }
    if (states.some)
        expanded = states.value.attrs;
    struct lower_error_option inset_error = lint_inset_conflict(expanded);
    if (inset_error.some) {
        *error = inset_error.value;
        return false;
    }
    struct bindings_row_list bindings = {};
    struct event_kind_u32_plan_code_list_triple_list handlers = {};
    struct u32_option surface = {};
    EACH (fixed, t.fixed_styles)
        PUSH(&bindings,
             lower_style_row(fixed->first, lower_lowerer_fixed(self, true, fixed->second), IMPLIED));
    EACH (fixed, t.fixed_props)
        PUSH(&bindings,
             lower_prop_row(fixed->first, lower_lowerer_fixed(self, false, fixed->second), IMPLIED));
    if (slice_is(tag, "text") && parent_tag.some && slice_is(parent_tag.value, "button")) {
        struct plan_code_option titles = {};
        if (!lower_lowerer_sizing_titles(self, scope, locals, &titles, error))
            return false;
        if (titles.some)
            PUSH(&bindings, lower_prop_row(GENERATED_PROP_ID_TEXT_RESERVATION, titles.value, IMPLIED));
    }
    if (option_text.some && option_text.value.second) {
        // The menu of a host splits the text. HTML has `rows` on a `textarea` only, so a page
        // prints nothing for it here.
        struct plan_code rows = lowerer_number_constant(self, 2.0);
        PUSH(&bindings, lower_prop_row(GENERATED_PROP_ID_ROWS, rows, IMPLIED));
    }
    if (cells) {
        struct plan_code rows = lowerer_bool_constant(self, true);
        PUSH(&bindings, lower_prop_row(GENERATED_PROP_ID_LIST_ROWS, rows, IMPLIED));
    }
    if (acting.some) {
        struct plan_code said = lowerer_bool_constant(self, acting.value);
        PUSH(&bindings, lower_prop_row(GENERATED_PROP_ID_GROUPED_ACTION, said, IMPLIED));
    }
    if (separated.some) {
        struct plan_code on = lowerer_bool_constant(self, separated.value);
        PUSH(&bindings, lower_prop_row(GENERATED_PROP_ID_GROUPED_ROW_SEPARATOR, on, IMPLIED));
    }
    // @ref LLP 1115.000 D6 — the author's own disabled look: no default dim.
    bool styled =
        states.some ? states.value.disabled_look : lower_lowerer_styles_disabled(self, expanded, scope);
    if (styled) {
        struct plan_code on = lowerer_bool_constant(self, true);
        PUSH(&bindings, lower_prop_row(GENERATED_PROP_ID_DISABLED_STYLED, on, IMPLIED));
    }
    lower_lowerer_link_color(self, tag, parent_tag, expanded, children, span, scope, locals, &bindings);
    if (!lower_lowerer_heading_style(self, tag, expanded, scope, locals, &bindings, error))
        return false;
    // CSS Overflow 4 §5.1.1: a clamped text ends in an ellipsis. A browser draws it, and a
    // native host reads it from this row.
    if (self->cx.native_scene && shorthands_clamped(tag, expanded)) {
        struct plan_code end = lower_lowerer_fixed(self, true, TEXT("ellipsis"));
        PUSH(&bindings, lower_style_row(GENERATED_STYLE_ID_TEXT_OVERFLOW, end, IMPLIED));
    }
    bool time_format = false;
    EACH (a, expanded)
        if (slice_is(a->name, "format") && a->value.kind == EXPR_STR
            && slice_in(a->value.str.text, "relative", "timer", "countdown"))
            time_format = true;
    if (slice_is(tag, "time") && time_format) {
        struct plan_code tabular = lower_lowerer_fixed(self, true, TEXT("tabular-nums"));
        PUSH(&bindings, lower_style_row(GENERATED_STYLE_ID_FONT_VARIANT_NUMERIC, tabular, IMPLIED));
    }
    // @ref LLP 1069.001 — an indeterminate
    // `progress` (no `value`, LLP 1116 D8) is busy, as ARIA's
    // `aria-busy`: a bool, which a fixed prop (text) cannot be.
    // @ref LLP 1115.000 D10.2 — a determinate one is full width, as a
    // range is; the indicator keeps its 20 by 20.
    if (slice_is(tag, "progress")) {
        if (controls_full_width(tag, expanded)) {
            EACH (full, FULL_WIDTH) {
                struct plan_code value = lower_lowerer_fixed(self, true, full->second);
                PUSH(&bindings, lower_style_row(full->first, value, IMPLIED));
            }
        } else {
            struct plan_code busy = lowerer_bool_constant(self, true);
            PUSH(&bindings, lower_prop_row(GENERATED_PROP_ID_ACCESSIBILITY_BUSY, busy, IMPLIED));
        }
    }
    // @ref LLP 1048.003 D4 — the page scrolls where this does.
    if (positional.count == 1 && controls_is_scroll_document(tag, &positional.at[0])) {
        const struct ast_attr *bound = find_attr(attrs, TEXT("document"));
        if (bound)
            return error_err(TEXT("lower-attr-tag"),
                             TEXT("`scroll` takes `document` or `document=(…)`, not both"), bound->span,
                             error);
        struct plan_code document = lowerer_bool_constant(self, true);
        PUSH(&bindings, lower_prop_row(GENERATED_PROP_ID_SCROLL_DOCUMENT, document, true));
        positional = (struct expr_list){};
    } else if (positional.count == 1) {
        bool word_bound = false;
        if (!lower_lowerer_control_word(self, tag, &positional.at[0], control, expanded, &bindings,
                                        &word_bound, error))
            return false;
        if (word_bound)
            positional = (struct expr_list){};
    }
    if (positional.count > 0) {
        const struct expr *first = &positional.at[0];
        if (!t.positional.some)
            return error_err(TEXT("lower-positional"),
                             slice_is(tag, "scroll")
                                 ? TEXT("`scroll` takes one word, `document`: `scroll document`")
                                 : format("`{}` takes no positional argument", tag),
                             expr_span(first), error);
        enum generated_prop_id prop = t.positional.value;
        // @ref LLP 1116.007 D3.1 — a symbol by another spelling is its role.
        struct expr_option role = {};
        if (prop_syntax(tag, prop).kind == PROP_SYNTAX_SYMBOL)
            role = symbols_roles(&self->cx, first);
        const struct expr *word = role.some ? &role.value : first;
        struct plan_code code = {};
        if (!attrs_compile_positional_prop(self, tag, word, prop, scope, locals, &code, error))
            return false;
        PUSH(&bindings, lower_prop_row(prop, code, true));
    }
    if (positional.count > 1)
        return error_err(TEXT("lower-positional"), format("`{}` takes at most one positional argument", tag),
                         expr_span(&positional.at[1]), error);
    struct sites_origin_list_option origins = {};
    if (self->sites) {
        origins.some = true;
        for (size_t i = 0; i < bindings.count; i++)
            PUSH(&origins.value, origin_tag());
    }
    struct font_use_list font = {};
    if (!lower_lowerer_font_use(self, expanded, &font, error))
        return false;
    // @ref LLP 1024 D1 — a module tag's own attribute named like
    // a row its box never uses is refused, not bound to nothing;
    // a class's rows are the style's, never a prop. By name over
    // the authored list: `expanded` is rewritten above (an
    // animation shorthand and its longhands compose), so a
    // position in it does not say whose an attribute is.
    bool is_module = native_is_module_tag(tag);
    struct slice_list refused = {};
    if (is_module)
        EACH (a, attrs)
            if (!slice_equal(a->name, TEXT("class"))) {
                struct lower_error_option refusal = native_refused(&self->cx, tag, a);
                if (refusal.some) {
                    PUSH(&refused, a->name);
                    PUSH(&self->errors, refusal.value);
                }
            }
    struct slice_option flex = tags_flex_container(tag, expanded);
    struct slice_option payload_control = controls_payload_control(tag, attrs);
    self->element_children = children.count > 0;
    struct row_choice_map row_choices = {};
    for (size_t index = 0; index < expanded.count; index++) {
        const struct ast_attr *a = &expanded.at[index];
        size_t first_binding = bindings.count;
        if (flex.some) {
            struct lower_error multicol = {};
            if (!tags_multicol_on_flex(flex.value, a, &multicol)) {
                PUSH(&self->errors, multicol);
                continue;
            }
        }
        if ((is_module && native_leftover(tag, a)) || slice_list_has(refused, a->name)
            || slice_equal(a->name, INDICATOR) || slice_is(a->name, "gesture") || dataset_paint_part(a->name)
            || dataset_authored(tag, a->name))
            continue;
        struct ast_attr own = {};
        bool native = self->cx.native_scene;
        struct ast_attr_option_option shown = disclosure_own(tag, a, native);
        if (!shown.some)
            shown = a11y_merge_details(a, native);
        if (shown.some) {
            if (!shown.value.some)
                continue;
            own = shown.value.value;
            a = &own;
        }
        struct lower_error_option toggle = handlers_unheard_toggle(tag, expanded, a, self->in_header);
        if (toggle.some) {
            PUSH(&self->errors, toggle.value);
            continue;
        }
        struct ast_attr_option scoped = hint_ids_scoped(&self->hint_ids, a, instance, arm);
        struct ast_attr_ref_ast_attr_list_pair target_attrs = {scoped.some ? &scoped.value : a, expanded};
        struct lower_error attr_error = {};
        if (!lower_lowerer_attr(self, tag, payload_control, target_attrs, scope, locals, &bindings, &handlers,
                                &surface, (struct u32_option){true, instance}, font, &attr_error)) {
            if (!slice_equal(attr_error.id, TEXT("forma-unknown-token"))
                || !syntax_span_set_has(self->cx.refused_colors, attr_error.span))
                PUSH(&self->errors, native_name_the_fix(n, attr_error));
        }
        if (!origins.some)
            continue;
        // A folded state part's (LLP 1121 D8): its class's where
        // the class wrote every state row in it.
        size_t row_class_len = class_len;
        struct bool_option folded = {};
        if (states.some && size_list_has(states.value.early, index)) {
            row_class_len = states.value.class_len;
            folded = (struct bool_option){true, false};
        } else if (states.some) {
            row_class_len = states.value.class_len;
            if (index >= states.value.base_len)
                folded = (struct bool_option){true, states.value.by_class.at[index - states.value.base_len]};
        }
        bool in_class_label = class_label.some;
        bool pressed =
            states.some && (index >= states.value.pressed || size_list_has(states.value.early, index));
        // Where an author wrote it (LLP 1122 D6; the source map
        // checks the name at the place against the source). A
        // conditional class and folded state keep their choices in
        // the separate development selection program.
        // A written row's origin is its place's: a class's row is
        // one of the class's attributes, whatever a rewrite (an
        // animation composed, a grouped list's rows inserted) did
        // to its position, a state part's row included. A row the
        // compiler wrote goes by position as before.
        bool positioned = in_class_label
                          && ((folded.some && folded.value)
                              || (!folded.some && index >= sheet_len && index < row_class_len));
        bool in_class;
        bool sheet_row;
        if (a->written) {
            in_class = in_class_label && syntax_span_set_has(class_spans, a->span);
            sheet_row = false;
        } else {
            in_class = positioned;
            sheet_row = !folded.some && index < sheet_len;
        }
        struct sites_written_option written = {};
        if (a->written && !folded.some)
            written = (struct sites_written_option){true, {a->span, a->name}};
        struct sites_origin origin = {};
        if (in_class) {
            struct sites_written_option class_written = written;
            if (slice_contains(class_label.value, TEXT("/")))
                class_written.some = false;
            origin = origin_class(class_label.value, class_written);
        } else if (sheet_row) {
            origin = origin_tag();
        } else {
            origin = origin_own(written);
        }
        // A folded `:disabled` or `:checked` row (LLP 1122): its base's attribute
        // where an author wrote it, and each part folded over it, each the class's
        // by its span.
        const struct states_fold *fold = nullptr;
        if (states.some && index >= states.value.base_len && index < states.value.pressed)
            fold = &states.value.folds.at[index - states.value.base_len];
        struct selection_choice_option choice = {};
        struct selection_choice *class_choice = slice_selection_choice_map_get(class_choices, a->name);
        if (fold && fold->selection.some)
            choice = fold->selection;
        else if (class_choice)
            choice = (struct selection_choice_option){true, *class_choice};
        for (size_t b = first_binding; b < bindings.count; b++)
            if (bindings.at[b].kind == BINDING_KIND_STYLE) {
                row_choice_map_remove(&row_choices, bindings.at[b].id, nullptr);
                if (choice.some)
                    row_choice_map_put(&row_choices, bindings.at[b].id, choice.value);
            }
        if (fold) {
            struct sites_origin *base = nullptr;
            if (fold->base.some) {
                struct sites_written base_written = {fold->base.value.first, fold->base.value.second};
                struct slice label = {};
                bool classed = in_class_label && syntax_span_set_has(class_spans, fold->base.value.first);
                if (classed) {
                    label = class_label.value;
                    struct sites_written_option w = {true, base_written};
                    if (slice_contains(label, TEXT("/")))
                        w.some = false;
                    base = BOX(origin_class(label, w));
                } else {
                    base = BOX(origin_own((struct sites_written_option){true, base_written}));
                }
            }
            struct sites_origin_list parts = {};
            EACH (part, fold->parts) {
                bool classed = in_class_label && syntax_span_set_has(class_spans, part->second);
                struct sites_origin of = {};
                if (classed)
                    of = origin_class(class_label.value, (struct sites_written_option){});
                else
                    of = origin_own((struct sites_written_option){});
                struct sites_origin state_origin = {.kind = SITES_ORIGIN_STATE,
                                                    .state = {BOX(of), part->first, part->second}};
                PUSH(&parts, state_origin);
            }
            origin = (struct sites_origin){.kind = SITES_ORIGIN_FOLDED, .folded = {base, parts}};
        }
        // `:active`'s, lowered to the press paint: where it is written.
        if (pressed)
            origin = (struct sites_origin){.kind = SITES_ORIGIN_STATE,
                                           .state = {BOX(origin), TEXT("active"), a->span}};
        origins_resize(&origins.value, bindings.count, origin);
    }
    // @ref LLP 1116.006 D2 — no box where no split shows it (the web shell shows it).
    if (place_split_placeholder(expanded)) {
        struct plan_code none = lower_lowerer_fixed(self, true, TEXT("none"));
        PUSH(&bindings, lower_style_row(GENERATED_STYLE_ID_DISPLAY, none, IMPLIED));
        if (origins.some)
            origins_resize(&origins.value, bindings.count, origin_tag());
    }
    if (button.some && !button.value.native && !has_style_binding(bindings, GENERATED_STYLE_ID_APPEARANCE)) {
        struct plan_code none = lower_lowerer_fixed(self, true, TEXT("none"));
        PUSH(&bindings, lower_style_row(GENERATED_STYLE_ID_APPEARANCE, none, IMPLIED));
        if (origins.some)
            origins_resize(&origins.value, bindings.count, origin_tag());
    }
    struct bool_option native_font = {button.some, button.value.native};
    if (t.node_type == GENERATED_NODE_TYPE_TEXT_INPUT) {
        bool appearance = false;
        if (!lower_lowerer_field_appearance(self, tag, expanded, span, &bindings, &appearance, error))
            return false;
        native_font = (struct bool_option){true, appearance};
        if (origins.some)
            origins_resize(&origins.value, bindings.count, origin_tag());
    } else {
        const struct ast_attr *elsewhere = fields_textfield_elsewhere(expanded);
        if (elsewhere)
            // @ref LLP 1116.007 D4
            return error_err(
                TEXT("lower-appearance"),
                TEXT("`appearance=\"textfield\"` is for a text field (an `input`, a `textarea`): it "
                     "drops a number input's stepper and changes nothing else. Write `\"auto\"` or "
                     "`\"none\"` here"),
                elsewhere->span, error);
    }
    // The web draws a hit slop as a pseudo-element, which an element the browser replaces
    // cannot have. HTML's `button` can.
    bool replaced = t.node_type == GENERATED_NODE_TYPE_IMAGE || t.node_type == GENERATED_NODE_TYPE_TEXT_INPUT
                    || t.node_type == GENERATED_NODE_TYPE_CONTROL || t.node_type == GENERATED_NODE_TYPE_VIDEO
                    || t.node_type == GENERATED_NODE_TYPE_WEB_VIEW;
    if (replaced && !native_button) {
        const struct ast_attr *slop = nullptr;
        struct slice slop_rest = {};
        EACH (a, expanded)
            if (!slop && slice_strip_prefix(a->name, TEXT("-exact-hit-slop"), &slop_rest))
                slop = a;
        if (slop) {
            struct slice name = slop->name;
            struct slice message = {};
            if (slice_in(tag, "input", "textarea", "select"))
                message =
                    format("`{}` on `{}`: a control has no slop, and a box around it does not pass on the "
                           "taps in its own. Put the `{}` and its title in a `label`, which hands it a tap "
                           "anywhere inside. iOS passes no tap to a `range`, and Android passes one to a "
                           "checkbox or a switch only",
                           name, tag, tag);
            else
                message =
                    format("`{}` on `{}`: the web draws a slop as a pseudo-element, which a replaced element "
                           "has none of. Put it on the box or button that holds the `{}`",
                           name, tag, tag);
            return error_err(TEXT("lower-hit-slop"), message, slop->span, error);
        }
    }
    if (!attrs_check_owner_clearance(expanded, error))
        return false;
    if (!attrs_check_layout_pan(expanded, error))
        return false;
    lower_lowerer_check_gesture_handlers(self, expanded, span, handlers);
    // @ref LLP 1069.001 D8 — rows a control derives.
    if (control.some && controls_derived_rows(&bindings)) {
        if (origins.some)
            origins_resize(&origins.value, bindings.count, origin_own((struct sites_written_option){}));
    }
    if (t.node_type == GENERATED_NODE_TYPE_NATIVE_VIEW) {
        struct ast_attr_ref_list rest = {};
        EACH (a, expanded)
            if (native_leftover(tag, a))
                PUSH(&rest, a);
        EACH (d, declared)
            PUSH(&rest, d);
        struct lower_error native_error = {};
        if (!lower_lowerer_native_bindings(self, tag, rest, scope, locals, &bindings, &handlers,
                                           &native_error))
            PUSH(&self->errors, native_error);
        if (origins.some)
            origins_resize(&origins.value, bindings.count, origin_own((struct sites_written_option){}));
    }
    if (slice_is(tag, "scroll") && self->list_actions.actions.count > 0) {
        struct bindings_row_option binding = {};
        if (!lower_lowerer_list_binding(self, expanded, children, scope, locals, &binding, error))
            return false;
        if (binding.some) {
            PUSH(&bindings, binding.value);
            if (origins.some)
                PUSH(&origins.value, origin_own((struct sites_written_option){}));
        }
    }
    lower_lowerer_data_row(self, tag, expanded, scope, locals, &bindings, &origins);
    // Two bindings for one row — a style's and the node's own, a
    // tag's fixed row and an attribute — the last one wins.
    struct u16_set competing = class_dedup_bindings(&bindings, &origins, self->authored_choices.some);
    bool video_listed = t.node_type == GENERATED_NODE_TYPE_VIDEO;
    EACH (c, children)
        if (video_listed && !media_is_source(c))
            video_listed = false;
    if (children.count > 0 && !generated_node_type_can_hold_children(t.node_type) && !video_listed)
        return error_err(TEXT("lower-leaf-children"), format("`{}` cannot hold children", tag),
                         ast_node_span(&children.at[0]), error);
    if (generated_node_type_is_text_leaf(t.node_type)
        && !text_children_check(tag, positional, expanded, vertical, children, error))
        return false;
    lower_lowerer_record_text_style(self, tag, native_font, expanded, span, instance);
    // Before the node is made: a refusal leaves no node behind.
    struct slice_ast_attr_list_pair_list looks =
        states.some ? states.value.looks : (struct slice_ast_attr_list_pair_list){};
    struct slice_syntax_span_set_pair_option class_opt = {};
    if (class_label.some)
        class_opt = (struct slice_syntax_span_set_pair_option){true, {class_label.value, class_spans}};
    struct state_looks state_out = {};
    if (!lower_lowerer_state_looks(self, tag, looks, class_opt, scope, locals, font, &state_out, error))
        return false;
    struct u8_bindings_row_list_pair_list look_rows = state_out.rows;
    struct slice_generated_style_id_sites_origin_pair_list_pair_list look_sites = state_out.sites;
    struct generated_style_id_syntax_span_slice_triple_list look_omissions = state_out.omissions;
    EACH (row, from_around)
        PUSH(&look_rows, *row);
    bool first_root = !parent_tag.some && !arm.some && order == 0;
    if (!lower_lowerer_bind_navigation(self, first_root, span, scope, locals, &bindings, &origins, error))
        return false;
    struct group *group = nullptr;
    if (slice_is(tag, "fieldset")
        && !lower_lowerer_group_scope(self, children, scope, arm, span, &bindings, &origins, &group, error))
        return false;
    uint32_t id = plan_builder_node(&self->b, t.node_type, parent, arm, order, bindings, handlers, surface);
    if (look_rows.count > 0)
        plan_builder_set_looks(&self->b, id, look_rows);
    if (self->sites) {
        struct sites *sites = self->sites;
        if (self->authored_choices.some) {
            struct ast_attr *class_attr = find_attr(attrs, TEXT("class"));
            authored_record(&self->authored_choices.value, sites, id, plan_builder_plan(&self->b), bindings,
                            origins.value, competing, look_rows, class_attr, self->styles);
        }
        overflow_record_scroll_box(sites, id, &t, expanded);
        sites_record_filter(sites, &t, span);
        sites_record_bindings(sites, id, plan_builder_plan(&self->b), attrs, bindings, origins.value);
        struct u32_option site_parent = parent.some ? parent : self->site_parent;
        uint32_t site_instance =
            (self->components.active_instance.some ? self->components.active_instance.value : 0) + instance;
        struct node_site site =
            sites_node_site(span, site_instance, site_parent, button, bindings, origins.value, look_sites);
        if (grouped_row) {
            struct slice_syntax_span_slice_pair_result value_part = {};
            if (native_button) {
                value_part.error =
                    (struct syntax_span_slice_pair){span, TEXT("the platform draws this button")};
            } else {
                struct slice value = {};
                struct syntax_span_slice_pair value_error = {};
                value_part.ok = cell_value_row(&self->cx, n, expanded, &value, &value_error);
                if (value_part.ok)
                    value_part.value = value;
                else
                    value_part.error = value_error;
            }
            struct slice disclosure = actions_disclosure_source(&self->cx, children, span);
            struct sites_presentation presentation = {
                .kind = SITES_PRESENTATION_GROUPED,
                .grouped = {value_part, disclosure},
            };
            site.presentation = (struct sites_presentation_option){true, presentation};
        } else if (slice_is(tag, "header")) {
            site.presentation = (struct sites_presentation_option){true, {.kind = SITES_PRESENTATION_HEADER}};
        } else if (list.some) {
            struct slice_option variant = look_variant(list.value.look);
            if (variant.some) {
                struct sites_presentation presentation = {.kind = SITES_PRESENTATION_LIST,
                                                          .list = variant.value};
                site.presentation = (struct sites_presentation_option){true, presentation};
            }
        }
        site.component_def = self->components.active_def;
        site.slot_hosts = u32_list_clone(self->site_slot_hosts);
        if (look_omissions.count == 0) {
            site.omitted = omitted_readers;
        } else {
            // A base omission explains a default before a state-only omission.
            EACH (o, omitted_readers)
                PUSH(&look_omissions, *o);
            site.omitted = look_omissions;
        }
        struct syntax_span *extent = syntax_span_syntax_span_map_get(sites->extents, span);
        site.end = extent ? *extent : span;
        EACH (p, self->part_names)
            if (syntax_span_equal(p->first, span)) {
                site.part = (struct slice_option){true, p->second};
                break;
            }
        EACH (l, self->library_nodes)
            if (syntax_span_equal(l->first, span)) {
                site.library = (struct slice_option){true, l->second};
                break;
            }
        PUSH(&sites->nodes, site);
        EACH (entry, row_choices) {
            struct selection_pending pending = {
                .key = ((uint64_t)id << 32) | entry->key,
                .choice = entry->value,
                .scope = types_scope_clone(scope),
                .locals = locals,
                .def = self->components.active_def,
            };
            PUSH(&sites->pending, pending);
        }
    }
    if (named.rows.count > 0) {
        if (self->sites)
            EACH (p, child_looks_pressed(named.rows))
                PUSH(&self->sites->pressed_children, *p);
        lower_lowerer_name_children(self, id, instance, named.rows);
    }
    // The children this element lowers in place of the authored ones, first match.
    struct ast_node_list final_children = written_children;
    struct ast_node_list_option implied = {};
    if (actions.some)
        final_children = actions.value;
    else if (sections.some)
        final_children = sections.value;
    else if (swiped.some)
        final_children = swiped.value;
    else if (face.some)
        final_children = face.value;
    else if (parted.some || disclosed.some)
        final_children = parted.some ? parted.value : disclosed.value;
    else if ((implied = tables_implied_bodies(tag, authored_children, span, instance)).some)
        final_children = implied.value;
    else if (bar.some)
        final_children = bar.value.second;
    else if (option_text.some)
        final_children = (struct ast_node_list){};
    else if (player.some)
        final_children = player.value.second;
    struct menu_rows_parent_option_slice_option_pair menu =
        menu_rows_parent_step(self->menu_parent, tag, control,
                              native_button || t.node_type == GENERATED_NODE_TYPE_PRESSABLE, expanded);
    struct ast_attr *position = nullptr;
    EACH (a, expanded)
        if (slice_is(a->name, "position"))
            position = a;
    bool positioned =
        !parent_tag.some
        || (position && !(position->value.kind == EXPR_STR && slice_is(position->value.str.text, "static")));
    EACH (fixed, t.fixed_styles)
        if (fixed->first == GENERATED_STYLE_ID_POSITION_TYPE && !slice_is(fixed->second, "static"))
            positioned = true;
    struct bool_option horizontal_flex = {};
    bool has_class = false;
    EACH (a, attrs)
        if (slice_is(a->name, "class") && a->value.kind != EXPR_IDENT)
            has_class = true;
    if (!has_class)
        horizontal_flex = width_horizontal_flex(t.fixed_styles, expanded);
    uint8_t rows = 0;
    if (grouped_list)
        rows = GROUPED;
    else if (cells || (self->row_depth == 1 && has_name(expanded, TEXT("swipeTrailing"))))
        rows = 1;
    *out = (struct element_step){
        .id = id,
        .group = group,
        .children = final_children,
        .tag = tag,
        .enters = slice_is(tag, "svg"),
        .positioned = positioned,
        .button_context = menu.second,
        .menu_parent = menu.first,
        .parents = parents_inside(self->parents, tag, t.fixed_styles, expanded),
        .horizontal_flex = horizontal_flex,
        .nav_place = nav_place,
        .rows = rows,
    };
    return true;
}
