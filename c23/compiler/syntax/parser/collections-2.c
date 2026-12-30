// contract/syntax/src/parser/collections.rs
#include "../syntax.h"

// `order (field)` or `order served`: the field the rows sort by, its direction and the order keyword.
struct collection_order {
    struct slice field;
    bool descending, ranked;
    struct syntax_span row;
};

// The state a collection's block shares between its clauses and the declaration that follows them.
struct collection_block {
    struct slice name, key, mapped, ranked;
    struct slice_syntax_span_pair_option second_key;
    struct slice_option_bool_pair_list directions;
    bool is_served;
    struct collection_partition_option partition;
    struct collection_field_path_list field_paths;
    struct slice_syntax_span_map mapped_at;
    bool has_order;
    struct collection_order order;
};

static bool parser_collection_key_spec(struct parser *self,
                                       struct slice_syntax_span_slice_syntax_span_pair_option_triple *out,
                                       struct syntax_error *error);
static bool parser_served_from(struct parser *self, struct syntax_span_served_from_option_pair *out,
                               struct syntax_error *error);
static bool collection_clause(void *context, struct parser *p, struct syntax_error *error);

static bool is_word(const struct token_kind *k, struct slice word) {
    return k->kind == TOKEN_KIND_IDENT && slice_equal(k->ident, word);
}

// collections.rs:206-432
bool parser_collection(struct parser *self, struct slice_option_bool_pair_list directions,
                       struct syntax_error *error) {
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("collection"), &span, error));
    struct slice name;
    TRY(parser_named_ident(self, span, &name, error));
    TRY(parser_expect_punct(self, TEXT(":"), &(struct syntax_span){}, error));
    struct slice_syntax_span_pair shape_pair;
    TRY(parser_ident(self, &shape_pair, error));
    bool implicit_origin = parser_eat_block_colon(self) || parser_peek_kind(self)->kind == TOKEN_KIND_NEWLINE;
    if (implicit_origin) {
        TRY(parser_newline(self, error));
        if (parser_peek_kind(self)->kind != TOKEN_KIND_INDENT)
            return parser_err(self, TEXT("syntax-collection-authority"),
                              TEXT("write an indented `key <field>` line"), error);
        parser_next(self);
    }
    struct syntax_span key_kw_span;
    TRY(parser_expect_word(self, TEXT("key"), &key_kw_span, error));
    struct slice_syntax_span_slice_syntax_span_pair_option_triple key_spec;
    TRY(parser_collection_key_spec(self, &key_spec, error));
    struct slice key = key_spec.first;
    struct syntax_span key_span = key_spec.second;
    struct slice_syntax_span_pair_option second_key = key_spec.third;

    // The word after the key names who decides the rows.
    struct syntax_span origin_span;
    struct served_from_option served = {};
    const struct token_kind *word = parser_peek_kind(self);
    if (word->kind == TOKEN_KIND_NEWLINE && implicit_origin) {
        origin_span = key_kw_span;
    } else if (word->kind == TOKEN_KIND_IDENT && !implicit_origin && slice_is(word->ident, "origin")) {
        TRY(parser_expect_word(self, TEXT("origin"), &origin_span, error));
    } else if (word->kind == TOKEN_KIND_IDENT && !implicit_origin && slice_is(word->ident, "from")) {
        struct syntax_span_served_from_option_pair from;
        TRY(parser_served_from(self, &from, error));
        origin_span = from.first;
        served = from.second;
    } else {
        return parser_err(
            self, TEXT("syntax-collection-authority"),
            TEXT("this collection requires `origin` authority, or `from <source>()` for a declared "
                 "source's rows"),
            error);
    }
    if (second_key.some && !served.some)
        return collections_bad(
            TEXT("type-collection-key"),
            TEXT("an origin collection takes one string key; a two-field key is for a served "
                 "collection"),
            second_key.value.second, error);
    TRY(parser_eat_block_colon_newline(self, error));
    bool is_served = served.some;

    struct collection_block block = {
        .name = name,
        .key = key,
        .second_key = second_key,
        .directions = directions,
        .is_served = is_served,
        .mapped = collection_form_word(COLLECTION_FORM_MAPPED_FIELD),
        .ranked = collection_form_word(COLLECTION_FORM_SERVED_ORDER),
    };
    if (implicit_origin)
        TRY(parser_block_rest(self, collection_clause, &block, error));
    else if (is_served)
        TRY(parser_required_block(self, span, TEXT("collection"), collection_clause, &block, error));
    else
        TRY(parser_block(self, collection_clause, &block, error));

    if (is_served && !block.has_order)
        return collections_bad(TEXT("syntax-collection-order-key"),
                               TEXT("add `order (…)` or `order served` to the collection"), span, error);
    struct collection_order order =
        block.has_order ? block.order : (struct collection_order){key, false, false, key_span};

    parser_record_extent(self, span);
    if (!self->names.collections)
        self->names.collections = NEW(struct collection_syntax);
    struct collection_decl_list *declarations = &self->names.collections->declarations;
    EACH (prior, *declarations) {
        if (slice_equal(prior->name, name))
            return parser_duplicate(TEXT("collection"), name, span, prior->span, error);
    }
    PUSH(declarations, {
                           .name = name,
                           .shape = shape_pair.first,
                           .shape_span = shape_pair.second,
                           .key = key,
                           .key_kw_span = key_kw_span,
                           .second_key = second_key,
                           .order = order.field,
                           .descending = order.descending,
                           .order_served = order.ranked,
                           .order_span = order.row,
                           .span = span,
                           .origin_span = origin_span,
                           .served = served,
                           .partition = block.partition,
                           .key_span = key_span,
                           .field_paths = block.field_paths,
                       });
    return true;
}

