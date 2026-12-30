// plan/src/collection/paging.rs
#include "../plan.h"

static bool paging_pointers_disjoint(struct slice a, struct slice b);
static bool paging_sends_from(const struct plan *plan, struct str_id source_id, struct slice source);

// paging.rs:15-28
struct paging paging_new(uint16_t max_pages, struct slice_slice_pair_option cursor) {
    uint8_t next_kind = cursor.some ? PAGED_BODY_CURSOR : PAGED_LINK;
    struct slice_slice_pair pair = cursor.some ? cursor.value : (struct slice_slice_pair){};
    return (struct paging){
        .next_kind = next_kind,
        .cursor_pointer = pair.first,
        .query_param = pair.second,
        .max_pages = max_pages,
    };
}

// paging.rs:31-33
// The response-root pointer and query parameter for a body cursor.
struct slice_slice_pair_option paging_body_cursor(const struct paging *self) {
    if (self->next_kind != PAGED_BODY_CURSOR)
        return (struct slice_slice_pair_option){};
    return (struct slice_slice_pair_option){true, {self->cursor_pointer, self->query_param}};
}

// Whether a resource row reads the source, by its name id or by its text.
static bool paging_reads_source(const struct plan *plan, struct str_id source_id, struct slice name) {
    EACH (row, plan->resources) {
        if (row->source.value == source_id.value || slice_equal(plan_str(plan, row->source), name))
            return true;
    }
    return false;
}

static bool paging_refuse_source(const struct collection_declaration *decl, struct collection_error *error) {
    *error = collection_named(decl->name, (struct collection_refusal){.kind = COLLECTION_REFUSAL_SOURCE});
    return false;
}

// paging.rs:35-66
bool paging_validate(const struct paging *self, const struct plan *plan,
                     const struct collection_declaration *decl, struct collection_error *error) {
    if (!decl->served.some)
        return paging_refuse_source(decl, error);
    const struct fetches_row *fetch = &plan->fetches.at[decl->served.value.source];
    struct str_id source_name_id = plan->sources.at[fetch->source].name;
    struct slice name = plan_str(plan, source_name_id);
    if (self->max_pages < 1 || self->max_pages > 1000 || !slice_is(plan_str(plan, fetch->method), "GET")
        || plan_str(plan, fetch->body).length || paging_reads_source(plan, source_name_id, name)
        || paging_sends_from(plan, source_name_id, name))
        return paging_refuse_source(decl, error);
    struct slice_slice_pair_option cursor = paging_body_cursor(self);
    if (cursor.some) {
        if (!paging_pointers_disjoint(plan_str(plan, fetch->pointer), cursor.value.first)
            || !paging_query_param_ok(cursor.value.second)
            || paging_query_collision(plan_str(plan, fetch->url), cursor.value.second))
            return paging_refuse_source(decl, error);
    } else if (self->next_kind != PAGED_LINK || self->cursor_pointer.length || self->query_param.length) {
        return paging_refuse_source(decl, error);
    }
    return true;
}

// The pieces of a text split at each `/`, as `str::split` yields them.
struct pointer_tokens {
    struct slice rest;
    bool done;
};

static bool pointer_tokens_next(struct pointer_tokens *it, struct slice *token) {
    if (it->done)
        return false;
    struct slice after;
    if (slice_split_once(it->rest, TEXT("/"), token, &after)) {
        it->rest = after;
    } else {
        *token = it->rest;
        it->done = true;
    }
    return true;
}

// paging.rs:71-99
// Validate both RFC 6901 pointers and return `true` iff neither is a prefix of the other, without
// allocating token vectors.
static bool paging_pointers_disjoint(struct slice a, struct slice b) {
    struct slice ra, rb;
    if (!slice_strip_prefix(a, TEXT("/"), &ra) || !slice_strip_prefix(b, TEXT("/"), &rb))
        return false;
    struct pointer_tokens ia = {ra, false}, ib = {rb, false};
    size_t n = 0;
    bool diverged = false;
    for (;;) {
        struct slice ta, tb;
        bool has_a = pointer_tokens_next(&ia, &ta), has_b = pointer_tokens_next(&ib, &tb);
        if (has_a && has_b) {
            n++;
            struct slice_option ua = collection_unescape_pointer_token(ta);
            struct slice_option ub = collection_unescape_pointer_token(tb);
            if (!ua.some || !ub.some)
                return false;
            diverged |= !slice_equal(ua.value, ub.value);
        } else if (has_a || has_b) {
            n++;
            if (!collection_unescape_pointer_token(has_a ? ta : tb).some)
                return false;
        } else {
            return diverged;
        }
        if (n > FIELD_POINTER_DEPTH)
            return false;
    }
}

