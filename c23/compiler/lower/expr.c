// contract/lower/src/expr.rs
#include "lower.h"

// The argument named `want`, or null when the call has none.
static const struct expr *command_named(struct expr_list args, struct slice want) {
    EACH (a, args)
        if (a->kind == EXPR_NAMED_ARG && slice_equal(a->named_arg.name, want))
            return a->named_arg.value;
    return nullptr;
}

// The `index`th argument that is not named, or null.
static const struct expr *positional_at(struct expr_list args, uint32_t index) {
    EACH (a, args) {
        if (a->kind == EXPR_NAMED_ARG)
            continue;
        if (index-- == 0)
            return a;
    }
    return nullptr;
}

static const struct expr *first_arg(struct expr_list args) {
    return args.count ? &args.at[0] : nullptr;
}

static bool has_named(struct expr_list args) {
    EACH (a, args)
        if (a->kind == EXPR_NAMED_ARG)
            return true;
    return false;
}

// expr.rs:24-32
struct slice_expr_list_syntax_span_triple_option expr_command_then(struct expr_list args) {
    EACH (a, args) {
        if (a->kind != EXPR_NAMED_ARG || !slice_is(a->named_arg.name, "then"))
            continue;
        // A callee that is not an action name leaves the search going on.
        struct slice_expr_list_pair_option split = components_frames_split_action_arg(a->named_arg.value);
        if (split.some)
            return (struct slice_expr_list_syntax_span_triple_option){
                true, {split.value.first, split.value.second, a->named_arg.span}};
    }
    return (struct slice_expr_list_syntax_span_triple_option){};
}

