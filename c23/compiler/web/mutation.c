// web/src/mutation_host.rs, expr_ops.rs and tx_opt.rs
#include "mutation.h"
#include "development.h"
#include "account.h"
#include "emit-expr.h"
#include "instances.h"
#include "live-reads.h"
#include "module-events.h"
#include "modules.h"
#include "outbound.h"
#include "resources.h"
#include "webmcp.h"

typedef bool (*emit_action)(struct web_projection *, uint32_t, uint32_t, struct slice *, struct slice *);

static bool refusal(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

static bool target(struct web_projection *context, uint32_t id, struct slice *out, struct slice *error) {
    const struct plan *plan = context->plan;
    struct u32_option owner = plan_slot(plan, plan_mutation(plan, id)->slot)->owner;
    if (!owner.some) {
        *out = format("{}", id);
        return true;
    }
    for (const struct web_scope *scope = context->scope; scope; scope = scope->caller) {
        if (scope->instance_base && scope->mounted_arm == owner.value) {
            *out = format("writeScope{}_{}()", scope->instance_base, id);
            return true;
        }
    }
    return refusal(error, format("Missing the mounted frame for mutation {}", id));
}

bool web_mutation_send(struct web_projection *context, struct plan_code code, uint32_t start, uint32_t end,
                       uint32_t locals, struct bytecode_instruction op, struct builder *out,
                       struct slice *error) {
    const struct plan *plan = context->plan;
    uint32_t mutation = (uint32_t)op.args.at[0];
    uint32_t source = (uint32_t)op.args.at[1];
    if (mutation >= plan->mutations.count || source >= plan->strings.count)
        return refusal(error, TEXT("Invalid mutation source"));
    struct u32_option key = plan_send_key_type(plan, mutation);
    bool share = slice_equal(plan_str(plan, (struct str_id){source}), SHARE_SEND);
    if (share && web_outbound_skipped(plan, code, op.pc))
        return true;
    auto arguments = share ? web_emit_share_arguments : web_emit_arguments;
    // SendKey consumes the last value after the arguments, immediately before Send.
    uint32_t argc = (uint32_t)op.args.at[2];
    if (key.some) {
        put(out, TEXT("{const args="));
        TRY(arguments(context, code, start, end, locals, argc + 1, out, error));
        put(out, TEXT(",key=args.pop();"));
        enum type_kind kind = plan_type(plan, key.value)->kind;
        struct slice type = kind == TYPE_KIND_NUMBER ? TEXT("number")
                            : kind == TYPE_KIND_STRING ? TEXT("string") : TEXT("boolean");
        put_format(out, "if(typeof key!=='{}')throw TypeError('invalid mutation key');", type);
    }
    struct slice destination;
    TRY(target(context, mutation, &destination, error));
    put_format(out, "(w.sends?" "?=[]).push([{},send{}_{},", destination, mutation, source);
    if (key.some) {
        put(out, TEXT("args,key]);}"));
    } else {
        TRY(arguments(context, code, start, end, locals, argc, out, error));
        put(out, TEXT("]);"));
    }
    return true;
}

bool web_mutation_store(struct web_projection *context, uint32_t slot, struct builder *out,
                        struct slice *error) {
    const struct plan *plan = context->plan;
    for (uint32_t i = 0; i < plan->mutations.count; i++) {
        if (plan->mutations.at[i].slot == slot) {
            struct slice destination;
            TRY(target(context, i, &destination, error));
            put_format(out, "(w.sends?" "?=[]).push([{}]);", destination);
            break;
        }
    }
    return true;
}

static bool send_source(struct web_projection *context, struct plan_code code,
                        struct bytecode_instruction op, struct u64_set *emitted,
                        struct builder *out, struct slice *error) {
    const struct plan *plan = context->plan;
    uint32_t id = (uint32_t)op.args.at[0], source = (uint32_t)op.args.at[1];
    if (id >= plan->mutations.count || source >= plan->strings.count)
        return refusal(error, TEXT("Invalid mutation source"));
    struct slice name = plan_str(plan, (struct str_id){source});
    bool share = slice_equal(name, SHARE_SEND);
    if (share && web_outbound_skipped(plan, code, op.pc))
        return true;
    if (!u64_set_add(emitted, ((uint64_t)id << 32) | source))
        return true;
    if (share) {
        context->page.share_send = true;
        put_format(out, "const send{}_{}={{name:'@share',request:args=>({{share:args{}}})}};", id, source,
                   web_account_declared(plan) ? TEXT(",gen:$account.gen()") : TEXT(""));
        return true;
    }
    const struct fetches_row *fetch = plan_fetch_named(plan, name);
    const struct modules_row *module = fetch ? nullptr : web_module_operation(plan, name);
    bool app = !fetch && !module && web_app_source(context, name);
    if (!fetch && !app && (!module || !module->send || module->live))
        return refusal(error, format("Mutation `{}` needs a declared source", name));
    uint32_t request = NONE;
    if (app) {
        EACH (row, plan->sources)
            if (slice_equal(plan_str(plan, row->name), name))
                request = (uint32_t)(row - plan->sources.at);
    } else {
        request = fetch ? fetch->source : module->source;
    }
    if (request >= plan->sources.count || op.args.at[2] != plan_source(plan, request)->params.len)
        return refusal(error, format("Invalid argument count for mutation source `{}`", name));
    put_format(out, "const send{}_{}={{name:", id, source);
    TRY(web_emit_value(plan_value_str(name), out, error));
    if (fetch && slice_is(plan_str(plan, fetch->method), "socket"))
        put_format(out, ",socket:{}", (uint32_t)(fetch - plan->fetches.at));
    if (fetch && web_live_reads(plan))
        put(out, TEXT(",http:true"));
    put(out, TEXT(",request:"));
    if (fetch)
        TRY(web_request(plan, fetch, out, error));
    else if (app)
        TRY(web_app_request(context, name, out, error));
    else
        TRY(web_module_request(context, module, out, error));
    put(out, TEXT(",decode:"));
    TRY(web_decoder(plan, fetch, plan->mutations.at[id].ty, out, error));
    put(out, TEXT("};"));
    return true;
}

static void merge(struct u32_set *into, struct u32_set from) {
    EACH (value, from)
        u32_set_add(into, *value);
}

// Track the two uses of a result slot separately at every join. The same
// action may assign and send only if the branches exclude each other.
static bool mutation_sends(struct web_projection *context, struct builder *out, struct slice *error) {
    const struct plan *plan = context->plan;
    struct u64_set emitted = {};
    struct u32_u32_map slots = {};
    for (uint32_t i = 0; i < plan->mutations.count; i++)
        u32_u32_map_put(&slots, plan->mutations.at[i].slot, i);
    EACH (action, plan->actions) {
        struct u32_set done = {};
        struct u32_u32_set_map joins = {};
        EACH (step, bytecode_instructions(plan_code(plan, action->body))) {
            if (!step->ok)
                return refusal(error, TEXT("Invalid mutation action bytecode"));
            struct bytecode_instruction op = step->value;
            struct u32_set *prior = u32_u32_set_map_get(joins, (uint32_t)op.pc);
            if (prior)
                merge(&done, *prior);
            uint32_t id = (uint32_t)op.args.at[0];
            bool sends = op.op == OPCODE_SEND;
            if (sends || op.op == OPCODE_STORE_SLOT) {
                if (sends) {
                    TRY(send_source(context, action->body, op, &emitted, out, error));
                } else {
                    const uint32_t *mutation = u32_u32_map_get(slots, id);
                    if (!mutation)
                        continue;
                    id = *mutation;
                }
                uint32_t use = id * 2 + sends;
                if (u32_set_has(done, use ^ 1)) {
                    uint32_t slot = plan->mutations.at[id].slot;
                    return refusal(error,
                                   format("An action cannot send and assign the same mutation (`{}`) in one "
                                          "run, and an action it calls is part of that run. Put the send and "
                                          "the assignment in branches that exclude each other, or start "
                                          "them from separate events.", plan_str(plan, plan_slot(plan, slot)->name)));
                }
                u32_set_add(&done, use);
            }
            if (op.op == OPCODE_JUMP_IF_FALSE || op.op == OPCODE_JUMP_IF_NONE || op.op == OPCODE_JUMP)
                merge(u32_u32_set_map_entry(&joins, id, nullptr), done);
            if (op.op == OPCODE_JUMP || op.op == OPCODE_RETURN)
                done.count = 0;
        }
    }
    return true;
}

static bool reply_action(struct web_projection *context, struct u32_option id, bool mounted, emit_action action,
                         struct u32_set *writable, struct slice *name, struct slice *error) {
    *name = TEXT("null");
    if (!id.some)
        return true;
    const struct plan *plan = context->plan;
    if (id.value >= plan->actions.count)
        return refusal(error, TEXT("Unknown mutation reply handler"));
    const struct actions_row *row = plan_action(plan, id.value);
    EACH (step, bytecode_instructions(plan_code(plan, row->body))) {
        if (!step->ok)
            return refusal(error, TEXT("Invalid mutation reply handler"));
        if (step->value.op == OPCODE_STORE_SLOT)
            u32_set_add(writable, (uint32_t)step->value.args.at[0]);
    }
    return mounted || action(context, id.value, 0, name, error);
}

// Bind continuations inside the factory that owns the row. Slot numbers of
// keyed rows are available only when the action runs, after the row mounts.
bool web_mutation_mount(struct web_projection *context, emit_action action, struct builder *out,
                        struct slice *error) {
    const struct plan *plan = context->plan;
    const struct web_scope *scope = context->scope;
    if (!scope->instance_base)
        return true;
    for (uint32_t id = 0; id < plan->mutations.count; id++) {
        const struct mutations_row *row = plan_mutation(plan, id);
        struct u32_option owner = plan_slot(plan, row->slot)->owner;
        if (!owner.some || owner.value != scope->mounted_arm)
            continue;
        struct slice slot, pending = TEXT("null"), failure = TEXT("null");
        TRY(web_instance_slot(plan, scope, row->slot, &slot, error));
        struct u32_x2_option status = plan_mutation_status(plan, id);
        if (status.some) {
            TRY(web_instance_slot(plan, scope, status.value.at[0], &pending, error));
            TRY(web_instance_slot(plan, scope, status.value.at[1], &failure, error));
        }
        struct slice then = TEXT("null"), failed = TEXT("null");
        struct u32_option handler = plan_failure_action(plan, id);
        uint32_t node = UINT32_MAX - scope->instance_base;
        if (row->then.some)
            TRY(action(context, row->then.value, node, &then, error));
        if (handler.some)
            TRY(action(context, handler.value, node, &failed, error));
        put_format(out, "function writeScope{}_{}(){{return [{},{},{},{},{},{}]}}",
                   scope->instance_base, id, id, slot, pending, failure, then, failed);
    }
    return true;
}

struct mutation_features {
    bool scheduled, parallel, refresh, preparation, shares, instances, account, wakes;
    bool development, hooks, tools, sockets;
};

static struct mutation_features mutation_features(const struct plan *plan) {
    struct mutation_features f = {.scheduled = plan->mutation_failures.count != 0,
                                  .wakes = web_module_wakes(plan),
                                  .account = web_account_declared(plan)};
    EACH (fetch, plan->fetches)
        f.sockets |= slice_is(plan_str(plan, fetch->method), "socket");
    bool queued = false;
    EACH (row, plan->mutations) {
        f.instances |= row->slot < plan->slots.count && plan_slot(plan, row->slot)->owner.some;
        f.scheduled |= row->then.some;
        f.refresh |= row->refreshes.len != 0;
        f.parallel |= row->mode == GENERATED_MUTATION_MODE_PARALLEL;
        queued |= row->mode == GENERATED_MUTATION_MODE_QUEUE;
    }
    f.scheduled |= queued;
    if (queued || plan->mutation_failures.count) {
        EACH (fetch, plan->fetches)
            f.preparation |= fetch->headers.len || slice_equal(plan_str(plan, fetch->origin), PLAN_SERVING_ORIGIN);
    }
    return f;
}

static bool mutation_rows(struct web_projection *context, struct u32_set *writable, emit_action action,
                          struct mutation_features f, struct builder *out, struct slice *error) {
    const struct plan *plan = context->plan;
    put(out, TEXT("const mutations=["));
    for (uint32_t id = 0; id < plan->mutations.count; id++) {
        const struct mutations_row *row = &plan->mutations.at[id];
        if (row->slot >= plan->slots.count)
            return refusal(error, TEXT("Unknown mutation result slot"));
        bool mounted = plan_slot(plan, row->slot)->owner.some;
        u32_set_add(writable, row->slot);
        struct u32_x2_option status = plan_mutation_status(plan, id);
        if (status.some) {
            u32_set_add(writable, status.value.at[0]);
            u32_set_add(writable, status.value.at[1]);
        }
        struct slice then, failed, mode;
        TRY(reply_action(context, row->then, mounted, action, writable, &then, error));
        TRY(reply_action(context, plan_failure_action(plan, id), mounted, action, writable, &failed, error));
        switch (row->mode) {
        case GENERATED_MUTATION_MODE_NEWEST:
            mode = TEXT("newest");
            break;
        case GENERATED_MUTATION_MODE_QUEUE:
            mode = TEXT("queue");
            break;
        case GENERATED_MUTATION_MODE_PARALLEL:
            mode = TEXT("parallel");
            break;
        default:
            return refusal(error, TEXT("Unknown mutation mode"));
        }
        put_format(out, "{{slot:{},mode:'{}',pending:false,failure:null,active:[]", row->slot, mode);
        if (mounted) {
            put(out, TEXT(",local:false,retired:0"));
            if (plan_send_key_type(plan, id).some)
                put(out, TEXT(",keyed:true"));
        }
        if (f.parallel)
            put(out, TEXT(",concluded:0"));
        if (f.scheduled)
            put_format(out, ",then:{},failed:{},waiting:[],completed:[]", then, failed);
        if (f.refresh)
            put(out, TEXT(",refresh:["));
        for (uint32_t i = 0; i < row->refreshes.len; i++) {
            const struct mutation_refreshes_row *r = plan_mutation_refreshe(plan, row->refreshes.start + i);
            if (r->resource >= plan->resources.count)
                return refusal(error, TEXT("Unknown resource to refresh after a write"));
            put_format(out, "{},", r->resource);
        }
        put(out, f.refresh ? TEXT("]},") : TEXT("},"));
    }
    put(out, TEXT("];"));
    return true;
}

// Detached transports finish in the session. Their old slot numbers may
// already belong to different rows, so never publish those answers there.
void web_mutation_release(const struct plan *plan, struct builder *out) {
    EACH (row, plan->mutations) {
        if (plan_slot(plan, row->slot)->owner.some) {
            put(out, TEXT("releaseWrites(s);"));
            return;
        }
    }
}

static void mutation_instances(struct builder *out, struct mutation_features f, bool keys) {
    put(out, TEXT("function releaseWrites(s){for(const m of mutations)"
                  "if(m.local&&m.slot!==null&&!(m.slot in s)){"
                  "rememberWrites();m.retired=writeSequence;m.slot=m.then=m.failed=m.failure=null;m.pending=false;"));
    if (f.scheduled)
        put(out, TEXT("m.completed=[];"));
    put(out, TEXT("}}function writeObserved(m,e){return !!e&&e.number>(m.retired||0)}"
                  "function writeInstance(target){if(typeof target==='number')return mutations[target];"
                  "const [id,slot,status,fault,then,failed]=target,base=mutations[id];"
                  "if(status===null)return Object.assign(base,{local:true,slot,status,then,failed});"
                  "const live=mutations.find(m=>m.base===id&&m.slot===slot);if(live)return live;"
                  "let index=mutations.findIndex(m=>m.base!==undefined&&m.slot===null&&!writeBusy(m));"
                  "if(index<0)index=mutations.length;"
                  "return mutations[index]={...base,base:id,local:true,slot,status,fault,then,failed}}"
                  "function mutationPending(m){return writeObserved(m,"));
    if (f.scheduled)
        put(out, TEXT("m.waiting.at(-1)||"));
    put(out, TEXT("m.active.at(-1))}"
                  "function writeOutstanding(m){if(m.base===undefined)return;let count=0;"
                  "for(const row of mutations)if(row.base===m.base)count+=row.active.length"));
    if (f.scheduled)
        put(out, TEXT("+row.waiting.length"));
    put(out, TEXT(";if(m.mode==='newest'&&mutationPending(m))count--;"
                  "if(count>=64)throw Error('too many outstanding writes')}"
                  "function writeStatus(w,m){m.pending=mutationPending(m);"
                  "if(m.local&&m.slot!==null&&m.status!==null){w[m.status]="));
    if (keys)
        put(out, TEXT("m.keyed?sendKeys(m):"));
    put(out, TEXT("m.pending;w[m.fault]=m.failure}}"));
}

static void withdraw(struct builder *out, bool instances) {
    if (instances)
        put(out, TEXT("if(m.mode==='newest'&&writeObserved(m,m.active.at(-1))){"
                      "m.active=m.active.slice(0,-1);ended.add(m)}"));
    else
        put(out, TEXT("if(m.mode==='newest'&&m.active.length){m.active=[];ended.add(m)}"));
}

// The page owns the request identity and its controller. Keep each entry until
// commit so replacing a write in a refused action cannot cancel an earlier one.
static void mutation_turn(struct builder *out, struct mutation_features f) {
    put(out,
        TEXT("const writeOwner=$sessionRoot;"
             "let writeSequence=0,writeClosed=false;"
             "function writeState(){const w=state.slice();if('mode'in state)w.mode=state.mode;return w}"));
    if (f.scheduled)
        put(out, TEXT("let landing=null;function writeBusy(m){return !!(m.active.length||m.waiting.length)}"
                      "function writeReady(){return mutations.some(m=>m.completed.length||"
                      "m.waiting.length&&!m.active.length)}"));
    else
        put(out, TEXT("function writeBusy(m){return !!m.active.length}"));
    if (f.refresh)
        put(out, TEXT("function writeRefresh(m,force,ids){for(const id of m.refresh)"
                      "if(force||!mutations.some(x=>writeBusy(x)&&x.refresh.includes(id)))ids.add(id)}"));
    put(out,
        TEXT("let writeBatch;"
             "function beginWrites(){return writeBatch={parent:writeBatch,sequence:writeSequence}}"
             "function rememberWrites(){if(writeBatch&&!writeBatch.saved)"
             "writeBatch.saved=mutations.map(m=>[m,{...m}])}"
             "function writePublish(w,edit){rememberWrites();const ids=new Set;edit(ids);"));
    if (f.account)
        put(out, TEXT("if($account.leaving())w=writeState();"));
    put(out, TEXT("for(const m of mutations)"));
    put(out, f.instances ? TEXT("writeStatus(w,m);") : TEXT("m.pending=writeBusy(m);"));
    put(out, TEXT("paint(w);"));
    if (f.refresh)
        put(out, TEXT("if(ids.size)refresh(ids);"));
    put(out, TEXT("}function finishWrites(batch,ok){const saved=batch.saved;writeBatch=batch.parent;"
                  "if(!ok){if(saved){writeSequence=batch.sequence;mutations.length=saved.length;"
                  "saved.forEach(([row,old],i)=>mutations[i]=Object.assign(row,old))}return}"
                  "if(writeBatch){if(!writeBatch.saved)writeBatch.saved=saved;return}"));
    // A refused failure view leaves its completed handler and next send for
    // the next accepted turn, even if that turn only changes ordinary state.
    if (f.scheduled) {
        put(out, TEXT("if(!landing&&writeReady())"));
        put(out, f.development ? TEXT("queueMicrotask(()=>{if(!hostDefer)writeLand()});")
                               : TEXT("queueMicrotask(writeLand);"));
    }
    put(out, TEXT("if(!saved)return;for(const [,m]of saved)for(const e of m.active)if("));
    if (f.tools)
        put(out, TEXT("!e.answered&&"));
    put(out, TEXT("!e.row.active.includes(e))e.controller?.abort();"));
    if (f.wakes)
        put(out, TEXT("if($wakes.size)queueMicrotask($checkWakes);"));
    put(out,
        TEXT("const next=mutations.flatMap(m=>m.active).filter(e=>!e.controller);"
             "for(const e of next.sort((a,b)=>a.number-b.number)){"
             "e.controller=new AbortController();"));
    if (f.development)
        put(out, TEXT("hostRequest(e.controller,e.row,e.request,e);"));
    if (f.shares)
        put(out, TEXT("if(e.request.share){shareStart({capability:e,request:e.request});continue}"));
    if (f.sockets)
        put(out, TEXT("if(e.socket!==undefined){sendSocket(e);continue}"));
    put(out,
        TEXT("webFetch(e.request,e.source.decode,e.source.name,e.controller)"
             ".then(answer=>writeReply(e,answer))}}"
             "function writeComplete(e,answer,ids){const m=e.row,f=answer.failure;"));
    if (f.refresh)
        put(out, TEXT("writeRefresh(m,!f,ids);"));
    if (f.instances)
        put(out, TEXT("if(!writeObserved(m,e))return;"));
    if (f.parallel)
        put(out, TEXT("if(m.mode!=='parallel'||e.number>=m.concluded){"
                      "m.concluded=e.number;m.failure=f||null}"));
    else
        put(out, TEXT("m.failure=f||null;"));
    if (f.scheduled) {
        put(out, TEXT("const action=f?m.failed:m.then;"
                      "if(action)m.completed=m.completed.concat([{action,args:[f||answer.value,e.key],failure:f"));
        if (f.wakes)
            put(out, TEXT(",wake:e.wake"));
        put(out, TEXT("}])"));
    }
    put(out, TEXT("}function writeStart(e,ids){const m=e.row;"));
    if (f.account)
        put(out, TEXT("if($account.held())throw Error('login changed');"));
    if (f.preparation)
        put(out, TEXT("try{e.request=e.source.request(e.args)}catch(error){"
                      "if(error.cause!=='refused'&&error.cause!=='error')throw error;"
                      "writeComplete(e,{failure:[error.cause,e.source.name+': '+error.message,'']},ids);return}"));
    else
        put(out, TEXT("e.request=e.source.request(e.args);"));
    put(out,
        TEXT("m.failure=null;m.active=m.active.concat([e])}"
             "function finiteSend(x){if(Array.isArray(x))x.forEach(finiteSend);"
             "else if(typeof x==='number'&&!Number.isFinite(x))throw Error('non-finite send argument')}"
             "function commitSends(w){"
             "if(writeClosed||!writeOwner.isConnected)throw Error('OwnerGone');"
             "const sends=w.sends;delete w.sends;"
             "writePublish(w,ids=>{const ended=new Set();"
             "for(const [i,source,args,key]of sends){const m="));
    put(out, f.instances ? TEXT("writeInstance(i);") : TEXT("mutations[i];"));
    put(out, TEXT("if(!source){"));
    if (f.scheduled)
        put(out, TEXT("if(landing?.row===m&&landing.failure&&w[m.slot]===null){"
                      "if(m.failure===landing.failure)m.failure=null;w[m.slot]=state[m.slot];continue}"));
    put(out, TEXT("m.failure=null;"));
    withdraw(out, f.instances);
    put(out, TEXT("continue}"));
    if (f.instances)
        put(out, TEXT("writeOutstanding(m);"));
    put(out, TEXT("finiteSend(args);finiteSend(key);"
                  "const e={row:m,source,args,key,number:++writeSequence};"));
    if (f.sockets)
        put(out, TEXT("if(source.socket!==undefined)bindSocket(e);"));
    if (f.hooks)
        put(out, TEXT("$noteSend(source.name,args);"));
    if (f.wakes)
        put(out, TEXT("e.wake=$wake;"));
    if (f.scheduled)
        put(out, TEXT("if(m.completed.length>=64)throw Error('completion queue full');"
                      "if(m.mode==='queue'&&(writeBusy(m)||m.completed.length)){"
                      "if(m.waiting.length>=64)throw Error('queue full');"
                      "m.waiting=m.waiting.concat([e]);continue}"));
    if (f.parallel) {
        put(out, TEXT("if(m.mode==='parallel'&&m.active.length"));
        if (f.scheduled)
            put(out, TEXT("+m.completed.length"));
        put(out, TEXT(">=64)throw Error('parallel full');"));
    }
    withdraw(out, f.instances);
    if (f.instances)
        put(out, TEXT("if(m.mode==='newest'&&m.active.length>=64)throw Error('too many outstanding writes');"));
    put(out, TEXT("writeStart(e,ids)}"));
    if (f.refresh)
        put(out, TEXT("for(const m of ended)writeRefresh(m,false,ids)"));
    put(out, TEXT("})}"));
}

// Replies apply in their own turns. A late parallel reply still runs its handler
// but cannot replace the result of a newer reply. A queue releases one head at a time.
static void mutation_scheduler(struct builder *out, bool wakes, bool development) {
    if (wakes)
        put(out, TEXT("function $wakeTurn(owner,run){"
                      "if(owner&&performance.now()>=owner.deadline)return 'CommitRefused';"
                      "return $inWake(owner,()=>turn(run))}"));
    put(out, TEXT("function writeLand(){if(writeClosed||!writeOwner.isConnected||landing)return;"));
    if (wakes)
        put(out, TEXT("if($wakes.size)queueMicrotask($checkWakes);"));
    put_format(out, "let remaining={};", (size_t)PLAN_ANALYSIS_TIMER_FIRE_LIMIT);
    put(out,
        TEXT("for(;;){const done=mutations.find(m=>m.completed.length);"
             "const m=done||mutations.find(m=>m.waiting.length&&!m.active.length);"
             "if(!m)return;"
             "if(--remaining<0){console.error('Mutation turn limit reached. "
             "Check for a cycle of sends between handlers.');"));
    if (development)
        put(out, TEXT("hostVerdict='CommitRefused';"));
    put(out,
        TEXT("return}let result;"
             "if(done){const entry=m.completed[0];m.completed=m.completed.slice(1);"
             "landing={row:m,failure:entry.failure};"));
    put(out, wakes ? TEXT("try{result=$wakeTurn(entry.wake,") : TEXT("try{result=turn("));
    put(out, TEXT("s=>entry.action(s,entry.args))}finally{landing=null}}else{result="));
    put(out, wakes ? TEXT("$wakeTurn(m.waiting[0].wake,") : TEXT("turn("));
    put(out, TEXT("()=>writePublish(writeState(),ids=>{const e=m.waiting[0];"
                  "m.waiting=m.waiting.slice(1);writeStart(e,ids)}))}"
                  "if(result==='CommitRefused'){"));
    // A refused reply ends this turn. Resume other due replies in a fresh task.
    put(out, development ? TEXT("if(done&&!hostDefer&&writeReady())") : TEXT("if(done&&writeReady())"));
    put(out, TEXT("setTimeout(writeLand,0);return}}}"));
}

static void mutation_delivery(struct builder *out, struct mutation_features f) {
    if (f.wakes) {
        put(out, TEXT("function $expireWrites(w){if(writeClosed)return;"
                      "turn(()=>writePublish(writeState(),()=>{const keep=e=>e.wake!==w;"
                      "for(const m of mutations){m.active=m.active.filter(keep);"));
        if (f.scheduled)
            put(out, TEXT("m.waiting=m.waiting.filter(keep);m.completed=m.completed.filter(keep);"));
        put(out, TEXT("}}));"));
        if (f.scheduled)
            put(out, TEXT("writeLand();"));
        put(out, TEXT("}function writeReply(e,answer){"
                      "if(!$wakeLive(e.wake))return;"
                      "$inWake(e.wake,()=>$writeReply(e,answer))}"
                      "function $writeReply(e,answer){"));
    } else
        put(out, TEXT("function writeReply(e,answer){"));
    if (f.development)
        put(out, TEXT("hostDone(e.controller);"));
    put(out, TEXT("const m=e.row;"
                  "if(writeClosed||!writeOwner.isConnected||!m.active.includes(e))return;"));
    // A timeout is an answer too. Only replacement by another turn supersedes a tool's send.
    if (f.tools)
        put(out, TEXT("e.answered=true;"));
    put(out, TEXT("const apply=a=>turn(()=>{const w=writeState();if(!a.failure"));
    if (f.instances)
        put(out, TEXT("&&writeObserved(m,e)"));
    if (f.parallel)
        put(out, TEXT("&&(m.mode!=='parallel'||e.number>=m.concluded)"));
    put(out, TEXT(")w[m.slot]=a.value;"
                  "writePublish(w,ids=>{m.active=m.active.filter(item=>item!==e);writeComplete(e,a,ids)})});"));
    put(out, f.account ? TEXT("if($account.receive(e,answer,apply)==='CommitRefused')")
                       : TEXT("if(apply(answer)==='CommitRefused')"));
    put(out, TEXT("{const result=failedTurn(f=>{m.active=m.active.filter(item=>item!==e);"
                  "writeComplete(e,{failure:f},new Set);m.pending=writeBusy(m)},"
                  "()=>writePublish(writeState(),ids=>{"));
    if (f.refresh)
        put(out, TEXT("writeRefresh(m,false,ids);"));
    put(out, TEXT("}));if(result==='CommitRefused')return result}"));
    if (f.scheduled)
        put(out, f.development ? TEXT("if(!hostDefer)writeLand()") : TEXT("writeLand()"));
    put_byte(out, '}');
    if (f.scheduled)
        mutation_scheduler(out, f.wakes, f.development);
    put(out, TEXT("addEventListener('pagehide',event=>{if(event.persisted)return;writeClosed=true;"
                  "for(const m of mutations){for(const e of m.active)e.controller?.abort();m.active=[];"));
    if (f.scheduled)
        put(out, TEXT("m.waiting=[];m.completed=[];"));
    put(out, TEXT("}});"));
}

bool web_mutation_prepare(struct web_projection *context, struct u32_set *writable, emit_action action,
                          struct builder *helpers, struct slice *error) {
    const struct plan *plan = context->plan;
    if (!plan->mutations.count)
        return true;
    TRY(mutation_sends(context, helpers, error));
    struct mutation_features f = mutation_features(plan);
    f.development = web_development(context);
    f.hooks = web_test_hooks(context);
    f.tools = web_tools_enabled(context);
    f.shares = context->page.share_send;
    TRY(mutation_rows(context, writable, action, f, helpers, error));
    if (plan->send_keys.count) {
        put(helpers, TEXT("function sendKeys(m){return m.active"));
        if (f.instances)
            put(helpers, TEXT(".filter(e=>writeObserved(m,e))"));
        put(helpers, TEXT(".map(e=>e.key)}"));
    }
    if (f.instances)
        mutation_instances(helpers, f, plan->send_keys.count != 0);
    mutation_turn(helpers, f);
    mutation_delivery(helpers, f);
    return true;
}
