// web/src/route_slide.rs
#include "route-slide.h"
#include "address-check.h"
#include "route-modal.h"
#include "route-split.h"
#include "publish.h"

bool web_slide_enabled(const struct web_projection *context) {
    if (!context || !context->manifest)
        return false;
    const struct json *routes = json_get(&context->manifest->json, TEXT("web_routes"));
    const struct json *transition = routes ? json_get(routes, TEXT("transition")) : nullptr;
    return transition && transition->kind == JSON_STRING && slice_is(transition->string, "slide");
}

static bool statement(enum opcode op) {
    return op == OPCODE_STORE_SLOT || op == OPCODE_COMMAND || op == OPCODE_CALL_ACTION_PROP
           || op == OPCODE_SEND || op == OPCODE_REFRESH || op == OPCODE_MORE_RESOURCE
           || op == OPCODE_RETRY_RESOURCE;
}

struct slide_join {
    size_t target;
    struct u8_list stack;
};
LIST(slide_joins, struct slide_join);

static bool merge(struct u8_list *stack, struct u8_list incoming) {
    if (stack->count != incoming.count)
        return false;
    for (uint32_t i = 0; i < stack->count; i++)
        stack->at[i] &= incoming.at[i];
    return true;
}

// The browser may wait before capturing the old view. The push or back must take
// its router from the live slot along every path through its argument expressions.
static bool live_router(const struct plan *plan, const struct actions_row *action) {
    auto code = bytecode_instructions(plan_code(plan, action->body));
    if (code.count < 3)
        return false;
    EACH (step, code)
        if (!step->ok)
            return false;
    struct bytecode_instruction call = code.at[code.count - 3].value;
    struct bytecode_instruction store = code.at[code.count - 2].value;
    if (code.at[code.count - 1].value.op != OPCODE_RETURN || store.op != OPCODE_STORE_SLOT
        || store.args.at[0] != plan->router.value || call.op != OPCODE_CALL)
        return false;
    struct stdlib_option move = stdlib_from_wire((uint8_t)call.args.at[0]);
    if (!move.some || (move.value != STDLIB_PUSH && move.value != STDLIB_BACK))
        return false;
    struct u8_list stack = {};
    struct slide_joins branches = {};
    bool reached = true;
    for (uint32_t i = 0; i < code.count - 2; i++) {
        struct bytecode_instruction inst = code.at[i].value;
        if (statement(inst.op))
            return false;
        EACH (branch, branches) {
            if (branch->target != inst.pc)
                continue;
            if (!reached)
                stack = branch->stack;
            else
                TRY(merge(&stack, branch->stack));
            reached = true;
            *branch = *POP(&branches);
            break;
        }
        if (!reached)
            continue;
        uint32_t arity;
        bool produces;
        if (!address_stack_effect(plan, inst, &arity, &produces) || stack.count < arity)
            return false;
        stack.count -= arity;
        if (inst.pc == call.pc)
            return !branches.count && arity && stack.at[stack.count];
        size_t id = inst.args.at[0];
        if (produces)
            PUSH(&stack, inst.op == OPCODE_LOAD_SLOT && id == plan->router.value);
        bool falls = inst.op == OPCODE_JUMP_IF_NONE || inst.op == OPCODE_JUMP_IF_FALSE;
        if (inst.op == OPCODE_RETURN) {
            reached = false;
        } else if (falls || inst.op == OPCODE_JUMP || inst.op == OPCODE_MAP || inst.op == OPCODE_FILTER) {
            if (id <= inst.pc)
                return false;
            struct slide_join *known = nullptr;
            EACH (branch, branches)
                if (branch->target == id)
                    known = branch;
            if (known)
                TRY(merge(&known->stack, stack));
            else
                PUSH(&branches, {id, u8_list_clone(stack)});
            reached = falls;
        }
    }
    return false;
}

bool web_slide_press(const struct web_projection *context, uint32_t site, const struct handlers_row *handler) {
    const struct plan *plan = context->plan;
    if (handler->event != EVENT_KIND_PRESS || !plan->router.some || !web_slide_enabled(context))
        return false;
    EACH (binding, sites_node_bindings(plan, &plan->nodes.at[site]))
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_HREF))
            return false;
    const struct actions_row *action = plan_action(plan, handler->action);
    return action->params.len == handler->args.len && live_router(plan, action);
}

bool web_slide_admit(const struct web_projection *context, struct slice *error) {
    if (!web_slide_enabled(context))
        return true;
    const struct plan *plan = context->plan;
    bool standalone = !context->recording || (!context->recording->embed && !context->recording->has_fragment);
    uint32_t roots = 0;
    bool one = standalone && context->client_shell && !web_split_selected(plan) && !web_has_route_modal(plan);
    EACH (route, plan->routes) {
        roots += !route->notfound && !route->parent.some;
        one &= !route->tab && route->presentation == ROUTE_PRESENTATION_PUSH;
    }
    if (!one || roots > 1) {
        *error = TEXT("web_routes.transition needs one web client stack");
        return false;
    }
    EACH (node, plan->nodes) {
        uint32_t site = (uint32_t)(node - plan->nodes.at);
        for (uint32_t i = 0; i < node->handlers.len; i++)
            if (web_slide_press(context, site, plan_handler(plan, node->handlers.start + i)))
                return true;
    }
    *error = TEXT("web_routes.transition needs a navigation press. In App, bind a button directly to an action "
                  "that only calls push or back on the live router and assigns it the result, or remove web_routes.transition");
    return false;
}

void web_slide_css(struct builder *out) {
    static const char css[] = {
#embed "../../../web/src/route-slide.css"
    };
    put(out, slice_replace((struct slice){css, sizeof css}, TEXT("\n"), TEXT("")));
}

void web_slide_runtime(const struct web_projection *context, struct builder *out) {
    static const char script[] = {
#embed "../../../web/src/route-slide.js"
    };
    struct slice source = {script, sizeof script};
    source = slice_replace(source, TEXT("nav.stack"), TEXT("routeStack(state[routerSlot])"));
    source = slice_replace(source, TEXT("historyEntry().index"), TEXT("navigation.currentEntry.index"));
    source = slice_replace(source, TEXT("r.addEventListener("), TEXT("document.body.addEventListener("));
    if (!context->page.fieldset)
        source = slice_replace(source, TEXT(":not(fieldset)"), TEXT(""));
    put(out, source);
}
