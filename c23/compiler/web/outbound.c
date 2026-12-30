// web/src/outbound.rs
#include "outbound.h"
#include "development.h"
#include "account.h"
#include "emit-expr.h"
#include "resources.h"

bool web_outbound_skipped(const struct plan *plan, struct plan_code code, size_t pc) {
    struct bytecode_instruction_list ops = {};
    size_t at = SIZE_MAX;
    EACH (step, bytecode_instructions(plan_code(plan, code))) {
        if (!step->ok)
            return false;
        if (step->value.pc == pc)
            at = ops.count;
        PUSH(&ops, step->value);
    }
    return at < ops.count && page_skips_command(plan, ops, at, TEXT("web"));
}

bool web_outbound_command(struct web_projection *context, struct bytecode_instruction command) {
    uint32_t id = (uint32_t)command.args.at[0];
    return id < context->plan->strings.count &&
           slice_in(plan_str(context->plan, (struct str_id){id}), "openURL", "share");
}

bool web_emit_outbound(struct web_projection *context, struct plan_code code, uint32_t start,
                       uint32_t end, uint32_t locals, struct bytecode_instruction command,
                       struct builder *out, struct slice *error) {
    uint32_t argc = (uint32_t)command.args.at[1];
    struct slice name = plan_str(context->plan, (struct str_id){(uint32_t)command.args.at[0]});
    if (slice_is(name, "share")) {
        if (web_outbound_skipped(context->plan, code, command.pc))
            return true;
        put(out, TEXT("(w.outbound?" "?=[]).push(['share',..."));
        TRY(web_emit_share_arguments(context, code, start, end, locals, argc, out, error));
    } else if (argc == 1) {
        put(out, TEXT("(w.outbound?" "?=[]).push(['openURL',null,null,"));
        TRY(web_emit_range_locals(context, code, start, end, locals, out, error));
    } else {
        *error = TEXT("openURL expects a URL");
        return false;
    }
    put(out, TEXT("]);"));
    context->page.outbound = true;
    return true;
}

void web_outbound_finish(struct web_projection *context, struct builder *out) {
    if (context->page.outbound)
        put(out, TEXT("if(w.outbound){for(const args of w.outbound)outbound(args);delete w.outbound}"));
}

bool web_outbound_runtime(struct web_projection *context, struct builder *out, struct slice *error) {
    bool send = context->page.share_send;
    if (!send && !context->page.outbound)
        return true;
    static const char source[] = {
#embed "../../../web/src/outbound.js"
    };
    struct slice script = {source, sizeof source};
    bool account = web_account_declared(context->plan);
    TRY(web_alternative(&script, TEXT("login"), account, error));
    TRY(web_alternative(&script, TEXT("files"), context->page.share_files, error));
    TRY(web_alternative(&script, TEXT("account"), account, error));
    TRY(web_alternative(&script, TEXT("send"), send, error));
    if (account) {
        script = slice_replace(script, TEXT("accountGen"), TEXT("$account.gen()"));
        script = slice_replace(script, TEXT("accountHold"), TEXT("$account.held()"));
    }
    if (send) {
        if (web_test_hooks(context)) {
            struct slice start = TEXT("new Promise((done,refuse)=>outbound(['share',...share],refuse,done))");
            if (!slice_contains(script, start)) {
                *error = TEXT("Missing share call in the browser runtime");
                return false;
            }
            script = slice_replace_first(script, start,
                format("Promise.resolve($testCall('@share',share,()=>{},$testEntries.get(capability.controller.signal)))",
                       start));
        }
        // The active entry itself identifies the write when the share sheet closes.
        put(out, TEXT("function complete(e,reply){writeReply(e,reply.kind?"
                      "{failure:['refused','share: '+reply.message,'']}:reply)}"));
    }
    put_byte(out, '\n');
    put(out, script);
    put_byte(out, '\n');
    return true;
}
