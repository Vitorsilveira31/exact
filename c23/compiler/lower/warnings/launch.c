// contract/lower/src/warnings/launch.rs
#include "../lower.h"

static const struct slice OF_LAUNCH_1[] = {TEXT("epochAtZero"), TEXT("seed")};
static const struct slice_list OF_LAUNCH = {(void *)OF_LAUNCH_1, 2, 0};

static bool launch_names_of_launch(const struct launch_names *self, const struct expr *e,
                                   struct slice_bool_bool_triple_list locals, uint32_t depth);
static struct slice_option launch_is_pending_of(const struct expr *expr, struct slice_set kept);
static void launch_scan_not_pending_on_kept(const struct expr *expr, struct slice_set kept,
                                            struct slice_u32_pair_set *warned, struct lower_error_list *out);

// The last local named `name`, the one a name in the body refers to, or null.
static const struct slice_bool_bool_triple *launch_local(struct slice_bool_bool_triple_list locals,
                                                         struct slice name) {
    EACH_BACK (local, locals)
        if (slice_equal(local->first, name))
            return local;
    return nullptr;
}

// launch.rs:40-80
struct launch_names launch_names_of(const struct ast_component *root, struct fn_decl_list fns) {
    struct launch_names names = {.fns = fns};
    EACH (r, root->resources)
        if (slice_is(r->source, "exactTime"))
            slice_set_add(&names.clocks, r->name);
    // Each round adds the names the last one made known; the bindings bound the rounds.
    for (uint32_t round = 0; round <= root->states.count + root->derives.count; round++) {
        struct slice_set clocks = slice_set_clone(names.clocks);
        struct slice_set launch = slice_set_clone(names.launch);
        struct slice_set zero = slice_set_clone(names.zero);
        for (int pass = 0; pass < 2; pass++) {
            struct ast_binding_list bindings = pass ? root->derives : root->states;
            EACH (b, bindings) {
                if (launch_names_clock(&names, &b->expr, (struct slice_bool_bool_triple_list){}))
                    slice_set_add(&clocks, b->name);
                if (launch_names_of_launch(&names, &b->expr, (struct slice_bool_bool_triple_list){}, 4))
                    slice_set_add(&launch, b->name);
                if (launch_names_zero(&names, &b->expr, (struct slice_bool_bool_triple_list){}))
                    slice_set_add(&zero, b->name);
            }
        }
        EACH (a, root->actions)
            launch_names_assigns(&names, a->body, &launch);
        if (slice_set_equal(clocks, names.clocks) && slice_set_equal(launch, names.launch)
            && slice_set_equal(zero, names.zero))
            break;
        names.clocks = clocks;
        names.launch = launch;
        names.zero = zero;
    }
    return names;
}

// launch.rs:83-114
void launch_names_assigns(const struct launch_names *self, struct stmt_list body, struct slice_set *out) {
    EACH (s, body) {
        switch (s->kind) {
        case STMT_ASSIGN:
            if (launch_names_of_launch(self, &s->assign.expr, (struct slice_bool_bool_triple_list){}, 4))
                slice_set_add(out, s->assign.target);
            break;
        case STMT_IF:
            launch_names_assigns(self, s->if_.then, out);
            launch_names_assigns(self, s->if_.otherwise, out);
            break;
        case STMT_MATCH:
            launch_names_assigns(self, s->match.some.second, out);
            launch_names_assigns(self, s->match.none, out);
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, s->match_arms.arms)
                launch_names_assigns(self, arm->body, out);
            break;
        case STMT_CALL:
            launch_names_assigns(self, s->call.body, out);
            break;
        case STMT_LET:
        case STMT_COMMAND:
        case STMT_SEND:
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        }
    }
}

// launch.rs:116-125
bool launch_names_clock(const struct launch_names *self, const struct expr *e,
                        struct slice_bool_bool_triple_list locals) {
    switch (e->kind) {
    case EXPR_IDENT: {
        const struct slice_bool_bool_triple *local = launch_local(locals, e->ident.name);
        if (local)
            return local->second;
        return slice_set_has(self->clocks, e->ident.name);
    }
    case EXPR_TYPED:
        return launch_names_clock(self, e->typed.value, locals);
    default:
        return false;
    }
}

// launch.rs:130-141
bool launch_names_zero(const struct launch_names *self, const struct expr *e,
                       struct slice_bool_bool_triple_list locals) {
    switch (e->kind) {
    case EXPR_NUMBER:
        return e->number.value == 0.0;
    case EXPR_IDENT:
        return !launch_local(locals, e->ident.name) && slice_set_has(self->zero, e->ident.name);
    case EXPR_TYPED:
        return launch_names_zero(self, e->typed.value, locals);
    case EXPR_UNARY:
        return e->unary.op == UN_OP_NEG && launch_names_zero(self, e->unary.operand, locals);
    case EXPR_BINARY:
        switch (e->binary.op) {
        case BIN_OP_MUL:
            return launch_names_zero(self, e->binary.left, locals)
                   || launch_names_zero(self, e->binary.right, locals);
        case BIN_OP_ADD:
        case BIN_OP_SUB:
            return launch_names_zero(self, e->binary.left, locals)
                   && launch_names_zero(self, e->binary.right, locals);
        default:
            return false;
        }
    default:
        return false;
    }
}

