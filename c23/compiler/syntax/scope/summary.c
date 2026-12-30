// contract/syntax/src/scope/summary.rs
#include "../syntax.h"

static void summary_collect_component(const struct ast_component *c, const struct v_next_syntax *vnext,
                                      struct slice_set *bound, struct slice_set *called,
                                      struct slice_set *sources);
static void summary_collect_property(const struct property_decl *prop, struct slice_set *bound,
                                     struct slice_set *called);

// summary.rs:23-129
struct file_ref_summary summary(const struct ast_file *file) {
    struct file_ref_summary out = {};
    EACH (style, file->styles) {
        EACH (p, style->params)
            slice_set_add(&out.bound, p->name);
        summary_collect_attrs(style->attrs, false, &out.bound, &out.called);
        summary_collect_attrs(style->media, false, &out.bound, &out.called);
    }
    EACH (decoration, file->decorations)
        summary_collect_attrs(decoration->attrs, false, &out.bound, &out.called);
    EACH (atom, file->atoms)
        summary_collect_attrs(atom->attrs, false, &out.bound, &out.called);
    EACH (k, file->keyframes) {
        EACH (frame, k->frames)
            summary_collect_attrs(frame->attrs, false, &out.bound, &out.called);
    }
    EACH (f, file->fns) {
        EACH (p, f->params)
            slice_set_add(&out.bound, p->name);
        summary_collect_expr(&f->body, &out.bound, &out.called);
    }
    if (file->routes.some) {
        EACH (row, file->routes.value.rows) {
            EACH (field, row->fields) {
                const struct expr *value = &field->value;
                bool source = slice_is(field->name, "pages") && value->kind == EXPR_CALL;
                if (source) {
                    bool declared = false;
                    EACH (f, file->fns)
                        declared |= slice_equal(f->name, value->call.name);
                    EACH (s, file->shapes)
                        declared |= slice_equal(s->name, value->call.name);
                    EACH (e, file->enums)
                        declared |= slice_equal(e->name, value->call.name);
                    source = !declared;
                }
                if (source) {
                    slice_set_add(&out.sources, value->call.name);
                    EACH (arg, value->call.args)
                        summary_collect_expr(arg, &out.bound, &out.called);
                } else {
                    summary_collect_expr(value, &out.bound, &out.called);
                }
            }
        }
    }
    EACH (test, file->tests)
        EACH (step, test->steps)
            if (step->kind == TEST_STEPS_STEP_EXPECT_STATE)
                summary_collect_expr(&step->expect_state.value, &out.bound, &out.called);
    EACH (prop, file->properties)
        summary_collect_property(prop, &out.bound, &out.called);
    const struct v_next_syntax *vnext = name_spans_vnext(&file->names);
    EACH (c, file->components)
        summary_collect_component(c, vnext, &out.bound, &out.called, &out.sources);
    if (file->members.some)
        summary_collect_component(&file->members.value, vnext, &out.members_bound, &out.called, &out.sources);
    if (vnext) {
        EACH (e, vnext->prop_defaults)
            summary_collect_expr(&e->value, &out.bound, &out.called);
        EACH (a, vnext->asserts) {
            summary_collect_expr(&a->lhs, &out.bound, &out.called);
            if (a->rhs.some)
                summary_collect_expr(&a->rhs.value, &out.bound, &out.called);
        }
        EACH (sc, vnext->assert_scenarios) {
            EACH (arg, sc->args)
                summary_collect_expr(&arg->value, &out.bound, &out.called);
            EACH (step, sc->steps) {
                if (step->kind == ASSERT_STEP_DO) {
                    EACH (arg, step->do_.args)
                        summary_collect_expr(arg, &out.bound, &out.called);
                } else {
                    summary_collect_expr(&step->expect.lhs, &out.bound, &out.called);
                    if (step->expect.rhs.some)
                        summary_collect_expr(&step->expect.rhs.value, &out.bound, &out.called);
                }
            }
        }
        EACH (p, vnext->previews) {
            EACH (opt, p->options)
                summary_collect_expr(&opt->value, &out.bound, &out.called);
            EACH (b, p->provides)
                summary_collect_expr(&b->expr, &out.bound, &out.called);
            summary_collect_nodes(p->body, &out.bound, &out.called);
        }
    }
    return out;
}

