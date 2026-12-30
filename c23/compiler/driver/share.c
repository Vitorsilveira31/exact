// contract/cli/src/share.rs
#include "driver.h"

static void share_name_in(struct stmt_list *body, struct slice_mut_syntax_span_pair_list *sends);

// The instruction is a `send` of the built-in share.
static bool share_send_instruction(const struct plan *plan, struct bytecode_instruction op) {
    return op.op == OPCODE_SEND
           && slice_equal(plan_str(plan, (struct str_id){.value = (uint32_t)op.args.at[1]}), SHARE_SEND);
}

static bool share_send_matches(void *context, struct bytecode_instruction op, struct str_id id) {
    (void)id;
    return share_send_instruction(context, op);
}

// share.rs:8-42
bool share_name_sends(struct ast_file *file, struct slice (*shown)(void *context, struct syntax_span),
                      void *context, struct compile_error_list *error) {
    EACH (m, file->modules)
        if (slice_is(m->name, "share"))
            return true;
    struct slice_mut_syntax_span_pair_list sends = {};
    EACH (component, file->components)
        EACH (action, component->actions)
            share_name_in(&action->body, &sends);
    struct source_decl *own = nullptr;
    EACH (s, file->sources)
        if (slice_is(s->name, "share")) {
            own = s;
            break;
        }
    if (!own) {
        EACH (send, sends)
            *send->first = SHARE_SEND;
        return true;
    }
    struct slice message =
        format("`source share` in `{}` takes the place of the built-in `share` in the whole app: rename the "
               "source to send the built-in one, or pass the source's arguments in order, without names",
               shown(context, own->span));
    struct compile_error_list refused = {};
    EACH (send, sends)
        PUSH(&refused, compile_error_from_type_error(
                           type_error_new(TEXT("type-named-argument"), message, send->second)));
    if (!refused.count)
        return true;
    *error = refused;
    return false;
}

// share.rs:45-73
// Each `send` of a `share` that names its arguments.
static void share_name_in(struct stmt_list *body, struct slice_mut_syntax_span_pair_list *sends) {
    EACH (stmt, *body) {
        switch (stmt->kind) {
        case STMT_SEND:
            if (slice_is(stmt->send.source, "share")) {
                bool named = false;
                EACH (arg, stmt->send.args)
                    if (arg->kind == EXPR_NAMED_ARG)
                        named = true;
                if (named)
                    PUSH(sends, {&stmt->send.source, stmt->send.span});
            }
            break;
        case STMT_IF:
            share_name_in(&stmt->if_.then, sends);
            share_name_in(&stmt->if_.otherwise, sends);
            break;
        case STMT_MATCH:
            share_name_in(&stmt->match.some.second, sends);
            share_name_in(&stmt->match.none, sends);
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, stmt->match_arms.arms)
                share_name_in(&arm->body, sends);
            break;
        case STMT_CALL:
            share_name_in(&stmt->call.body, sends);
            break;
        default:
            break;
        }
    }
}

static struct compile_error share_refused(struct slice message, struct slice_option file,
                                          struct syntax_span span) {
    struct compile_error error = compile_error_from_lower_error(
        (struct lower_error){.id = TEXT("share-outcome-target"), .message = message, .span = span});
    error.file = file;
    return error;
}

// share.rs:76-117
struct compile_error_list share_refusals(const struct plan *plan, struct slice target,
                                         const struct source_map *map) {
    struct compile_error_list out = {};
    if (slice_is(target, "web"))
        return out;
    struct u8_list code = plan_code_bytes(plan);
    struct bytecode_instruction_bytecode_decode_error_result_list steps = bytecode_instructions(code);
    bool sends = false;
    EACH (step, steps)
        if (step->ok && share_send_instruction(plan, step->value)) {
            sends = true;
            break;
        }
    if (!sends)
        return out;
    struct slice instead =
        slice_in(target, "ios", "macos", "android")
            ? TEXT("Call `share(…)` without `send` there: the sheet opens and the app gets no answer")
            : TEXT("Copy the text or the link with `copyText` there");
    struct slice message =
        format("`{}` cannot answer `send … = share(…)` yet. Only the web says how a share ended. {}.", target,
               instead);
    struct slice_syntax_span_pair_set sites = {};
    if (map) {
        struct u32_list actions = {};
        for (uint32_t i = 0; i < plan->actions.count; i++)
            PUSH(&actions, i);
        sites = source_map_call_sites(map, plan, actions, share_send_matches, (void *)plan);
    }
    if (!sites.count) {
        PUSH(&out, share_refused(message, (struct slice_option){}, (struct syntax_span){}));
        return out;
    }
    EACH (site, sites)
        PUSH(&out, share_refused(message, (struct slice_option){true, site->first}, site->second));
    return out;
}
