// engine/origin/src/served.rs and engine/core-fetch/src/select/paged.rs
#include "contract-test-collection-served.h"
#include "../core-fetch/core-fetch.h"

static struct plan_value failed(struct slice code, struct slice message, struct slice reason) {
    return plan_value_some(plan_value_record(LIST_OF(struct plan_value_list, plan_value_str(code),
        plan_value_str(message), plan_value_str(reason))));
}

struct plan_value contract_test_page_failure(struct test_served *source, struct slice reason, struct slice message) {
    return failed(TEXT("shape"), format("{}: {}", source->name, message), reason);
}

const struct json *contract_test_pointer(const struct json *root, struct slice path) {
    if (!path.length)
        return root;
    struct slice_list_option parts = collection_parse_field_pointer(path);
    if (!parts.some)
        return nullptr;
    EACH (token, parts.value) {
        if (!root)
            break;
        if (root->kind == JSON_ARRAY) {
            uint32_t index;
            if (!slice_u32(*token, &index) || index >= root->array.count)
                return nullptr;
            root = &root->array.at[index];
        } else {
            root = json_get(root, *token);
        }
    }
    return root;
}

static struct slice value_type(const struct json *value) {
    if (!value)
        return TEXT("missing");
    switch (value->kind) {
    case JSON_STRING: return TEXT("string");
    case JSON_ARRAY: return TEXT("array");
    case JSON_OBJECT: return TEXT("object");
    case JSON_BOOL: return TEXT("boolean");
    case JSON_NULL: return TEXT("null");
    default: return TEXT("number");
    }
}

static struct slice field_path(const struct collection_declaration *d, uint32_t slot) {
    struct slice_list paths = d->served.value.field_pointers;
    return slot < paths.count ? paths.at[slot] : (struct slice){};
}

static struct slice location(struct test_collection *store, uint32_t row, uint32_t slot) {
    const struct plan *plan = store->served->plan;
    uint32_t start = plan_type(plan, store->declaration->shape)->fields.start;
    struct slice field = plan_str(plan, plan_field(plan, start + slot)->name);
    struct slice path = field_path(store->declaration, slot);
    return format("row {} field `{}` at `{}`", row + 1, field, path.length ? path : format("/{}", field));
}

static bool decode_scalar(const struct plan *plan, uint32_t ty, const struct json *v, struct plan_value *out,
                          struct slice *expected) {
    struct type_kind_bool_pair_option type = collection_row_field(plan, ty, true);
    if (!type.some)
        return false;
    if (type.value.second && (!v || v->kind == JSON_NULL)) {
        *out = (struct plan_value){.kind = PLAN_VALUE_OPTION};
        return true;
    }
    switch (type.value.first) {
    case TYPE_KIND_STRING:
        *expected = TEXT("string");
        if (!v || v->kind != JSON_STRING)
            return false;
        *out = plan_value_str(v->string);
        break;
    case TYPE_KIND_BOOL:
        *expected = TEXT("boolean");
        if (!v || v->kind != JSON_BOOL)
            return false;
        *out = (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = v->boolean};
        break;
    case TYPE_KIND_NUMBER:
        *expected = TEXT("number");
        if (!v || (v->kind != JSON_DOUBLE && v->kind != JSON_UNSIGNED && v->kind != JSON_SIGNED))
            return false;
        *out = (struct plan_value){.kind = PLAN_VALUE_NUMBER,
            .number = v->kind == JSON_UNSIGNED ? (double)v->whole
                      : v->kind == JSON_SIGNED ? (double)v->negative : v->number};
        break;
    default:
        return false;
    }
    if (type.value.second)
        *out = plan_value_some(*out);
    return true;
}

static struct plan_value fields(struct test_collection *store, const struct json *items, struct plan_value_list *out) {
    struct test_served *s = store->served;
    const struct collection_declaration *d = store->declaration;
    struct fields_range shape = plan_type(s->plan, d->shape)->fields;
    for (uint32_t i = 0; i < items->array.count; i++) {
        const struct json *item = &items->array.at[i];
        struct plan_value_list row = {};
        if (item->kind != JSON_OBJECT)
            return contract_test_page_failure(s, TEXT(""), TEXT("the reply is outside the declared shape"));
        for (uint32_t j = 0; j < shape.len; j++) {
            const struct fields_row *field = plan_field(s->plan, shape.start + j);
            struct slice path = field_path(d, j);
            const struct json *v = path.length ? contract_test_pointer(item, path)
                                               : json_get(item, plan_str(s->plan, field->name));
            struct plan_value value;
            struct slice expected = {};
            if (!decode_scalar(s->plan, field->ty, v, &value, &expected)) {
                struct slice at = location(store, i, j);
                struct slice message = !v && !path.length ? format("{} is missing or not of its declared type", at)
                    : format("{} expected {}, got {}", at, expected, value_type(v));
                return contract_test_page_failure(s, path.length && !s->paging ? TEXT("FieldKind") : TEXT(""), message);
            }
            PUSH(&row, value);
        }
        PUSH(out, plan_value_record(row));
    }
    return (struct plan_value){.kind = PLAN_VALUE_OPTION};
}

