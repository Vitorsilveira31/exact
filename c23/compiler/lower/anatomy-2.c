// contract/lower/src/anatomy.rs
#include "lower.h"

struct anatomy_style {
    struct slice name;
    struct ast_attr_ref_list rows;
};

LIST(anatomy_style_list, struct anatomy_style);

static const struct style_decl *anatomy_style_named(const struct ast_file *file, struct slice name) {
    for (uint32_t i = file->styles.count; i > 0; i--)
        if (slice_equal(file->styles.at[i - 1].name, name))
            return &file->styles.at[i - 1];
    return nullptr;
}

static const struct part_decl *anatomy_part_named(const struct anatomy *a, struct slice name) {
    EACH (p, a->parts)
        if (slice_equal(p->name, name))
            return p;
    return nullptr;
}

static struct slice anatomy_from(struct anatomy_style_list styles, const struct ast_attr *a) {
    EACH (style, styles)
        EACH (r, style->rows)
            if (*r == a)
                return format("`style {}`", style->name);
    return TEXT("its own row");
}

static bool anatomy_only_control(struct slice_list groups) {
    EACH (g, groups)
        if (!slice_is(*g, "control"))
            return false;
    return true;
}

static bool anatomy_has_corner(const struct ast_attr *a) {
    EACH (id, anatomy_rows_of(a))
        if (*id == GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT
            || *id == GENERATED_STYLE_ID_BORDER_RADIUS_TOP_RIGHT
            || *id == GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT
            || *id == GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT)
            return true;
    return false;
}

static bool anatomy_outside_control(const struct ast_attr *a, bool button) {
    EACH (id, anatomy_rows_of(a))
        if (!anatomy_control_rows(button, *id))
            return true;
    return false;
}

static bool anatomy_unheld(const struct ast_attr *a, struct slice_list groups) {
    EACH (id, anatomy_rows_of(a)) {
        bool held = false;
        EACH (g, groups)
            held = held || anatomy_holds(*g, *id);
        if (!held)
            return true;
    }
    return false;
}

static bool anatomy_flagged(struct lower_error_list refused, const struct ast_component *c,
                            const struct mark *m) {
    struct slice said = format("part `{}` of `{}`", m->part, c->name);
    EACH (e, refused)
        if (syntax_span_equal(e->span, m->span)
            || (slice_is(e->id, "lower-anatomy-control") && slice_contains(e->message, said)))
            return true;
    return false;
}

