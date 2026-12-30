// engine/core-plan/src/paint_choices.rs
#include "core-plan.h"

typedef typeof(((struct paint_rows *)0)->parse) choice_parser;

// A word of a choice's text before it is placed in the table, with its index.
struct choice_word {
    struct slice text;
    uint32_t index;
};
LIST(choice_word_list, struct choice_word);

// The parser of a declaration, given to `computed_guarded_forms` with its context.
struct choice_parse {
    struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row,
                                                const struct plan_value *);
};

static struct computed_declaration_option choice_parse_value(void *context, const struct plan *p,
                                                             struct bindings_row b,
                                                             const struct plan_value *v) {
    const struct choice_parse *c = context;
    return c->parse(p, b, v);
}

// `binary_search_by_key` over the numbers. It probes the way Rust does, so that equal keys and unsorted
// rows give the index that Rust gives. `found` tells a match from the place to insert.
static size_t number_search(const struct u64_u32_pair *items, size_t size, uint64_t key, bool *found) {
    if (!size) {
        *found = false;
        return 0;
    }
    size_t base = 0;
    while (size > 1) {
        size_t half = size / 2, mid = base + half;
        if (items[mid].first <= key)
            base = mid;
        size -= half;
    }
    *found = items[base].first == key;
    return *found ? base : base + (items[base].first < key);
}

// `binary_search_by_key` over the words, probed as `number_search` is.
static size_t word_search(const struct choice_word_list *words, struct slice text, bool *found) {
    if (!words->count) {
        *found = false;
        return 0;
    }
    size_t base = 0, size = words->count;
    while (size > 1) {
        size_t half = size / 2, mid = base + half;
        if (slice_compare(words->at[mid].text, text) <= 0)
            base = mid;
        size -= half;
    }
    int order = slice_compare(words->at[base].text, text);
    *found = order == 0;
    return *found ? base : base + (order < 0);
}

// paint_choices.rs:38-43
struct u32_option choice_keys_number(const struct choice_keys *self, const struct choice_choices *range,
                                     double n) {
    struct u64_u32_pair_list numbers =
        SUBLIST(self->numbers, range->num_start, range->num_start + range->num_len);
    bool found;
    size_t at = number_search(numbers.at, numbers.count, double_bits(n), &found);
    if (!found)
        return (struct u32_option){};
    return (struct u32_option){true, numbers.at[at].second};
}

// paint_choices.rs:44-58
struct u32_option choice_keys_string(const struct choice_keys *self, const struct choice_choices *range,
                                     struct slice s) {
    size_t lo = range->str_start, hi = lo + range->str_len;
    while (lo < hi) {
        size_t i = lo + (hi - lo) / 2;
        uint32_t start = i == 0 ? 0 : self->strings.at[i - 1].first;
        struct u32_u32_pair entry = self->strings.at[i];
        int order = slice_compare(slice_range(self->text, start, entry.first), s);
        if (order < 0)
            lo = i + 1;
        else if (order > 0)
            hi = i;
        else
            return (struct u32_option){true, entry.second};
    }
    return (struct u32_option){};
}

// paint_choices.rs:59-65
struct u32_option choice_keys_index(const struct choice_keys *self, const struct choice_choices *range,
                                    const struct plan_value *value) {
    if (value->kind == PLAN_VALUE_OPTION && !value->option)
        return range->none != UINT32_MAX ? (struct u32_option){true, range->none} : (struct u32_option){};
    if (value->kind == PLAN_VALUE_NUMBER)
        return choice_keys_number(self, range, value->number);
    struct slice_option s = plan_value_as_str(value);
    if (!s.some)
        return (struct u32_option){};
    return choice_keys_string(self, range, s.value);
}

// code.rs:393-404 and paint_choices.rs:6-19. The match can set the scheme to one word or clear it.
static struct plan_value_computed_declaration_pair_list_option optional_scheme(const struct plan *p,
                                                                               struct bindings_row b,
                                                                               choice_parser parse) {
    struct plan_value_computed_declaration_pair_list_option result = {};
    if (!bindings_row_is_style(b, GENERATED_STYLE_ID_COLOR_SCHEME))
        return result;
    struct plan_code_option expr = domain_value_expr(p, b);
    if (!expr.some)
        return result;
    auto code = domain_decode(plan_code_at(p, expr.value));
    if (!code.some)
        return result;
    auto arms = keywords_arms(code.value.first, code.value.second);
    if (!arms.some)
        return result;
    struct u64_opcode_u64_triple word = arms.value.second, none = arms.value.third;
    if (word.second == OPCODE_NONE) {
        word = arms.value.third;
        none = arms.value.second;
    }
    if (word.second != OPCODE_STR || none.second != OPCODE_NONE)
        return result;
    struct plan_value_option literal = domain_literal(p, word.second, word.third);
    if (!literal.some)
        return result;
    struct plan_value values[] = {literal.value, {.kind = PLAN_VALUE_OPTION, .option = nullptr}};
    for (size_t i = 0; i < 2; i++) {
        struct computed_declaration_option declaration = parse(p, b, &values[i]);
        if (!declaration.some
            || (declaration.value.kind != COMPUTED_DECLARATION_PAINT
                && declaration.value.kind != COMPUTED_DECLARATION_CLEAR))
            return (struct plan_value_computed_declaration_pair_list_option){};
        PUSH(&result.value, ((struct plan_value_computed_declaration_pair){values[i], declaration.value}));
    }
    result.some = true;
    return result;
}