// One clause of a collection's block: the partition, a field's JSON Pointer or the order.
static bool collection_clause(void *context, struct parser *p, struct syntax_error *error) {
    struct collection_block *b = context;
    struct slice partition_word = collection_form_word(COLLECTION_FORM_ACCOUNT_PARTITION);
    if (parser_at_ident(p, partition_word)
        && !(is_word(parser_peek2(p), b->mapped) || is_word(parser_peek2(p), TEXT("at")))) {
        struct syntax_span at;
        TRY(parser_expect_word(p, partition_word, &at, error));
        if (b->partition.some)
            return parser_duplicate(TEXT("collection partition"), b->name, at, b->partition.value.span,
                                    error);
        struct slice_list tail = collection_form_tail(COLLECTION_FORM_ACCOUNT_PARTITION);
        struct slice kinds[] = {TEXT("scope"), TEXT("policy")};
        for (uint32_t i = 0; i < tail.count && i < sizeof kinds / sizeof kinds[0]; i++) {
            struct slice_syntax_span_pair found;
            TRY(parser_field_name(p, &found, error));
            if (!slice_equal(found.first, tail.at[i]))
                return collections_bad(
                    TEXT("syntax-collection-partition"),
                    format("partition {} `{}` is unavailable: use `partition account keep-sealed` "
                           "in this slice",
                           kinds[i], found.first),
                    found.second, error);
        }
        if (b->is_served)
            return collections_bad(
                TEXT("syntax-collection-partition"),
                TEXT("only an `origin` collection declares `partition account keep-sealed` in this "
                     "slice"),
                at, error);
        TRY(parser_newline(p, error));
        b->partition = (struct collection_partition_option){true, {at}};
        return true;
    }
    struct slice paging_fix = TEXT("declare `next` on the `source` that serves this collection");
    if (parser_at_ident(p, TEXT("next")) && !is_word(parser_peek2(p), b->mapped))
        return parser_err(p, TEXT("lower-collection-next"), paging_fix, error);
    if (is_word(parser_peek2(p), b->mapped) || is_word(parser_peek2(p), TEXT("at"))) {
        struct slice_syntax_span_pair field_pair;
        TRY(parser_field_name(p, &field_pair, error));
        struct slice field = field_pair.first;
        struct syntax_span field_span = field_pair.second;
        if (parser_at_ident(p, TEXT("at")))
            return parser_err(p, TEXT("lower-collection-field-path"),
                              format("write `{} from \"/path\"` to read a field from a JSON Pointer", field),
                              error);
        TRY(parser_expect_word(p, b->mapped, &(struct syntax_span){}, error));
        if (!b->is_served)
            return collections_bad(TEXT("lower-collection-field-path"),
                                   TEXT("only a served collection reads fields from a JSON Pointer"),
                                   field_span, error);
        struct syntax_span pointer_span = parser_peek(p)->span;
        struct slice pointer;
        TRY(parser_str_lit(p, TEXT("a JSON Pointer in quotes"), &pointer, error));
        const struct token_kind *after = parser_peek_kind(p);
        if (slice_is(field, "next") && after->kind != TOKEN_KIND_NEWLINE && after->kind != TOKEN_KIND_EOF)
            return collections_bad(TEXT("lower-collection-next"), paging_fix, field_span, error);
        TRY(parser_newline(p, error));
        const struct syntax_span *first = slice_syntax_span_map_get(b->mapped_at, field);
        if (first)
            return parser_duplicate(TEXT("collection field path"), field, field_span, *first, error);
        slice_syntax_span_map_put(&b->mapped_at, field, field_span);
        PUSH(&b->field_paths, {field, field_span, pointer, pointer_span});
        return true;
    }

    struct syntax_span row;
    TRY(parser_expect_word(p, TEXT("order"), &row, error));
    struct slice field = {};
    bool descending = false, ranked_order = false;
    if (parser_at_ident(p, b->ranked)) {
        struct syntax_span at;
        TRY(parser_expect_word(p, b->ranked, &at, error));
        if (!b->is_served)
            return collections_bad(TEXT("syntax-collection-order-key"),
                                   format("order the collection by its key: `order ({})`", b->key), at,
                                   error);
        TRY(parser_newline(p, error));
        ranked_order = true;
    } else {
        TRY(parser_expect_punct(p, TEXT("("), &(struct syntax_span){}, error));
        struct slice_syntax_span_pair first_pair;
        TRY(parser_field_name(p, &first_pair, error));
        struct slice_syntax_span_pair_option second = {};
        if (b->is_served && parser_eat_punct(p, COLLECTIONS_PAIR)) {
            struct slice_syntax_span_pair second_pair;
            TRY(parser_field_name(p, &second_pair, error));
            second = (struct slice_syntax_span_pair_option){true, second_pair};
        }
        const struct slice_option_bool_pair *direction = nullptr;
        EACH (d, b->directions) {
            if (d->first.some ? parser_at_ident(p, d->first.value) : parser_at_punct(p, TEXT(")"))) {
                direction = d;
                break;
            }
        }
        descending = direction && direction->second;
        bool explicit_word = direction && direction->first.some;
        struct slice_option expected = b->second_key.some
                                           ? (struct slice_option){true, b->second_key.value.first}
                                           : (struct slice_option){};
        bool same_second =
            second.some == expected.some && (!second.some || slice_equal(second.value.first, expected.value));
        if (b->is_served
            && (!slice_equal(first_pair.first, b->key) || !same_second || parser_at_punct(p, COLLECTIONS_PAIR)
                || descending || (expected.some && explicit_word))) {
            struct slice spec = expected.some ? format("{}, {}", b->key, expected.value) : b->key;
            return collections_bad(TEXT("syntax-collection-order-key"),
                                   format("order the collection by its key: `order ({})`", spec),
                                   first_pair.second, error);
        }
        if (explicit_word)
            parser_next(p);
        if (!b->is_served && (!direction || !parser_at_punct(p, TEXT(")")))) {
            struct slice_list forms = {};
            EACH (d, b->directions)
                PUSH(&forms,
                     d->first.some ? format("`order (field {})`", d->first.value) : TEXT("`order (field)`"));
            return parser_err(p, TEXT("syntax-collection-order-field-count"),
                              format("order by one field: write {}", slice_join(forms, TEXT(" or "))), error);
        }
        TRY(parser_expect_punct(p, TEXT(")"), &(struct syntax_span){}, error));
        TRY(parser_newline(p, error));
        field = first_pair.first;
    }
    if (b->has_order)
        return parser_duplicate(TEXT("collection order"), b->name, row, b->order.row, error);
    b->has_order = true;
    b->order = (struct collection_order){field, descending, ranked_order, row};
    return true;
}