// anatomy.rs:317-414
struct lower_error_list anatomy_rows(const struct ast_component *c, const struct ast_file *file,
                                     const struct part_decl *decl, const struct mark *m) {
    struct lower_error_list out = {};
    struct slice_ast_attr_list_ast_node_list_triple_option found = anatomy_element(c->view, m->node);
    if (!found.some)
        return out;
    struct slice tag = found.value.first;
    struct ast_attr_list attrs = found.value.second;
    struct slice comp = c->name;
    struct slice part = decl->name;
    struct slice_list groups = {};
    EACH (g, decl->groups)
        PUSH(&groups, g->first);
    struct slice said = slice_join(groups, TEXT(" "));
    // The style a name finds is the one lowering keeps (the last), and a class row the node sets
    // itself never reaches it (`class::rows`).
    struct anatomy_style_list styles = {};
    EACH (cls, anatomy_classes(attrs)) {
        const struct style_decl *s = anatomy_style_named(file, cls->first);
        if (s)
            PUSH(&styles, {cls->first, anatomy_surviving(s->attrs, attrs)});
    }
    struct ast_attr_ref_list all = {};
    EACH (style, styles)
        EACH (a, style->rows)
            PUSH(&all, *a);
    EACH (a, attrs)
        PUSH(&all, a);
    bool control = slice_list_has(groups, TEXT("control"));
    if (anatomy_native(tag, all, control)) {
        if (!anatomy_only_control(groups)) {
            PUSH(&out, {TEXT("lower-anatomy-control"),
                        format("part `{}` of `{}` is a native `{}`: a native control's part takes the "
                               "`control` group alone (`{}`), not `{}`{}",
                               part, comp, tag,
                               anatomy_declared(part, LIST_OF(struct slice_list, TEXT("control"))), said,
                               slice_is(tag, "button") ? TEXT("; a `button` with `appearance=\"none\"` is a "
                                                              "bare box, which takes the other groups")
                                                       : TEXT("")),
                        decl->span});
            return out;
        }
        bool button = slice_is(tag, "button");
        EACH (a, all)
            if (anatomy_outside_control(*a, button))
                PUSH(&out,
                     {TEXT("lower-anatomy-control"),
                      format("`{}` ({}) on part `{}` of `{}`, a native `{}`: the `control` group takes {}",
                             (*a)->name, anatomy_from(styles, *a), part, comp, tag,
                             button ? TEXT("`accent-color` and the rows a native button carries")
                                    : TEXT("`accent-color` alone")),
                      (*a)->span});
        // A corner keeps a button native only with `appearance="auto"`:
        // without it the button is demoted to a bare box (`buttons.rs`).
        const struct ast_attr *radius = nullptr;
        EACH (a, all)
            if (anatomy_has_corner(*a)) {
                radius = *a;
                break;
            }
        struct slice_option ap = anatomy_appearance(all);
        if (button && radius && !(ap.some && slice_is(ap.value, "auto")))
            PUSH(&out, {TEXT("lower-anatomy-control"),
                        format("`{}` on part `{}` of `{}`: a corner keeps a native button native only with "
                               "`appearance=\"auto\"`, else it draws as a bare box",
                               radius->name, part, comp),
                        radius->span});
        return out;
    }
    if (control) {
        PUSH(&out, {TEXT("lower-anatomy-control"),
                    format("part `{}` of `{}` is a `{}`, no native control: the `control` group is a native "
                           "control's alone",
                           part, comp, tag),
                    decl->span});
        return out;
    }
    EACH (style, styles)
        EACH (a, style->rows)
            if (anatomy_unheld(*a, groups))
                PUSH(&out, {TEXT("lower-anatomy-row"),
                            format("`{}` in `style {}`, which `class` brings to part `{}` of `{}`: the part "
                                   "takes `{}`, and a class brings a part only its groups' rows",
                                   (*a)->name, style->name, part, comp, said),
                            (*a)->span});
    return out;
}

static bool anatomy_refused_at(struct u32_u32_lower_error_triple_list refused, struct syntax_span span) {
    EACH (r, refused)
        if (r->first == span.line && r->second == span.col)
            return true;
    return false;
}

// The part of a `forma` name before its first `.`, the component of a short name.
static struct slice anatomy_param_short(struct slice name) {
    struct slice before = {}, after = {};
    return slice_split_once(name, TEXT("."), &before, &after) ? before : name;
}

static bool anatomy_param_under_library(const struct ast_file *file, struct slice name) {
    EACH (p, file->library_packages)
        if (slice_starts(name, format("{}/", *p)))
            return true;
    return false;
}

static bool anatomy_param_exported(const struct ast_file *file, struct slice name) {
    if (slice_contains(name, TEXT("#")) || slice_contains(name, TEXT("/")))
        return false;
    EACH (i, file->library) {
        struct slice before = {}, after = {};
        if (slice_rsplit_once(*i, TEXT("#"), &before, &after)
            && slice_equal(after, anatomy_param_short(name)))
            return true;
    }
    return false;
}