// paint_choices.rs:66-143
struct choice_choices_core_plan_paint_op_list_pair_option choice_keys_add_selected(
    uint32_t selection, struct choice_keys *self, const struct plan *p, struct bindings_row b,
    choice_parser parse, bool index_literals, uint32_t ops_start) {
    uint32_t none = UINT32_MAX;
    uint32_t num_start = self->numbers.count;
    uint32_t str_start = self->strings.count;
    struct choice_word_list words = {};
    struct computed_declaration_list declarations = {};
    struct choice_parse parser = {parse};
    struct plan_value_computed_declaration_pair_list_option forms =
        computed_guarded_forms(selection, p, b, choice_parse_value, &parser);
    if (!forms.some && (selection & OPTIONAL_SCHEME))
        forms = optional_scheme(p, b, parse);
    if (!forms.some)
        return (struct choice_choices_core_plan_paint_op_list_pair_option){};
    struct plan_value_computed_declaration_pair_list pairs = forms.value;
    EACH (pair, pairs) {
        size_t at = 0;
        while (at < declarations.count && !computed_declaration_equal(&declarations.at[at], &pair->second))
            at++;
        if (at == declarations.count)
            PUSH(&declarations, computed_declaration_clone(&pair->second));
        if (!index_literals)
            continue;
        uint32_t i = at;
        const struct plan_value *v = &pair->first;
        if (v->kind == PLAN_VALUE_OPTION && !v->option) {
            none = i;
            continue;
        }
        if (v->kind == PLAN_VALUE_NUMBER) {
            PUSH(&self->numbers, {double_bits(v->number), i});
            continue;
        }
        struct slice_option raw = plan_value_as_str(v);
        if (!raw.some)
            return (struct choice_choices_core_plan_paint_op_list_pair_option){};
        bool found;
        size_t at_word = word_search(&words, raw.value, &found);
        if (found)
            words.at[at_word].index = i;
        else
            INSERT(&words, at_word, ((struct choice_word){raw.value, i}));
        struct u8_slice_pair_option token = theme_paint_token(p, b.id, raw.value);
        if (!token.some)
            continue;
        struct literal_literal lit = theme_literal(token.value, theme_takes_number(b.id));
        if (lit.kind == LITERAL_LITERAL_NUMBER) {
            size_t at_number = number_search(self->numbers.at + num_start, self->numbers.count - num_start,
                                             double_bits(lit.number), &found);
            if (!found)
                INSERT(&self->numbers, num_start + at_number,
                       ((struct u64_u32_pair){double_bits(lit.number), i}));
        } else {
            size_t at_resolved = word_search(&words, token.value.second, &found);
            if (!found)
                INSERT(&words, at_resolved, ((struct choice_word){token.value.second, i}));
        }
    }
    struct builder text = {};
    put(&text, self->text);
    uint32_t end = self->text.length;
    EACH (word, words) {
        put(&text, word->text);
        end += word->text.length;
        PUSH(&self->strings, {end, word->index});
    }
    self->text = built(&text);
    struct core_plan_paint_op_list ops = {};
    EACH (declaration, declarations) {
        struct core_plan_paint_op_option op = core_plan_paint_op_from(*declaration);
        if (!op.some)
            return (struct choice_choices_core_plan_paint_op_list_pair_option){};
        PUSH(&ops, op.value);
    }
    if (ops_start > UINT32_MAX - ops.count)
        return (struct choice_choices_core_plan_paint_op_list_pair_option){};
    struct choice_choices choices = {
        .none = none,
        .ops = {ops_start, ops_start + ops.count},
        .num_len = self->numbers.count - num_start,
        .num_start = num_start,
        .str_start = str_start,
        .str_len = self->strings.count - str_start,
    };
    return (struct choice_choices_core_plan_paint_op_list_pair_option){true, {choices, ops}};
}

struct choice_choices_core_plan_paint_op_list_pair_option choice_keys_add(
    struct choice_keys *self, const struct plan *p, struct bindings_row b, choice_parser parse,
    bool index_literals, uint32_t ops_start) {
    return choice_keys_add_selected(LINKS_GUARD_CALLS, self, p, b, parse, index_literals, ops_start);
}

// paint_choices.rs:159-197
bool dynamic_choice_publish(const struct dynamic_choice *self, const struct plan_value *value,
                            struct style_write write, struct core_fault *error) {
    if (write.field.kind != PROPERTIES_FIELD_HOST_STYLE) {
        *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
        return false;
    }
    if (!write.paint) {
        *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
        return false;
    }
    uint16_t ordinal = write.field.host_style;
    struct paint_field_option kind = paint_inline_kind(ordinal);
    if (kind.some)
        return paint_rows_publish_inline(
            write.paint, write.plan, self->value, ordinal, kind.value, value, write.turn, write.site,
            (struct slice_list_mut_u32_pair_option){true, {write.journal, write.view}}, error);
    struct u32_option idx = paint_rows_intern_binding(write.paint, write.plan, self->value, value);
    if (!idx.some) {
#if EXACT_ANDROID_CANVAS
        // A colour that the canvas cannot read is cleared, with a note in the journal.
        struct generated_style_id_option id = bindings_row_style_id(self->value);
        if (id.some
            && (generated_style_id_codec(id.value) == STYLE_CODEC_COLOR_VALUE
                || generated_style_id_codec(id.value) == STYLE_CODEC_KEYWORD_COLOR
                || generated_style_id_codec(id.value) == STYLE_CODEC_PAINT)
            && plan_value_as_str(value).some && !core_turn_read(write.turn, write.site).some) {
            PUSH(write.journal, format("view {}: invalid {} colour, declaration cleared", write.view,
                                       generated_style_id_name(id.value)));
            return core_turn_clear_style_choice(write.turn, write.site, ordinal, error);
        }
#endif
        *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
        return false;
    }
    return core_turn_set_style_choice(write.turn, write.site, ordinal, idx.value, error);
}
