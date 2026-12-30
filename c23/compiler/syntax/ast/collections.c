// contract/syntax/src/ast/collections.rs
#include "../syntax.h"

// collections.rs:42-51
static enum collection_form COLLECTION_FORM_ROWS[] = {
    COLLECTION_FORM_COMPOSITE_KEY,
    COLLECTION_FORM_SERVED_ORDER,
    COLLECTION_FORM_MAPPED_FIELD,
    COLLECTION_FORM_ACCOUNT_PARTITION,
};

// collections.rs:42-51
const struct collection_form_list COLLECTION_FORM_ALL = {COLLECTION_FORM_ROWS, 4, 0};

// collections.rs:42-51
struct slice collection_form_example(enum collection_form self) {
    switch (self) {
    case COLLECTION_FORM_COMPOSITE_KEY:
        return TEXT("collection items: Item key (id, tag) from get()\n  order (id, tag)\n");
    case COLLECTION_FORM_SERVED_ORDER:
        return TEXT("collection items: Item key id from get()\n  order served\n");
    case COLLECTION_FORM_MAPPED_FIELD:
        return TEXT("collection items: Item key id from get()\n  order (id)\n  name from \"/meta/name\"\n");
    case COLLECTION_FORM_ACCOUNT_PARTITION:
        return TEXT("collection items: Item key id origin\n  order (id)\n  partition account keep-sealed\n");
    }
}

// collections.rs:42-51
struct slice_list collection_form_tail(enum collection_form self) {
    if (self != COLLECTION_FORM_ACCOUNT_PARTITION)
        return (struct slice_list){};
    return LIST_OF(struct slice_list, TEXT("account"), TEXT("keep-sealed"));
}

// collections.rs:42-51
struct slice collection_form_word(enum collection_form self) {
    switch (self) {
    case COLLECTION_FORM_COMPOSITE_KEY:
        return TEXT("(");
    case COLLECTION_FORM_SERVED_ORDER:
        return TEXT("served");
    case COLLECTION_FORM_MAPPED_FIELD:
        return TEXT("from");
    case COLLECTION_FORM_ACCOUNT_PARTITION:
        return TEXT("partition");
    }
}

// collections.rs:77-84
struct slice source_word_api_url(struct slice base, struct slice_option path) {
    uint32_t end = base.length;
    while (end && base.at[end - 1] == '/')
        end--;
    base = slice_to(base, end);
    if (!path.some)
        return base;
    if (!base.length || slice_starts(path.value, TEXT("/")))
        return format("{}{}", base, path.value);
    return format("{}/{}", base, path.value);
}

// collections.rs:97-106
struct slice_option source_decl_socket_target(const struct source_decl *self) {
    EACH (line, self->lines) {
        if (!slice_equal(line->key, source_form_word(SOURCE_FORM_SOCKET)))
            continue;
        if (line->words.count == 1 && line->words.at[0].kind == SOURCE_WORD_BARE)
            return (struct slice_option){true, line->words.at[0].bare};
        return (struct slice_option){};
    }
    return (struct slice_option){};
}

// collections.rs:109-116
bool source_decl_is_socket(const struct source_decl *self) {
    EACH (line, self->lines) {
        if (!slice_is(line->key, "url") || line->words.count != 1
            || line->words.at[0].kind != SOURCE_WORD_QUOTED)
            continue;
        struct slice scheme;
        if (!slice_split_once(line->words.at[0].quoted, TEXT("://"), &scheme, nullptr))
            continue;
        if (slice_equal_ignore_case(scheme, TEXT("ws")) || slice_equal_ignore_case(scheme, TEXT("wss")))
            return true;
    }
    return false;
}

// Whether a byte of `a` is an ASCII control character (`u8::is_ascii_control`).
static bool has_ascii_control(struct slice a) {
    for (uint32_t i = 0; i < a.length; i++) {
        uint8_t byte = a.at[i];
        if (byte < 0x20 || byte == 0x7f)
            return true;
    }
    return false;
}