struct sends_scan {
    const struct plan *plan;
    struct str_id source_id;
    struct slice source;
    bool sends;
};

// paging.rs:102-125
// A placeholder is itself a resource row. Sends carry the source as their second operand.
static void paging_sends_visit(void *context, struct plan_code code) {
    struct sends_scan *scan = context;
    if (scan->sends)
        return;
    struct u8_list bytes = plan_code_at(scan->plan, code);
    struct bytes_reader reader = bytes_reader_new(bytes);
    while (!scan->sends && !bytes_reader_is_empty(&reader)) {
        size_t at = bytes_reader_position(&reader);
        uint32_t visits = 0;
        struct opcode_u32_option_pair_option instr = collection_instruction(&reader, &visits);
        scan->sends = !instr.some;
        if (instr.some && instr.value.first == OPCODE_SEND) {
            struct str_id id = {collection_word(bytes, at + 5)};
            scan->sends =
                id.value == scan->source_id.value || slice_equal(plan_str(scan->plan, id), scan->source);
        }
    }
}

static bool paging_sends_from(const struct plan *plan, struct str_id source_id, struct slice source) {
    struct sends_scan scan = {plan, source_id, source, false};
    plan_each_code(plan, paging_sends_visit, &scan);
    return scan.sends;
}

// paging.rs:128-131
bool paging_query_param_ok(struct slice name) {
    if (name.length < 1 || name.length > 256)
        return false;
    for (uint32_t i = 0; i < name.length;) {
        uint32_t c = next_code_point(name, &i);
        if (is_whitespace(c) || is_control(c) || c == '?' || c == '&' || c == '=' || c == '#')
            return false;
    }
    return true;
}

// The byte that `%XY` at `at` names, when two hexadecimal digits follow it.
static bool paging_percent_byte(struct slice text, uint32_t at, uint8_t *out) {
    if (at + 2 >= text.length)
        return false;
    int high = hex_digit((uint8_t)text.at[at + 1]), low = hex_digit((uint8_t)text.at[at + 2]);
    if (high < 0 || low < 0)
        return false;
    *out = (uint8_t)(high * 16 + low);
    return true;
}

// A form-urlencoded name: `+` is a space, `%XY` a byte, and malformed UTF-8 becomes U+FFFD.
static struct slice paging_form_decode(struct slice text) {
    struct bytes_writer bytes = {};
    for (uint32_t i = 0; i < text.length; i++) {
        uint8_t byte;
        if (text.at[i] == '+') {
            bytes_writer_u8(&bytes, ' ');
        } else if (text.at[i] == '%' && paging_percent_byte(text, i, &byte)) {
            bytes_writer_u8(&bytes, byte);
            i += 2;
        } else {
            bytes_writer_u8(&bytes, (uint8_t)text.at[i]);
        }
    }
    struct u8_list decoded = bytes_writer_into_vec(bytes);
    return lossy_utf8((const char *)decoded.at, decoded.count);
}

// Whether a query has a field named `name`, split as `form_urlencoded::parse` splits it: at each `&`,
// then at the first `=`. Empty fields are skipped.
static bool paging_query_has_field(struct slice query, struct slice name) {
    struct slice rest = query;
    while (rest.length) {
        struct slice field = rest;
        struct slice after = {};
        if (slice_split_once(rest, TEXT("&"), &field, &after))
            rest = after;
        else
            rest = (struct slice){};
        if (!field.length)
            continue;
        struct slice key = field;
        slice_split_once(field, TEXT("="), &key, NULL);
        if (slice_equal(paging_form_decode(key), name))
            return true;
    }
    return false;
}

// paging.rs:134-139
// Whether the URL already names a query field after form decoding its name.
bool paging_query_collision(struct slice url, struct slice name) {
    struct slice without_fragment = url;
    slice_split_once(url, TEXT("#"), &without_fragment, NULL);
    struct slice query;
    if (!slice_split_once(without_fragment, TEXT("?"), NULL, &query))
        return false;
    return paging_query_has_field(query, name);
}

