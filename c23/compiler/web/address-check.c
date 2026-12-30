// web/src/address_check.rs (LLP 1172.007.000 D5)
#include "visit-writes.h"
#include "address-payloads.h"
#include "source-range.h"
#include "../base/file.h"

static bool url_arguments(struct address_graph *graph, struct slice *error) {
    const struct plan *plan = graph->plan;
    EACH (source, plan->sources) {
        if (slice_equal(plan_str(plan, source->name), SHARE_SEND)) {
            struct u32_set url = {};
            u32_set_add(&url, 2);
            u32_u32_set_map_put(&graph->url_args, source->name.value, url);
        }
    }
    EACH (fetch, plan->fetches) {
        struct str_id source = plan_source(plan, fetch->source)->name;
        struct slice_slice_pair_list params = plan_fetch_parts(plan, fetch->params);
        struct slice remaining = plan_str(plan, fetch->url), after, key;
        struct u32_set positions = {};
        while (slice_split_once(remaining, TEXT("{"), nullptr, &after)) {
            if (!slice_split_once(after, TEXT("}"), &key, &remaining))
                goto invalid;
            if (slice_starts(key, TEXT("secret:")))
                continue;
            uint32_t i = 0;
            while (i < params.count && !slice_equal(params.at[i].first, key))
                i++;
            if (i == params.count)
                goto invalid;
            u32_set_add(&positions, i);
        }
        if (positions.count)
            u32_u32_set_map_put(&graph->url_args, source.value, positions);
        continue;
    invalid:
        *error = format("The URL template of source `{}` needs balanced braces and declared parameter names",
                        plan_str(plan, source));
        return false;
    }
    return true;
}

static int sink_order(const void *left, const void *right) {
    const struct address_sink *a = left, *b = right;
    if (a->kind != b->kind)
        return a->kind - b->kind;
    if (a->owner != b->owner)
        return u32_order(&a->owner, &b->owner);
    if (a->pc != b->pc)
        return a->pc < b->pc ? -1 : 1;
    if (a->target != b->target)
        return u32_order(&a->target, &b->target);
    return u32_order(&a->name.value, &b->name.value);
}

struct address_positions {
    const struct source_map *map;
    struct slice directory;
};

static struct json location(struct address_positions positions, struct syntax_span start, struct syntax_span end) {
    return web_source_range(positions.map, positions.directory, start, end);
}

static struct json node_range(struct address_positions pos, uint32_t site) {
    if (!pos.map || !pos.map->sites || site >= pos.map->sites->nodes.count)
        return json_null();
    const struct node_site *node = &pos.map->sites->nodes.at[site];
    return location(pos, node->span, node->end);
}

static struct json sink_range(struct address_positions pos, const struct plan *plan, const struct address_sink *sink) {
    if (!pos.map || !pos.map->sites || !pos.map->sources)
        return json_null();
    const struct sites *sites = pos.map->sites;
    uint32_t id = sink->owner;
    switch (sink->kind) {
    case ADDRESS_ROUTE:
        EACH (write, sites->writes)
            if (write->first == (((uint64_t)id << 32) | sink->pc)) {
                struct syntax_span *end = syntax_span_syntax_span_map_get(sites->extents, write->second);
                return location(pos, write->second, end ? *end : write->second);
            }
        break;
    case ADDRESS_COMMAND: {
        struct slice_syntax_span_pair_option command = source_map_command(pos.map, id, sink->pc);
        return command.some ? location(pos, command.value.second, command.value.second) : json_null();
    }
    case ADDRESS_RESOURCE:
        if (id < sites->resources.count) {
            struct syntax_span span = sites->resources.at[id].span;
            return location(pos, span, span);
        }
        return json_null();
    case ADDRESS_MUTATION: {
        uint32_t slot = plan_mutation(plan, sink->target)->slot;
        if (slot < sites->slots.count) {
            struct syntax_span span = sites->slots.at[slot].span;
            return location(pos, span, span);
        }
        break;
    }
    case ADDRESS_PROPERTY:
        return node_range(pos, id);
    }
    if (id >= sites->actions.count)
        return json_null();
    struct syntax_span span = sites->actions.at[id].span;
    return location(pos, span, span);
}