// launch.rs:146-184
// Whether `e` is the launch's own: a clock's `epochAtZero` or `seed`, a name holding one, a list
// holding one, a `fn` returning one (`depth` bounds the expansion), or one plus or minus a value
// zero at launch.
static bool launch_names_of_launch(const struct launch_names *self, const struct expr *e,
                                   struct slice_bool_bool_triple_list locals, uint32_t depth) {
    switch (e->kind) {
    case EXPR_BINARY:
        switch (e->binary.op) {
        case BIN_OP_ADD:
            return (launch_names_of_launch(self, e->binary.left, locals, depth)
                    && launch_names_zero(self, e->binary.right, locals))
                   || (launch_names_zero(self, e->binary.left, locals)
                       && launch_names_of_launch(self, e->binary.right, locals, depth));
        case BIN_OP_SUB:
            return launch_names_of_launch(self, e->binary.left, locals, depth)
                   && launch_names_zero(self, e->binary.right, locals);
        default:
            return false;
        }
    case EXPR_MEMBER:
        return slice_list_has(OF_LAUNCH, e->member.field) && launch_names_clock(self, e->member.base, locals);
    case EXPR_IDENT: {
        const struct slice_bool_bool_triple *local = launch_local(locals, e->ident.name);
        if (local)
            return local->third;
        return slice_set_has(self->launch, e->ident.name);
    }
    case EXPR_TYPED:
        return launch_names_of_launch(self, e->typed.value, locals, depth);
    case EXPR_LIST:
        EACH (item, e->list.items)
            if (launch_names_of_launch(self, item, locals, depth))
                return true;
        return false;
    case EXPR_CALL: {
        if (depth == 0)
            return false;
        const struct fn_decl *f = nullptr;
        EACH (candidate, self->fns)
            if (slice_equal(candidate->name, e->call.name)) {
                f = candidate;
                break;
            }
        if (!f)
            return false;
        struct slice_bool_bool_triple_list bound = {};
        uint32_t n = f->params.count < e->call.args.count ? f->params.count : e->call.args.count;
        for (uint32_t i = 0; i < n; i++) {
            const struct expr *arg = &e->call.args.at[i];
            PUSH(&bound, {f->params.at[i].name, launch_names_clock(self, arg, locals),
                          launch_names_of_launch(self, arg, locals, depth)});
        }
        return launch_names_of_launch(self, &f->body, bound, depth - 1);
    }
    default:
        return false;
    }
}

// The declaration of `span` among the file's resources; the last one when several have it.
static const struct resource_decl *launch_declaration(const struct ast_file *file, struct syntax_span span) {
    const struct resource_decl *found = nullptr;
    EACH (c, file->components)
        EACH (r, c->resources)
            if (syntax_span_equal(r->span, span))
                found = r;
    return found;
}

struct span_index {
    struct syntax_span span;
    size_t index;
};
LIST(span_index_list, struct span_index);

// Adds (`span`, `index`) to `set`; false when it was there already.
static bool launch_warn_new(struct span_index_list *set, struct syntax_span span, size_t index) {
    EACH (w, *set)
        if (syntax_span_equal(w->span, span) && w->index == index)
            return false;
    PUSH(set, ((struct span_index){span, index}));
    return true;
}

// launch.rs:187-222
void launch_identity(const struct ast_component *root, const struct ast_file *file,
                     struct lower_error_list *out) {
    struct launch_names names = launch_names_of(root, file->fns);
    // Use the expanded arguments to detect clock dependence. A repair must
    // refer to the arguments in scope where the author declared the resource.
    struct span_index_list warned = {};
    // A `transient` resource keeps no answer to show (LLP 1156.005 D4).
    EACH (r, root->resources) {
        if (r->transient)
            continue;
        size_t identity_count = r->identity.some ? r->identity.value : r->args.count;
        struct expr_list identity = SUBLIST(r->args, 0, identity_count);
        for (size_t k = 0; k < identity.count; k++) {
            if (!launch_names_of_launch(&names, &identity.at[k], (struct slice_bool_bool_triple_list){}, 4))
                continue;
            if (!launch_warn_new(&warned, r->span, k))
                continue;
            const struct resource_decl *declared = launch_declaration(file, r->span);
            const struct resource_decl *source =
                declared && declared->args.count == r->args.count ? declared : r;
            struct expr_list written = SUBLIST(source->args, 0, identity.count);
            struct lower_error error = {
                .id = TEXT("lower-resource-launch-identity"),
                .message = launch_message(source, written, k),
                .span = expr_span(&written.at[k]),
            };
            PUSH(out, error);
        }
    }
}

