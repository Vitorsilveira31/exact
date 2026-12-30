// web/src/events.rs and mutation.rs
#include "observers.h"

bool web_observer_listener(enum event_kind event, uint32_t node, struct builder *out) {
    if (event == EVENT_KIND_RESIZE)
        put_format(out, "$observe.resize(n{},e=>{{", node);
    else if (event == EVENT_KIND_INTERSECT)
        put_format(out, "$observe.intersect(n{},e=>{{", node);
    else
        return false;
    return true;
}

bool web_observer_arguments(enum event_kind event, uint32_t count, struct builder *out) {
    if (event == EVENT_KIND_RESIZE && count <= 2) {
        if (count)
            put(out, TEXT("e.width"));
        if (count == 2)
            put(out, TEXT(",e.height"));
        return true;
    }
    if (event == EVENT_KIND_INTERSECT && count <= 1) {
        if (count)
            put(out, TEXT("[e.isIntersecting,e.intersectionRatio]"));
        return true;
    }
    return false;
}

static void observers(bool resize, bool intersect, bool swaps, struct builder *out) {
    put(out, TEXT("const $observe=(r=>{"));
    if (resize) {
        static const char sizes[] = {
#embed "../../../web/src/resize.js"
        };
        put(out, (struct slice){sizes, sizeof sizes});
        // A keyed row is built before commit. A refused row must never start observing.
        put(out, TEXT("function resize(n,run){"));
        if (swaps)
            put(out, TEXT("n._resizeRun=run;"));
        put(out,
            TEXT(
                "if(r.contains(n))observeElement(n,run);"
                "else queueMicrotask(()=>{if(r.contains(n)&&!resizeTargets.has(n))observeElement(n,run)})}"));
    }
    if (intersect) {
        static const char visibility[] = {
#embed "../../../web/src/intersect.js"
        };
        EACH (line, slice_lines(((struct slice){visibility, sizeof visibility}))) {
            struct slice code = slice_trim(*line);
            if (!slice_starts(code, TEXT("//")))
                put(out, code);
        }
    }
    put(out, TEXT("return{"));
    if (resize)
        put(out, TEXT("resize,"));
    if (intersect)
        put(out, swaps ? TEXT("intersect(n,run){n._intersectRun=run;observeIntersection(n,run)},")
                       : TEXT("intersect:observeIntersection,"));
    if (swaps) {
        put(out, TEXT("resume(n){"));
        if (resize)
            put(out, TEXT("if(n._resizeRun)observeElement(n,n._resizeRun);"));
        if (intersect)
            put(out, TEXT("if(n._intersectRun)observeIntersection(n,n._intersectRun);"));
        put(out, TEXT("},"));
    }
    put(out, TEXT("retire(n){"));
    if (resize)
        put(out, TEXT("retireResize(n);"));
    if (intersect)
        put(out, TEXT("retireIntersection(n);"));
    // The embed and fragment publishers scope document.body to the mount.
    put(out, TEXT("}}})(document.body);"));
}

bool web_observer_runtime(const struct plan *plan, bool dom, bool swaps, bool fields, struct builder *out) {
    bool resize = false, intersect = false;
    EACH (handler, plan->handlers) {
        resize |= handler->event == EVENT_KIND_RESIZE;
        intersect |= handler->event == EVENT_KIND_INTERSECT;
    }
    if (resize || intersect)
        observers(resize, intersect, swaps, out);
    else if (!dom && !fields)
        return false;
    put(out, TEXT("function $retireNode(n){"));
    if (fields)
        put(out, TEXT("if(n._control){n._retired=true;n.composing=n._hold=n._owed=false;"
                      "n._offer=n._prior=n._composition=null}"));
    if (resize || intersect)
        put(out, TEXT("$observe.retire(n);"));
    if (dom)
        put(out, TEXT("$domEvents.retire(n);"));
    put(out, TEXT("}function $retireTree(n){$retireNode(n);for(const c of n.children)$retireTree(c)}"));
    if (swaps) {
        put(out, TEXT("function $resumeTree(n){"));
        if (fields)
            put(out, TEXT("if(n._control)n._retired=false;"));
        if (resize || intersect)
            put(out, TEXT("$observe.resume(n);"));
        if (dom)
            put(out, TEXT("$domEvents.resume(n);"));
        put(out, TEXT("for(const c of n.children)$resumeTree(c)}"));
    }
    return true;
}

void web_branch_swap(bool retire, bool source_branches, bool offsets, struct builder *out) {
    put(out, TEXT("function swap(r,z){"));
    if (source_branches)
        put(out, TEXT("r._restore?.();"));
    put(out, TEXT("const range=document.createRange();"
                  "range.setStartAfter(r);range.setEndBefore(z);"
                  "const previous=range.extractContents();"));
    if (retire)
        put(out, TEXT("$retireTree(previous);"));
    // Detaching a box clears its scroll position. On remount a manual box
    // needs its bound offsets again, even if their values did not change.
    if (offsets)
        put(out, TEXT("for(const n of previous.querySelectorAll('[data-route-manual]'))n._offsets={};"));
    put(out, TEXT("z.before(r.content);r.content.append(previous)"));
    if (retire)
        put(out, TEXT(";if(r.isConnected)for(let "
                      "n=r.nextSibling;n!==z;n=n.nextSibling)if(n.nodeType===1)$resumeTree(n)"));
    if (source_branches)
        put(out, TEXT(";r._capture?.()"));
    put_byte(out, '}');
}
