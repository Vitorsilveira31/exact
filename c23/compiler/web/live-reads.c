// Polling and conditional requests for live sources. LLP 1016.004.
#include "live-reads.h"
#include "development.h"
#include "resources.h"

bool web_live_reads(const struct plan *plan) {
    if (!plan->lives.count)
        return false;
    EACH (row, plan->resources) {
        const struct fetches_row *fetch = plan_fetch_named(plan, plan_str(plan, row->source));
        if (fetch && plan_is_live(plan, fetch->source))
            return true;
    }
    return false;
}

bool web_live_runtime(const struct web_projection *page, struct builder *out, struct slice *error) {
    static const char source[] = {
#embed "../../../web/src/live_reads.js"
    };
    const struct plan *plan = page->plan;
    struct slice runtime = {source, sizeof source};
    TRY(web_alternative(&runtime, TEXT("writes"), plan->mutations.count != 0, error));
    TRY(web_alternative(&runtime, TEXT("limit"), plan_has_timeouts(plan), error));
    runtime = slice_replace(runtime, TEXT("/*deadline*/"),
                            web_development(page) ? TEXT("(globalThis.exactDeadline??setTimeout)") : TEXT("setTimeout"));
    runtime = slice_replace(runtime, TEXT("hidden||document.hidden||!r.isConnected"),
                            TEXT("document.hidden||!$owner.isConnected"));
    runtime = slice_replace(runtime, TEXT("/*request*/"), TEXT("row.request(JSON.parse(row.requestKey??row.key))"));
    runtime = slice_replace(runtime, TEXT("e=>e.source>=0"), TEXT("e=>e.source.http"));
    runtime = slice_replace(runtime, TEXT("m.stalled===null&&m.waiting.some"), TEXT("m.waiting?.some"));
    // Use the resource object as the key so moving a family member preserves its feed.
    runtime = slice_replace(runtime, TEXT("resources.forEach((row,index)=>{"),
                            TEXT("const rows=new Set(resources.flatMap(f=>f.members?[...f.members.values()]:[f]));"
                                 "for(const [r,f]of feeds)if(!rows.has(r)){clearTimeout(f.timer);feeds.delete(r)}"
                                 "rows.forEach(row=>{const index=row;"));
    runtime = slice_replace(runtime, TEXT("![/*live*/].includes(row.family??index)"), TEXT("!row.live"));
    runtime = slice_replace(runtime, TEXT("resources[entry.resource]"), TEXT("entry.resource"));
    runtime = slice_replace(runtime, TEXT("resources[f.index]"), TEXT("f.index"));
    runtime = slice_replace(runtime, TEXT("resources[o.index]"), TEXT("o.index"));
    runtime = slice_replace(runtime, TEXT("resources[other.index]"), TEXT("other.index"));
    runtime = slice_replace(runtime, TEXT("decodeReply(entry,reply)"),
                            TEXT("$httpReply(reply,row.decode,row.source,entry.request.url)"));
    runtime = slice_replace(runtime, TEXT("f.open=row.active={...entry,capability:null,forced:true}"),
                            TEXT("$ask(row,JSON.parse(row.requestKey??row.key),true)"));
    runtime = slice_replace(runtime, TEXT("release()"), TEXT("$releaseFeeds()"));
    put(out, runtime);
    // A quiet ask belongs to the feed, not the row's pending state. Only a changed
    // answer goes through the row's ordinary commit and refusal handling.
    put(out, TEXT("const $polling=new Set;"
                  "function $releaseFeeds(){"
                  "const wanted=new Set(feedAsks());"
                  "for(const e of $polling)if(!wanted.has(e)){$polling.delete(e);e.controller.abort()}"
                  "for(const e of wanted)if(!$polling.has(e)){"
                  "$polling.add(e);const r=e.resource,c=e.controller=new AbortController();"
                  "c.resource=r;c.feed=true;"
                  "webFetch(e.request,r.decode,r.source,c,true).then(reply=>{"
                  "if($polling.delete(e)&&$owner.isConnected)$feedResult(e,reply,true)})}}"
                  "function $feedResult(entry,reply,quiet){"
                  "const row=entry.resource;"
                  "if(!quiet&&row.active!==entry||!$owner.isConnected)return;"
                  "const answer=feedAnswer(entry,reply);if(!answer)return;"
                  "const controller=quiet?entry.controller:entry;"
                  "if(quiet)row.active=controller;"
                  "return $answer(row,controller,answer)}"));
    return true;
}
