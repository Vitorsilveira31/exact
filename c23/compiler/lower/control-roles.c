// contract/lower/src/control_roles.rs
#include "lower.h"

static const struct slice FIELD_ROWS_1[] = {TEXT("background-color"), TEXT("background")};
static const struct slice FIELD_ROWS_2[] = {TEXT("color")};
static const struct slice FIELD_ROWS_3[] = {TEXT("::placeholder color")};
static const struct slice_slice_list_pair FIELD_ROWS_4[] = {
    {TEXT("Field"), {(void *)FIELD_ROWS_1, 2, 0}},
    {TEXT("FieldText"), {(void *)FIELD_ROWS_2, 1, 0}},
    {TEXT("placeholder"), {(void *)FIELD_ROWS_3, 1, 0}},
};
static const struct slice_slice_list_pair_list FIELD_ROWS = {(void *)FIELD_ROWS_4, 3, 0};

// A control the app draws, its first use, and where its accent comes from.
LIST(control_roles_used_list, struct used);

// A node still to visit, with the accent that surrounds it.
struct control_roles_visit {
    const struct ast_node *node;
    struct syntax_span_option around;
};
LIST(control_roles_visit_list, struct control_roles_visit);

// A parameter, a host and a control that were already said.
struct control_roles_said {
    struct slice target, control, parameter;
};
LIST(control_roles_said_list, struct control_roles_said);

LIST(control_roles_found_list, struct control_roles_found);

// The span of the role `name` in the design's overrides, if the design overrides it.
static struct syntax_span_option role_of(struct slice_syntax_span_pair_list roles, struct slice name) {
    EACH (r, roles)
        if (slice_equal(r->first, name))
            return (struct syntax_span_option){true, r->second};
    return (struct syntax_span_option){};
}

// The index of the first host the table has a column for, the terminal aside; -1 when none.
static int judged_host(struct slice name) {
    for (uint32_t i = 0; i < CONTROL_HOSTS.count; i++)
        if (slice_equal(CONTROL_HOSTS.at[i], name) && !slice_is(CONTROL_HOSTS.at[i], "terminal"))
            return (int)i;
    return -1;
}

// The position of a target's name in the table's host order; -1 (first) when the table has no column.
static int host_rank(struct slice name) {
    for (uint32_t i = 0; i < CONTROL_HOSTS.count; i++)
        if (slice_equal(CONTROL_HOSTS.at[i], name))
            return (int)i;
    return -1;
}

static int by_host_order(void *context, const void *a, const void *b) {
    (void)context;
    const struct icons_target *x = a, *y = b;
    int rx = host_rank(x->name), ry = host_rank(y->name);
    return rx < ry ? -1 : rx > ry;
}

// control_roles.rs:34-36
void control_roles_note_accent(struct lower_cx *cx, struct f64_bool_pair_option ink,
                               struct f64_bool_pair_option text) {
    cx->accent_ink = ink;
    cx->accent_text = text;
}

