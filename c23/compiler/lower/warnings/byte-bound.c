// contract/lower/src/warnings/byte_bound.rs
#include "../lower.h"

struct bound_found {
    struct syntax_span span;
    struct slice shape, name;
    uint32_t most;
    struct slice target;
    double growth;
};
LIST(bound_found_list, struct bound_found);

struct bound_scan {
    const struct types_checked *checked;
    const struct v_next_syntax *syntax;
    struct slice_f64_map typed;
    struct bound_found_list *found;
};

struct byte_work {
    const struct expr *e;
    double cut, grown;
};
LIST(byte_work_list, struct byte_work);

struct byte_read {
    struct slice name;
    uint32_t grown;
};
LIST(byte_read_list, struct byte_read);

struct counts_scan {
    bool found;
    struct slice_list called;
};

static const struct expr *attr_value(struct ast_attr_list attrs, const char *name) {
    EACH (a, attrs) {
        if (slice_is(a->name, name))
            return &a->value;
    }
    return nullptr;
}

static void carried_add(struct slice_f64_f64_pair_map *found, struct slice text, double cut, double grown) {
    bool fresh;
    struct f64_f64_pair *most = slice_f64_f64_pair_map_entry(found, text, &fresh);
    if (fresh) {
        most->first = cut;
        most->second = grown;
    } else {
        most->first = fmax(most->first, cut);
        most->second = fmax(most->second, grown);
    }
}

static bool byte_read_has(struct byte_read_list list, struct byte_read key) {
    EACH (r, list) {
        if (slice_equal(r->name, key.name) && r->grown == key.grown)
            return true;
    }
    return false;
}

static bool counts_escapes(struct expr_list args) {
    EACH (arg, args) {
        struct expr_ref_list walked = expr_walk(arg);
        EACH (w, walked) {
            if ((*w)->kind == EXPR_CALL && slice_is((*w)->call.name, "encodeURIComponent"))
                return true;
        }
    }
    return false;
}

static void counts_read(struct counts_scan *scan, const struct expr *e) {
    struct expr_ref_list walked = expr_walk(e);
    EACH (w, walked) {
        const struct expr *x = *w;
        switch (x->kind) {
        case EXPR_STR:
            scan->found = scan->found || slice_is(x->str.text, "InvalidArguments");
            break;
        case EXPR_CALL:
            scan->found = scan->found || (slice_is(x->call.name, "length") && counts_escapes(x->call.args));
            PUSH(&scan->called, x->call.name);
            break;
        default:
            break;
        }
    }
}

static void counts_visit(void *context, const struct expr *e) {
    counts_read(context, e);
}

static struct slice_f64_f64_pair_map byte_bound_of(void *context, const struct stmt *s,
                                                   struct slice_slice_f64_f64_pair_map_pair_list locals) {
    const struct bound_scan *scan = context;
    if (s->kind == STMT_LET)
        return byte_bound_texts(scan->checked, &s->let.expr, locals);
    return (struct slice_f64_f64_pair_map){};
}

static void byte_bound_visit(void *context, const struct stmt *s,
                             struct slice_slice_f64_f64_pair_map_pair_list locals) {
    struct bound_scan *scan = context;
    if (s->kind != STMT_SEND)
        return;
    bool sourced = false;
    EACH (src, scan->checked->file->sources) {
        if (slice_equal(src->name, s->send.source)) {
            sourced = true;
            break;
        }
    }
    if (!sourced)
        return;
    EACH (arg, s->send.args) {
        struct expr_ref_list walked = expr_walk(arg);
        EACH (w, walked) {
            const struct expr *e = *w;
            if (e->kind != EXPR_CALL)
                continue;
            EACH (field, e->call.args) {
                if (field->kind != EXPR_NAMED_ARG)
                    continue;
                struct slice name = field->named_arg.name;
                uint32_t *bound = slice_slice_pair_u32_map_get(scan->syntax->byte_bounds,
                                                               (struct slice_slice_pair){e->call.name, name});
                if (!bound)
                    continue;
                uint32_t most = *bound;
                struct slice_f64_f64_pair_map texts =
                    byte_bound_texts(scan->checked, field->named_arg.value, locals);
                bool has = false;
                double growth = 0;
                EACH (t, texts) {
                    double *typed_length = slice_f64_map_get(scan->typed, t->key);
                    if (!typed_length)
                        continue;
                    double length = fmin(*typed_length * t->value.second, t->value.first);
                    if (length * 3.0 > (double)most) {
                        growth = has ? fmax(growth, t->value.second) : t->value.second;
                        has = true;
                    }
                }
                if (has)
                    PUSH(scan->found,
                         ((struct bound_found){field->named_arg.span, launch_authored(e->call.name), name,
                                               most, s->send.target, growth}));
            }
        }
    }
}