// expr.rs:37-140
struct expr_ref_list expr_command_args(struct slice name, struct expr_list args) {
    struct expr_ref_list out = {};
    if (slice_is(name, "setSelectionRange")) {
        EACH (a, args)
            if (a->kind != EXPR_NAMED_ARG)
                PUSH(&out, a);
        return out;
    }
    if (slice_is(name, "motion") && args.count == 2 && args.at[1].kind == EXPR_NAMED_ARG
        && slice_is(args.at[1].named_arg.name, "then")) {
        PUSH(&out, &args.at[0]);
        return out;
    }
    // @ref LLP 1070.000 §1: the list, the key, then the options in a fixed
    // order, `none` where the author left the web's default: six, the
    // runner's own. An element's  is four, the id and the
    // options, which the runner leaves to its host.
    if (slice_is(name, "scrollIntoView")) {
        EACH (a, args)
            if (a->kind != EXPR_NAMED_ARG)
                PUSH(&out, a);
        bool element = out.count == 1;
        PUSH(&out, command_named(args, TEXT("block")));
        PUSH(&out, command_named(args, TEXT("inline")));
        PUSH(&out, command_named(args, TEXT("behavior")));
        if (!element) {
            PUSH(&out, command_named(args, TEXT("row")));
            PUSH(&out, command_named(args, TEXT("offset")));
        }
        return out;
    }
    // @ref LLP 1212.000 D3 — `openWindow(location[, reuse=bool])` lowers as `(url, reuse_or_none)`.
    if (slice_is(name, "openWindow")) {
        PUSH(&out, positional_at(args, 0));
        PUSH(&out, command_named(args, TEXT("reuse")));
        return out;
    }
    // @ref LLP 1020.002 D3 — a frame's `reload(id, ignoreCache=)`: the id,
    // then the flag (`none` for a plain reload). Bare `reload()` stays empty.
    if (slice_is(name, "reload") && args.count) {
        PUSH(&out, &args.at[0]);
        PUSH(&out, command_named(args, TEXT("ignoreCache")));
        return out;
    }
    // @ref LLP 1020.002 D7 — the id, the `app:/` path, then the clip (`none`
    // for the whole viewport).
    if (slice_is(name, "captureScreenshot")) {
        PUSH(&out, positional_at(args, 0));
        PUSH(&out, positional_at(args, 1));
        PUSH(&out, command_named(args, TEXT("clip")));
        return out;
    }
    // @ref LLP 1042 §9.1 — the image, then Exact's window and how it opens:
    // `(id, presentation, title, width, height)`, `none` for an absent one.
    // A plain request stays `(id)`.
    if (slice_is(name, "requestPictureInPicture") && has_named(args)) {
        PUSH(&out, positional_at(args, 0));
        PUSH(&out, command_named(args, TEXT("presentation")));
        PUSH(&out, command_named(args, TEXT("title")));
        PUSH(&out, command_named(args, TEXT("width")));
        PUSH(&out, command_named(args, TEXT("height")));
        return out;
    }
    if (slice_in(name, "showPopover", "togglePopover")) {
        PUSH(&out, first_arg(args));
        PUSH(&out, command_named(args, TEXT("source")));
        return out;
    }
    // `saveFile(id, text=, suggestedName=)` lowers as `(id, none,
    // suggestedName, text)`: four, where the copy of a file is three.
    if (slice_is(name, "saveFile") && has_named(args)) {
        PUSH(&out, first_arg(args));
        PUSH(&out, nullptr);
        PUSH(&out, command_named(args, TEXT("suggestedName")));
        PUSH(&out, command_named(args, TEXT("text")));
        return out;
    }
    // @ref LLP 1096 D2, LLP 1125 D10 — the sound first, then `at`, `gain`,
    // `group`, `playbackRate` and `pan`, `none` where the author left the
    // default (now, 1, no group, 1, centred), and `loop` where it is written.
    if (slice_is(name, "playSound")) {
        PUSH(&out, positional_at(args, 0));
        PUSH(&out, command_named(args, TEXT("at")));
        PUSH(&out, command_named(args, TEXT("gain")));
        PUSH(&out, command_named(args, TEXT("group")));
        PUSH(&out, command_named(args, TEXT("playbackRate")));
        PUSH(&out, command_named(args, TEXT("pan")));
        const struct expr *loop = command_named(args, TEXT("loop"));
        if (loop)
            PUSH(&out, loop);
        return out;
    }
    // @ref LLP 1125 D7 — the output and the data, then `at` (`none` for now).
    if (slice_is(name, "sendMIDI")) {
        PUSH(&out, positional_at(args, 0));
        PUSH(&out, positional_at(args, 1));
        PUSH(&out, command_named(args, TEXT("at")));
        return out;
    }
    // The Web Share API's members, `stopSounds`' group and `setSounds`'
    // options, in a fixed order, `none` where the author gave none.
    struct slice_list order = {};
    if (slice_is(name, "share") && command_named(args, TEXT("html")))
        order =
            LIST_OF(struct slice_list, TEXT("title"), TEXT("text"), TEXT("url"), TEXT("files"), TEXT("html"));
    else if (slice_is(name, "share"))
        order = LIST_OF(struct slice_list, TEXT("title"), TEXT("text"), TEXT("url"), TEXT("files"));
    else if (slice_is(name, "motion"))
        order = LIST_OF(struct slice_list, TEXT("transition"));
    // One source has one signature, so a send always has the place of `html`.
    else if (slice_equal(name, SHARE_SEND))
        order =
            LIST_OF(struct slice_list, TEXT("title"), TEXT("text"), TEXT("url"), TEXT("files"), TEXT("html"));
    else if (slice_is(name, "stopSounds"))
        order = LIST_OF(struct slice_list, TEXT("group"));
    else if (slice_is(name, "setSounds"))
        order = LIST_OF(struct slice_list, TEXT("group"), TEXT("gain"), TEXT("playbackRate"), TEXT("pan"),
                        TEXT("ramp"));
    else {
        EACH (a, args)
            PUSH(&out, a);
        return out;
    }
    EACH (want, order)
        PUSH(&out, command_named(args, *want));
    return out;
}