// collections.rs:434-464
static bool parser_collection_key_spec(struct parser *self,
                                       struct slice_syntax_span_slice_syntax_span_pair_option_triple *out,
                                       struct syntax_error *error) {
    if (!parser_eat_punct(self, TUPLE)) {
        struct slice_syntax_span_pair field;
        TRY(parser_field_name(self, &field, error));
        *out = (struct slice_syntax_span_slice_syntax_span_pair_option_triple){field.first, field.second, {}};
        return true;
    }
    struct slice_syntax_span_pair first;
    TRY(parser_field_name(self, &first, error));
    if (!parser_eat_punct(self, COLLECTIONS_PAIR))
        return collections_bad(TEXT("syntax-collection-key"),
                               format("write a single key without parentheses: `key {}`", first.first),
                               first.second, error);
    struct slice_syntax_span_pair second;
    TRY(parser_field_name(self, &second, error));
    if (parser_at_punct(self, COLLECTIONS_PAIR))
        return parser_err(self, TEXT("syntax-collection-key"),
                          TEXT("a collection key has one field (`key a`) or two (`key (a, b)`)"), error);
    TRY(parser_expect_punct(self, TEXT(")"), &(struct syntax_span){}, error));
    if (slice_equal(first.first, second.first))
        return collections_bad(
            TEXT("syntax-collection-key"),
            format("use two distinct key fields, not `({}, {})`", first.first, second.first), second.second,
            error);
    *out = (struct slice_syntax_span_slice_syntax_span_pair_option_triple){
        first.first, first.second, {true, second}};
    return true;
}