// collections.rs:121-136
bool source_line_refusal_field(const struct source_line *self, bool api, struct slice_option *out,
                               struct slice *error) {
    struct source_word_list words = self->words;
    if (words.count == 1 && words.at[0].kind == SOURCE_WORD_BARE && !api
        && slice_is(words.at[0].bare, "none")) {
        *out = (struct slice_option){};
        return true;
    }
    if (words.count != 1 || words.at[0].kind != SOURCE_WORD_QUOTED) {
        *error = TEXT("Use one quoted member name or JSON Pointer, such as `refusal \"error\"` or "
                      "`refusal \"/error/code\"`.");
        return false;
    }
    struct slice name = words.at[0].quoted;
    if (slice_in(name, "reason", "/reason")) {
        *error =
            TEXT("Remove this `refusal` line. Exact checks `reason` first. Use `refusal none` on a source to "
                 "clear a default.");
        return false;
    }
    if (slice_in(name, "constructor", "__proto__", "prototype")) {
        *error = TEXT("This member is reserved. Choose another refusal field.");
        return false;
    }
    if (slice_trim(name).length == 0 || name.length > 128 || has_ascii_control(name)) {
        *error = TEXT("Use a nonblank refusal field of at most 128 UTF-8 bytes without control characters.");
        return false;
    }
    if (slice_starts(name, TEXT("/"))) {
        if (!collections_pointer_ok(name)) {
            *error = TEXT("Write `~` as `~0` and a `/` inside a key as `~1` in the `refusal` JSON Pointer "
                          "(RFC 6901).");
            return false;
        }
    } else if (slice_contains(name, TEXT("/")) || slice_contains(name, TEXT("."))) {
        *error = TEXT("Start a `refusal` path with a slash, as in `refusal \"/error/code\"`. The name of a "
                      "top-level member has no dots or slashes.");
        return false;
    }
    *out = (struct slice_option){true, name};
    return true;
}

// collections.rs:140-144
bool collections_pointer_ok(struct slice p) {
    if (p.length && p.at[0] != '/')
        return false;
    for (uint32_t i = 0; i < p.length; i++) {
        if (p.at[i] == '~' && (i + 1 >= p.length || (p.at[i + 1] != '0' && p.at[i + 1] != '1')))
            return false;
    }
    return true;
}

// collections.rs:151-164
bool source_line_timeout_ms(const struct source_line *self, bool api, struct u32_option *out,
                            struct slice *error) {
    struct source_word_list words = self->words;
    if (words.count == 1 && words.at[0].kind == SOURCE_WORD_BARE && slice_is(words.at[0].bare, "none")) {
        if (!api) {
            *out = (struct u32_option){};
            return true;
        }
        *error = TEXT(
            "Remove `timeout none` from the `api`. Without a `timeout` line its sources have no limit of "
            "their own.");
        return false;
    }
    uint64_t ms = 0;
    bool parsed = words.count == 1 && words.at[0].kind == SOURCE_WORD_NUMBER
                  && slice_u64(slice_replace(words.at[0].number, TEXT("_"), TEXT("")), &ms);
    if (!parsed || ms < 100) {
        *error = TEXT(
            "`timeout` takes a whole number of milliseconds, at least 100, such as `timeout 20000` for 20 "
            "seconds.");
        return false;
    }
    *out = (struct u32_option){true, ms < MAX_TIMEOUT_MS ? (uint32_t)ms : (uint32_t)MAX_TIMEOUT_MS};
    return true;
}

// collections.rs:184-192
struct slice source_form_word(enum source_form self) {
    switch (self) {
    case SOURCE_FORM_SOCKET:
        return TEXT("socket");
    case SOURCE_FORM_PAGED:
        return TEXT("next");
    case SOURCE_FORM_REFUSAL:
        return TEXT("refusal");
    case SOURCE_FORM_LIVE:
        return TEXT("live");
    case SOURCE_FORM_TIMEOUT:
        return TEXT("timeout");
    }
}

// collections.rs:195-211
struct slice source_form_example(enum source_form self) {
    switch (self) {
    case SOURCE_FORM_REFUSAL:
        return TEXT("source get() -> string:\n  url \"https://example.com/item\"\n  refusal \"error\"\n");
    case SOURCE_FORM_SOCKET:
        return TEXT("source subscribe(topic: string) -> bool:\n  socket book\n  body json\n");
    case SOURCE_FORM_LIVE:
        return TEXT("source get() -> string:\n  url \"https://example.com/item\"\n  live\n");
    case SOURCE_FORM_TIMEOUT:
        return TEXT("source get() -> string:\n  url \"https://example.com/item\"\n  timeout 20000\n");
    case SOURCE_FORM_PAGED:
        return TEXT("source get() -> Item[]:\n  url \"https://example.com/items\"\n  next link\n");
    }
}

// collections.rs:347-349
struct syntax_span_collection_write_ref_pair_list name_spans_collection_writes(
    const struct name_spans *self) {
    struct syntax_span_collection_write_ref_pair_list out = {};
    if (!self->collections)
        return out;
    EACH (entry, self->collections->writes)
        PUSH(&out, {entry->key, &entry->value});
    return out;
}

// collections.rs:352-356
struct syntax_span_list name_spans_collection_reads(const struct name_spans *self) {
    if (!self->collections)
        return (struct syntax_span_list){};
    return self->collections->reads;
}

// collections.rs:361-366
struct collection_decl_list ast_file_collections(const struct ast_file *self) {
    if (!self->names.collections)
        return (struct collection_decl_list){};
    return self->names.collections->declarations;
}
