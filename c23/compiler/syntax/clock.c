// contract/syntax/src/clock.rs
#include "syntax.h"

static const struct slice CSS_KEYWORDS_1[] = {
    TEXT("auto"),  TEXT("none"),   TEXT("inherit"),      TEXT("initial"),
    TEXT("unset"), TEXT("revert"), TEXT("revert-layer"),
};
static const struct slice_list CSS_KEYWORDS = {(void *)CSS_KEYWORDS_1, 7, 0};

static bool clock_is_timeline(const struct ast_attr *a);

// clock.rs:21-28
bool clock_resolve_clock_timelines(struct ast_file *file, struct syntax_error *error) {
    struct slice_slice_map names = {};
    EACH (timeline, file->timelines)
        slice_slice_map_put(&names, timeline->name, timeline->name);
    return clock_resolve_clock_timelines_in(file, names, error);
}

// Adds `name` to `locals` when `names` maps it, which is when a timeline may be meant by it.
static void clock_add_local(struct slice_slice_map names, struct slice_set *locals, struct slice name) {
    if (slice_slice_map_has(names, name))
        slice_set_add(locals, name);
}

// clock.rs:33-91
bool clock_resolve_clock_timelines_in(struct ast_file *file, struct slice_slice_map names,
                                      struct syntax_error *error) {
    EACH (style, file->styles) {
        struct slice_set params = {};
        EACH (p, style->params)
            slice_set_add(&params, p->name);
        TRY(clock_attrs(names, params, &style->attrs, error));
        const struct ast_attr *unknown = nullptr;
        EACH (a, style->attrs)
            if (a->value.kind == EXPR_IDENT && !slice_set_has(params, a->value.ident.name)) {
                unknown = a;
                break;
            }
        if (unknown) {
            struct slice name = unknown->value.ident.name;
            struct syntax_span span = unknown->value.ident.span;
            if (!clock_is_timeline(unknown)) {
                struct slice_list listed = {};
                EACH (p, style->params)
                    PUSH(&listed, format("`{}`", p->name));
                struct slice takes = listed.count ? format(": a bare name here is a parameter ({})",
                                                           slice_join(listed, TEXT(", ")))
                                                  : TEXT(", which takes no parameters");
                *error = (struct syntax_error){
                    TEXT("type-unknown-name"),
                    format("unknown name `{}` in `style {}`{}; a CSS keyword is quoted, as in "
                           "`display=\"flex\"`",
                           name, style->name, takes),
                    span,
                };
                return false;
            }
            *error = (struct syntax_error){
                TEXT("contract-timeline-unknown"),
                format("`{}={}` in `style {}`: no `timeline {}` is declared or used", unknown->name, name,
                       style->name, name),
                unknown->span,
            };
            return false;
        }
    }
    if (!names.count)
        return true;
    EACH (component, file->components) {
        struct slice_set locals = {};
        EACH (p, component->props)
            clock_add_local(names, &locals, p->name);
        EACH (p, component->injects)
            clock_add_local(names, &locals, p->name);
        EACH (b, component->states)
            clock_add_local(names, &locals, b->name);
        EACH (b, component->derives)
            clock_add_local(names, &locals, b->name);
        EACH (r, component->resources)
            clock_add_local(names, &locals, r->name);
        EACH (m, component->mutations)
            clock_add_local(names, &locals, m->name);
        EACH (a, component->actions)
            clock_add_local(names, &locals, a->name);
        // Members its other files declare (LLP 1091.002 D5).
        EACH (member, component->members.outer)
            clock_add_local(names, &locals, member->first);
        TRY(clock_nodes(names, locals, &component->view, error));
    }
    return true;
}

// clock.rs:104-106
static bool clock_is_timeline(const struct ast_attr *a) {
    return slice_is(a->name, "animation-timeline") || slice_is(a->name, "animationTimeline");
}

// clock.rs:108-144
bool clock_attrs(struct slice_slice_map names, struct slice_set locals, struct ast_attr_list *attrs,
                 struct syntax_error *error) {
    EACH (a, *attrs) {
        if (!clock_is_timeline(a))
            continue;
        if (a->value.kind == EXPR_IDENT) {
            const struct slice *to = slice_slice_map_get(names, a->value.ident.name);
            if (to && !slice_set_has(locals, a->value.ident.name))
                a->value =
                    (struct expr){EXPR_STR, .str = {format("-exact-clock({})", *to), a->value.ident.span}};
        } else if (a->value.kind == EXPR_STR) {
            // CSS's own keywords stay CSS's, whatever a `timeline` is named,
            // and where a local takes the name, the unquoted spelling is it.
            struct slice text = slice_trim(a->value.str.text);
            if (slice_slice_map_has(names, text) && !slice_set_has(locals, text)
                && !slice_list_has(CSS_KEYWORDS, slice_ascii_lower(text))) {
                *error = (struct syntax_error){
                    TEXT("contract-timeline-quoted"),
                    format(
                        "`{}=\"{}\"` is a string, not the declared `timeline {}`: write it unquoted, `{}={}`",
                        a->name, text, text, a->name, text),
                    a->value.str.span,
                };
                return false;
            }
        }
    }
    return true;
}

// clock.rs:146-166
bool clock_nodes(struct slice_slice_map names, struct slice_set locals, struct ast_node_list *list,
                 struct syntax_error *error) {
    EACH (node, *list) {
        if (node->kind == AST_NODE_ELEMENT)
            TRY(clock_attrs(names, locals, &node->element.attrs, error));
        EACH (child, ast_node_scoped_child_lists_mut(node)) {
            struct binds binds = child->second;
            if (!binds.names.count && !binds.index.some) {
                TRY(clock_nodes(names, locals, child->first, error));
                continue;
            }
            struct slice_set inner = slice_set_clone(locals);
            EACH (name, binds.names)
                slice_set_add(&inner, *name);
            if (binds.index.some)
                slice_set_add(&inner, binds.index.value);
            TRY(clock_nodes(names, inner, child->first, error));
        }
    }
    return true;
}
