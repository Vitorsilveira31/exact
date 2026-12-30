// web/src/sources.rs and the view commit boundary.
#include "actions.h"
#include "action-body.h"
#include "development.h"
#include "dialogs.h"
#include "scroll.h"
#include "timers.h"
#include "webmcp.h"
#include "route-slide.h"
#include "route-scroll.h"
#include "routes.h"
#include "keyframes.h"

bool web_route_blur(const struct web_projection *context) {
    if (!context->route_history)
        return false;
    EACH (handler, context->plan->handlers)
        if (handler->event == EVENT_KIND_BLUR)
            return true;
    EACH (node, context->plan->nodes) {
        if (node->node_type != GENERATED_NODE_TYPE_TEXT_INPUT || !node->arm.some)
            continue;
        for (uint32_t i = 0; i < node->handlers.len; i++)
            if (plan_handler(context->plan, node->handlers.start + i)->event == EVENT_KIND_CHANGE)
                return true;
    }
    return false;
}

// The departing field still belongs to the old DOM. Deliver its change and
// blur into the pending state, then let the outer turn paint once.
static void blur_runtime(struct builder *out) {
    put(out, TEXT("const routeBlur={};function routeFocus(next){"
                  "const a=document.activeElement;"
                  "if(!a?._retireBlur||!document.body.contains(a))return;"
                  "const before=state;if(routeLeaf(before[routerSlot])[0]===routeLeaf(next[routerSlot])[0])return;"
                  "state=next;routeBlur.field=a;try{a.blur();"
                  "if(state!==next)Object.assign(next,state)"
                  "}finally{state=before;routeBlur.field=null}}"));
}

