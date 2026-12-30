// web/src/snapshot.rs
#include "snapshot.h"
#include "publish.h"
#include "../core-fetch/core-fetch.h"
#include "../core-plan/core-plan.h"
#include "../location/location.h"

struct web_snapshot {
    struct slice_slice_map replies;
};

static bool navigation(const struct plan *plan, const struct nodes_row *node) {
    if (!plan->router.some || node->handlers.len != 1)
        return false;
    const struct handlers_row *handler = plan_handler(plan, node->handlers.start);
    if (handler->event == EVENT_KIND_PRESS && handler->args.len == 1) {
        struct u8_list arg = plan_code(plan, plan_arg(plan, handler->args.start)->expr);
        bool matches = false;
        for (uint32_t i = 0; i < node->bindings.len; ++i) {
            struct bindings_row field = plan_binding(plan, node->bindings.start + i);
            if (field.kind == BINDING_KIND_PROP && field.id == GENERATED_PROP_ID_HREF) {
                matches = slice_equal(text_of_bytes(arg), text_of_bytes(plan_code(plan, field.expr)));
                break;
            }
        }
        if (!matches)
            return false;
    } else if (handler->event != EVENT_KIND_NAVIGATE || handler->args.len)
        return false;

    struct plan_code code = plan_action(plan, handler->action)->body;
    struct bytecode_instruction_bytecode_decode_error_result_list body = bytecode_instructions(plan_code(plan, code));
    if (body.count != 5)
        return false;
    EACH (step, body)
        if (!step->ok)
            return false;
    return body.at[0].value.op == OPCODE_LOAD_SLOT && body.at[0].value.args.at[0] == plan->router.value
           && body.at[1].value.op == OPCODE_LOAD_PARAM && body.at[1].value.args.at[0] == 0
           && body.at[2].value.op == OPCODE_CALL && body.at[2].value.args.at[0] == STDLIB_PUSH
           && body.at[3].value.op == OPCODE_STORE_SLOT && body.at[3].value.args.at[0] == plan->router.value
           && body.at[4].value.op == OPCODE_RETURN;
}

static bool read_files(struct web_projection *page, const struct json *files, struct slice *error) {
    struct slice root;
    struct file_error why;
    if (!path_canonical(page->directory, &root, &why)) {
        *error = why.text;
        return false;
    }
    EACH (entry, files->object) {
        struct slice path;
        if (entry->value.kind != JSON_STRING ||
            !path_canonical(path_join(root, entry->value.string), &path, &why) ||
            !path_starts_with(path, root) || !path_is_file(path)) {
            *error = TEXT("Keep snapshot files inside the app");
            return false;
        }
        struct u8_list bytes;
        if (!file_read(path, &bytes, &why)) {
            *error = why.text;
            return false;
        }
        slice_slice_map_put(&page->snapshot->replies, entry->key, text_of_bytes(bytes));
        if (page->recording)
            slice_slice_map_put(&page->recording->inputs, entry->value.string, text_of_bytes(bytes));
    }
    return true;
}

bool web_snapshot_read(struct web_projection *page, struct slice_slice_pair_list *pages,
                       struct slice *error) {
    const struct json *web = json_get(&page->manifest->json, TEXT("web"));
    if (!web)
        return true;
    struct json urls = json_member(web, TEXT("url_states"));
    struct json files = json_member(web, TEXT("snapshots"));
    if (web->kind != JSON_OBJECT || web->object.count != 2 || files.kind != JSON_OBJECT
        || urls.kind != JSON_ARRAY || !urls.array.count) {
        *error = TEXT("Declare web.url_states and web.snapshots");
        return false;
    }
    const struct plan *plan = page->plan;
    EACH (node, plan->nodes) {
        if (node->handlers.len && !navigation(plan, node)) {
            *error = TEXT("Use links for navigation between snapshot documents");
            return false;
        }
    }
    page->snapshot = allocate(sizeof *page->snapshot);
    TRY(read_files(page, &files, error));
    struct json table = json_object();
    EACH (item, *pages)
        json_set(&table, item->first, json_text(item->second));
    EACH (entry, urls.array) {
        if (entry->kind != JSON_STRING) {
            *error = TEXT("Declare snapshot URLs as strings");
            return false;
        }
        struct slice url = entry->string;
        const struct route_tables *routes = page->launch.first.tables;
        if (!slice_equal(url, url_canonical(url)) || !slice_starts(url, TEXT("/")) ||
            !(routes ? checked_table_matches_pattern_index(&routes->table, url).some : slice_is(url, "/"))) {
            *error = format("Unreachable snapshot URL {}", url);
            return false;
        }
        if (json_get(&table, url))
            continue;
        struct slice filename = format("snapshots/{}.html", pages->count);
        PUSH(pages, {url, filename});
        json_set(&table, url, json_text(filename));
    }
    slice_slice_map_put(&page->assets.files, TEXT("routes.json"), json_print(table));
    return true;
}

bool web_snapshot_settle(struct web_projection *page, struct slice *error) {
    if (!page->snapshot)
        return true;
    page->answers = (struct u32_plan_value_map){};
    const struct plan *plan = page->plan;
    struct slice_set answered = {};
    struct size_list_size_list_pair order;
    TRY(code_derive_order(plan, false, &order, error));
    EACH (index, order.first) {
        if (*index < plan->derives.count)
            continue;
        uint32_t id = (uint32_t)(*index - plan->derives.count);
        const struct resources_row *row = plan_resource(plan, id);
        if (row->gate.len) {
            struct plan_value gate;
            TRY(web_evaluate(page, plan_arg(plan, row->gate.start)->expr, &gate, error));
            if (gate.kind == PLAN_VALUE_BOOL && !gate.bool_)
                continue;
        }
        struct slice source = plan_str(plan, row->source);
        const struct fetches_row *fetch = plan_fetch_named(plan, source);
        if (!fetch || row->each.len || plan_pagination(plan, id)) {
            *error = format("Use a single GET snapshot for {}", source);
            return false;
        }
        struct plan_value_list args = {};
        for (uint32_t i = 0; i < row->args.len; ++i) {
            struct plan_value value;
            TRY(web_evaluate(page, plan_arg(plan, row->args.start + i)->expr, &value, error));
            PUSH(&args, value);
        }
        struct http_request request;
        struct core_data_failure failure;
        if (!core_fetch_request(plan, fetch, args, (struct slice_option){}, &request, &failure)) {
            *error = format("Cannot construct the snapshot request for {}", source);
            return false;
        }
        const struct slice *reply = slice_slice_map_get(page->snapshot->replies, request.url);
        if (!reply || request.body.count || !slice_is(request.method, "GET")) {
            *error = format("Declare a GET snapshot for {}", request.url);
            return false;
        }
        if (!slice_set_add(&answered, request.url)) {
            *error = TEXT("A snapshot request repeats. Remove refresh or use request rendering");
            return false;
        }
        struct plan_value_option value =
            CORE_FETCH_FETCHES.reply(plan, fetch, row->ty, bytes_of_text(*reply), nullptr);
        if (!value.some) {
            *error = format("The snapshot for {} does not match its declared result", source);
            return false;
        }
        u32_plan_value_map_put(&page->answers, id, value.value);
    }
    return true;
}