// Turn a plan error from a paged envelope into the collection error that wraps it.
static bool paging_fail_format(struct plan_error error, struct collection_error *out) {
    *out = collection_error_from_plan_error(error);
    return false;
}

// paging.rs:143-166
bool collection_plan_from_plan_paged(struct plan plan, struct collection_declaration declaration,
                                     const struct paging *paging, struct collection_plan_u8_list_pair *out,
                                     struct collection_error *error) {
    struct collection_plan_u8_list_pair from;
    TRY(collection_plan_from_plan(plan, declaration, &from, error));
    struct collection_plan wrapped = from.first;
    TRY(paging_validate(paging, collection_plan_plan(&wrapped), collection_plan_declaration(&wrapped),
                        error));
    wrapped.paging = BOX(paging_clone(paging));
    struct bytes_writer settings = {};
    paging_write_fields(paging, &settings);
    struct u8_list blocks[2] = {bytes_writer_into_vec(settings), from.second};
    struct bytes_writer frame = bytes_writer_with_capacity(20 + blocks[0].count + blocks[1].count);
    bytes_writer_bytes(&frame, (struct u8_list){(uint8_t *)COLLECTION_MAGIC->at, 4, 4});
    bytes_writer_u64(&frame, SERVED_PAGED_DIGEST);
    EACH (index, PAGED_BLOCK_ORDER) {
        struct u8_list part = blocks[*index];
        bytes_writer_u32(&frame, part.count);
        bytes_writer_bytes(&frame, part);
    }
    *out = (struct collection_plan_u8_list_pair){wrapped, bytes_writer_into_vec(frame)};
    return true;
}

// paging.rs:169-201
// Open a paged envelope and return its settings beside the validated collection plan.
bool collection_plan_decode_paged(struct u8_list bytes, enum collection_admission admission,
                                  struct collection_plan_paging_pair *out, struct collection_error *error) {
    struct bytes_reader frame = bytes_reader_new(bytes);
    struct plan_error perr;
    struct u8_list magic;
    if (!bytes_reader_bytes(&frame, 4, &magic, &perr))
        return paging_fail_format(perr, error);
    if (!u8_list_equal(magic, (struct u8_list){(uint8_t *)COLLECTION_MAGIC->at, 4, 4}))
        return paging_fail_format((struct plan_error){.kind = PLAN_ERROR_BAD_MAGIC}, error);
    uint64_t digest;
    if (!bytes_reader_u64(&frame, &digest, &perr))
        return paging_fail_format(perr, error);
    if (digest != SERVED_PAGED_DIGEST)
        return paging_fail_format(
            (struct plan_error){.kind = PLAN_ERROR_FORMAT_DIGEST_MISMATCH,
                                .format_digest_mismatch = {SERVED_PAGED_DIGEST, digest}},
            error);
    struct u8_list blocks[2] = {};
    EACH (index, PAGED_BLOCK_ORDER) {
        uint32_t len;
        if (!bytes_reader_u32(&frame, &len, &perr))
            return paging_fail_format(perr, error);
        if (!bytes_reader_bytes(&frame, len, &blocks[*index], &perr))
            return paging_fail_format(perr, error);
    }
    struct bytes_reader settings = bytes_reader_new(blocks[0]);
    struct paging paging = {};
    if (!paging_read_fields(&settings, &paging, &perr))
        return paging_fail_format(perr, error);
    if (!bytes_reader_is_empty(&settings))
        return paging_fail_format((struct plan_error){.kind = PLAN_ERROR_TRAILING_BYTES,
                                                      .trailing_bytes = bytes_reader_remaining(&settings)},
                                  error);
    if (!bytes_reader_is_empty(&frame))
        return paging_fail_format((struct plan_error){.kind = PLAN_ERROR_TRAILING_BYTES,
                                                      .trailing_bytes = bytes_reader_remaining(&frame)},
                                  error);
    // A paged envelope wraps a served form, never a projected origin order.
    struct collection_plan built = {};
    TRY(collection_plan_decode_served_extended(blocks[1], admission, &built, error));
    TRY(paging_validate(&paging, collection_plan_plan(&built), collection_plan_declaration(&built), error));
    built.paging = BOX(paging_clone(&paging));
    *out = (struct collection_plan_paging_pair){built, paging};
    return true;
}