// anatomy.rs:420-468
struct u32_u32_lower_error_triple_list anatomy_param_lines(const struct design *design,
                                                           struct param_token_list params,
                                                           struct slice_list identities,
                                                           const struct ast_file *file) {
    struct u32_u32_lower_error_triple_list out = {};
    struct params_resolver resolver = params_resolver_new(params, identities);
    EACH (entry, design->params) {
        struct slice name = entry->name.value;
        const struct param_token *p = nullptr;
        struct lower_error e = {};
        bool ok = params_resolver_resolve(&resolver, name, &p, &e);
        struct lower_error error = {};
        if (!ok && slice_is(e.id, "forma-param-unknown") && anatomy_param_under_library(file, name)) {
            error = (struct lower_error){
                TEXT("forma-package-unknown"),
                format("`{}` in the design's `params` block names no param of the library: its names are its "
                       "API, so a renamed or removed one fails the build",
                       name),
                {}};
        } else if (!ok && slice_is(e.id, "forma-param-unknown") && anatomy_param_exported(file, name)) {
            error = (struct lower_error){
                TEXT("forma-param-short-library"),
                format("`{}` names no param, and `{}` is a library component: a library's params are named "
                       "in full (`<package>/<file>#{}.<param>`), so a renamed or removed one fails the build",
                       name, anatomy_param_short(name), anatomy_param_short(name)),
                {}};
        } else if (ok && !slice_contains(name, TEXT("#")) && slice_list_has(file->library, p->identity)) {
            error = (struct lower_error){
                TEXT("forma-param-short-library"),
                format("`{}` names a library component's param by its short name: write it in full, `{}`",
                       name, p->full),
                {}};
        } else {
            continue;
        }
        PUSH(&out, {entry->name.line, entry->name.col, error});
    }
    return out;
}

// anatomy.rs:473-488
struct lower_error_list anatomy_unknown_params(const struct design *design, struct param_token_list params,
                                               const struct ast_file *file, uint32_t source_id) {
    struct slice_list identities = params_identities(file);
    struct u32_u32_lower_error_triple_list refused = anatomy_param_lines(design, params, identities, file);
    struct lower_error_list unknown = params_unknown(design, params, identities, source_id);
    RETAIN(w, &unknown, !anatomy_refused_at(refused, w->span));
    return unknown;
}

// anatomy.rs:491-505
struct lower_error_list anatomy_platform(const struct ast_file *file) {
    if (!file->library_packages.count)
        return (struct lower_error_list){};
    // A package without a design may relay or shadow a library's provider.
    struct ast_component_ref_bool_pair_list components = {};
    EACH (c, file->components) {
        if (c->params.package.some)
            PUSH(&components, {c, slice_list_has(file->library_packages, c->params.package.value)});
    }
    return platform_check(file, components);
}

static struct slice_list_option anatomy_columns(struct slice v) {
    struct slice_f32_pair_list_option cols = scale_ranged(v);
    if (!cols.some)
        return (struct slice_list_option){};
    struct slice_list out = {};
    EACH (col, cols.value)
        PUSH(&out, scale_px(col->second));
    return (struct slice_list_option){true, out};
}

static struct slice_list_option anatomy_fold(void *context, struct slice name) {
    struct lower_cx *cx = context;
    // The design's own token first (a base name it sets among them); a base name it leaves unset,
    // or an expression over one, in every column.
    struct measure_kind_slice_list_pair_option measured = theme_measure_written(cx, name);
    if (!measured.some)
        return anatomy_columns(name);
    struct slice_list values = {};
    EACH (v, measured.value.second) {
        struct slice_list_option cols = anatomy_columns(*v);
        if (cols.some)
            EXTEND(&values, cols.value);
        else
            PUSH(&values, *v);
    }
    return (struct slice_list_option){true, values};
}