// summary.rs:131-231
static void summary_collect_component(const struct ast_component *c, const struct v_next_syntax *vnext,
                                      struct slice_set *bound, struct slice_set *called,
                                      struct slice_set *sources) {
    EACH (p, c->props)
        slice_set_add(bound, p->name);
    EACH (p, c->injects)
        slice_set_add(bound, p->name);
    EACH (b, c->states) {
        summary_collect_expr(&b->expr, bound, called);
        slice_set_add(bound, b->name);
    }
    EACH (b, c->derives)
        slice_set_add(bound, b->name);
    EACH (r, c->resources)
        slice_set_add(bound, r->name);
    EACH (m, c->mutations)
        slice_set_add(bound, m->name);
    EACH (a, c->actions)
        slice_set_add(bound, a->name);
    struct ast_binding_ref_list providers = ast_component_provider_bindings(c);
    EACH (b, providers)
        summary_collect_expr(&(*b)->expr, bound, called);
    EACH (b, c->derives)
        summary_collect_expr(&b->expr, bound, called);
    EACH (res, c->resources) {
        slice_set_add(sources, res->source);
        if (res->each.some) {
            summary_collect_expr(&res->each.value.list, bound, called);
            slice_set_add(bound, res->each.value.item);
            if (res->each.value.key.some)
                summary_collect_expr(&res->each.value.key.value, bound, called);
        }
        if (res->pages.some) {
            slice_set_add(bound, res->pages.value.cursor);
            slice_set_add(bound, res->pages.value.page);
            if (res->pages.value.prev.some)
                slice_set_add(bound, res->pages.value.prev.value);
            summary_collect_expr(&res->pages.value.next, bound, called);
        }
        EACH (arg, res->args)
            summary_collect_expr(arg, bound, called);
        if (res->gate.some)
            summary_collect_expr(&res->gate.value, bound, called);
        if (res->placeholder.some) {
            slice_set_add(sources, res->placeholder.value.source);
            EACH (arg, res->placeholder.value.args)
                summary_collect_expr(arg, bound, called);
        }
    }
    EACH (a, c->actions) {
        EACH (p, a->params)
            slice_set_add(bound, p->name);
        EACH (req, a->requires)
            summary_collect_expr(&req->expr, bound, called);
        summary_collect_stmts(a->body, bound, called, sources);
    }
    EACH (req, c->requires)
        summary_collect_expr(&req->expr, bound, called);
    EACH (prop, c->properties) {
        if (prop->kind.kind == PROPERTY_KIND_AFTER) {
            EACH (a, c->actions) {
                if (slice_equal(a->name, prop->kind.after)) {
                    EACH (p, a->params)
                        slice_set_add(bound, p->name);
                    break;
                }
            }
        }
        summary_collect_property(prop, bound, called);
    }
    EACH (t, c->tasks) {
        summary_collect_expr(&t->timer.first, bound, called);
        if (t->gate.some)
            summary_collect_expr(&t->gate.value, bound, called);
        if (t->key.some)
            summary_collect_expr(&t->key.value, bound, called);
    }
    EACH (q, c->sequences) {
        if (q->gate.some)
            summary_collect_expr(&q->gate.value, bound, called);
        if (q->key.some)
            summary_collect_expr(&q->key.value, bound, called);
        summary_collect_expr(&q->tracks, bound, called);
        EACH (o, q->options)
            summary_collect_expr(&o->second, bound, called);
    }
    summary_collect_nodes(c->view, bound, called);
    if (vnext) {
        EACH (e, vnext->fragments) {
            if (slice_equal(e->key.first, c->name)) {
                EACH (p, e->value.params)
                    slice_set_add(bound, p->name);
                summary_collect_nodes(e->value.body, bound, called);
            }
        }
        const struct chrome_decl *ch = slice_chrome_decl_map_get(vnext->chrome, c->name);
        if (ch) {
            if (ch->title.some)
                summary_collect_expr(&ch->title.value, bound, called);
            if (ch->tab_bar.some)
                summary_collect_expr(&ch->tab_bar.value, bound, called);
            if (ch->bar.some)
                summary_collect_expr(&ch->bar.value, bound, called);
        }
    }
}

// summary.rs:233-243
static void summary_collect_property(const struct property_decl *prop, struct slice_set *bound,
                                     struct slice_set *called) {
    EACH (line, prop->lines)
        if (line->form.kind == PROPERTY_FORM_EXPR)
            summary_collect_expr(&line->form.expr, bound, called);
}