void web_turn(struct web_projection *context, const struct web_timers *timers, bool reads,
              bool persist, struct builder *out) {
    bool visits = context->plan->visit_inputs.count || context->page.kept.count;
    bool draws = context->page.draws;
    bool writes = context->plan->mutations.count != 0;
    const struct web_commands *commands = &context->page.commands;
    bool tools = web_tools_enabled(context);
    bool serialize = tools || web_leaves_copies(context);
    bool blur = web_route_blur(context);
    if (blur)
        blur_runtime(out);
    if (context->plan->route_results.count)
        web_route_results_runtime(context, out);
    // A focus event can arrive while departing copies are being placed.
    // Only the field that's leaving with its visit may join this publication.
    if (serialize) {
        put(out, TEXT("let $toolBusy=false;function turn(run){"));
        if (blur)
            put(out, TEXT("if($toolBusy&&routeBlur.field)return $toolTurn(run);"));
        put(out, TEXT("if($toolBusy){queueMicrotask(()=>turn(run));return}$toolBusy=true;try{"));
        if (tools)
            put(out, TEXT("const verdict=$toolTurn(run);turn.settled?.(verdict);return verdict"));
        else
            put(out, TEXT("return $toolTurn(run)"));
        put(out, TEXT("}finally{$toolBusy=false}}"));
    }
    if (context->page.scroll.pending) {
        put(out, serialize ? TEXT("let browserCommands;function $toolTurn(run){")
                       : TEXT("let browserCommands;function turn(run){"));
        if (commands->motion_result)
            put(out, TEXT("$scroll.startMotions();"));
        bool covered = web_scroll_visits(context);
        if (covered)
            put(out, TEXT("const visit=$scroll.beginVisit();"));
        put(out, TEXT("const previous=browserCommands,commands=[];browserCommands=commands;"
                      "let result;try{result=$commitTurn(run)}finally{browserCommands=previous}"
                      "if(result==='Accepted'){"));
        if (commands->still) {
            put(out, TEXT("if(commands.still)"));
            if (blur)
                put(out, TEXT("if(previous&&routeBlur.field)previous.still?" "?=commands.still;else "));
            put(out, TEXT("endStill(commands.still);"));
        }
        if (blur)
            put(out, TEXT("if(previous&&routeBlur.field)previous.push(...commands);else "));
        put(out, TEXT("for(const [apply,args,from]of commands)"));
        bool keep = web_route_scroll_active(context);
        if (keep)
            put(out, TEXT("{const kept=document.body._kept,"
                          "placed=kept?.nodes().map(n=>[n,n.scrollLeft,n.scrollTop])??[];"));
        put(out, covered ? TEXT("$scroll.apply(visit,apply,args,from)") : TEXT("apply(args,from)"));
        if (keep)
            put(out, TEXT(";for(const [node,left,top]of placed){const [x,y]=kept.get(node)??[];"
                          "kept.set(node,[x||node.scrollLeft!==left,y||node.scrollTop!==top])}}"));
        put(out, TEXT("}return result}function $commitTurn(run){"));
    } else
        put(out, serialize ? TEXT("function $toolTurn(run){") : TEXT("function turn(run){"));
    if (web_slide_enabled(context))
        put(out, TEXT("slideFlush();"));
    web_dialog_enter(context, out);
    if (web_test_hooks(context))
        put(out, TEXT("const heldSave=$held;"));
    if (commands->scheme_cookie.length)
        put(out, TEXT("const previousScheme=schemeNext;schemeNext=undefined;"));
    if (timers->elapsed)
        put(out, TEXT("$turnElapsed=undefined;"));
    if (draws)
        put(out, TEXT("const restoreDraw=$draw.capture();"));
    if (visits)
        put(out, TEXT("const visitSave=$visitValues;"));
    if (context->plan->route_results.count)
        put(out, TEXT("const receiverSave=routeReceivers;"));
    if (timers->dynamic_slots)
        put(out, TEXT("const frameSave=$frames,freeSave=$free;"));
    if (reads)
        put(out, TEXT("const readSave=$beginReads();"));
    if (writes)
        put(out, TEXT("const writeSave=beginWrites();"));
    if (persist)
        put(out, TEXT("$persistDepth++;"));
    put(out, draws ? TEXT("const saved=state;try{$draw.run(()=>run(saved));")
                    : TEXT("const saved=state;try{run(saved);"));
    if (context->page.kept.count)
        put(out, TEXT("saveVisits();"));
    if (persist)
        put(out, TEXT("if($persistDepth===1)$persistence.persistSave();"));
    if (reads)
        put(out, TEXT("$finishReads(readSave,true);"));
    if (writes)
        put(out, TEXT("finishWrites(writeSave,true);"));
    if (commands->loops && context->plan->router.some)
        put(out, TEXT("$sounds.leave();"));
    if (commands->scheme_cookie.length)
        put(out, TEXT("releaseScheme(previousScheme);"));
    if (context->actions->languages || commands->locale) {
        put(out, TEXT("if(turn.retryTexts"));
        if (blur)
            put(out, TEXT("&&!routeBlur.field"));
        put(out, TEXT(")queueMicrotask(()=>turn.retryTexts?.());"));
    }
    put(out, TEXT("return 'Accepted'}catch(error){"));
    if (commands->scheme_cookie.length)
        put(out, TEXT("schemeNext=previousScheme;"));
    if (draws || reads || writes)
        put(out, TEXT("const redraw=state!==saved;"));
    put(out, TEXT("state=saved;"));
    if (web_test_hooks(context))
        put(out, TEXT("$held=heldSave;"));
    if (reads)
        put(out, TEXT("$finishReads(readSave,false);"));
    if (writes)
        put(out, TEXT("finishWrites(writeSave,false);"));
    if (visits)
        put(out, TEXT("$visitValues=visitSave;"));
    if (context->plan->route_results.count)
        put(out, TEXT("routeReceivers=receiverSave;"));
    if (timers->dynamic_slots)
        put(out, TEXT("$frames=$draft=frameSave;$free=freeSave;"));
    if (draws || reads || writes) {
        put(out, TEXT("if(redraw){"));
        if (reads)
            put(out, TEXT("const reset=$beginReads();"));
        put(out, draws ? TEXT("try{paint(saved);restoreDraw()}catch{}") : TEXT("try{paint(saved)}catch{}"));
        if (reads)
            put(out, TEXT("$finishReads(reset,false);"));
        put(out, TEXT("state=saved}"));
    }
    if (context->page.deferred_views) {
        // A reply can replace state while the route loads. Only a newer navigation supersedes the visit.
        struct slice current = context->plan->router.some
            ? format("state[{}]===saved[{}]", context->plan->router.value, context->plan->router.value)
            : TEXT("state===saved");
        put_format(out, "if(error?.view===$views){{const v=++$visit,live=()=>v===$visit&&{};"
                        "error.ready.then(()=>{{if(live())turn(run)}},e=>{{if(live())turn.error=e}});"
                        "return 'Accepted'}}", current);
    }
    put(out, TEXT("turn.error=error;return 'CommitRefused'}"));
    if (persist)
        put(out, TEXT("finally{$persistDepth--}"));
    put_byte(out, '}');
}
