// web/src/route_results.rs and route-results.js
#include "routes.h"
#include "value-types.h"
#include "action-body.h"
#include "emit-expr.h"
#include "instances.h"

static const struct route_results_row *result_for(const struct plan *plan, uint32_t action) {
    uint32_t lo = 0, hi = plan->route_results.count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        const struct route_results_row *row = plan->route_results.at + mid;
        if (row->action == action)
            return row;
        if (row->action < action)
            lo = mid + 1;
        else
            hi = mid;
    }
    return nullptr;
}

// Only keyed rows have movable slots. A retained editor can acquire another frame
// while its picker remains open. Its slots then follow the visit, not the old frame.
static void editor_frame(const struct web_projection *page, uint32_t slot, struct builder *out) {
    struct u32_option owner = plan_slot(page->plan, slot)->owner;
    if (!owner.some)
        return;
    for (const struct web_scope *frame = page->scope; frame; frame = frame->caller) {
        if (!frame->instance_base || frame->mounted_arm != owner.value)
            continue;
        if (!web_keyed_scope(page->plan, frame))
            return;
        put_format(out, "owner:$f{},", frame->instance_base);
        if (u32_set_has(page->page.kept, slot)) {
            put(out, TEXT("slots:["));
            EACH (id, frame->instance_slots)
                put_format(out, "{},", *id);
            put(out, TEXT("],"));
        }
        return;
    }
}

bool web_route_result_note(struct web_projection *page, uint32_t action, struct slice *error) {
    const struct plan *plan = page->plan;
    const struct route_results_row *result = result_for(plan, action);
    if (!result)
        return true;
    struct web_actions *live = page->actions;
    struct builder *out = &live->bodies;
    put(out, TEXT("w.routeResult={items:["));
    for (const struct web_scope *scope = page->scope; scope; scope = scope->caller) {
        if (!scope->region.some || plan_region(plan, scope->region.value)->kind != REGION_KIND_EACH)
            continue;
        if (scope->item_js.length)
            put(out, scope->item_js);
        else
            TRY(web_emit_value(scope->item, out, error));
        put_byte(out, ',');
    }
    put(out, TEXT("],"));
    if (!result->receiver.some) {
        struct plan_code expr = plan_arg(plan, result->args.start)->expr;
        web_action_depends(page, expr, true);
        put(out, TEXT("value:"));
        TRY(web_emit_expr(page, expr, out, error));
    } else {
        const struct actions_row *receiver = plan_action(plan, result->receiver.value);
        uint32_t slot = plan_write(plan, receiver->writes.start)->slot;
        editor_frame(page, slot, out);
        uint32_t ty = plan_param(plan, receiver->params.start)->ty;
        u32_set_add(&live->checks, ty);
        put_format(out, "receive:(s,w,p,$slot)=>{{check{}(p[0]);", web_check_id(plan, ty));
        TRY(web_action_body(page, result->receiver.value, error));
        put_byte(out, '}');
    }
    put(out, TEXT("};"));
    return true;
}

void web_route_results_runtime(const struct web_projection *page, struct builder *out) {
    bool frames = page->actions->timers.dynamic_slots;
    bool kept = frames && page->page.kept.count;
    put(out, TEXT("let routeReceivers=[];"
                  "function routeResultMove(w){const move=w.routeResult;if(!move)return;"
                  "delete w.routeResult;"
                  "const [from,name]=routeLeaf(state[routerSlot]),to=routeLeaf(w[routerSlot])[0];"
                  "if(from===to)return;"
                  "if(!move.items.some(item=>item?.[0]===from&&item[1]===name))"
                  "throw Error('only the top visit can use `result=`');"
                  "delete move.items;return Object.assign(move,{from,to})}"
                  "function routeResults(w,move){"
                  "const nav=w[routerSlot];"));
    if (frames)
        put(out, TEXT("routeReceivers=routeReceivers.filter(r=>!r.owner||r.slots||$frames.has(r.owner));"));
    put(out, TEXT("if(move?.receive)routeReceivers=[...routeReceivers,move];"
                  "else if(move&&move.to===routeLeaf(nav)[0]){"
                  "const r=routeReceivers.find(r=>r.from===move.to&&r.to===move.from);"
                  "if(r){const s=w.slice();s.mode=w.mode;"));
    if (kept) {
        // The retained editor may be absent from this render. Give it a private
        // draft until the next mount, with all reads observing the pre-write values.
        put(out, TEXT("if(r.slots&&!$frames.has(r.owner)){"
                      "const keys=r.slots.map(id=>id+':'+r.from);"
                      "for(const k of keys)s[k]=$visitValues.get(k);"
                      "r.receive(s,w,[move.value],(o,i)=>o===r.owner?"
                      "($visitValues.ids?.get(keys[i])??keys[i]):$slot(o,i));"
                      "const values=new Map($visitValues);"
                      "for(const k of keys)if(Object.hasOwn(w,k)){values.set(k,w[k]);delete w[k]}"
                      "$visitValues=values}else "));
    }
    put(out, frames ? TEXT("r.receive(s,w,[move.value],$slot);") : TEXT("r.receive(s,w,[move.value]);"));
    put(out, TEXT("}}routeReceivers=routeReceivers.filter(({from,to})=>nav[1].some(([,stack])=>"
                  "stack.some((visit,i)=>visit[0]===to&&stack[i-1]?.[0]===from)))}"));
}
