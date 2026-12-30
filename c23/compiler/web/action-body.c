// web/src/lowering.rs
#include "action-body.h"
#include "value-types.h"
#include "../base/command.h"
#include "dialogs.h"
#include "emit-expr.h"
#include "instances.h"
#include "live-styles.h"
#include "modules.h"
#include "mutation.h"
#include "outbound.h"
#include "routes.h"
#include "scroll.h"

struct web_body {
    struct web_projection *page;
    struct plan_code code;
    struct bytecode_instruction_list ops;
};

static bool store(struct web_body *body, uint32_t slot, uint32_t start, uint32_t end, uint32_t locals,
                  struct slice *error) {
    struct web_projection *page = body->page;
    const struct plan *plan = page->plan;
    const struct slots_row *row = plan_slot(plan, slot);
    if (plan->router.some && plan->router.value == slot) {
        page->actions->router_writes = true;
        return web_route_store(page, body->code, start, end, locals, &page->actions->bodies, error);
    }
    struct slice local;
    TRY(web_instance_slot(plan, page->scope, slot, &local, error));
    struct web_actions *live = page->actions;
    if (row->persist)
        u32_set_add(&live->slots, slot);
    struct builder *out = &live->bodies;
    u32_set_add(&live->checks, row->ty);
    put_format(out, "w[{}]=check{}(", local, web_check_id(plan, row->ty));
    TRY(web_emit_range_locals(page, body->code, start, end, locals, out, error));
    put(out, TEXT(");"));
    return web_mutation_store(page, slot, out, error);
}

static uint32_t instruction_at(struct bytecode_instruction_list ops, uint32_t start, uint32_t end,
                               size_t pc) {
    while (start < end) {
        uint32_t mid = start + (end - start) / 2;
        if (ops.at[mid].pc < pc)
            start = mid + 1;
        else
            end = mid;
    }
    return start;
}

static bool effect(enum opcode op) {
    return op == OPCODE_STORE_SLOT || op == OPCODE_COMMAND || op == OPCODE_REFRESH || op == OPCODE_SEND
           || op == OPCODE_SEND_KEY || op == OPCODE_CALL_ACTION_PROP || op == OPCODE_MORE_RESOURCE
           || op == OPCODE_RETRY_RESOURCE;
}

// The command holds its arguments before the patch. The result starts another
// turn with a fresh write set and the lexical frame of the original call.
static bool result_command(struct web_body *body, uint32_t start, uint32_t locals,
                           const struct bytecode_instruction *op, struct slice name, struct slice *error) {
    struct web_projection *page = body->page;
    struct web_actions *live = page->actions;
    struct u32_option action = plan_result_action(page->plan, name);
    bool motion = slice_starts(name, MOTION_THEN);
    uint32_t count = (uint32_t)op->args.at[1];
    if (!action.some || (motion && !count))
        return web_action_unsupported(error, TEXT("a missing action of `then=`"));
    EACH (prior, live->result_actions) {
        if (*prior == action.value) {
            struct slice fix = motion
                ? TEXT("Use `keyframes` with `infinite` for a motion that repeats.")
                : TEXT("Call `setSelectionRange` from an event of the field, such as `compositionend`.");
            *error = format("The action that `then=` names cannot make the same call again. {}", fix);
            return false;
        }
    }
    if (live->result_actions.count >= MAX_CALL_DEPTH)
        return web_action_unsupported(error, TEXT("deeply nested action results"));
    struct builder args = {};
    TRY(web_emit_arguments(page, body->code, start, op->pc, locals, count, &args, error));
    struct builder *out = &live->bodies;
    page->page.scroll.pending = true;
    page->page.commands.motion_result |= motion;
    page->page.commands.selection_result |= !motion;
    if (motion) {
        TRY(web_motion_target(page, built(&args), error));
        put(out, TEXT("(a=>$scroll.beginMotion(a[0],e?.currentTarget,"));
    } else
        put(out, TEXT("(a=>$scroll.selectionThen("));
    struct slice frames = web_result_frames(page);
    if (frames.length) {
        page->page.commands.result_frames = true;
        put_format(out, "$resultFrames(s,[{}],(s,$slot,x)=>{{", frames);
    } else
        put(out, TEXT("(...x)=>s=>{"));
    put(out, motion ? TEXT("const p=a.slice(1),e=undefined;")
                    : TEXT("const p=[...a,...x],e=undefined;"));
    struct web_dialogs *dialogs = &page->page.dialogs;
    bool pending = dialogs->pending, prevent = dialogs->pending_prevent, stop = dialogs->pending_stop;
    bool opens = live->opens_window;
    dialogs->pending = dialogs->pending_prevent = dialogs->pending_stop = false;
    PUSH(&live->result_actions, action.value);
    bool ok = web_action_update(page, action.value, error);
    --live->result_actions.count;
    dialogs->pending = pending;
    dialogs->pending_prevent = prevent;
    dialogs->pending_stop = stop;
    live->opens_window = opens;
    if (!ok)
        return false;
    put(out, frames.length ? TEXT("})") : TEXT("}"));
    put_format(out, "))({});", built(&args));
    return true;
}