// anatomy.rs:528-628
void lower_lowerer_check_anatomy(struct lower_lowerer *self, const struct ast_file *file) {
    EACH (e, anatomy_platform(file))
        lower_lowerer_own_push(self, *e);
    for (uint32_t ci = 0; ci < file->components.count; ci++) {
        const struct ast_component *c = &file->components.at[ci];
        // An exported library component's slot (LLP 1139 D0, D4).
        bool library = c->params.identity.some && slice_list_has(file->library, c->params.identity.value);
        if (library) {
            struct syntax_span_list spans = {};
            anatomy_element_spans(c->view, &spans);
            EACH (s, spans)
                PUSH(&self->library_nodes, {*s, c->params.identity.value});
        }
        // The library rules (LLP 1139 D1, D6): an exported component's knobs and controls; any
        // component of a library package's host reads.
        if (library) {
            struct types_ty_list derives = {};
            if (ci < self->types->components.count)
                derives = self->types->components.at[ci].derives;
            struct controls ctl = library_control(c, derives);
            EACH (e, library_literal(&self->cx, c, file))
                lower_lowerer_own_push(self, *e);
            EACH (e, ctl.refused)
                lower_lowerer_own_push(self, *e);
            EXTEND(&self->library_buttons, ctl.buttons);
        }
        if (library && c->unnamed_slot) {
            EACH (e, slot_check(c, file, anatomy_fold, &self->cx))
                lower_lowerer_own_push(self, *e);
        }
        if (anatomy_is_empty(&c->anatomy))
            continue;
        struct lower_error_list refused = anatomy_check(c, file);
        EACH (m, c->anatomy.marks)
            if (m->own && anatomy_part_named(&c->anatomy, m->part))
                PUSH(&self->part_names, {m->node, m->part});
        EACH (m, c->anatomy.marks) {
            if (!m->own || anatomy_flagged(refused, c, m))
                continue;
            const struct part_decl *decl = anatomy_part_named(&c->anatomy, m->part);
            if (!decl)
                continue;
            bool control = true;
            EACH (g, decl->groups)
                if (!slice_is(g->first, "control"))
                    control = false;
            struct slice_ast_attr_list_ast_node_list_triple_option found = anatomy_element(c->view, m->node);
            if (found.some && slice_is(found.value.first, "button"))
                PUSH(&self->control_parts, {m->node, m->span, m->part, c->name, control});
        }
        EACH (e, refused)
            lower_lowerer_own_push(self, *e);
    }
}

// anatomy.rs:637-662
void lower_lowerer_button_part(struct lower_lowerer *self, struct syntax_span node, bool native,
                               struct slice_option reason) {
    // A library button with a control's role, drawn as a bare box (D6).
    if (!native) {
        for (uint32_t i = 0; i < self->library_buttons.count; i++) {
            if (syntax_span_equal(self->library_buttons.at[i].span, node)) {
                struct lower_error e = self->library_buttons.at[i];
                uint32_t last = --self->library_buttons.count;
                self->library_buttons.at[i] = self->library_buttons.at[last];
                lower_lowerer_own_push(self, e);
                break;
            }
        }
    }
    const struct control_part *found = nullptr;
    EACH (p, self->control_parts)
        if (syntax_span_equal(p->node, node)) {
            found = p;
            break;
        }
    if (!found)
        return;
    struct control_part p = *found;
    struct slice message = {};
    if (p.control && !native) {
        struct slice why = reason.some ? reason.value : TEXT("its `appearance` is `none`");
        message = format("part `{}` of `{}` is a native button the platform draws as a bare box here: {} (a "
                         "library control is refused where an app's button would be demoted)",
                         p.part, p.component, why);
    } else if (!p.control && native) {
        message = format("part `{}` of `{}` is a button the platform draws as its own here: a native "
                         "button's part takes the `control` group alone (`{}`); write `appearance=\"none\"` "
                         "for the authored pressable, which takes the other groups",
                         p.part, p.component,
                         anatomy_declared(p.part, LIST_OF(struct slice_list, TEXT("control"))));
    } else {
        return;
    }
    lower_lowerer_own_push(self, (struct lower_error){TEXT("lower-anatomy-control"), message, p.mark});
}

// anatomy.rs:762-775
void anatomy_reads(const struct expr *e, struct slice_list *bound, bool inside, struct slice_list *out) {
    if (e->kind == EXPR_IDENT && inside && !slice_list_has(*bound, e->ident.name)
        && !slice_list_has(*out, e->ident.name))
        PUSH(out, e->ident.name);
    inside = inside || e->kind == EXPR_TERNARY || e->kind == EXPR_MATCH;
    EACH (pair, expr_scoped_operands(e)) {
        uint32_t mark = bound->count;
        EXTEND(bound, binds_iter(pair->second));
        anatomy_reads(pair->first, bound, inside, out);
        bound->count = mark;
    }
}