// launch.rs:228-253
void launch_keep_gated_by_pending(const struct ast_component *root, struct lower_error_list *out) {
    struct slice_set kept = {};
    EACH (r, root->resources)
        if (r->keep && !r->transient)
            slice_set_add(&kept, r->name);
    if (!kept.count)
        return;
    struct slice_u32_pair_set warned = {};
    EACH (d, root->derives)
        launch_scan_not_pending_on_kept(&d->expr, kept, &warned, out);
    EACH (p, root->provides)
        launch_scan_not_pending_on_kept(&p->expr, kept, &warned, out);
    EACH (node, ast_node_walk(root->view))
        if ((*node)->kind == AST_NODE_WHEN)
            launch_scan_not_pending_on_kept(&(*node)->when.cond, kept, &warned, out);
}

// launch.rs:255-267
static struct slice_option launch_is_pending_of(const struct expr *expr, struct slice_set kept) {
    switch (expr->kind) {
    case EXPR_TYPED:
        return launch_is_pending_of(expr->typed.value, kept);
    case EXPR_CALL:
        if (slice_is(expr->call.name, "pending") && expr->call.args.count == 1) {
            const struct expr *arg = &expr->call.args.at[0];
            if (arg->kind == EXPR_IDENT && slice_set_has(kept, arg->ident.name))
                return (struct slice_option){true, arg->ident.name};
        }
        return (struct slice_option){};
    default:
        return (struct slice_option){};
    }
}

// launch.rs:269-298
static void launch_scan_not_pending_on_kept(const struct expr *expr, struct slice_set kept,
                                            struct slice_u32_pair_set *warned, struct lower_error_list *out) {
    if (expr->kind == EXPR_UNARY && expr->unary.op == UN_OP_NOT) {
        struct slice_option pending = launch_is_pending_of(expr->unary.operand, kept);
        if (pending.some) {
            struct slice name = launch_authored(pending.value);
            if (slice_u32_pair_set_add(warned, (struct slice_u32_pair){name, expr->unary.span.line})) {
                struct lower_error error = {
                    .id = TEXT("lower-keep-gated-by-pending"),
                    .message =
                        format("`{}` says `keep`, so commit 0 holds its last kept answer while the relaunch "
                               "refresh is still pending; gating rendering on `!pending({})` or `{} is Ok` "
                               "hides the kept first frame until the network replies. Render from `{}`'s "
                               "value directly (or check `current({})` only for a refreshing indicator)",
                               name, name, name, name, name),
                    .span = expr->unary.span,
                };
                PUSH(out, error);
            }
            return;
        }
        launch_scan_not_pending_on_kept(expr->unary.operand, kept, warned, out);
        return;
    }
    EACH (child, expr_operands(expr))
        launch_scan_not_pending_on_kept(*child, kept, warned, out);
}

// launch.rs:305-334
struct slice launch_message(const struct resource_decl *r, struct expr_list identity, size_t k) {
    struct slice name = launch_authored(r->name);
    struct slice said = launch_written(&identity.at[k]);
    struct slice_list rest = {};
    for (size_t j = 0; j < identity.count; j++)
        if (j != k)
            PUSH(&rest, launch_written(&identity.at[j]));
    struct slice_list context = {};
    PUSH(&context, said);
    for (size_t j = identity.count; j < r->args.count; j++)
        PUSH(&context, launch_written(&r->args.at[j]));
    struct slice declaration = format("resource {} = {}({}) with {}", name, r->source,
                                      slice_join(rest, TEXT(", ")), slice_join(context, TEXT(", ")));
    struct slice order = k + 1 == identity.count ? TEXT("the source receives it where it did")
                                                 : format("the source then receives it after the call's "
                                                          "other arguments, so change `{}`'s parameters to "
                                                          "that order too",
                                                          r->source);
    return format(
        "`{}`'s kept answer is never shown at launch because `{}` changes every launch: a "
        "store-reading resource's first frame shows the answer kept at the last launch only when its "
        "identifying arguments match. Pass it after `with` (`{}`), which still reaches the source but is "
        "not counted; {}",
        name, said, declaration, order);
}

// launch.rs:337-340
struct slice launch_authored(struct slice name) {
    name = calls_shown(name);
    struct slice before;
    if (slice_split_once(name, TEXT("@"), &before, nullptr))
        return before;
    return name;
}

// launch.rs:344-359
struct slice launch_written(const struct expr *e) {
    switch (e->kind) {
    case EXPR_MEMBER:
        return format("{}.{}", launch_written(e->member.base), e->member.field);
    case EXPR_NUMBER:
        return format("{}", e->number.value);
    case EXPR_STR:
        return format("{:?}", e->str.text);
    case EXPR_BOOL:
        return format("{}", e->bool_.value);
    case EXPR_IDENT:
        return launch_authored(e->ident.name);
    case EXPR_CALL: {
        struct slice_list args = {};
        EACH (arg, e->call.args)
            PUSH(&args, launch_written(arg));
        return format("{}({})", launch_authored(e->call.name), slice_join(args, TEXT(", ")));
    }
    case EXPR_TYPED:
        return launch_written(e->typed.value);
    default:
        return TEXT("…");
    }
}