// Constructors, short-circuit operators and pattern matches all bind temporary locals.
// An action local survives until an effect. Count drops along one path at a join,
// but check both paths for effects.
static bool temporary(struct bytecode_instruction_list ops, uint32_t at, uint32_t end) {
    uint32_t depth = 1;
    for (uint32_t i = at + 1; i < end; ++i) {
        const struct bytecode_instruction *step = &ops.at[i];
        if (effect(step->op))
            return false;
        if (step->op == OPCODE_BIND_LOCAL)
            ++depth;
        if (step->op == OPCODE_DROP_LOCAL && !--depth)
            return true;
        if (step->op == OPCODE_JUMP) {
            uint32_t join = instruction_at(ops, i + 1, end, step->args.at[0]);
            for (uint32_t k = i + 1; k < join; ++k)
                if (effect(ops.at[k].op))
                    return false;
            i = join - 1;
        }
    }
    return false;
}

// Both ternaries and statements lower to a forward pair of jumps. A store inside
// the join belongs to a statement. The expression writer handles the other case.
static bool block(struct web_body *body, uint32_t start, uint32_t end, uint32_t locals, size_t depth,
                  struct slice *error) {
    if (depth > MAX_SITE_DEPTH)
        return web_action_unsupported(error, TEXT("deeply nested action branches"));
    struct builder *out = &body->page->actions->bodies;
    struct bytecode_instruction_list ops = body->ops;
    uint32_t base = locals;
    uint32_t first = start;
    for (uint32_t i = start; i < end; i++) {
        const struct bytecode_instruction *op = &ops.at[i];
        uint32_t offset = (uint32_t)ops.at[first].pc;
        uint32_t pc = (uint32_t)op->pc;
        uint32_t id = (uint32_t)op->args.at[0];
        switch (op->op) {
        case OPCODE_JUMP_IF_NONE:
        case OPCODE_JUMP_IF_FALSE: {
            uint32_t no = instruction_at(ops, i + 1, end, id);
            if (no <= i + 1 || ops.at[no - 1].op != OPCODE_JUMP)
                continue;
            uint32_t join = instruction_at(ops, no, end, ops.at[no - 1].args.at[0]);
            bool statement = false;
            for (uint32_t k = i + 1; k < join; k++)
                statement |= effect(ops.at[k].op);
            if (!statement) {
                // Bindings inside a value-producing match belong to the expression.
                i = join - 1;
                continue;
            }
            bool match = op->op == OPCODE_JUMP_IF_NONE;
            uint32_t yes = i + 1, then_end = no - 1;
            if (match) {
                // The subject is evaluated once. Only the some arm owns its payload.
                if (then_end < yes + 3 || no >= join || ops.at[yes].op != OPCODE_UNWRAP
                    || ops.at[yes + 1].op != OPCODE_BIND_LOCAL || ops.at[then_end - 1].op != OPCODE_DROP_LOCAL
                    || ops.at[no].op != OPCODE_POP)
                    return web_action_unsupported(error, TEXT("invalid option match in an action"));
                yes += 2;
                --then_end;
                ++no;
                put_format(out, "{{const l{}=", locals);
            } else {
                put(out, TEXT("if("));
            }
            TRY(web_emit_range_locals(body->page, body->code, offset, pc, locals, out, error));
            if (match)
                put_format(out, ";if(l{}!==null){{", locals);
            else
                put(out, TEXT("){"));
            TRY(block(body, yes, then_end, locals + match, depth + 1, error));
            if (no < join) {
                put(out, TEXT("}else{"));
                TRY(block(body, no, join, locals, depth + 1, error));
            }
            put_byte(out, '}');
            if (match)
                put_byte(out, '}');
            i = join - 1;
            break;
        }
        case OPCODE_MORE_RESOURCE:
        case OPCODE_RETRY_RESOURCE:
            if (i != first)
                return web_action_unsupported(error, TEXT("pagination arguments"));
            put_format(out, "(w.pages??" "=[]).push([{},{}]);", id,
                       op->op == OPCODE_RETRY_RESOURCE ? TEXT("true") : TEXT("false"));
            break;
        case OPCODE_REFRESH:
            if (i != first)
                return web_action_unsupported(error, TEXT("refresh arguments"));
            put_format(out,
                       "(w.refresh?"
                       "?=new Set()).add({});",
                       id);
            break;
        case OPCODE_CALL_ACTION_PROP:
            // Keep the caller's writes and browser event in the same transaction.
            put(out, TEXT("(p=>{"));
            TRY(web_action_body(body->page, id, error));
            put(out, TEXT("})("));
            TRY(web_emit_arguments(body->page, body->code, offset, pc, locals, (uint32_t)op->args.at[1], out,
                                   error));
            put(out, TEXT(");"));
            break;
        case OPCODE_SEND_KEY:
            if (i + 1 >= end || ops.at[i + 1].op != OPCODE_SEND || ops.at[i + 1].args.at[0] != id)
                return web_action_unsupported(error, TEXT("a mutation key without its send"));
            op = &ops.at[++i];
            [[fallthrough]];
        case OPCODE_SEND:
            TRY(web_mutation_send(body->page, body->code, offset, pc, locals, *op, out, error));
            break;
        case OPCODE_COMMAND:
            if (body->page->actions->tool) {
                struct slice command = plan_str(body->page->plan, (struct str_id){id});
                if (plan_command_result(command).some)
                    break;
                if (slice_list_has(SKIPPED, command)) {
                    put_format(out, "$skipped.push({});", json_print(json_text(command)));
                    break;
                }
            }
            if (slice_is(plan_str(body->page->plan, (struct str_id){id}), "openWindow")
                && body->page->plan->router.some) {
                body->page->actions->opens_window = true;
                put(out, TEXT("(w.windows??"
                              "=[]).push(routeOpenWindow(..."));
                TRY(web_emit_arguments(body->page, body->code, offset, pc, locals,
                                       (uint32_t)op->args.at[1], out, error));
                put(out, TEXT("));"));
            } else if (body->page->worlds
                && slice_in(plan_str(body->page->plan, (struct str_id){id}), "postMessage", "sendGameMessage")) {
                bool post = slice_is(plan_str(body->page->plan, (struct str_id){id}), "postMessage");
                if (post && op->args.at[1] != 2)
                    return web_action_unsupported(error, TEXT("postMessage without a command and a surface target"));
                put(out, TEXT("(w.posts??"
                              "=[]).push(["));
                put(out, post ? TEXT("$world.post,") : TEXT("$world.send,"));
                TRY(web_emit_arguments(body->page, body->code, offset, pc, locals,
                                       (uint32_t)op->args.at[1], out, error));
                put(out, TEXT("]);"));
            } else if (slice_starts(plan_str(body->page->plan, (struct str_id){id}), MOTION_THEN)
                       || slice_starts(plan_str(body->page->plan, (struct str_id){id}), SELECTION_THEN))
                TRY(result_command(body, offset, locals, op, plan_str(body->page->plan, (struct str_id){id}), error));
            else if (web_page_command(plan_str(body->page->plan, (struct str_id){id})))
                TRY(web_emit_page_command(body->page, body->code, offset, locals, ops, i, out, error));
            else if (web_dialog_command(body->page, *op))
                TRY(web_emit_dialog_command(body->page, body->code, offset, pc, locals, *op, out, error));
            else if (web_scroll_command(body->page, *op))
                TRY(web_emit_scroll_command(body->page, body->code, offset, pc, locals, *op, out, error));
            else if (web_outbound_command(body->page, *op))
                TRY(web_emit_outbound(body->page, body->code, offset, pc, locals, *op, out, error));
            else if (web_module_command(body->page->plan, id))
                TRY(web_emit_module_command(body->page, body->code, offset, pc, locals, *op, out, error));
            else
                TRY(web_command_mode(body->page, body->code, offset, pc, locals, *op, out, error));
            break;
        case OPCODE_STORE_SLOT:
            TRY(store(body, id, offset, pc, locals, error));
            break;
        case OPCODE_BIND_LOCAL:
            if (temporary(ops, i, end))
                continue;
            put_format(out, "{{const l{}=", locals);
            TRY(web_emit_range_locals(body->page, body->code, offset, pc, locals, out, error));
            put_byte(out, ';');
            locals++;
            break;
        case OPCODE_DROP_LOCAL:
            if (i != first)
                continue;
            if (locals <= base)
                return web_action_unsupported(error, TEXT("unbalanced action locals"));
            locals--;
            put_byte(out, '}');
            break;
        case OPCODE_RETURN:
            if (i + 1 != end)
                return web_action_unsupported(error, TEXT("an early return in an action"));
            if (i != first)
                TRY(web_emit_action_tail(body->page, body->code, offset, pc, locals, out, error));
            break;
        default:
            continue;
        }
        first = i + 1;
    }
    if (locals != base || first != end)
        return web_action_unsupported(error, TEXT("non-local action operations"));
    return true;
}