// collections.rs:467-478
// `from <source>(…)`, the authority of a served collection.
static bool parser_served_from(struct parser *self, struct syntax_span_served_from_option_pair *out,
                               struct syntax_error *error) {
    struct syntax_span from;
    TRY(parser_expect_word(self, TEXT("from"), &from, error));
    struct slice_syntax_span_pair source;
    TRY(parser_ident(self, &source, error));
    TRY(parser_expect_punct(self, TEXT("("), &(struct syntax_span){}, error));
    struct expr_list arguments;
    TRY(parser_call_args(self, &arguments, error));
    *out = (struct syntax_span_served_from_option_pair){
        from,
        {true, {.source = source.first, .span = source.second, .arguments = arguments}},
    };
    return true;
}

// collections.rs:481-487
bool collections_bad(struct slice id, struct slice message, struct syntax_span span,
                     struct syntax_error *error) {
    *error = (struct syntax_error){id, message, span};
    return false;
}

// collections.rs:489-497
struct collection_op_option collections_point_operation(struct slice name) {
    if (slice_is(name, "add"))
        return (struct collection_op_option){true, COLLECTION_OP_ADD};
    if (slice_is(name, "put"))
        return (struct collection_op_option){true, COLLECTION_OP_PUT};
    if (slice_is(name, "set"))
        return (struct collection_op_option){true, COLLECTION_OP_SET};
    if (slice_is(name, "remove"))
        return (struct collection_op_option){true, COLLECTION_OP_REMOVE};
    return (struct collection_op_option){};
}