static struct slice describe(const struct plan *plan, const struct address_sink *sink) {
    switch (sink->kind) {
    case ADDRESS_ROUTE:
        return format("the router's address in action `{}`", plan_str(plan, plan_action(plan, sink->owner)->name));
    case ADDRESS_COMMAND:
        return format("the URL passed to `{}`", plan_str(plan, sink->name));
    case ADDRESS_RESOURCE: {
        const struct resources_row *row = plan_resource(plan, sink->owner);
        return format("the request URL of resource `{}` from `{}`", plan_str(plan, row->name),
                      plan_str(plan, row->source));
    }
    case ADDRESS_MUTATION: {
        struct slice action = plan_str(plan, plan_action(plan, sink->owner)->name);
        struct slice source = plan_str(plan, sink->name);
        if (slice_equal(source, SHARE_SEND))
            return format("the URL passed to `share` in action `{}`", action);
        struct slice name = plan_str(plan, plan_mutation(plan, sink->target)->name);
        return format("the request URL of mutation `{}` from `{}` in action `{}`", name, source, action);
    }
    case ADDRESS_PROPERTY:
        return format("the node's URL property `{}`", generated_prop_id_name(sink->target));
    }
}

static struct slice where(struct json range) {
    return format("{}:{}:{}", json_member(&range, TEXT("file")).string, json_member(&range, TEXT("line")).whole,
                  json_member(&range, TEXT("column")).whole);
}

static struct slice field_name(const struct plan *plan, uint32_t site, struct json range) {
    if (range.kind == JSON_OBJECT)
        return format("at {}", where(range));
    struct slice_option label = sites_literal_text(plan, &plan->nodes.at[site], GENERATED_PROP_ID_ACCESSIBILITY_LABEL);
    return label.some ? format("{:?} at site {}", label.value, site) : format("at site {}", site);
}

static void finding(const struct plan *plan, struct address_positions pos, uint32_t site, const struct address_sink *sink,
                    struct web_build *build, struct builder *messages) {
    struct json range = sink_range(pos, plan, sink), source = node_range(pos, site);
    struct slice message = format("The credential field {} reaches {}. A value typed into a password, "
                                  "payment or one-time-code field must stay out of addresses because addresses "
                                  "are kept in history and sent in requests.",
                                  field_name(plan, site, source), describe(plan, sink));
    struct slice fix = TEXT("Send the credential in a request body or keep it out of the address. "
                            "Give the credential field its own action and a slot of its own.");
    if (messages->length)
        put_byte(messages, '\n');
    put_format(messages, "[web.credential-in-address] {}", message);
    if (range.kind == JSON_OBJECT)
        put_format(messages, " ({})", where(range));
    put_format(messages, "\n{}", fix);
    struct json_list related = {};
    if (source.kind == JSON_OBJECT)
        PUSH(&related, OBJECT({TEXT("range"), source},
                              {TEXT("note"), json_text(TEXT("The credential field is declared here."))}));
    struct json command = OBJECT({TEXT("kind"), json_text(TEXT("command"))},
                                 {TEXT("argv"), json_texts(TEXTS(TEXT("exact"), TEXT("--static-web"),
                                                               TEXT("build"), TEXT("APP"),
                                                               TEXT("--out"), TEXT("DIRECTORY")))});
    struct json hint = OBJECT({TEXT("title"), json_text(fix)}, {TEXT("applicability"), json_text(TEXT("none"))},
                              {TEXT("action"), command});
    struct json host = OBJECT(
        {TEXT("host"), json_text(TEXT("web"))},
        {TEXT("fact"), json_text(TEXT("This emitter supports static elements, declared URL/resource snapshots, "
                                    "document links, scalar action parameters, text input and declared "
                                    "asynchronous list resources."))});
    struct json diagnostic = OBJECT(
        {TEXT("id"), json_text(TEXT("web.credential-in-address"))}, {TEXT("class"), json_text(TEXT("finding"))},
        {TEXT("severity"), json_text(TEXT("error"))}, {TEXT("message"), json_text(message)},
        {TEXT("range"), range}, {TEXT("lost"), json_text(TEXT("No site is published."))},
        {TEXT("expected"), json_null()}, {TEXT("actual"), json_null()}, {TEXT("related"), json_array(related)},
        {TEXT("host_fact"), host}, {TEXT("fixes"), JSON_LIST(hint)},
        {TEXT("doc"), json_text(TEXT("web/REFERENCE.md#refusals"))}, {TEXT("consequences"), json_array((struct json_list){})});
    PUSH(&build->findings, diagnostic);
}