// expr.rs:143-157
bool expr_compile_or_none(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *e,
                          const struct types_scope *scope, uint16_t *locals, struct types_ty *out,
                          struct lower_error *error) {
    if (e)
        return expr_compile(l, asm_, e, scope, locals, out, error);
    asm__simple(asm_, OPCODE_NONE);
    *out = (struct types_ty){TYPES_TY_OPTION, .option = BOX((struct types_ty){TYPES_TY_STRING})};
    return true;
}

// expr.rs:162-170
bool expr_compile(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *e,
                  const struct types_scope *scope, uint16_t *locals, struct types_ty *out,
                  struct lower_error *error) {
    return expr_compile_value(l, asm_, e, scope, locals, false, out, error);
}

// expr.rs:174-190
bool expr_compile_value(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *e,
                        const struct types_scope *scope, uint16_t *locals, bool motion, struct types_ty *out,
                        struct lower_error *error) {
    struct types_ty_option prepared = {};
    if (!expr_prepare_value(l, asm_, e, scope, &prepared, error))
        return false;
    if (prepared.some) {
        *out = prepared.value;
        return true;
    }
    if (e->kind == EXPR_BINARY)
        return expr_compile_binary(l, asm_, e->binary.op, e->binary.left, e->binary.right,
                                   (struct value_scope){.first = scope, .second = locals, .third = motion},
                                   out, error);
    return expr_emit(l, asm_, e, scope, locals, motion, out, error);
}

// expr.rs:194-210
// Charge every expression, including an argument that can reuse a local.
// A shared read already leaves its value on the operand stack.
bool expr_prepare_value(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *e,
                        const struct types_scope *scope, struct types_ty_option *out,
                        struct lower_error *error) {
    *out = (struct types_ty_option){};
    if (l->fn_budget.chain.count && !fn_budget_charge(&l->fn_budget, 1, expr_span(e), error))
        return false;
    if (!types_scope_in_action(scope)) {
        struct u32_types_ty_pair_option shared = {};
        if (!lower_lowerer_shared_expression(l, e, scope, &shared, error))
            return false;
        if (shared.some) {
            asm__load_derive(asm_, shared.value.first);
            *out = (struct types_ty_option){true, shared.value.second};
        }
    }
    return true;
}