// byte_bound.rs:16-101
void byte_bound_check(const struct types_checked *checked, struct lower_error_list *out) {
    const struct ast_component *root = &checked->expanded.root;
    const struct v_next_syntax *syntax = ast_file_vnext(checked->file);
    if (!syntax || syntax->byte_bounds.count == 0)
        return;
    struct slice_f64_map typed = byte_bound_typed(root);
    struct bound_found_list found = {};
    struct bound_scan scan = {checked, syntax, typed, &found};
    EACH (action, root->actions) {
        struct slice_slice_f64_f64_pair_map_pair_list locals = {};
        clock_visit_statements_slice_f64_f64_pair_map(action->body, &locals, byte_bound_of, &scan,
                                                      byte_bound_visit, &scan);
    }
    struct bound_found_list kept = {};
    EACH (f, found) {
        bool said = false;
        EACH (k, kept) {
            if (slice_equal(k->shape, f->shape) && slice_equal(k->name, f->name)) {
                said = true;
                break;
            }
        }
        if (!said)
            PUSH(&kept, *f);
    }
    found = kept;
    if (found.count == 0)
        return;
    const struct bound_found *first = &found.at[0];
    if (byte_bound_counts(checked))
        return;
    struct builder others = {};
    for (uint32_t i = 1; i < found.count; i++) {
        if (i > 1)
            put(&others, TEXT(", "));
        put_format(&others, "`{}.{}` ({})", found.at[i].shape, found.at[i].name, found.at[i].most);
    }
    struct slice others_text = built(&others);
    struct slice also = {};
    if (others_text.length > 0)
        also = format(". The same goes for {}", others_text);
    uint32_t bytes = 3 * (uint32_t)first->growth;
    struct slice target = launch_authored(first->target);
    struct slice once = TEXT(" once it is normalized");
    if (bytes == 3)
        once = TEXT("");
    else if (bytes == 6)
        once = TEXT(" once it is uppercased");
    struct slice set = {};
    uint32_t fits = first->most / bytes;
    if (fits == 0)
        set = TEXT("Refuse");
    else
        set = format("Set `maxlength={}`, which always fits, or refuse", fits);
    PUSH(
        out,
        ((struct lower_error){
            .id = TEXT("lower-byte-bound"),
            .message = format(
                "the server takes at most {} bytes for `{}.{}`, and nothing here counts the bytes of what "
                "a person types. `maxlength` counts letters, and one letter can take {} bytes{}. The server "
                "refuses a longer text every time, and the app sees only `failed({})`, so trying again never "
                "helps. {} more than {} bytes before the `send`: `fn byteLength(text: string) -> number = 2 "
                "* "
                "encodeURIComponent(text).replaceAll(\"%\", \"\").length - "
                "encodeURIComponent(text).length`{}",
                first->most, first->shape, first->name, bytes, once, target, set, first->most, also),
            .span = first->span,
        }));
}

// byte_bound.rs:110-117
struct f64_option byte_bound_growth(struct slice name, const struct expr *form) {
    if (slice_is(name, "normalize") && form && form->kind == EXPR_STR
        && slice_starts(form->str.text, TEXT("NFK")))
        return (struct f64_option){true, 11.0};
    if (slice_is(name, "normalize") || slice_is(name, "foldAccents"))
        return (struct f64_option){true, 3.0};
    if (slice_is(name, "toUpperCase"))
        return (struct f64_option){true, 2.0};
    return (struct f64_option){};
}

// byte_bound.rs:120-143
struct slice_f64_map byte_bound_typed(const struct ast_component *root) {
    struct slice_f64_map found = {};
    struct ast_node_ref_list nodes = ast_node_walk(root->view);
    EACH (n, nodes) {
        const struct ast_node *node = *n;
        if (node->kind != AST_NODE_ELEMENT)
            continue;
        struct ast_attr_list attrs = node->element.attrs;
        // What these types hold is ASCII of a fixed form.
        const struct expr *type = attr_value(attrs, "type");
        bool fixed =
            type && type->kind == EXPR_STR
            && slice_in(type->str.text, "number", "date", "time", "datetime-local", "month", "week", "color");
        if (!slice_in(node->element.tag, "input", "textarea") || fixed)
            continue;
        const struct expr *value = attr_value(attrs, "value");
        struct slice_option state = value ? byte_bound_path(value) : (struct slice_option){};
        if (!state.some)
            continue;
        const struct expr *max = attr_value(attrs, "maxlength");
        double most = max && max->kind == EXPR_NUMBER ? max->number.value : INFINITY;
        bool fresh;
        double *length = slice_f64_map_entry(&found, state.value, &fresh);
        *length = fresh ? most : fmax(*length, most);
    }
    return found;
}

// byte_bound.rs:146-152
struct slice_option byte_bound_path(const struct expr *e) {
    switch (e->kind) {
    case EXPR_IDENT:
        return (struct slice_option){true, e->ident.name};
    case EXPR_MEMBER: {
        struct slice_option of = byte_bound_path(e->member.base);
        if (!of.some)
            return (struct slice_option){};
        return (struct slice_option){true, format("{}.{}", of.value, e->member.field)};
    }
    default:
        return (struct slice_option){};
    }
}

