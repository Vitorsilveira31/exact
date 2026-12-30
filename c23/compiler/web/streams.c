// web/src/live_replies.rs
#include "streams.h"
#include "development.h"
#include "resources.h"
#include "../selection/assets.h"

bool web_has_streams(const struct web_projection *context) {
    return context->manifest && json_get(&context->manifest->json, TEXT("event_streams"));
}

static uint32_t callback(const struct plan *plan, struct slice name) {
    EACH (action, plan->actions)
        if (slice_equal(plan_str(plan, action->name), name))
            return (uint32_t)(action - plan->actions.at);
    UNREACHABLE("stream callback was validated when selecting the stream");
}

bool web_stream_targets(struct web_projection *context, struct u32_set *targets,
                        struct slice *rows, struct slice *error) {
    *rows = TEXT("");
    if (!web_has_streams(context))
        return true;
    TRY(selected_streams_for_build(context->manifest, context->plan, web_development(context), rows, error));
    EACH (line, slice_lines(*rows)) {
        struct slice_list fields = slice_split_whitespace(*line);
        if (fields.count != 7) {
            *error = TEXT("Invalid stream declaration");
            return false;
        }
        for (unsigned i = 1; i <= 3; ++i)
            if (!slice_is(fields.at[i], "-"))
                u32_set_add(targets, callback(context->plan, fields.at[i]));
    }
    return true;
}

// Keep the reader owned by its resource until the last callback commits.
// A change of arguments or a refresh cancels even a reconnect timer.
static bool reader(bool sse, bool socket, bool sends, bool ndjson, bool reconnect,
                   struct builder *out, struct slice *error) {
    static const char events[] = {
#embed "../../../web/src/event_stream.js"
    };
    static const char sockets[] = {
#embed "../../../web/src/socket.js"
    };
    struct slice script = {events, sizeof events};
    if (socket)
        script = format("{}\n{}", ((struct slice){sockets, sizeof sockets}), script);
    TRY(web_alternative(&script, TEXT("family"), false, error));
    TRY(web_alternative(&script, TEXT("send"), sends, error));
    if (sends) {
        script = slice_replace(script, TEXT("socketTargets[head.source]"), TEXT("socketTargets[head.source.socket]"));
        script = slice_replace(script, TEXT("complete(entry.capability,"), TEXT("$socketComplete(entry,"));
        put(out, TEXT("function $socketComplete(e,r){writeReply(e,r.kind?"
                      "{failure:['error',r.message,'']}:{value:e.source.decode(true)})}"));
    }
    TRY(web_alternative(&script, TEXT("ndjson"), ndjson, error));
    TRY(web_alternative(&script, TEXT("current"), true, error));
    TRY(web_alternative(&script, TEXT("development"), false, error));
    TRY(web_alternative(&script, TEXT("reconnect"), reconnect, error));
    TRY(web_alternative(&script, TEXT("socket"), socket, error));
    TRY(web_alternative(&script, TEXT("sse"), sse, error));
    script = slice_replace(script, TEXT("!hidden&&"), TEXT("$owner.isConnected&&"));
    script = slice_replace(script, TEXT("book.delete(entry.capability);"), TEXT(""));
    script = slice_replace(script, TEXT("row.empty=false;"), TEXT("row.answered=row.key;"));
    // A reconnect that closes before its first message keeps the last answer for this key.
    script = slice_replace(script, TEXT("row.empty=row.pending;"), TEXT(""));
    // The page's transaction boundary also snapshots writes made by stream actions.
    script = slice_replace(script, TEXT("turn("), TEXT("$streamTurn(entry,"));
    put(out, TEXT("addEventListener('pagehide',event=>{if(!event.persisted)"
                  "for(const row of resources)if(row.stream&&row.active){"
                  "const entry=row.active;row.active=null;entry.abort()}});"
                  "function $streamTurn(entry,body){return turn(s=>{"
                  "$rememberRead(resources[entry.resource]);body();if(state===s)paint(s)})}"
                  "function $startStream(row,controller,request){"
                  "const entry=row.active={resource:row.stream.index,request,controller,status:'Pending',"
                  "abort(){this.controller?.abort()}};startEvents(entry,row.stream)}"));
    put(out, script);
    put_byte(out, '\n');
    return true;
}

bool web_stream_runtime(struct web_projection *context, struct slice rows,
                        bool (*action)(struct web_projection *, uint32_t, uint32_t,
                                       struct slice *, struct slice *),
                        struct builder *out, struct slice *error) {
    bool sse = false, socket = false, ndjson = false, reconnect = false;
    const struct plan *plan = context->plan;
    EACH (line, slice_lines(rows)) {
        struct slice *fields = slice_split_whitespace(*line).at;
        bool ws = slice_is(fields[6], "socket");
        bool lines = slice_is(fields[6], "1");
        sse |= !ws;
        socket |= ws;
        ndjson |= lines;
        reconnect |= slice_is(fields[5], "1");
        EACH (resource, plan->resources) {
            if (!slice_equal(plan_str(plan, resource->name), fields[0]))
                continue;
            uint32_t index = (uint32_t)(resource - plan->resources.at);
            put_format(out, "resources[{}].stream={{index:{},idle:{},", index, index, fields[4]);
            if (ws)
                put(out, TEXT("socket:true,"));
            else
                put(out, lines ? TEXT("ndjson:true,media:'application/x-ndjson',")
                               : TEXT("media:'text/event-stream',"));
            if (slice_is(fields[5], "1"))
                put(out, TEXT("reconnect:true,"));
            const char *names[] = {"event", "open", "end"};
            for (unsigned i = 0; i < 3; ++i) {
                if (slice_is(fields[i + 1], "-"))
                    continue;
                struct slice function;
                TRY(action(context, callback(plan, fields[i + 1]), 0, &function, error));
                put_format(out, "{}:()=>{}(state),", names[i], function);
            }
            put(out, TEXT("};"));
        }
    }
    struct builder targets = {};
    EACH (fetch, plan->fetches) {
        if (!slice_is(plan_str(plan, fetch->method), "socket"))
            continue;
        uint32_t index = 0;
        while (index < plan->resources.count && plan_resource(plan, index)->source.value != fetch->url.value)
            ++index;
        if (!socket || index == plan->resources.count) {
            *error = format("Missing WebSocket resource for `{}`", plan_str(plan, fetch->url));
            return false;
        }
        put_format(&targets, "{}:{},", (uint32_t)(fetch - plan->fetches.at), index);
    }
    if (targets.length)
        put_format(out, "const socketTargets={{{}}};", built(&targets));
    return reader(sse, socket, targets.length != 0, ndjson, reconnect, out, error);
}