bool web_address_check(const struct plan *plan, const struct source_map *map, struct slice directory,
                       struct web_build *build, struct slice *error) {
    struct web_credentials seeds = web_credential_seeds(plan);
    if (!seeds.count)
        return true;
    struct address_graph graph = {.plan = plan};
    TRY(url_arguments(&graph, error));
    TRY(address_walk(&graph, error));
    TRY(web_address_attach(&graph, plan, error));
    SORT(&graph.sinks, sink_order);
    struct builder messages = {};
    struct u32_list work = {};
    uint32_t *marked = allocate(sizeof(*marked) * graph.edges.count);
    struct address_positions positions = {map, directory};
    uint32_t first = build->findings.count;
    // Seeds are grouped by field. Reuse the worklist and marks for every walk.
    for (uint32_t i = 0; i < seeds.count;) {
        uint32_t site = seeds.at[i].site, generation = i + 1;
        do {
            struct web_credential seed = seeds.at[i++];
            PUSH(&work, address_param(&graph, seed.action, seed.param));
        } while (i < seeds.count && seeds.at[i].site == site);
        while (work.count) {
            uint32_t id = work.at[--work.count];
            if (id >= graph.edges.count) {
                *error = TEXT("Invalid address expression input");
                return false;
            }
            if (marked[id] == generation)
                continue;
            marked[id] = generation;
            EXTEND(&work, graph.edges.at[id]);
        }
        struct u64_set mutations = {};
        const struct address_sink *last = nullptr;
        EACH (sink, graph.sinks) {
            if (marked[sink->vertex] != generation || (last && !sink_order(last, sink)))
                continue;
            if (sink->kind == ADDRESS_MUTATION
                && !u64_set_add(&mutations, ((uint64_t)sink->target << 32) | sink->name.value))
                continue;
            finding(plan, positions, site, sink, build, &messages);
            last = sink;
        }
    }
    if (!messages.length)
        return true;
    struct json hint = json_member(&build->findings.at[first], TEXT("fixes")).array.at[0];
    struct json command = json_member(&hint, TEXT("action"));
    struct json next = OBJECT({TEXT("argv"), json_member(&command, TEXT("argv"))},
                              {TEXT("why"), json_member(&hint, TEXT("title"))},
                              {TEXT("applicability"), json_member(&hint, TEXT("applicability"))});
    build->address_refusal = OBJECT(
        {TEXT("envelope"), json_u64(1)}, {TEXT("verb"), json_text(TEXT("build"))},
        {TEXT("verdict"), json_text(TEXT("findings"))}, {TEXT("exit_code"), json_u64(1)},
        {TEXT("result"), json_null()}, {TEXT("findings"), json_array(build->findings)},
        {TEXT("next"), JSON_LIST(next)}, {TEXT("artifacts"), json_array((struct json_list){})});
    *error = built(&messages);
    return false;
}