// byte_bound.rs:155-212
struct slice_f64_f64_pair_map byte_bound_texts(const struct types_checked *checked, const struct expr *e,
                                               struct slice_slice_f64_f64_pair_map_pair_list locals) {
    const struct ast_component *root = &checked->expanded.root;
    struct slice_f64_f64_pair_map found = {};
    struct byte_work_list next = {};
    struct byte_read_list seen_reads = {};
    PUSH(&next, ((struct byte_work){e, INFINITY, 1.0}));
    while (next.count > 0) {
        struct byte_work work = next.at[--next.count];
        const struct expr *x = work.e;
        double cut = work.cut, grown = work.grown;
        switch (x->kind) {
        case EXPR_IDENT: {
            struct slice name = x->ident.name;
            struct slice_f64_f64_pair_map *texts = nullptr;
            EACH_BACK (local, locals) {
                if (slice_equal(local->first, name)) {
                    texts = &local->second;
                    break;
                }
            }
            if (texts) {
                EACH (t, *texts)
                    carried_add(&found, t->key, fmin(cut, t->value.first * grown),
                                fmax(grown, t->value.second));
                break;
            }
            const struct ast_binding *derive = nullptr;
            EACH (d, root->derives) {
                if (slice_equal(d->name, name)) {
                    derive = d;
                    break;
                }
            }
            if (derive) {
                struct byte_read key = {name, (uint32_t)grown};
                if (!byte_read_has(seen_reads, key)) {
                    PUSH(&seen_reads, key);
                    PUSH(&next, ((struct byte_work){&derive->expr, cut, grown}));
                }
            } else {
                carried_add(&found, name, cut, grown);
            }
            break;
        }
        case EXPR_MEMBER: {
            struct slice_option text = byte_bound_path(x);
            if (text.some)
                carried_add(&found, text.value, cut, grown);
            break;
        }
        case EXPR_TEMPLATE:
            EACH (part, x->template.parts) {
                if (part->kind == TEMPLATE_PART_EXPR)
                    PUSH(&next, ((struct byte_work){&part->expr, cut, grown}));
            }
            break;
        case EXPR_TERNARY:
            PUSH(&next, ((struct byte_work){x->ternary.yes, cut, grown}));
            PUSH(&next, ((struct byte_work){x->ternary.no, cut, grown}));
            break;
        case EXPR_SOME:
            PUSH(&next, ((struct byte_work){x->some.value, cut, grown}));
            break;
        case EXPR_TYPED:
            PUSH(&next, ((struct byte_work){x->typed.value, cut, grown}));
            break;
        case EXPR_BINARY:
            if (x->binary.op == BIN_OP_ADD) {
                PUSH(&next, ((struct byte_work){x->binary.left, cut, grown}));
                PUSH(&next, ((struct byte_work){x->binary.right, cut, grown}));
            }
            break;
        case EXPR_CALL: {
            // An app's own function of a standard name.
            bool own = false;
            EACH (f, checked->file->fns) {
                if (slice_equal(f->name, x->call.name)) {
                    own = true;
                    break;
                }
            }
            if (own)
                break;
            const struct expr *form = x->call.args.count > 1 ? &x->call.args.at[1] : nullptr;
            struct f64_option g = byte_bound_growth(x->call.name, form);
            if (g.some) {
                double grown_now = fmax(g.value, grown);
                if (x->call.args.count > 0)
                    PUSH(&next, ((struct byte_work){&x->call.args.at[0], cut, grown_now}));
            } else if (slice_in(x->call.name, "trim", "toLowerCase", "replaceAll")) {
                if (x->call.args.count > 0)
                    PUSH(&next, ((struct byte_work){&x->call.args.at[0], cut, grown}));
            } else if (slice_is(x->call.name, "slice")) {
                struct expr_list args = x->call.args;
                if (args.count == 3 && args.at[1].kind == EXPR_NUMBER && args.at[2].kind == EXPR_NUMBER) {
                    double from = args.at[1].number.value, to = args.at[2].number.value;
                    PUSH(&next, ((struct byte_work){&args.at[0], fmin(cut, (to - from) * grown), grown}));
                }
            }
            break;
        }
        default:
            break;
        }
    }
    return found;
}

// byte_bound.rs:216-241
bool byte_bound_counts(const struct types_checked *checked) {
    struct counts_scan scan = {};
    first_page_exprs(&checked->expanded.root, counts_visit, &scan);
    struct slice_list seen = {};
    while (scan.called.count > 0) {
        struct slice name = scan.called.at[--scan.called.count];
        EACH (f, checked->file->fns) {
            if (slice_equal(f->name, name)) {
                if (!slice_list_has(seen, name)) {
                    PUSH(&seen, name);
                    counts_read(&scan, &f->body);
                }
                break;
            }
        }
    }
    return scan.found;
}