// Action props walk out to the component use, where curried arguments are
// evaluated before the parameters supplied by the child. Each hop uses its caller's scope.
bool web_action_body(struct web_projection *context, uint32_t id, struct slice *error) {
    const struct plan *plan = context->plan;
    struct web_actions *live = context->actions;
    struct u32_u32_pair_option prop = plan_component_action_prop(plan, id);
    if (prop.some) {
        if (live->callback_depth >= 16)
            return web_action_unsupported(error, TEXT("deeply nested action callbacks"));
        const struct web_scope *scope = context->scope;
        while (scope
               && (scope->region.some || plan_component_use(plan, scope->use_id)->def != prop.value.first))
            scope = scope->caller;
        const struct component_use_frames_row *frame = scope ? plan_use_frame(plan, scope->use_id) : nullptr;
        if (!frame || prop.value.second >= frame->action_args.len)
            return web_action_unsupported(error, TEXT("an action outside its component"));
        const struct component_use_actions_row *binding =
            plan_component_use_action(plan, frame->action_args.start + prop.value.second);
        const struct web_scope *saved = context->scope;
        context->scope = scope->caller;
        if (binding->curried.len) {
            put(&live->bodies, TEXT("p=["));
            for (uint32_t i = 0; i < binding->curried.len; i++) {
                struct plan_code code = plan_arg(plan, binding->curried.start + i)->expr;
                web_action_depends(context, code, true);
                if (!web_emit_expr(context, code, &live->bodies, error)) {
                    context->scope = saved;
                    return false;
                }
                put_byte(&live->bodies, ',');
            }
            put(&live->bodies, TEXT("...p];"));
        }
        live->callback_depth++;
        bool ok = web_action_body(context, binding->target, error);
        live->callback_depth--;
        context->scope = saved;
        return ok;
    }
    const struct actions_row *row = plan_action(context->plan, id);
    struct web_body body = {.page = context, .code = row->body};
    TRY(web_route_result_note(context, id, error));
    web_action_depends(context, row->body, true);
    EACH (step, bytecode_instructions(plan_code(context->plan, row->body))) {
        if (!step->ok)
            return web_action_unsupported(error, TEXT("invalid action instructions"));
        PUSH(&body.ops, step->value);
    }
    return block(&body, 0, body.ops.count, 0, 0, error);
}