// control_roles.rs:48-245
void control_roles_unreachable(struct lower_cx *cx, struct ast_node_list view, struct style_decl_list styles,
                               struct lower_error_list *out) {
    // In the table's host order, so a line names the hosts as the table does.
    struct icons_target_list targets = icons_shipped(cx);
    SORT_WITH(&targets, by_host_order, nullptr);
    struct slice_syntax_span_pair_list roles = theme_overridden_roles(cx);
    struct control_roles_used_list uses = {};
    struct control_roles_visit_list stack = {};
    EACH_BACK (n, view)
        PUSH(&stack, ((struct control_roles_visit){n, {}}));
    struct control_roles_visit *top;
    while ((top = POP(&stack))) {
        struct control_roles_visit visit = *top;
        const struct ast_node *node = visit.node;
        struct syntax_span_option around = visit.around;
        if (node->kind == AST_NODE_ELEMENT) {
            struct slice tag = node->element.tag;
            struct expr_list positional = node->element.positional;
            struct ast_attr_list attrs = node->element.attrs;
            struct syntax_span span = node->element.span;
            // Each set of classes the node may take is judged on its own
            // (its control, its accent and its field rows together).
            struct syntax_span_option accent = {};
            struct lower_control_roles_rows all = lower_control_roles_rows_of(attrs, styles);
            struct lower_control_roles_rows_list sets = lower_control_roles_rows_split(all);
            EACH (rows, sets) {
                // The accent's row that holds (the node's own over its
                // classes', cited): `auto` the platform's again, `none`
                // or none written the one around it.
                struct ast_attr_ref_list holds = lower_control_roles_rows_holds(rows, TEXT("accent-color"));
                const struct ast_attr *a = holds.at[0];
                struct syntax_span_option here;
                if (a && control_roles_authored(&a->value))
                    here = (struct syntax_span_option){true, a->span};
                else if (a && !control_roles_clears(&a->value))
                    here = (struct syntax_span_option){};
                else
                    here = around;
                if (!accent.some)
                    accent = here;
                struct slice_list controls = control_roles_control(tag, positional, rows);
                EACH (control, controls) {
                    struct slice_list own = {};
                    EACH (row, FIELD_ROWS) {
                        bool any = false;
                        EACH (m, row->second)
                            if (lower_control_roles_rows_always(rows, *m)) {
                                any = true;
                                break;
                            }
                        if (any)
                            PUSH(&own, row->first);
                    }
                    struct used entry = {*control, span, here, own};
                    PUSH(&uses, entry);
                }
            }
            EACH_BACK (child, node->element.children) {
                struct control_roles_visit next = {child, accent};
                PUSH(&stack, next);
            }
            continue;
        }
        struct ast_node_list_list lists = ast_node_child_lists(node);
        EACH_BACK (list, lists)
            EACH_BACK (child, *list) {
                struct control_roles_visit next = {child, around};
                PUSH(&stack, next);
            }
    }
    // UIKit keeps a filled button's white label on any tint (LLP 1116.019 D3).
    struct f64_bool_pair_option low = {};
    if (cx->accent_ink.some && cx->accent_ink.value.first < LABEL_CONTRAST)
        low = cx->accent_ink;
    const struct used *filled = nullptr;
    EACH (u, uses)
        if (slice_starts(u->control, TEXT("button-prominent")) && !u->accent.some) {
            filled = u;
            break;
        }
    struct syntax_span_option set = role_of(roles, TEXT("AccentColor"));
    if (low.some && filled && set.some) {
        double r = low.value.first;
        bool dark = low.value.second;
        struct slice scheme = dark ? TEXT("dark") : TEXT("light");
        struct lower_error error = {
            TEXT("forma-contrast"),
            format("`AccentColor` is {:.2}:1 under a prominent button's white label in {}: below {}:1, a "
                   "control "
                   "label's ratio; UIKit keeps the label white on any tint, so leave the accent unsaid (the "
                   "platform's blue) or deepen its {} side (the first at line {})",
                   floor(r * 100.0) / 100.0, scheme, LABEL_CONTRAST, scheme, filled->at.line),
            set.value,
        };
        PUSH(out, error);
    }
    struct f64_bool_pair_option faint = {};
    if (cx->accent_text.some && cx->accent_text.value.first < TEXT_CONTRAST)
        faint = cx->accent_text;
    bool tinted = false;
    EACH (t, targets)
        if (slice_is(t->name, "web") || slice_is(t->name, "ios")) {
            tinted = true;
            break;
        }
    if (faint.some && cx->accent_link.some && set.some && tinted) {
        double r = faint.value.first;
        bool dark = faint.value.second;
        struct slice scheme = dark ? TEXT("dark") : TEXT("light");
        struct lower_error error = {
            TEXT("forma-contrast"),
            format("`AccentColor` is {:.2}:1 as a link's text on the page in {}: below {}:1, WCAG's ratio "
                   "for text; "
                   "the web and iOS draw a link in the accent, so {} its {} side or give the link a `color` "
                   "(the "
                   "first at line {})",
                   floor(r * 100.0) / 100.0, scheme, TEXT_CONTRAST, dark ? TEXT("lighten") : TEXT("deepen"),
                   scheme, cx->accent_link.value.line),
            set.value,
        };
        PUSH(out, error);
    }
    struct control_roles_said_list said = {};
    struct control_roles_found_list found = {};
    EACH (target, targets) {
        // A target with no column (tvOS, watchOS: not D9's hosts) is not
        // judged; nor the terminal, which draws no colour at all (its
        // column says so, for the table's reader, not for every app).
        int judged = judged_host(target->name);
        if (judged < 0)
            continue;
        uint32_t column = (uint32_t)judged;
        EACH (row, GENERATED_CONTROLS) {
            struct slice control =
                row->state.some ? format("{}:{}", row->control, row->state.value) : row->control;
            const struct fidelity_slice_pair *cell = &row->hosts.at[column];
            if (cell->first != FIDELITY_NONE)
                continue;
            struct slice why = cell->second;
            // The first use the parameter reaches, and where it is set.
            // A timed progress is the web's bar and every other host's spinner.
            bool timed = (slice_is(control, "progress") && slice_is(target->name, "web"))
                         || (slice_is(control, "spinner")
                             && slice_in(target->name, "ios", "macos", "linux", "windows", "android"));
            bool reached = false;
            struct syntax_span first = {};
            struct syntax_span_option where = {};
            EACH (u, uses) {
                if (!slice_equal(u->control, control) && !(timed && slice_is(u->control, "progress:timed")))
                    continue;
                if (slice_is(row->parameter, "accent-color"))
                    where = u->accent.some ? u->accent : role_of(roles, TEXT("AccentColor"));
                else if (slice_list_has(u->own, row->parameter))
                    where = (struct syntax_span_option){};
                else
                    where = role_of(roles, row->parameter);
                if (where.some) {
                    first = u->at;
                    reached = true;
                    break;
                }
            }
            if (!reached)
                continue;
            struct syntax_span set_span = where.value;
            struct control_roles_said key = {target->name, control, row->parameter};
            bool said_before = false;
            EACH (s, said)
                if (slice_equal(s->target, key.target) && slice_equal(s->control, key.control)
                    && slice_equal(s->parameter, key.parameter)) {
                    said_before = true;
                    break;
                }
            if (said_before)
                continue;
            PUSH(&said, key);
            uint32_t fi = 0;
            bool have = false;
            for (uint32_t i = 0; i < found.count; i++)
                if (slice_equal(found.at[i].parameter, row->parameter)
                    && syntax_span_equal(found.at[i].span, set_span)) {
                    fi = i;
                    have = true;
                    break;
                }
            if (!have) {
                struct control_roles_found fresh = {row->parameter, set_span, first.line, {}, {}};
                PUSH(&found, fresh);
                fi = found.count - 1;
            }
            struct control_roles_found *f = &found.at[fi];
            if (first.line < f->line)
                f->line = first.line;
            bool listed = false;
            EACH (t, f->targets)
                if (icons_target_equal(*t, target)) {
                    listed = true;
                    break;
                }
            if (!listed)
                PUSH(&f->targets, target);
            // A control and its state that the host leaves alike (a range
            // and a disabled range) are one part, and so are the hosts that
            // leave the same controls alike.
            struct slice host = control_roles_host_name(target->name);
            struct slice named = control_roles_plural(control);
            struct control_roles_part *part = nullptr;
            EACH (p, f->parts)
                if (slice_equal(p->why, why) && p->hosts.count == 1 && slice_equal(p->hosts.at[0], host)) {
                    part = p;
                    break;
                }
            if (part) {
                PUSH(&part->controls, named);
                continue;
            }
            EACH (p, f->parts)
                if (slice_equal(p->why, why) && p->controls.count == 1
                    && slice_equal(p->controls.at[0], named)) {
                    part = p;
                    break;
                }
            if (part) {
                PUSH(&part->hosts, host);
                continue;
            }
            struct control_roles_part fresh = {LIST_OF(struct slice_list, host),
                                               LIST_OF(struct slice_list, named), why};
            PUSH(&f->parts, fresh);
        }
    }
    // One line a declaration (LLP 1121 D9): an accent
    // that six controls leave alone is one thing to know, not six.
    EACH (f, found) {
        struct lower_error error = {TEXT("forma-unreachable"), control_roles_found_message(f), f->span};
        PUSH(out, error);
    }
}