// expr.rs:239-382
bool expr_emit(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *e,
               const struct types_scope *scope, uint16_t *locals, bool motion, struct types_ty *out,
               struct lower_error *error) {
    // A shared helper may also supply plain text. Substitute at the literal
    // of this expansion only, without copying or walking the whole function.
    struct expr_option timed = {};
    if (motion && l->fn_budget.chain.count)
        timed = motion_helper_literal(e, theme_motion_tokens(&l->cx));
    if (timed.some)
        e = &timed.value;
    struct value_scope vs = {.first = scope, .second = locals, .third = motion};
    struct local_scope ls = {.scope = scope, .locals = locals};
    switch (e->kind) {
    case EXPR_NUMBER:
        asm__number(asm_, e->number.value);
        *out = (struct types_ty){TYPES_TY_NUMBER};
        return true;
    case EXPR_STR: {
        struct str_id id = plan_builder_str(&l->b, e->str.text);
        asm__str(asm_, id);
        *out = (struct types_ty){TYPES_TY_STRING};
        return true;
    }
    case EXPR_BOOL:
        asm__bool(asm_, e->bool_.value);
        *out = (struct types_ty){TYPES_TY_BOOL};
        return true;
    case EXPR_NAMED_ARG:
        return error_err(
            TEXT("lower-named-argument"),
            TEXT("named arguments go to a component use, a shape's call (`Row(title=…)`), "
                 "`empty(…)`, `t(…)`, a canvas `surface=` binding and `share`, `scrollIntoView`, "
                 "`setSelectionRange`; another call's arguments are positional"),
            e->named_arg.span, error);
    case EXPR_NONE:
        asm__simple(asm_, OPCODE_NONE);
        *out = (struct types_ty){TYPES_TY_OPTION, .option = BOX((struct types_ty){TYPES_TY_UNKNOWN})};
        return true;
    case EXPR_LIST:
        return expr_compile_list(l, asm_, e->list.items, e->list.span, scope, locals, out, error);
    case EXPR_SOME: {
        struct expr *chain = types_shapes_expand_optional_chain(&l->types->shapes, e->some.value);
        if (chain)
            return expr_compile(l, asm_, chain, scope, locals, out, error);
        struct types_ty inner = {};
        if (!expr_compile(l, asm_, e->some.value, scope, locals, &inner, error))
            return false;
        asm__simple(asm_, OPCODE_SOME);
        *out = (struct types_ty){TYPES_TY_OPTION, .option = BOX(inner)};
        return true;
    }
    case EXPR_TEMPLATE:
        return expr_compile_template(l, asm_, e->template.parts, scope, locals, out, error);
    case EXPR_IDENT:
        return expr_compile_name(l, asm_, e->ident.name, e->ident.span, scope, out, error);
    case EXPR_MEMBER:
        return expr_compile_member(l, asm_, e, e->member.base, e->member.field, e->member.span, vs, out,
                                   error);
    case EXPR_CALL:
        return expr_compile_call(l, asm_, e->call.name, e->call.args, e->call.span, vs, out, error);
    case EXPR_RECORD_UPDATE:
        return records_compile_record_update(l, asm_, e->record_update.base, e->record_update.fields,
                                             e->record_update.span, scope, locals, out, error);
    case EXPR_UNARY: {
        struct types_ty operand = {};
        if (!expr_compile(l, asm_, e->unary.operand, scope, locals, &operand, error))
            return false;
        if (e->unary.op == UN_OP_NEG) {
            asm__simple(asm_, OPCODE_NEG);
            *out = (struct types_ty){TYPES_TY_NUMBER};
        } else {
            asm__simple(asm_, OPCODE_NOT);
            *out = (struct types_ty){TYPES_TY_BOOL};
        }
        return true;
    }
    case EXPR_BINARY:
        return expr_compile_binary(l, asm_, e->binary.op, e->binary.left, e->binary.right, vs, out, error);
    case EXPR_TERNARY:
        return expr_compile_ternary(l, asm_, e, e->ternary.condition, e->ternary.yes, e->ternary.no, vs, out,
                                    error);
    case EXPR_PARSE_ID: {
        struct types_ty raw = {};
        if (!expr_compile(l, asm_, e->parse_id.expr, scope, locals, &raw, error))
            return false;
        *out = (struct types_ty){TYPES_TY_ID, .id = {e->parse_id.entity, e->parse_id.carrier}};
        return true;
    }
    case EXPR_ENUM_VARIANT:
        return tagged_enums_compile_variant(l, asm_, e->enum_variant.enum_name, e->enum_variant.variant,
                                            e->enum_variant.args, e->enum_variant.span, ls, out, error);
    case EXPR_ENUM_MATCH:
        return tagged_enums_compile_match(l, asm_, e, e->enum_match.subject, e->enum_match.outcome,
                                          e->enum_match.arms, e->enum_match.span, ls, out, error);
    case EXPR_HOLE:
        return error_err(TEXT("lower-typed-hole"), TEXT("typed hole `?` cannot be lowered into a plan"),
                         e->hole, error);
    case EXPR_OUTCOME_IS:
        return error_err(TEXT("lower-unexpanded-outcome"), TEXT("`is` outcome test survived into lowering"),
                         e->outcome_is.span, error);
    case EXPR_MATCH:
        return expr_compile_opt_match(l, asm_, e->match.subject, e->match.var, e->match.some, e->match.none,
                                      vs, out, error);
    case EXPR_LET:
        return expr_compile_let(l, asm_, e->let.name, e->let.value, e->let.body, vs, out, error);
    case EXPR_TYPED:
        return expr_compile_typed(l, asm_, e->typed.value, &e->typed.type, e->typed.span, vs, out, error);
    case EXPR_ARROW:
        return error_err(TEXT("lower-arrow-position"),
                         TEXT("an arrow function is only the argument of `xs.map(…)` or `xs.filter(…)`"),
                         e->arrow.span, error);
    }
    UNREACHABLE("every expression kind returns above");
}
