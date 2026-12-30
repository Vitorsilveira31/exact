// contract/cli/src/manifest.rs, native_streams and ResolvedStream (LLP 1016.000).
#include "assets.h"
#include "../base/outside.h"
#include "../driver/manifest-stream.h"
#include "../seam/seam.h"

static bool callback(const struct plan *plan, struct slice name, struct slice *error) {
    const struct actions_row *action = nullptr;
    EACH (row, plan->actions) {
        if (!slice_equal(plan_str(plan, row->name), name))
            continue;
        if (action || row->params.len)
            goto invalid;
        action = row;
    }
    if (!action) {
        *error = format("Missing stream action {}", name);
        return false;
    }
    EACH (op, bytecode_instructions(plan_code_at(plan, action->body)))
        if (op->ok && op->value.op == OPCODE_REFRESH)
            goto invalid;
    return true;

invalid:
    *error = format("Stream action {} must be unique, take no arguments and never refresh resources", name);
    return false;
}

static bool check_socket(const struct manifest *manifest, struct slice name, struct slice address,
                         bool development, struct slice *error) {
    struct web_url url;
    TRY(web_url_parse(address, &url, error));
    bool loopback = web_url_is_loopback(&url) || slice_is(url.host, "localhost");
    if (slice_is(url.scheme, "ws") && !(development && loopback)) {
        *error = format("{} needs wss:// outside a loopback development build", name);
        return false;
    }
    struct slice_list lines = {};
    const struct json *grants = json_get(&manifest->json, TEXT("grants"));
    if (grants && grants->kind == JSON_ARRAY) {
        EACH (grant, grants->array) {
            if (grant->kind != JSON_STRING)
                continue;
            struct slice_list words = slice_split_whitespace(grant->string);
            if (words.count && slice_is(words.at[0], "net.websocket"))
                PUSH(&lines, grant->string);
        }
    }
    if (!grants_admitting(slice_join(lines, TEXT("\n")), (struct slice_option){}, url.text).some) {
        *error = format("Add `net.websocket {}` to grants in app.json for `{}`", web_url_origin(&url), name);
        return false;
    }
    return true;
}

static bool row(const struct manifest *manifest, const struct plan *plan, struct slice name,
                const struct json *options, bool development, struct builder *rows, struct slice *error) {
    struct event_stream stream;
    struct slice why;
    if (!manifest_event_stream(options, &stream, &why)) {
        *error = format("event_streams.{}: {}", name, why);
        return false;
    }
    const struct resources_row *resource = nullptr;
    EACH (candidate, plan->resources) {
        if (!slice_equal(plan_str(plan, candidate->name), name))
            continue;
        if (resource) {
            resource = nullptr;
            break;
        }
        resource = candidate;
    }
    if (!resource) {
        *error = format("event_streams.{} must select one declared resource", name);
        return false;
    }
    if (plan_pagination(plan, (uint32_t)(resource - plan->resources.at))) {
        *error = format("{} is paginated and needs one reply per page", name);
        return false;
    }
    if (resource->each.len) {
        *error = format("Remove `for` from {}. Each row would hold a connection, and a browser allows six "
                        "to a host over HTTP/1.1. Read one stream that carries every row", name);
        return false;
    }
    if (resource->keep) {
        *error = format("Remove `keep` from {}. An event from an earlier visit would be shown as if it were live",
                        name);
        return false;
    }
    const struct fetches_row *fetch = plan_fetch_named(plan, plan_str(plan, resource->source));
    if (!fetch) {
        *error = format("{} needs a declared source with a URL", name);
        return false;
    }
    if (!slice_is(plan_str(plan, fetch->method), "GET") || plan_str(plan, fetch->body).length) {
        *error = format("{} needs a GET without a body", name);
        return false;
    }
    struct slice origin = plan_str(plan, fetch->origin);
    bool socket = slice_starts(origin, TEXT("wss://")) || slice_starts(origin, TEXT("ws://"));
    bool ndjson = false;
    EACH (header, plan_fetch_parts(plan, fetch->headers)) {
        if (!slice_equal_ignore_case(header->first, TEXT("accept")))
            continue;
        ndjson = slice_equal_ignore_case(slice_trim(header->second), TEXT("application/x-ndjson"));
        if (!ndjson || socket) {
            *error = format("Remove the Accept header from the source of {} to read server-sent events, "
                            "or set it to `application/x-ndjson` over HTTP to read a JSON value from each line",
                            name);
            return false;
        }
        break;
    }
    uint64_t idle = stream.idle_ms.some ? stream.idle_ms.value : 60000;
    if (idle < 100 || idle > 3600000) {
        *error = format("{} idle_ms must be between 100 and 3600000", name);
        return false;
    }
    TRY(callback(plan, stream.on_event, error));
    if (stream.on_open.some)
        TRY(callback(plan, stream.on_open.value, error));
    if (stream.on_end.some)
        TRY(callback(plan, stream.on_end.value, error));
    if (socket)
        TRY(check_socket(manifest, name, plan_str(plan, fetch->url), development, error));
    if (rows->length)
        put_byte(rows, '\n');
    put_format(rows, "{} {} {} {} {} {} {}", name, stream.on_event,
               stream.on_open.some ? stream.on_open.value : TEXT("-"),
               stream.on_end.some ? stream.on_end.value : TEXT("-"), idle, (unsigned)stream.reconnect,
               socket ? "socket" : ndjson ? "1" : "0");
    return true;
}

bool selected_streams_for_build(const struct manifest *manifest, const struct plan *plan,
                                bool development, struct slice *out, struct slice *error) {
    const struct json *streams = json_get(&manifest->json, TEXT("event_streams"));
    if (!streams || streams->kind != JSON_OBJECT) {
        *out = TEXT("");
        return true;
    }
    if (manifest_rust_drawing_keys(manifest).count || json_get(&manifest->json, TEXT("auth"))) {
        *error = TEXT("event_streams needs a standalone app with no canvas, world, collection, sign-in or "
                      "host pack. Remove those from this target, or read a separate source that answers once.");
        return false;
    }
    struct builder rows = {};
    EACH (entry, streams->object)
        TRY(row(manifest, plan, entry->key, &entry->value, development, &rows, error));
    *out = built(&rows);
    return true;
}

bool selected_streams(const struct manifest *manifest, const struct plan *plan,
                      struct slice *out, struct slice *error) {
    return selected_streams_for_build(manifest, plan, false, out, error);
}