// control_roles.rs:265-298
struct slice control_roles_found_message(const struct control_roles_found *self) {
    struct slice_list hosts = {};
    EACH (p, self->parts)
        EACH (h, p->hosts)
            if (!slice_list_has(hosts, *h))
                PUSH(&hosts, *h);
    struct slice body;
    if (self->parts.count == 1) {
        const struct control_roles_part *p = &self->parts.at[0];
        body = format("{} on {} {}: {}", self->parameter, control_roles_and(p->hosts),
                      slice_join(p->controls, TEXT(" and ")), p->why);
    } else {
        struct slice_list each = {};
        EACH (p, self->parts) {
            struct slice piece;
            if (hosts.count == 1)
                piece = format("{} ({})", slice_join(p->controls, TEXT(" and ")), p->why);
            else
                piece = format("{} {} ({})", control_roles_and(p->hosts),
                               slice_join(p->controls, TEXT(" and ")), p->why);
            PUSH(&each, piece);
        }
        body = format("{} on {}: the platform's look stands on {}", self->parameter,
                      slice_replace(control_roles_and(hosts), TEXT("the web's"), TEXT("the web")),
                      slice_join(each, TEXT("; ")));
    }
    return format("{} (the first at line {}){}", body, self->line, control_roles_found_stop(self));
}