static int compare_key(void *context, const void *left, const void *right) {
    const struct test_collection *store = context;
    const struct collection_declaration *d = store->declaration;
    const struct plan_value *a = left, *b = right;
    struct u32_option second = d->served.value.second_key;
    for (unsigned i = 0; i <= second.some; i++) {
        uint32_t field = i ? second.value - (d->key - store->key) : store->key;
        const struct plan_value *x = &a->record.at[field], *y = &b->record.at[field];
        int cmp = x->kind == PLAN_VALUE_NUMBER ? (x->number > y->number) - (x->number < y->number)
                                                : slice_order(&x->str, &y->str);
        if (cmp)
            return cmp;
    }
    return 0;
}

static struct plan_value convert(struct test_collection *store, struct plan_value_list page, struct plan_value_list *out) {
    struct test_served *s = store->served;
    const struct collection_declaration *d = store->declaration;
    struct u32_option second = d->served.value.second_key;
    struct plan_value_list rows = COPY(s->staged);
    bool ranked = collection_declaration_is_in_served_order(d);
    for (uint32_t i = 0; i < page.count; i++) {
        const struct plan_value *row = &page.at[i];
        size_t bytes = 0;
        for (unsigned j = 0; j <= second.some; j++) {
            uint32_t field = j ? second.value - (d->key - store->key) : store->key;
            const struct plan_value *key = &row->record.at[field];
            if (key->kind == PLAN_VALUE_NUMBER) {
                if (fabs(key->number) > 9007199254740991.0 || trunc(key->number) != key->number)
                    return contract_test_page_failure(s, TEXT("InexactNumber"),
                        format("{} must be an integer of magnitude at most 2^53 - 1", location(store, i, field)));
                bytes += 8;
            } else {
                bytes += key->str.length + 2;
                for (size_t k = 0; k < key->str.length && bytes <= 1024; k++)
                    bytes += key->str.at[k] == 0;
            }
            if (bytes > 1017)
                return contract_test_page_failure(s, TEXT("ProjectionTooWide"),
                    format("{} is too long to order the collection by", location(store, i, field)));
        }
        PUSH(&rows, *row);
    }
    struct plan_value_list sorted = ranked ? COPY(rows) : rows;
    SORT_WITH(&sorted, compare_key, store);
    for (uint32_t i = 1; i < sorted.count; i++) {
        if (compare_key(store, &sorted.at[i - 1], &sorted.at[i]))
            continue;
        uint32_t at = 0;
        while (at < page.count && page.at[at].record.at != sorted.at[i].record.at)
            at++;
        return contract_test_page_failure(s, TEXT("RepeatedKey"),
            format("{} repeats a key an earlier row holds", location(store, at, store->key)));
    }
    *out = rows;
    return (struct plan_value){.kind = PLAN_VALUE_OPTION};
}

struct plan_value contract_test_served_decode(struct test_collection *store, const struct api_reply *reply,
                                              struct plan_value_list *rows) {
    struct test_served *s = store->served;
    if (reply->kind == API_REPLY_FAILED) {
        struct slice code = reply->failed.kind == API_FAILURE_KIND_TIMEOUT ? TEXT("timeout")
            : reply->failed.kind == API_FAILURE_KIND_REFUSED ? TEXT("refused")
            : reply->failed.kind == API_FAILURE_KIND_NETWORK ? TEXT("network") : TEXT("error");
        return failed(code, reply->failed.message, TEXT(""));
    }
    if (reply->kind != API_REPLY_RESPONSE)
        return failed(TEXT("error"), format("{}: an answer that is not an HTTP reply", s->name), TEXT(""));
    uint16_t status = reply->response.status;
    struct u8_list body = reply->response.body;
    if (status < 200 || status >= 300) {
        struct slice reason = declared_http_refusal(s->plan, s->fetch, body);
        struct slice origin = plan_str(s->plan, s->fetch->origin);
        return failed(reason.length ? reason : TEXT("error"), format("{}: HTTP {} from {}", s->name, status, origin),
                      reason);
    }

    struct plan_value_option bound = {};
    if (!store->declaration->served.value.field_pointers.count)
        bound = CORE_FETCH_FETCHES.reply(s->plan, s->fetch, s->ty, body, nullptr);
    struct json root = {};
    struct slice problem;
    struct plan_value_list page = {};
    if (s->paging || !bound.some) {
        if (!json_parse(text_of_bytes(body), &root, &problem)) {
            struct core_data_failure error = core_fetch_failure(s->plan, s->fetch, s->ty, body);
            return core_data_failure_option(&error);
        }
    }
    if (bound.some) {
        page = bound.value.list;
    } else {
        const struct json *items = contract_test_pointer(&root, plan_str(s->plan, s->fetch->pointer));
        if (!items || items->kind != JSON_ARRAY) {
            struct core_data_failure error = core_fetch_failure(s->plan, s->fetch, s->ty, body);
            return core_data_failure_option(&error);
        }
        struct plan_value problem = fields(store, items, &page);
        if (problem.option)
            return problem;
        if (!store->declaration->served.value.field_pointers.count) {
            struct core_data_failure error = core_fetch_failure(s->plan, s->fetch, s->ty, body);
            return core_data_failure_option(&error);
        }
    }
    if (s->paging) {
        struct plan_value problem = contract_test_page_next(s, reply, &root);
        if (problem.option)
            return problem;
    }
    return convert(store, page, rows);
}
