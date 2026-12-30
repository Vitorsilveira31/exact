// Copies, equality and order of the types of layout.h.
#include "layout.h"

struct authored_percentage authored_percentage_clone(struct authored_percentage x) {
    return x;
}
bool authored_percentage_equal(struct authored_percentage a, struct authored_percentage b) {
    return a.coeff_lo == b.coeff_lo && a.coeff_hi == b.coeff_hi && a.exponent == b.exponent;
}
int authored_percentage_compare(struct authored_percentage a, struct authored_percentage b) {
    int order = (a.coeff_lo > b.coeff_lo) - (a.coeff_lo < b.coeff_lo);
    if (!order) order = (a.coeff_hi > b.coeff_hi) - (a.coeff_hi < b.coeff_hi);
    return order ? order : (a.exponent > b.exponent) - (a.exponent < b.exponent);
}
struct calc_expression calc_expression_clone(struct calc_expression x) {
    return x;
}
bool calc_expression_equal(struct calc_expression a, struct calc_expression b) {
    return a.px == b.px && a.fraction == b.fraction && authored_percentage_equal(a.percent, b.percent);
}
int calc_expression_compare(struct calc_expression a, struct calc_expression b) {
    int order = (a.px > b.px) - (a.px < b.px);
    if (!order) order = (a.fraction > b.fraction) - (a.fraction < b.fraction);
    return order ? order : authored_percentage_compare(a.percent, b.percent);
}
struct operation operation_clone(struct operation x) {
    return x;
}
bool operation_equal(struct operation a, struct operation b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case OPERATION_FUNCTION:
        return a.function == b.function;
    case OPERATION_BINARY:
        return a.binary == b.binary;
    default:
        return true;
    }
}
int operation_compare(struct operation a, struct operation b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case OPERATION_FUNCTION: {
        return (a.function > b.function) - (a.function < b.function);
    }
    case OPERATION_BINARY: {
        return (a.binary > b.binary) - (a.binary < b.binary);
    }
    default:
        return 0;
    }
}
struct calc_value_list calc_value_list_clone(struct calc_value_list x) {
    struct calc_value_list copy = COPY(x);
    EACH (item, copy) *item = calc_value_clone(item);
    return copy;
}
bool calc_value_list_equal(struct calc_value_list a, struct calc_value_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(calc_value_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int calc_value_list_compare(struct calc_value_list a, struct calc_value_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = calc_value_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct calculation_calc_comparison calculation_calc_comparison_clone(const struct calculation_calc_comparison *x) {
    struct calculation_calc_comparison copy = *x;
    copy.arguments = calc_value_list_clone(copy.arguments);
    return copy;
}
bool calculation_calc_comparison_equal(const struct calculation_calc_comparison *a, const struct calculation_calc_comparison *b) {
    return operation_equal(a->operation, b->operation) && a->length_power == b->length_power && calc_value_list_equal(a->arguments, b->arguments) && a->nodes == b->nodes;
}
int calculation_calc_comparison_compare(const struct calculation_calc_comparison *a, const struct calculation_calc_comparison *b) {
    int order = operation_compare(a->operation, b->operation);
    if (!order) order = (a->length_power > b->length_power) - (a->length_power < b->length_power);
    if (!order) order = calc_value_list_compare(a->arguments, b->arguments);
    return order ? order : (a->nodes > b->nodes) - (a->nodes < b->nodes);
}
struct calc_value calc_value_clone(const struct calc_value *x) {
    struct calc_value copy = *x;
    switch (copy.kind) {
    case CALC_VALUE_COMPARE:
        copy.compare = calculation_calc_comparison_clone(&copy.compare);
        break;
    default:
        break;
    }
    return copy;
}
bool calc_value_equal(const struct calc_value *a, const struct calc_value *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CALC_VALUE_LINEAR:
        return calc_expression_equal(a->linear, b->linear);
    case CALC_VALUE_NUMBER:
        return a->number == b->number;
    case CALC_VALUE_COMPARE:
        return calculation_calc_comparison_equal(&a->compare, &b->compare);
    default:
        return true;
    }
}
int calc_value_compare(const struct calc_value *a, const struct calc_value *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CALC_VALUE_LINEAR: {
        return calc_expression_compare(a->linear, b->linear);
    }
    case CALC_VALUE_NUMBER: {
        return (a->number > b->number) - (a->number < b->number);
    }
    case CALC_VALUE_COMPARE: {
        return calculation_calc_comparison_compare(&a->compare, &b->compare);
    }
    default:
        return 0;
    }
}
struct fragment_id fragment_id_clone(struct fragment_id x) {
    return x;
}
bool fragment_id_equal(struct fragment_id a, struct fragment_id b) {
    return a.value == b.value;
}
int fragment_id_compare(struct fragment_id a, struct fragment_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct placed_child placed_child_clone(struct placed_child x) {
    return x;
}
bool placed_child_equal(struct placed_child a, struct placed_child b) {
    return layout_point_equal(a.offset, b.offset) && fragment_id_equal(a.fragment, b.fragment);
}
int placed_child_compare(struct placed_child a, struct placed_child b) {
    int order = layout_point_compare(a.offset, b.offset);
    return order ? order : fragment_id_compare(a.fragment, b.fragment);
}
struct placed_child_list placed_child_list_clone(struct placed_child_list x) {
    struct placed_child_list copy = COPY(x);
    return copy;
}
bool placed_child_list_equal(struct placed_child_list a, struct placed_child_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(placed_child_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int placed_child_list_compare(struct placed_child_list a, struct placed_child_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = placed_child_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
int child_list_chunk_compare(const struct child_list_chunk *a, const struct child_list_chunk *b) {
    int order = placed_child_list_compare(a->values, b->values);
    if (!order) order = (!a->arena || !b->arena ? !!a->arena - !!b->arena : fragment_storage_compare(a->arena, b->arena));
    return order ? order : (a->owners > b->owners) - (a->owners < b->owners);
}
struct placed_child_x4 placed_child_x4_clone(const struct placed_child_x4 *x) {
    return *x;
}
bool placed_child_x4_equal(const struct placed_child_x4 *a, const struct placed_child_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(placed_child_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int placed_child_x4_compare(const struct placed_child_x4 *a, const struct placed_child_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = placed_child_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct child_list_chunks child_list_chunks_clone(const struct child_list_chunks *x) {
    struct child_list_chunks copy = *x;
    switch (copy.kind) {
    case CHILD_LIST_CHUNKS_INLINE:
        copy.inline_.arena = SHARE(copy.inline_.arena);
        break;
    case CHILD_LIST_CHUNKS_ONE:
        copy.one.chunk = SHARE(copy.one.chunk);
        break;
    case CHILD_LIST_CHUNKS_MANY:
        copy.many.chunks = SHARE(copy.many.chunks);
        break;
    default:
        break;
    }
    return copy;
}
bool child_list_chunks_equal(const struct child_list_chunks *a, const struct child_list_chunks *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CHILD_LIST_CHUNKS_EMPTY:
        return a->empty.hint == b->empty.hint;
    case CHILD_LIST_CHUNKS_INLINE:
        return a->inline_.len == b->inline_.len && a->inline_.state == b->inline_.state && a->inline_.hint == b->inline_.hint && (a->inline_.arena == b->inline_.arena || (a->inline_.arena && b->inline_.arena && fragment_storage_equal(a->inline_.arena, b->inline_.arena))) && placed_child_x4_equal(&a->inline_.buf, &b->inline_.buf);
    case CHILD_LIST_CHUNKS_ONE:
        return a->one.held == b->one.held && a->one.hint == b->one.hint && (a->one.chunk == b->one.chunk || (a->one.chunk && b->one.chunk && child_list_chunk_equal((struct child_list_chunk *)a->one.chunk, (struct child_list_chunk *)b->one.chunk)));
    case CHILD_LIST_CHUNKS_MANY:
        return a->many.held == b->many.held && a->many.hint == b->many.hint && a->many.len == b->many.len && (a->many.chunks == b->many.chunks || (a->many.chunks && b->many.chunks && child_list_chunk_shared_list_equal((*a->many.chunks), (*b->many.chunks))));
    default:
        return true;
    }
}
int child_list_chunks_compare(const struct child_list_chunks *a, const struct child_list_chunks *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CHILD_LIST_CHUNKS_EMPTY: {
        return (a->empty.hint > b->empty.hint) - (a->empty.hint < b->empty.hint);
    }
    case CHILD_LIST_CHUNKS_INLINE: {
        int order = (a->inline_.len > b->inline_.len) - (a->inline_.len < b->inline_.len);
        if (!order) order = (a->inline_.state > b->inline_.state) - (a->inline_.state < b->inline_.state);
        if (!order) order = (a->inline_.hint > b->inline_.hint) - (a->inline_.hint < b->inline_.hint);
        if (!order) order = (!a->inline_.arena || !b->inline_.arena ? !!a->inline_.arena - !!b->inline_.arena : fragment_storage_compare(a->inline_.arena, b->inline_.arena));
        return order ? order : placed_child_x4_compare(&a->inline_.buf, &b->inline_.buf);
    }
    case CHILD_LIST_CHUNKS_ONE: {
        int order = (a->one.held > b->one.held) - (a->one.held < b->one.held);
        if (!order) order = (a->one.hint > b->one.hint) - (a->one.hint < b->one.hint);
        return order ? order : (!a->one.chunk || !b->one.chunk ? !!a->one.chunk - !!b->one.chunk : child_list_chunk_compare(a->one.chunk, b->one.chunk));
    }
    case CHILD_LIST_CHUNKS_MANY: {
        int order = (a->many.held > b->many.held) - (a->many.held < b->many.held);
        if (!order) order = (a->many.hint > b->many.hint) - (a->many.hint < b->many.hint);
        if (!order) order = (a->many.len > b->many.len) - (a->many.len < b->many.len);
        return order ? order : (!a->many.chunks || !b->many.chunks ? !!a->many.chunks - !!b->many.chunks : child_list_chunk_shared_list_compare((*a->many.chunks), (*b->many.chunks)));
    }
    default:
        return 0;
    }
}
int child_list_compare(const struct child_list *a, const struct child_list *b) {
    return child_list_chunks_compare(&a->value, &b->value);
}
struct child_list_chunk_shared_list child_list_chunk_shared_list_clone(struct child_list_chunk_shared_list x) {
    struct child_list_chunk_shared_list copy = COPY(x);
    EACH (item, copy) *item = SHARE((*item));
    return copy;
}
bool child_list_chunk_shared_list_equal(struct child_list_chunk_shared_list a, struct child_list_chunk_shared_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && child_list_chunk_equal((struct child_list_chunk *)a.at[i], (struct child_list_chunk *)b.at[i]))))) return false;
    return true;
}
int child_list_chunk_shared_list_compare(struct child_list_chunk_shared_list a, struct child_list_chunk_shared_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : child_list_chunk_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct child_iter_inner child_iter_inner_clone(const struct child_iter_inner *x) {
    struct child_iter_inner copy = *x;
    switch (copy.kind) {
    case CHILD_ITER_INNER_SLICE:
        copy.slice = placed_child_list_clone(copy.slice);
        break;
    case CHILD_ITER_INNER_MANY:
        copy.many.chunks = child_list_chunk_shared_list_clone(copy.many.chunks);
        copy.many.current = placed_child_list_clone(copy.many.current);
        break;
    default:
        break;
    }
    return copy;
}
bool child_iter_inner_equal(const struct child_iter_inner *a, const struct child_iter_inner *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CHILD_ITER_INNER_SLICE:
        return placed_child_list_equal(a->slice, b->slice);
    case CHILD_ITER_INNER_MANY:
        return child_list_chunk_shared_list_equal(a->many.chunks, b->many.chunks) && placed_child_list_equal(a->many.current, b->many.current);
    default:
        return true;
    }
}
int child_iter_inner_compare(const struct child_iter_inner *a, const struct child_iter_inner *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CHILD_ITER_INNER_SLICE: {
        return placed_child_list_compare(a->slice, b->slice);
    }
    case CHILD_ITER_INNER_MANY: {
        int order = child_list_chunk_shared_list_compare(a->many.chunks, b->many.chunks);
        return order ? order : placed_child_list_compare(a->many.current, b->many.current);
    }
    default:
        return 0;
    }
}
struct child_iter child_iter_clone(const struct child_iter *x) {
    struct child_iter copy = *x;
    copy.value = child_iter_inner_clone(&copy.value);
    return copy;
}
bool child_iter_equal(const struct child_iter *a, const struct child_iter *b) {
    return child_iter_inner_equal(&a->value, &b->value);
}
int child_iter_compare(const struct child_iter *a, const struct child_iter *b) {
    return child_iter_inner_compare(&a->value, &b->value);
}
struct released_chunks released_chunks_clone(const struct released_chunks *x) {
    struct released_chunks copy = *x;
    switch (copy.kind) {
    case RELEASED_CHUNKS_ONE:
        copy.one = SHARE(copy.one);
        break;
    case RELEASED_CHUNKS_MANY:
        copy.many = SHARE(copy.many);
        break;
    default:
        break;
    }
    return copy;
}
bool released_chunks_equal(const struct released_chunks *a, const struct released_chunks *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case RELEASED_CHUNKS_ONE:
        return (a->one == b->one || (a->one && b->one && child_list_chunk_equal((struct child_list_chunk *)a->one, (struct child_list_chunk *)b->one)));
    case RELEASED_CHUNKS_MANY:
        return (a->many == b->many || (a->many && b->many && child_list_chunk_shared_list_equal((*a->many), (*b->many))));
    default:
        return true;
    }
}
int released_chunks_compare(const struct released_chunks *a, const struct released_chunks *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case RELEASED_CHUNKS_ONE: {
        return (!a->one || !b->one ? !!a->one - !!b->one : child_list_chunk_compare(a->one, b->one));
    }
    case RELEASED_CHUNKS_MANY: {
        return (!a->many || !b->many ? !!a->many - !!b->many : child_list_chunk_shared_list_compare((*a->many), (*b->many)));
    }
    default:
        return 0;
    }
}
struct released released_clone(const struct released *x) {
    struct released copy = *x;
    copy.chunks = released_chunks_clone(&copy.chunks);
    return copy;
}
bool released_equal(const struct released *a, const struct released *b) {
    return released_chunks_equal(&a->chunks, &b->chunks) && a->len == b->len;
}
int released_compare(const struct released *a, const struct released *b) {
    int order = released_chunks_compare(&a->chunks, &b->chunks);
    return order ? order : (a->len > b->len) - (a->len < b->len);
}
struct placed_children placed_children_clone(const struct placed_children *x) {
    struct placed_children copy = *x;
    copy.list = child_list_clone(&copy.list);
    return copy;
}
bool placed_children_equal(const struct placed_children *a, const struct placed_children *b) {
    return (a->arena == b->arena || (a->arena && b->arena && fragment_arena_equal(a->arena, b->arena))) && child_list_equal(&a->list, &b->list);
}
int placed_children_compare(const struct placed_children *a, const struct placed_children *b) {
    int order = (!a->arena || !b->arena ? !!a->arena - !!b->arena : fragment_arena_compare(a->arena, b->arena));
    return order ? order : child_list_compare(&a->list, &b->list);
}
struct node_key node_key_clone(struct node_key x) {
    return x;
}
bool node_key_equal(struct node_key a, struct node_key b) {
    return a.index == b.index && a.generation == b.generation;
}
int node_key_compare(struct node_key a, struct node_key b) {
    int order = (a.index > b.index) - (a.index < b.index);
    return order ? order : (a.generation > b.generation) - (a.generation < b.generation);
}
struct env_revision env_revision_clone(struct env_revision x) {
    return x;
}
bool env_revision_equal(struct env_revision a, struct env_revision b) {
    return a.value == b.value;
}
int env_revision_compare(struct env_revision a, struct env_revision b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct absolute_parent absolute_parent_clone(const struct absolute_parent *x) {
    return *x;
}
bool absolute_parent_equal(const struct absolute_parent *a, const struct absolute_parent *b) {
    return node_key_equal(a->node, b->node) && a->solver == b->solver && u64_bool_pair_equal(a->run, b->run) && env_revision_equal(a->env, b->env) && layout_rect_equal(a->containing_block, b->containing_block);
}
int absolute_parent_compare(const struct absolute_parent *a, const struct absolute_parent *b) {
    int order = node_key_compare(a->node, b->node);
    if (!order) order = (a->solver > b->solver) - (a->solver < b->solver);
    if (!order) order = u64_bool_pair_compare(a->run, b->run);
    if (!order) order = env_revision_compare(a->env, b->env);
    return order ? order : layout_rect_compare(a->containing_block, b->containing_block);
}
struct definite definite_clone(struct definite x) {
    return x;
}
bool definite_equal(struct definite a, struct definite b) {
    return a.value == b.value;
}
int definite_compare(struct definite a, struct definite b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct layout_unit_definite_pair layout_unit_definite_pair_clone(struct layout_unit_definite_pair x) {
    return x;
}
bool layout_unit_definite_pair_equal(struct layout_unit_definite_pair a, struct layout_unit_definite_pair b) {
    return layout_unit_equal(a.first, b.first) && definite_equal(a.second, b.second);
}
int layout_unit_definite_pair_compare(struct layout_unit_definite_pair a, struct layout_unit_definite_pair b) {
    int order = layout_unit_compare(a.first, b.first);
    return order ? order : definite_compare(a.second, b.second);
}
struct layout_unit_definite_pair_option layout_unit_definite_pair_option_clone(struct layout_unit_definite_pair_option x) {
    return x;
}
bool layout_unit_definite_pair_option_equal(struct layout_unit_definite_pair_option a, struct layout_unit_definite_pair_option b) {
    return a.some == b.some && (!a.some || layout_unit_definite_pair_equal(a.value, b.value));
}
int layout_unit_definite_pair_option_compare(struct layout_unit_definite_pair_option a, struct layout_unit_definite_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_unit_definite_pair_compare(a.value, b.value);
}
struct layout_unit_definite_pair_option_x2 layout_unit_definite_pair_option_x2_clone(const struct layout_unit_definite_pair_option_x2 *x) {
    return *x;
}
bool layout_unit_definite_pair_option_x2_equal(const struct layout_unit_definite_pair_option_x2 *a, const struct layout_unit_definite_pair_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(layout_unit_definite_pair_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int layout_unit_definite_pair_option_x2_compare(const struct layout_unit_definite_pair_option_x2 *a, const struct layout_unit_definite_pair_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = layout_unit_definite_pair_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct margin_strut margin_strut_clone(struct margin_strut x) {
    return x;
}
bool margin_strut_equal(struct margin_strut a, struct margin_strut b) {
    return layout_unit_equal(a.positive, b.positive) && layout_unit_equal(a.negative, b.negative);
}
int margin_strut_compare(struct margin_strut a, struct margin_strut b) {
    int order = layout_unit_compare(a.positive, b.positive);
    return order ? order : layout_unit_compare(a.negative, b.negative);
}
struct exclusion_space_id exclusion_space_id_clone(struct exclusion_space_id x) {
    return x;
}
bool exclusion_space_id_equal(struct exclusion_space_id a, struct exclusion_space_id b) {
    return a.value == b.value;
}
int exclusion_space_id_compare(struct exclusion_space_id a, struct exclusion_space_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct exclusion_space_id_option exclusion_space_id_option_clone(struct exclusion_space_id_option x) {
    return x;
}
bool exclusion_space_id_option_equal(struct exclusion_space_id_option a, struct exclusion_space_id_option b) {
    return a.some == b.some && (!a.some || exclusion_space_id_equal(a.value, b.value));
}
int exclusion_space_id_option_compare(struct exclusion_space_id_option a, struct exclusion_space_id_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return exclusion_space_id_compare(a.value, b.value);
}
struct break_rules break_rules_clone(struct break_rules x) {
    return x;
}
bool break_rules_equal(struct break_rules a, struct break_rules b) {
    return a.value == b.value;
}
int break_rules_compare(struct break_rules a, struct break_rules b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct fragmentainer fragmentainer_clone(struct fragmentainer x) {
    return x;
}
bool fragmentainer_equal(struct fragmentainer a, struct fragmentainer b) {
    return layout_unit_equal(a.available_block, b.available_block) && break_rules_equal(a.break_rules, b.break_rules);
}
int fragmentainer_compare(struct fragmentainer a, struct fragmentainer b) {
    int order = layout_unit_compare(a.available_block, b.available_block);
    return order ? order : break_rules_compare(a.break_rules, b.break_rules);
}
struct fragmentainer_option fragmentainer_option_clone(struct fragmentainer_option x) {
    return x;
}
bool fragmentainer_option_equal(struct fragmentainer_option a, struct fragmentainer_option b) {
    return a.some == b.some && (!a.some || fragmentainer_equal(a.value, b.value));
}
int fragmentainer_option_compare(struct fragmentainer_option a, struct fragmentainer_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fragmentainer_compare(a.value, b.value);
}
struct break_token_id break_token_id_clone(struct break_token_id x) {
    return x;
}
bool break_token_id_equal(struct break_token_id a, struct break_token_id b) {
    return a.value == b.value;
}
int break_token_id_compare(struct break_token_id a, struct break_token_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct break_token_id_option break_token_id_option_clone(struct break_token_id_option x) {
    return x;
}
bool break_token_id_option_equal(struct break_token_id_option a, struct break_token_id_option b) {
    return a.some == b.some && (!a.some || break_token_id_equal(a.value, b.value));
}
int break_token_id_option_compare(struct break_token_id_option a, struct break_token_id_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return break_token_id_compare(a.value, b.value);
}
struct writing writing_clone(struct writing x) {
    return x;
}
bool writing_equal(struct writing a, struct writing b) {
    return a.mode == b.mode && a.direction == b.direction;
}
int writing_compare(struct writing a, struct writing b) {
    int order = (a.mode > b.mode) - (a.mode < b.mode);
    return order ? order : (a.direction > b.direction) - (a.direction < b.direction);
}
struct constraint_space constraint_space_clone(const struct constraint_space *x) {
    return *x;
}
int constraint_space_compare(const struct constraint_space *a, const struct constraint_space *b) {
    int order = available_x2_compare(&a->available, &b->available);
    if (!order) order = layout_unit_definite_pair_option_x2_compare(&a->fixed, &b->fixed);
    if (!order) order = layout_unit_option_x2_compare(&a->percent_basis, &b->percent_basis);
    if (!order) order = layout_unit_option_x2_compare(&a->stretch_fit, &b->stretch_fit);
    if (!order) order = (a->orthogonal_flow > b->orthogonal_flow) - (a->orthogonal_flow < b->orthogonal_flow);
    if (!order) order = (a->auto_inline > b->auto_inline) - (a->auto_inline < b->auto_inline);
    if (!order) order = bool_x2_compare(&a->ignore_own_size, &b->ignore_own_size);
    if (!order) order = bool_x2_compare(&a->ignore_own_bounds, &b->ignore_own_bounds);
    if (!order) order = (a->layout_root > b->layout_root) - (a->layout_root < b->layout_root);
    if (!order) order = (a->new_formatting_context > b->new_formatting_context) - (a->new_formatting_context < b->new_formatting_context);
    if (!order) order = (a->leading_margin_only > b->leading_margin_only) - (a->leading_margin_only < b->leading_margin_only);
    if (!order) order = layout_unit_compare(a->margin_origin, b->margin_origin);
    if (!order) order = (a->adjoining_floats > b->adjoining_floats) - (a->adjoining_floats < b->adjoining_floats);
    if (!order) order = margin_strut_compare(a->margin_strut, b->margin_strut);
    if (!order) order = layout_point_option_compare(a->bfc_offset, b->bfc_offset);
    if (!order) order = layout_unit_option_compare(a->clearance_floor, b->clearance_floor);
    if (!order) order = exclusion_space_id_option_compare(a->exclusions, b->exclusions);
    if (!order) order = fragmentainer_option_compare(a->fragmentainer, b->fragmentainer);
    if (!order) order = break_token_id_option_compare(a->incoming_break, b->incoming_break);
    if (!order) order = writing_compare(a->writing, b->writing);
    return order ? order : env_revision_compare(a->env, b->env);
}
struct constraint_space constraint_space_default(void) {
    return (struct constraint_space){.available = {.at = {{AVAILABLE_MAX_CONTENT}, {AVAILABLE_MAX_CONTENT}}}};
}
struct static_alignment_x2 static_alignment_x2_clone(const struct static_alignment_x2 *x) {
    return *x;
}
bool static_alignment_x2_equal(const struct static_alignment_x2 *a, const struct static_alignment_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int static_alignment_x2_compare(const struct static_alignment_x2 *a, const struct static_alignment_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct static_position_rect static_position_rect_clone(struct static_position_rect x) {
    return x;
}
bool static_position_rect_equal(struct static_position_rect a, struct static_position_rect b) {
    return layout_size_equal(a.size, b.size) && static_alignment_x2_equal(&a.align, &b.align);
}
int static_position_rect_compare(struct static_position_rect a, struct static_position_rect b) {
    int order = layout_size_compare(a.size, b.size);
    return order ? order : static_alignment_x2_compare(&a.align, &b.align);
}
struct static_position_rect_option static_position_rect_option_clone(struct static_position_rect_option x) {
    return x;
}
bool static_position_rect_option_equal(struct static_position_rect_option a, struct static_position_rect_option b) {
    return a.some == b.some && (!a.some || static_position_rect_equal(a.value, b.value));
}
int static_position_rect_option_compare(struct static_position_rect_option a, struct static_position_rect_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return static_position_rect_compare(a.value, b.value);
}
struct positioning_container positioning_container_clone(const struct positioning_container *x) {
    return *x;
}
bool positioning_container_equal(const struct positioning_container *a, const struct positioning_container *b) {
    return layout_rect_equal(a->padding_box, b->padding_box) && writing_equal(a->writing, b->writing) && bool_x2_option_equal(a->scrolls, b->scrolls);
}
int positioning_container_compare(const struct positioning_container *a, const struct positioning_container *b) {
    int order = layout_rect_compare(a->padding_box, b->padding_box);
    if (!order) order = writing_compare(a->writing, b->writing);
    return order ? order : bool_x2_option_compare(a->scrolls, b->scrolls);
}
struct positioning_container_option positioning_container_option_clone(struct positioning_container_option x) {
    return x;
}
bool positioning_container_option_equal(struct positioning_container_option a, struct positioning_container_option b) {
    return a.some == b.some && (!a.some || positioning_container_equal(&a.value, &b.value));
}
int positioning_container_option_compare(struct positioning_container_option a, struct positioning_container_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return positioning_container_compare(&a.value, &b.value);
}
struct out_of_flow out_of_flow_clone(const struct out_of_flow *x) {
    return *x;
}
bool out_of_flow_equal(const struct out_of_flow *a, const struct out_of_flow *b) {
    return node_key_equal(a->node, b->node) && layout_point_equal(a->static_position, b->static_position) && writing_equal(a->static_writing, b->static_writing) && static_position_rect_option_equal(a->static_rect, b->static_rect) && positioning_container_option_equal(a->containing_block, b->containing_block);
}
int out_of_flow_compare(const struct out_of_flow *a, const struct out_of_flow *b) {
    int order = node_key_compare(a->node, b->node);
    if (!order) order = layout_point_compare(a->static_position, b->static_position);
    if (!order) order = writing_compare(a->static_writing, b->static_writing);
    if (!order) order = static_position_rect_option_compare(a->static_rect, b->static_rect);
    return order ? order : positioning_container_option_compare(a->containing_block, b->containing_block);
}
struct absolute_box absolute_box_clone(const struct absolute_box *x) {
    return *x;
}
bool absolute_box_equal(const struct absolute_box *a, const struct absolute_box *b) {
    return constraint_space_equal(&a->space, &b->space) && layout_unit_x2_equal(&a->room, &b->room) && a->shrinks == b->shrinks && layout_unit_option_x4_equal(&a->insets, &b->insets) && layout_unit_x4_equal(&a->margin, &b->margin) && bool_x4_equal(&a->auto_margin, &b->auto_margin) && layout_sides_equal(a->padding, b->padding) && layout_unit_x2_equal(&a->edges, &b->edges) && out_of_flow_equal(&a->static_entry, &b->static_entry);
}
int absolute_box_compare(const struct absolute_box *a, const struct absolute_box *b) {
    int order = constraint_space_compare(&a->space, &b->space);
    if (!order) order = layout_unit_x2_compare(&a->room, &b->room);
    if (!order) order = (a->shrinks > b->shrinks) - (a->shrinks < b->shrinks);
    if (!order) order = layout_unit_option_x4_compare(&a->insets, &b->insets);
    if (!order) order = layout_unit_x4_compare(&a->margin, &b->margin);
    if (!order) order = bool_x4_compare(&a->auto_margin, &b->auto_margin);
    if (!order) order = layout_sides_compare(a->padding, b->padding);
    if (!order) order = layout_unit_x2_compare(&a->edges, &b->edges);
    return order ? order : out_of_flow_compare(&a->static_entry, &b->static_entry);
}
struct baselines baselines_clone(struct baselines x) {
    return x;
}
bool baselines_equal(struct baselines a, struct baselines b) {
    return layout_unit_option_equal(a.first, b.first) && layout_unit_option_equal(a.last, b.last);
}
int baselines_compare(struct baselines a, struct baselines b) {
    int order = layout_unit_option_compare(a.first, b.first);
    return order ? order : layout_unit_option_compare(a.last, b.last);
}
struct child_summary child_summary_clone(const struct child_summary *x) {
    return *x;
}
bool child_summary_equal(const struct child_summary *a, const struct child_summary *b) {
    return layout_size_equal(a->size, b->size) && layout_rect_equal(a->overflow, b->overflow) && baselines_equal(a->baselines, b->baselines) && a->self_collapsing == b->self_collapsing && margin_strut_equal(a->end_margin_strut, b->end_margin_strut) && layout_unit_option_equal(a->bfc_block_offset, b->bfc_block_offset) && a->proof == b->proof;
}
int child_summary_compare(const struct child_summary *a, const struct child_summary *b) {
    int order = layout_size_compare(a->size, b->size);
    if (!order) order = layout_rect_compare(a->overflow, b->overflow);
    if (!order) order = baselines_compare(a->baselines, b->baselines);
    if (!order) order = (a->self_collapsing > b->self_collapsing) - (a->self_collapsing < b->self_collapsing);
    if (!order) order = margin_strut_compare(a->end_margin_strut, b->end_margin_strut);
    if (!order) order = layout_unit_option_compare(a->bfc_block_offset, b->bfc_block_offset);
    return order ? order : (a->proof > b->proof) - (a->proof < b->proof);
}
struct child_summary child_summary_default(void) {
    return (struct child_summary){.proof = HEIGHT_PROOF_UNPROVED};
}
struct space_id space_id_clone(struct space_id x) {
    return x;
}
bool space_id_equal(struct space_id a, struct space_id b) {
    return u64_x4_equal(&a.value, &b.value);
}
int space_id_compare(struct space_id a, struct space_id b) {
    return u64_x4_compare(&a.value, &b.value);
}
struct epoch epoch_clone(struct epoch x) {
    return x;
}
bool epoch_equal(struct epoch a, struct epoch b) {
    return a.value == b.value;
}
int epoch_compare(struct epoch a, struct epoch b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct space_id_epoch_pair space_id_epoch_pair_clone(const struct space_id_epoch_pair *x) {
    return *x;
}
bool space_id_epoch_pair_equal(const struct space_id_epoch_pair *a, const struct space_id_epoch_pair *b) {
    return space_id_equal(a->first, b->first) && epoch_equal(a->second, b->second);
}
int space_id_epoch_pair_compare(const struct space_id_epoch_pair *a, const struct space_id_epoch_pair *b) {
    int order = space_id_compare(a->first, b->first);
    return order ? order : epoch_compare(a->second, b->second);
}
struct lines_id lines_id_clone(struct lines_id x) {
    return x;
}
bool lines_id_equal(struct lines_id a, struct lines_id b) {
    return a.value == b.value;
}
int lines_id_compare(struct lines_id a, struct lines_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct lines_id_option lines_id_option_clone(struct lines_id_option x) {
    return x;
}
bool lines_id_option_equal(struct lines_id_option a, struct lines_id_option b) {
    return a.some == b.some && (!a.some || lines_id_equal(a.value, b.value));
}
int lines_id_option_compare(struct lines_id_option a, struct lines_id_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return lines_id_compare(a.value, b.value);
}
struct out_of_flows out_of_flows_clone(const struct out_of_flows *x) {
    struct out_of_flows copy = *x;
    copy.value = copy.value ? BOX(out_of_flow_list_clone(*copy.value)) : nullptr;
    return copy;
}
bool out_of_flows_equal(const struct out_of_flows *a, const struct out_of_flows *b) {
    return (a->value == b->value || (a->value && b->value && out_of_flow_list_equal((*a->value), (*b->value))));
}
int out_of_flows_compare(const struct out_of_flows *a, const struct out_of_flows *b) {
    return (!a->value || !b->value ? !!a->value - !!b->value : out_of_flow_list_compare((*a->value), (*b->value)));
}
struct estimate_revision estimate_revision_clone(struct estimate_revision x) {
    return x;
}
bool estimate_revision_equal(struct estimate_revision a, struct estimate_revision b) {
    return a.value == b.value;
}
int estimate_revision_compare(struct estimate_revision a, struct estimate_revision b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct estimate_revision_option estimate_revision_option_clone(struct estimate_revision_option x) {
    return x;
}
bool estimate_revision_option_equal(struct estimate_revision_option a, struct estimate_revision_option b) {
    return a.some == b.some && (!a.some || estimate_revision_equal(a.value, b.value));
}
int estimate_revision_option_compare(struct estimate_revision_option a, struct estimate_revision_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return estimate_revision_compare(a.value, b.value);
}
struct fragment fragment_clone(const struct fragment *x) {
    struct fragment copy = *x;
    copy.children = child_list_clone(&copy.children);
    copy.scroll = SHARE(copy.scroll);
    copy.out_of_flow = out_of_flows_clone(&copy.out_of_flow);
    return copy;
}
bool fragment_equal(const struct fragment *a, const struct fragment *b) {
    return node_key_equal(a->node, b->node) && a->index == b->index && space_id_epoch_pair_equal(&a->key, &b->key) && layout_size_equal(a->size, b->size) && child_list_equal(&a->children, &b->children) && lines_id_option_equal(a->lines, b->lines) && layout_rect_equal(a->overflow, b->overflow) && (a->scroll == b->scroll || (a->scroll && b->scroll && scroll_geometry_equal((*a->scroll), (*b->scroll)))) && baselines_equal(a->baselines, b->baselines) && layout_sides_equal(a->padding, b->padding) && layout_sides_equal(a->border, b->border) && layout_unit_option_equal(a->bfc_block_offset, b->bfc_block_offset) && a->self_collapsing == b->self_collapsing && margin_strut_equal(a->end_margin_strut, b->end_margin_strut) && exclusion_space_id_option_equal(a->exclusions_out, b->exclusions_out) && break_token_id_option_equal(a->break_token, b->break_token) && out_of_flows_equal(&a->out_of_flow, &b->out_of_flow) && a->proof == b->proof && estimate_revision_option_equal(a->provisional, b->provisional);
}
int fragment_compare(const struct fragment *a, const struct fragment *b) {
    int order = node_key_compare(a->node, b->node);
    if (!order) order = (a->index > b->index) - (a->index < b->index);
    if (!order) order = space_id_epoch_pair_compare(&a->key, &b->key);
    if (!order) order = layout_size_compare(a->size, b->size);
    if (!order) order = child_list_compare(&a->children, &b->children);
    if (!order) order = lines_id_option_compare(a->lines, b->lines);
    if (!order) order = layout_rect_compare(a->overflow, b->overflow);
    if (!order) order = (!a->scroll || !b->scroll ? !!a->scroll - !!b->scroll : scroll_geometry_compare((*a->scroll), (*b->scroll)));
    if (!order) order = baselines_compare(a->baselines, b->baselines);
    if (!order) order = layout_sides_compare(a->padding, b->padding);
    if (!order) order = layout_sides_compare(a->border, b->border);
    if (!order) order = layout_unit_option_compare(a->bfc_block_offset, b->bfc_block_offset);
    if (!order) order = (a->self_collapsing > b->self_collapsing) - (a->self_collapsing < b->self_collapsing);
    if (!order) order = margin_strut_compare(a->end_margin_strut, b->end_margin_strut);
    if (!order) order = exclusion_space_id_option_compare(a->exclusions_out, b->exclusions_out);
    if (!order) order = break_token_id_option_compare(a->break_token, b->break_token);
    if (!order) order = out_of_flows_compare(&a->out_of_flow, &b->out_of_flow);
    if (!order) order = (a->proof > b->proof) - (a->proof < b->proof);
    return order ? order : estimate_revision_option_compare(a->provisional, b->provisional);
}
struct fragment fragment_default(void) {
    return (struct fragment){.key = {.first = space_id_default()}, .children = child_list_default(), .proof = HEIGHT_PROOF_UNPROVED};
}
struct intrinsic_input intrinsic_input_clone(const struct intrinsic_input *x) {
    return *x;
}
bool intrinsic_input_equal(const struct intrinsic_input *a, const struct intrinsic_input *b) {
    return writing_equal(a->writing, b->writing) && epoch_equal(a->epoch, b->epoch) && env_revision_equal(a->env, b->env) && layout_unit_option_x2_equal(&a->percent_basis, &b->percent_basis) && a->orthogonal_flow == b->orthogonal_flow && layout_unit_option_x2_equal(&a->stretch_fit, &b->stretch_fit) && layout_unit_option_equal(a->definite_block, b->definite_block) && a->ignore_preferred_inline_size == b->ignore_preferred_inline_size && a->ignore_preferred_block_size == b->ignore_preferred_block_size && a->ignore_inline_bounds == b->ignore_inline_bounds && a->max_content_only == b->max_content_only && a->fits_nested_table == b->fits_nested_table;
}
int intrinsic_input_compare(const struct intrinsic_input *a, const struct intrinsic_input *b) {
    int order = writing_compare(a->writing, b->writing);
    if (!order) order = epoch_compare(a->epoch, b->epoch);
    if (!order) order = env_revision_compare(a->env, b->env);
    if (!order) order = layout_unit_option_x2_compare(&a->percent_basis, &b->percent_basis);
    if (!order) order = (a->orthogonal_flow > b->orthogonal_flow) - (a->orthogonal_flow < b->orthogonal_flow);
    if (!order) order = layout_unit_option_x2_compare(&a->stretch_fit, &b->stretch_fit);
    if (!order) order = layout_unit_option_compare(a->definite_block, b->definite_block);
    if (!order) order = (a->ignore_preferred_inline_size > b->ignore_preferred_inline_size) - (a->ignore_preferred_inline_size < b->ignore_preferred_inline_size);
    if (!order) order = (a->ignore_preferred_block_size > b->ignore_preferred_block_size) - (a->ignore_preferred_block_size < b->ignore_preferred_block_size);
    if (!order) order = (a->ignore_inline_bounds > b->ignore_inline_bounds) - (a->ignore_inline_bounds < b->ignore_inline_bounds);
    if (!order) order = (a->max_content_only > b->max_content_only) - (a->max_content_only < b->max_content_only);
    return order ? order : (a->fits_nested_table > b->fits_nested_table) - (a->fits_nested_table < b->fits_nested_table);
}
struct min_max_sizes min_max_sizes_clone(struct min_max_sizes x) {
    return x;
}
bool min_max_sizes_equal(struct min_max_sizes a, struct min_max_sizes b) {
    return layout_unit_equal(a.min_content, b.min_content) && layout_unit_equal(a.max_content, b.max_content);
}
int min_max_sizes_compare(struct min_max_sizes a, struct min_max_sizes b) {
    int order = layout_unit_compare(a.min_content, b.min_content);
    return order ? order : layout_unit_compare(a.max_content, b.max_content);
}
struct leaf_memo leaf_memo_clone(const struct leaf_memo *x) {
    return *x;
}
bool leaf_memo_equal(const struct leaf_memo *a, const struct leaf_memo *b) {
    return epoch_equal(a->epoch, b->epoch) && env_revision_equal(a->env, b->env) && a->min_w == b->min_w && a->max_w == b->max_w && a->invariant_from == b->invariant_from && a->nat_h == b->nat_h && a->nat_baseline == b->nat_baseline && a->nat_block_cap == b->nat_block_cap && a->last_w == b->last_w && a->last_h == b->last_h && a->last_baseline == b->last_baseline && a->last_block_cap == b->last_block_cap;
}
int leaf_memo_compare(const struct leaf_memo *a, const struct leaf_memo *b) {
    int order = epoch_compare(a->epoch, b->epoch);
    if (!order) order = env_revision_compare(a->env, b->env);
    if (!order) order = (a->min_w > b->min_w) - (a->min_w < b->min_w);
    if (!order) order = (a->max_w > b->max_w) - (a->max_w < b->max_w);
    if (!order) order = (a->invariant_from > b->invariant_from) - (a->invariant_from < b->invariant_from);
    if (!order) order = (a->nat_h > b->nat_h) - (a->nat_h < b->nat_h);
    if (!order) order = (a->nat_baseline > b->nat_baseline) - (a->nat_baseline < b->nat_baseline);
    if (!order) order = (a->nat_block_cap > b->nat_block_cap) - (a->nat_block_cap < b->nat_block_cap);
    if (!order) order = (a->last_w > b->last_w) - (a->last_w < b->last_w);
    if (!order) order = (a->last_h > b->last_h) - (a->last_h < b->last_h);
    if (!order) order = (a->last_baseline > b->last_baseline) - (a->last_baseline < b->last_baseline);
    return order ? order : (a->last_block_cap > b->last_block_cap) - (a->last_block_cap < b->last_block_cap);
}
struct fragment_release fragment_release_clone(const struct fragment_release *x) {
    struct fragment_release copy = *x;
    switch (copy.kind) {
    case FRAGMENT_RELEASE_CHILDREN:
        copy.children = released_clone(&copy.children);
        break;
    case FRAGMENT_RELEASE_DIRECTORY:
        copy.directory = child_list_chunk_shared_list_clone(copy.directory);
        break;
    case FRAGMENT_RELEASE_CHUNK:
        copy.chunk.first = SHARE(copy.chunk.first);
        break;
    default:
        break;
    }
    return copy;
}
bool fragment_release_equal(const struct fragment_release *a, const struct fragment_release *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case FRAGMENT_RELEASE_ITEMS:
        return a->items == b->items;
    case FRAGMENT_RELEASE_FRAGMENT:
        return fragment_id_equal(a->fragment, b->fragment);
    case FRAGMENT_RELEASE_CHILDREN:
        return released_equal(&a->children, &b->children);
    case FRAGMENT_RELEASE_DIRECTORY:
        return child_list_chunk_shared_list_equal(a->directory, b->directory);
    case FRAGMENT_RELEASE_EXCLUSIONS:
        return exclusion_space_id_equal(a->exclusions, b->exclusions);
    case FRAGMENT_RELEASE_BREAK:
        return break_token_id_equal(a->break_, b->break_);
    case FRAGMENT_RELEASE_LINES:
        return lines_id_equal(a->lines, b->lines);
    case FRAGMENT_RELEASE_CHUNK:
        return (a->chunk.first == b->chunk.first || (a->chunk.first && b->chunk.first && child_list_chunk_equal((struct child_list_chunk *)a->chunk.first, (struct child_list_chunk *)b->chunk.first))) && a->chunk.second == b->chunk.second;
    default:
        return true;
    }
}
int fragment_release_compare(const struct fragment_release *a, const struct fragment_release *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FRAGMENT_RELEASE_ITEMS: {
        return 0;
    }
    case FRAGMENT_RELEASE_FRAGMENT: {
        return fragment_id_compare(a->fragment, b->fragment);
    }
    case FRAGMENT_RELEASE_CHILDREN: {
        return released_compare(&a->children, &b->children);
    }
    case FRAGMENT_RELEASE_DIRECTORY: {
        return child_list_chunk_shared_list_compare(a->directory, b->directory);
    }
    case FRAGMENT_RELEASE_EXCLUSIONS: {
        return exclusion_space_id_compare(a->exclusions, b->exclusions);
    }
    case FRAGMENT_RELEASE_BREAK: {
        return break_token_id_compare(a->break_, b->break_);
    }
    case FRAGMENT_RELEASE_LINES: {
        return lines_id_compare(a->lines, b->lines);
    }
    case FRAGMENT_RELEASE_CHUNK: {
        int order = (!a->chunk.first || !b->chunk.first ? !!a->chunk.first - !!b->chunk.first : child_list_chunk_compare(a->chunk.first, b->chunk.first));
        return order ? order : (a->chunk.second > b->chunk.second) - (a->chunk.second < b->chunk.second);
    }
    default:
        return 0;
    }
}
struct fragment_release_list fragment_release_list_clone(struct fragment_release_list x) {
    struct fragment_release_list copy = COPY(x);
    EACH (item, copy) *item = fragment_release_clone(item);
    return copy;
}
bool fragment_release_list_equal(struct fragment_release_list a, struct fragment_release_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(fragment_release_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int fragment_release_list_compare(struct fragment_release_list a, struct fragment_release_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = fragment_release_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct fragment_release_list_list fragment_release_list_list_clone(struct fragment_release_list_list x) {
    struct fragment_release_list_list copy = COPY(x);
    EACH (item, copy) *item = fragment_release_list_clone((*item));
    return copy;
}
bool fragment_release_list_list_equal(struct fragment_release_list_list a, struct fragment_release_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(fragment_release_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int fragment_release_list_list_compare(struct fragment_release_list_list a, struct fragment_release_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = fragment_release_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct fragment_pending fragment_pending_clone(const struct fragment_pending *x) {
    struct fragment_pending copy = *x;
    copy.first = fragment_release_list_clone(copy.first);
    copy.spilled = fragment_release_list_list_clone(copy.spilled);
    return copy;
}
bool fragment_pending_equal(const struct fragment_pending *a, const struct fragment_pending *b) {
    return fragment_release_list_equal(a->first, b->first) && fragment_release_list_list_equal(a->spilled, b->spilled) && a->after == b->after && a->room == b->room;
}
int fragment_pending_compare(const struct fragment_pending *a, const struct fragment_pending *b) {
    int order = fragment_release_list_compare(a->first, b->first);
    if (!order) order = fragment_release_list_list_compare(a->spilled, b->spilled);
    if (!order) order = (a->after > b->after) - (a->after < b->after);
    return order ? order : (a->room > b->room) - (a->room < b->room);
}
struct dense_chunk_list dense_chunk_list_clone(struct dense_chunk_list x) {
    struct dense_chunk_list copy = COPY(x);
    EACH (item, copy) *item = dense_chunk_clone(item);
    return copy;
}
bool dense_chunk_list_equal(struct dense_chunk_list a, struct dense_chunk_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(dense_chunk_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int dense_chunk_list_compare(struct dense_chunk_list a, struct dense_chunk_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = dense_chunk_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct page_index page_index_clone(const struct page_index *x) {
    struct page_index copy = *x;
    copy.dense = dense_chunk_list_clone(copy.dense);
    copy.sparse = copy.sparse ? BOX(sparse_index_clone(copy.sparse)) : nullptr;
    return copy;
}
bool page_index_equal(const struct page_index *a, const struct page_index *b) {
    return dense_chunk_list_equal(a->dense, b->dense) && a->dense_base == b->dense_base && a->dense_len == b->dense_len && (a->sparse == b->sparse || (a->sparse && b->sparse && sparse_index_equal(a->sparse, b->sparse)));
}
int page_index_compare(const struct page_index *a, const struct page_index *b) {
    int order = dense_chunk_list_compare(a->dense, b->dense);
    if (!order) order = (a->dense_base > b->dense_base) - (a->dense_base < b->dense_base);
    if (!order) order = (a->dense_len > b->dense_len) - (a->dense_len < b->dense_len);
    return order ? order : (!a->sparse || !b->sparse ? !!a->sparse - !!b->sparse : sparse_index_compare(a->sparse, b->sparse));
}
struct pages_page_fragment_u32_pair_box_list pages_page_fragment_u32_pair_box_list_clone(struct pages_page_fragment_u32_pair_box_list x) {
    struct pages_page_fragment_u32_pair_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(pages_page_fragment_u32_pair_clone((*item))) : nullptr;
    return copy;
}
bool pages_page_fragment_u32_pair_box_list_equal(struct pages_page_fragment_u32_pair_box_list a, struct pages_page_fragment_u32_pair_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && pages_page_fragment_u32_pair_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int pages_page_fragment_u32_pair_box_list_compare(struct pages_page_fragment_u32_pair_box_list a, struct pages_page_fragment_u32_pair_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : pages_page_fragment_u32_pair_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_pages_pages_fragment_u32_pair layout_pages_pages_fragment_u32_pair_clone(const struct layout_pages_pages_fragment_u32_pair *x) {
    struct layout_pages_pages_fragment_u32_pair copy = *x;
    copy.index = page_index_clone(&copy.index);
    copy.pages = pages_page_fragment_u32_pair_box_list_clone(copy.pages);
    return copy;
}
bool layout_pages_pages_fragment_u32_pair_equal(const struct layout_pages_pages_fragment_u32_pair *a, const struct layout_pages_pages_fragment_u32_pair *b) {
    return page_index_equal(&a->index, &b->index) && pages_page_fragment_u32_pair_box_list_equal(a->pages, b->pages) && a->live == b->live && a->overflow == b->overflow && u32_u32_pair_equal(a->recent, b->recent) && a->dense == b->dense;
}
int layout_pages_pages_fragment_u32_pair_compare(const struct layout_pages_pages_fragment_u32_pair *a, const struct layout_pages_pages_fragment_u32_pair *b) {
    int order = page_index_compare(&a->index, &b->index);
    if (!order) order = pages_page_fragment_u32_pair_box_list_compare(a->pages, b->pages);
    if (!order) order = (a->live > b->live) - (a->live < b->live);
    if (!order) order = (a->overflow > b->overflow) - (a->overflow < b->overflow);
    if (!order) order = u32_u32_pair_compare(a->recent, b->recent);
    return order ? order : (a->dense > b->dense) - (a->dense < b->dense);
}
struct pages_page_u64_constraint_space_size_triple_box_list pages_page_u64_constraint_space_size_triple_box_list_clone(struct pages_page_u64_constraint_space_size_triple_box_list x) {
    struct pages_page_u64_constraint_space_size_triple_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(pages_page_u64_constraint_space_size_triple_clone((*item))) : nullptr;
    return copy;
}
bool pages_page_u64_constraint_space_size_triple_box_list_equal(struct pages_page_u64_constraint_space_size_triple_box_list a, struct pages_page_u64_constraint_space_size_triple_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && pages_page_u64_constraint_space_size_triple_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int pages_page_u64_constraint_space_size_triple_box_list_compare(struct pages_page_u64_constraint_space_size_triple_box_list a, struct pages_page_u64_constraint_space_size_triple_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : pages_page_u64_constraint_space_size_triple_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_pages_pages_u64_constraint_space_size_triple layout_pages_pages_u64_constraint_space_size_triple_clone(const struct layout_pages_pages_u64_constraint_space_size_triple *x) {
    struct layout_pages_pages_u64_constraint_space_size_triple copy = *x;
    copy.index = page_index_clone(&copy.index);
    copy.pages = pages_page_u64_constraint_space_size_triple_box_list_clone(copy.pages);
    return copy;
}
bool layout_pages_pages_u64_constraint_space_size_triple_equal(const struct layout_pages_pages_u64_constraint_space_size_triple *a, const struct layout_pages_pages_u64_constraint_space_size_triple *b) {
    return page_index_equal(&a->index, &b->index) && pages_page_u64_constraint_space_size_triple_box_list_equal(a->pages, b->pages) && a->live == b->live && a->overflow == b->overflow && u32_u32_pair_equal(a->recent, b->recent) && a->dense == b->dense;
}
int layout_pages_pages_u64_constraint_space_size_triple_compare(const struct layout_pages_pages_u64_constraint_space_size_triple *a, const struct layout_pages_pages_u64_constraint_space_size_triple *b) {
    int order = page_index_compare(&a->index, &b->index);
    if (!order) order = pages_page_u64_constraint_space_size_triple_box_list_compare(a->pages, b->pages);
    if (!order) order = (a->live > b->live) - (a->live < b->live);
    if (!order) order = (a->overflow > b->overflow) - (a->overflow < b->overflow);
    if (!order) order = u32_u32_pair_compare(a->recent, b->recent);
    return order ? order : (a->dense > b->dense) - (a->dense < b->dense);
}
struct interner_constraint_space interner_constraint_space_clone(const struct interner_constraint_space *x) {
    struct interner_constraint_space copy = *x;
    copy.values = layout_pages_pages_u64_constraint_space_size_triple_clone(&copy.values);
    return copy;
}
bool interner_constraint_space_equal(const struct interner_constraint_space *a, const struct interner_constraint_space *b) {
    return a->next == b->next && true && layout_pages_pages_u64_constraint_space_size_triple_equal(&a->values, &b->values);
}
int interner_constraint_space_compare(const struct interner_constraint_space *a, const struct interner_constraint_space *b) {
    int order = (a->next > b->next) - (a->next < b->next);
    if (!order) order = 0;
    return order ? order : layout_pages_pages_u64_constraint_space_size_triple_compare(&a->values, &b->values);
}
struct pages_page_u64_exclusion_space_size_triple_box_list pages_page_u64_exclusion_space_size_triple_box_list_clone(struct pages_page_u64_exclusion_space_size_triple_box_list x) {
    struct pages_page_u64_exclusion_space_size_triple_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(pages_page_u64_exclusion_space_size_triple_clone((*item))) : nullptr;
    return copy;
}
bool pages_page_u64_exclusion_space_size_triple_box_list_equal(struct pages_page_u64_exclusion_space_size_triple_box_list a, struct pages_page_u64_exclusion_space_size_triple_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && pages_page_u64_exclusion_space_size_triple_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int pages_page_u64_exclusion_space_size_triple_box_list_compare(struct pages_page_u64_exclusion_space_size_triple_box_list a, struct pages_page_u64_exclusion_space_size_triple_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : pages_page_u64_exclusion_space_size_triple_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_pages_pages_u64_exclusion_space_size_triple layout_pages_pages_u64_exclusion_space_size_triple_clone(const struct layout_pages_pages_u64_exclusion_space_size_triple *x) {
    struct layout_pages_pages_u64_exclusion_space_size_triple copy = *x;
    copy.index = page_index_clone(&copy.index);
    copy.pages = pages_page_u64_exclusion_space_size_triple_box_list_clone(copy.pages);
    return copy;
}
bool layout_pages_pages_u64_exclusion_space_size_triple_equal(const struct layout_pages_pages_u64_exclusion_space_size_triple *a, const struct layout_pages_pages_u64_exclusion_space_size_triple *b) {
    return page_index_equal(&a->index, &b->index) && pages_page_u64_exclusion_space_size_triple_box_list_equal(a->pages, b->pages) && a->live == b->live && a->overflow == b->overflow && u32_u32_pair_equal(a->recent, b->recent) && a->dense == b->dense;
}
int layout_pages_pages_u64_exclusion_space_size_triple_compare(const struct layout_pages_pages_u64_exclusion_space_size_triple *a, const struct layout_pages_pages_u64_exclusion_space_size_triple *b) {
    int order = page_index_compare(&a->index, &b->index);
    if (!order) order = pages_page_u64_exclusion_space_size_triple_box_list_compare(a->pages, b->pages);
    if (!order) order = (a->live > b->live) - (a->live < b->live);
    if (!order) order = (a->overflow > b->overflow) - (a->overflow < b->overflow);
    if (!order) order = u32_u32_pair_compare(a->recent, b->recent);
    return order ? order : (a->dense > b->dense) - (a->dense < b->dense);
}
struct interner_exclusion_space interner_exclusion_space_clone(const struct interner_exclusion_space *x) {
    struct interner_exclusion_space copy = *x;
    copy.values = layout_pages_pages_u64_exclusion_space_size_triple_clone(&copy.values);
    return copy;
}
bool interner_exclusion_space_equal(const struct interner_exclusion_space *a, const struct interner_exclusion_space *b) {
    return a->next == b->next && true && layout_pages_pages_u64_exclusion_space_size_triple_equal(&a->values, &b->values);
}
int interner_exclusion_space_compare(const struct interner_exclusion_space *a, const struct interner_exclusion_space *b) {
    int order = (a->next > b->next) - (a->next < b->next);
    if (!order) order = 0;
    return order ? order : layout_pages_pages_u64_exclusion_space_size_triple_compare(&a->values, &b->values);
}
struct exclusion_space_interner exclusion_space_interner_clone(const struct exclusion_space_interner *x) {
    struct exclusion_space_interner copy = *x;
    copy.value = interner_exclusion_space_clone(&copy.value);
    return copy;
}
bool exclusion_space_interner_equal(const struct exclusion_space_interner *a, const struct exclusion_space_interner *b) {
    return interner_exclusion_space_equal(&a->value, &b->value);
}
int exclusion_space_interner_compare(const struct exclusion_space_interner *a, const struct exclusion_space_interner *b) {
    return interner_exclusion_space_compare(&a->value, &b->value);
}
struct exclusion_space_interner exclusion_space_interner_default(void) {
    return (struct exclusion_space_interner){.value = interner_exclusion_space_default()};
}
struct pages_page_u64_u8_list_size_triple_box_list pages_page_u64_u8_list_size_triple_box_list_clone(struct pages_page_u64_u8_list_size_triple_box_list x) {
    struct pages_page_u64_u8_list_size_triple_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(pages_page_u64_u8_list_size_triple_clone((*item))) : nullptr;
    return copy;
}
bool pages_page_u64_u8_list_size_triple_box_list_equal(struct pages_page_u64_u8_list_size_triple_box_list a, struct pages_page_u64_u8_list_size_triple_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && pages_page_u64_u8_list_size_triple_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int pages_page_u64_u8_list_size_triple_box_list_compare(struct pages_page_u64_u8_list_size_triple_box_list a, struct pages_page_u64_u8_list_size_triple_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : pages_page_u64_u8_list_size_triple_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_pages_pages_u64_u8_list_size_triple layout_pages_pages_u64_u8_list_size_triple_clone(const struct layout_pages_pages_u64_u8_list_size_triple *x) {
    struct layout_pages_pages_u64_u8_list_size_triple copy = *x;
    copy.index = page_index_clone(&copy.index);
    copy.pages = pages_page_u64_u8_list_size_triple_box_list_clone(copy.pages);
    return copy;
}
bool layout_pages_pages_u64_u8_list_size_triple_equal(const struct layout_pages_pages_u64_u8_list_size_triple *a, const struct layout_pages_pages_u64_u8_list_size_triple *b) {
    return page_index_equal(&a->index, &b->index) && pages_page_u64_u8_list_size_triple_box_list_equal(a->pages, b->pages) && a->live == b->live && a->overflow == b->overflow && u32_u32_pair_equal(a->recent, b->recent) && a->dense == b->dense;
}
int layout_pages_pages_u64_u8_list_size_triple_compare(const struct layout_pages_pages_u64_u8_list_size_triple *a, const struct layout_pages_pages_u64_u8_list_size_triple *b) {
    int order = page_index_compare(&a->index, &b->index);
    if (!order) order = pages_page_u64_u8_list_size_triple_box_list_compare(a->pages, b->pages);
    if (!order) order = (a->live > b->live) - (a->live < b->live);
    if (!order) order = (a->overflow > b->overflow) - (a->overflow < b->overflow);
    if (!order) order = u32_u32_pair_compare(a->recent, b->recent);
    return order ? order : (a->dense > b->dense) - (a->dense < b->dense);
}
struct interner_u8_list interner_u8_list_clone(const struct interner_u8_list *x) {
    struct interner_u8_list copy = *x;
    copy.values = layout_pages_pages_u64_u8_list_size_triple_clone(&copy.values);
    return copy;
}
bool interner_u8_list_equal(const struct interner_u8_list *a, const struct interner_u8_list *b) {
    return a->next == b->next && true && layout_pages_pages_u64_u8_list_size_triple_equal(&a->values, &b->values);
}
int interner_u8_list_compare(const struct interner_u8_list *a, const struct interner_u8_list *b) {
    int order = (a->next > b->next) - (a->next < b->next);
    if (!order) order = 0;
    return order ? order : layout_pages_pages_u64_u8_list_size_triple_compare(&a->values, &b->values);
}
struct pages_page_u64_u32_pair_box_list pages_page_u64_u32_pair_box_list_clone(struct pages_page_u64_u32_pair_box_list x) {
    struct pages_page_u64_u32_pair_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(pages_page_u64_u32_pair_clone((*item))) : nullptr;
    return copy;
}
bool pages_page_u64_u32_pair_box_list_equal(struct pages_page_u64_u32_pair_box_list a, struct pages_page_u64_u32_pair_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && pages_page_u64_u32_pair_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int pages_page_u64_u32_pair_box_list_compare(struct pages_page_u64_u32_pair_box_list a, struct pages_page_u64_u32_pair_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : pages_page_u64_u32_pair_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_pages_pages_u64_u32_pair layout_pages_pages_u64_u32_pair_clone(const struct layout_pages_pages_u64_u32_pair *x) {
    struct layout_pages_pages_u64_u32_pair copy = *x;
    copy.index = page_index_clone(&copy.index);
    copy.pages = pages_page_u64_u32_pair_box_list_clone(copy.pages);
    return copy;
}
bool layout_pages_pages_u64_u32_pair_equal(const struct layout_pages_pages_u64_u32_pair *a, const struct layout_pages_pages_u64_u32_pair *b) {
    return page_index_equal(&a->index, &b->index) && pages_page_u64_u32_pair_box_list_equal(a->pages, b->pages) && a->live == b->live && a->overflow == b->overflow && u32_u32_pair_equal(a->recent, b->recent) && a->dense == b->dense;
}
int layout_pages_pages_u64_u32_pair_compare(const struct layout_pages_pages_u64_u32_pair *a, const struct layout_pages_pages_u64_u32_pair *b) {
    int order = page_index_compare(&a->index, &b->index);
    if (!order) order = pages_page_u64_u32_pair_box_list_compare(a->pages, b->pages);
    if (!order) order = (a->live > b->live) - (a->live < b->live);
    if (!order) order = (a->overflow > b->overflow) - (a->overflow < b->overflow);
    if (!order) order = u32_u32_pair_compare(a->recent, b->recent);
    return order ? order : (a->dense > b->dense) - (a->dense < b->dense);
}
struct receipt_children_list receipt_children_list_clone(struct receipt_children_list x) {
    struct receipt_children_list copy = COPY(x);
    return copy;
}
bool receipt_children_list_equal(struct receipt_children_list a, struct receipt_children_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(receipt_children_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int receipt_children_list_compare(struct receipt_children_list a, struct receipt_children_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = receipt_children_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct fragment_storage fragment_storage_clone(const struct fragment_storage *x) {
    struct fragment_storage copy = *x;
    copy.fragments = layout_pages_pages_fragment_u32_pair_clone(&copy.fragments);
    copy.pending = fragment_pending_clone(&copy.pending);
    copy.spaces = interner_constraint_space_clone(&copy.spaces);
    copy.exclusions = exclusion_space_interner_clone(&copy.exclusions);
    copy.breaks = interner_u8_list_clone(&copy.breaks);
    copy.natural_flags = layout_pages_pages_u64_u32_pair_clone(&copy.natural_flags);
    copy.receipt_walk = receipt_children_list_clone(copy.receipt_walk);
    return copy;
}
bool fragment_storage_equal(const struct fragment_storage *a, const struct fragment_storage *b) {
    return a->next == b->next && layout_pages_pages_fragment_u32_pair_equal(&a->fragments, &b->fragments) && fragment_pending_equal(&a->pending, &b->pending) && interner_constraint_space_equal(&a->spaces, &b->spaces) && exclusion_space_interner_equal(&a->exclusions, &b->exclusions) && a->lines == b->lines && interner_u8_list_equal(&a->breaks, &b->breaks) && a->columns == b->columns && a->lanes == b->lanes && layout_pages_pages_u64_u32_pair_equal(&a->natural_flags, &b->natural_flags) && a->receipt_len == b->receipt_len && receipt_children_list_equal(a->receipt_walk, b->receipt_walk);
}
int fragment_storage_compare(const struct fragment_storage *a, const struct fragment_storage *b) {
    int order = (a->next > b->next) - (a->next < b->next);
    if (!order) order = layout_pages_pages_fragment_u32_pair_compare(&a->fragments, &b->fragments);
    if (!order) order = fragment_pending_compare(&a->pending, &b->pending);
    if (!order) order = interner_constraint_space_compare(&a->spaces, &b->spaces);
    if (!order) order = exclusion_space_interner_compare(&a->exclusions, &b->exclusions);
    if (!order) order = 0;
    if (!order) order = interner_u8_list_compare(&a->breaks, &b->breaks);
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = layout_pages_pages_u64_u32_pair_compare(&a->natural_flags, &b->natural_flags);
    if (!order) order = (a->receipt_len > b->receipt_len) - (a->receipt_len < b->receipt_len);
    return order ? order : receipt_children_list_compare(a->receipt_walk, b->receipt_walk);
}
struct fragment_storage fragment_storage_default(void) {
    return (struct fragment_storage){.fragments = layout_pages_pages_fragment_u32_pair_default(), .pending = fragment_pending_default(), .spaces = interner_constraint_space_default(), .exclusions = exclusion_space_interner_default(), .breaks = interner_u8_list_default(), .natural_flags = layout_pages_pages_u64_u32_pair_default()};
}
struct recorded_column_list recorded_column_list_clone(struct recorded_column_list x) {
    struct recorded_column_list copy = COPY(x);
    EACH (item, copy) *item = recorded_column_clone(item);
    return copy;
}
bool recorded_column_list_equal(struct recorded_column_list a, struct recorded_column_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(recorded_column_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int recorded_column_list_compare(struct recorded_column_list a, struct recorded_column_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = recorded_column_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct column_record column_record_clone(const struct column_record *x) {
    struct column_record copy = *x;
    copy.columns = recorded_column_list_clone(copy.columns);
    return copy;
}
bool column_record_equal(const struct column_record *a, const struct column_record *b) {
    return node_key_equal(a->node, b->node) && fragment_id_equal(a->content, b->content) && layout_unit_equal(a->column_width, b->column_width) && layout_unit_equal(a->block_size, b->block_size) && recorded_column_list_equal(a->columns, b->columns);
}
int column_record_compare(const struct column_record *a, const struct column_record *b) {
    int order = node_key_compare(a->node, b->node);
    if (!order) order = fragment_id_compare(a->content, b->content);
    if (!order) order = layout_unit_compare(a->column_width, b->column_width);
    if (!order) order = layout_unit_compare(a->block_size, b->block_size);
    return order ? order : recorded_column_list_compare(a->columns, b->columns);
}
struct recorded_column recorded_column_clone(const struct recorded_column *x) {
    struct recorded_column copy = *x;
    copy.pieces = placed_child_list_clone(copy.pieces);
    copy.next = u8_list_option_clone(copy.next);
    return copy;
}
bool recorded_column_equal(const struct recorded_column *a, const struct recorded_column *b) {
    return placed_child_list_equal(a->pieces, b->pieces) && u8_list_option_equal(a->next, b->next) && layout_unit_equal(a->start, b->start) && layout_unit_equal(a->reach, b->reach);
}
int recorded_column_compare(const struct recorded_column *a, const struct recorded_column *b) {
    int order = placed_child_list_compare(a->pieces, b->pieces);
    if (!order) order = u8_list_option_compare(a->next, b->next);
    if (!order) order = layout_unit_compare(a->start, b->start);
    return order ? order : layout_unit_compare(a->reach, b->reach);
}
struct fragment_arena fragment_arena_clone(const struct fragment_arena *x) {
    struct fragment_arena copy = *x;
    copy.store = SHARE(copy.store);
    return copy;
}
bool fragment_arena_equal(const struct fragment_arena *a, const struct fragment_arena *b) {
    return (a->store == b->store || (a->store && b->store && fragment_storage_equal(a->store, b->store)));
}
int fragment_arena_compare(const struct fragment_arena *a, const struct fragment_arena *b) {
    return (!a->store || !b->store ? !!a->store - !!b->store : fragment_storage_compare(a->store, b->store));
}
struct release_queue release_queue_clone(const struct release_queue *x) {
    struct release_queue copy = *x;
    copy.value = fragment_arena_clone(&copy.value);
    return copy;
}
bool release_queue_equal(const struct release_queue *a, const struct release_queue *b) {
    return fragment_arena_equal(&a->value, &b->value);
}
int release_queue_compare(const struct release_queue *a, const struct release_queue *b) {
    return fragment_arena_compare(&a->value, &b->value);
}
struct cache_entry cache_entry_clone(struct cache_entry x) {
    return x;
}
bool cache_entry_equal(struct cache_entry a, struct cache_entry b) {
    return epoch_equal(a.epoch, b.epoch) && a.solver_and_digest == b.solver_and_digest && fragment_id_equal(a.fragment, b.fragment);
}
int cache_entry_compare(struct cache_entry a, struct cache_entry b) {
    int order = epoch_compare(a.epoch, b.epoch);
    if (!order) order = (a.solver_and_digest > b.solver_and_digest) - (a.solver_and_digest < b.solver_and_digest);
    return order ? order : fragment_id_compare(a.fragment, b.fragment);
}
struct cache_entry_option cache_entry_option_clone(struct cache_entry_option x) {
    return x;
}
bool cache_entry_option_equal(struct cache_entry_option a, struct cache_entry_option b) {
    return a.some == b.some && (!a.some || cache_entry_equal(a.value, b.value));
}
int cache_entry_option_compare(struct cache_entry_option a, struct cache_entry_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return cache_entry_compare(a.value, b.value);
}
struct cache_entry_option_x2 cache_entry_option_x2_clone(const struct cache_entry_option_x2 *x) {
    return *x;
}
bool cache_entry_option_x2_equal(const struct cache_entry_option_x2 *a, const struct cache_entry_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(cache_entry_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int cache_entry_option_x2_compare(const struct cache_entry_option_x2 *a, const struct cache_entry_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = cache_entry_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct cache_entry_option_x3 cache_entry_option_x3_clone(const struct cache_entry_option_x3 *x) {
    return *x;
}
bool cache_entry_option_x3_equal(const struct cache_entry_option_x3 *a, const struct cache_entry_option_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(cache_entry_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int cache_entry_option_x3_compare(const struct cache_entry_option_x3 *a, const struct cache_entry_option_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = cache_entry_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct cache_overflow_full cache_overflow_full_clone(const struct cache_overflow_full *x) {
    return *x;
}
bool cache_overflow_full_equal(const struct cache_overflow_full *a, const struct cache_overflow_full *b) {
    return cache_entry_option_x2_equal(&a->layouts, &b->layouts) && cache_entry_option_x3_equal(&a->measures, &b->measures);
}
int cache_overflow_full_compare(const struct cache_overflow_full *a, const struct cache_overflow_full *b) {
    int order = cache_entry_option_x2_compare(&a->layouts, &b->layouts);
    return order ? order : cache_entry_option_x3_compare(&a->measures, &b->measures);
}
struct cache_overflow cache_overflow_clone(const struct cache_overflow *x) {
    struct cache_overflow copy = *x;
    copy.full = copy.full ? BOX(*copy.full) : nullptr;
    return copy;
}
bool cache_overflow_equal(const struct cache_overflow *a, const struct cache_overflow *b) {
    return cache_entry_option_equal(a->measure0, b->measure0) && (a->full == b->full || (a->full && b->full && cache_overflow_full_equal(a->full, b->full)));
}
int cache_overflow_compare(const struct cache_overflow *a, const struct cache_overflow *b) {
    int order = cache_entry_option_compare(a->measure0, b->measure0);
    return order ? order : (!a->full || !b->full ? !!a->full - !!b->full : cache_overflow_full_compare(a->full, b->full));
}
struct compact_intrinsic_key compact_intrinsic_key_clone(const struct compact_intrinsic_key *x) {
    struct compact_intrinsic_key copy = *x;
    switch (copy.kind) {
    case COMPACT_INTRINSIC_KEY_STRETCH:
        copy.stretch.second = copy.stretch.second ? BOX(*copy.stretch.second) : nullptr;
        break;
    default:
        break;
    }
    return copy;
}
bool compact_intrinsic_key_equal(const struct compact_intrinsic_key *a, const struct compact_intrinsic_key *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case COMPACT_INTRINSIC_KEY_INLINE:
        return epoch_equal(a->inline_.epoch, b->inline_.epoch) && env_revision_equal(a->inline_.env, b->inline_.env) && i32_x2_equal(&a->inline_.percent_basis, &b->inline_.percent_basis) && a->inline_.definite_block == b->inline_.definite_block && writing_equal(a->inline_.writing, b->inline_.writing) && a->inline_.flags == b->inline_.flags;
    case COMPACT_INTRINSIC_KEY_STRETCH:
        return a->stretch.first == b->stretch.first && (a->stretch.second == b->stretch.second || (a->stretch.second && b->stretch.second && intrinsic_input_equal(a->stretch.second, b->stretch.second)));
    default:
        return true;
    }
}
int compact_intrinsic_key_compare(const struct compact_intrinsic_key *a, const struct compact_intrinsic_key *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case COMPACT_INTRINSIC_KEY_INLINE: {
        int order = epoch_compare(a->inline_.epoch, b->inline_.epoch);
        if (!order) order = env_revision_compare(a->inline_.env, b->inline_.env);
        if (!order) order = i32_x2_compare(&a->inline_.percent_basis, &b->inline_.percent_basis);
        if (!order) order = (a->inline_.definite_block > b->inline_.definite_block) - (a->inline_.definite_block < b->inline_.definite_block);
        if (!order) order = writing_compare(a->inline_.writing, b->inline_.writing);
        return order ? order : (a->inline_.flags > b->inline_.flags) - (a->inline_.flags < b->inline_.flags);
    }
    case COMPACT_INTRINSIC_KEY_STRETCH: {
        int order = (a->stretch.first > b->stretch.first) - (a->stretch.first < b->stretch.first);
        return order ? order : (!a->stretch.second || !b->stretch.second ? !!a->stretch.second - !!b->stretch.second : intrinsic_input_compare(a->stretch.second, b->stretch.second));
    }
    default:
        return 0;
    }
}
struct compact_intrinsic_entry compact_intrinsic_entry_clone(const struct compact_intrinsic_entry *x) {
    struct compact_intrinsic_entry copy = *x;
    copy.key = compact_intrinsic_key_clone(&copy.key);
    return copy;
}
bool compact_intrinsic_entry_equal(const struct compact_intrinsic_entry *a, const struct compact_intrinsic_entry *b) {
    return compact_intrinsic_key_equal(&a->key, &b->key) && min_max_sizes_equal(a->sizes, b->sizes);
}
int compact_intrinsic_entry_compare(const struct compact_intrinsic_entry *a, const struct compact_intrinsic_entry *b) {
    int order = compact_intrinsic_key_compare(&a->key, &b->key);
    return order ? order : min_max_sizes_compare(a->sizes, b->sizes);
}
struct node_cache node_cache_clone(const struct node_cache *x) {
    struct node_cache copy = *x;
    copy.observed = copy.observed ? BOX(observed_node_clone(copy.observed)) : nullptr;
    copy.arena = fragment_arena_clone(&copy.arena);
    copy.overflow = copy.overflow ? BOX(cache_overflow_clone(copy.overflow)) : nullptr;
    copy.intrinsics = copy.intrinsics ? BOX(intrinsic_cache_clone(copy.intrinsics)) : nullptr;
    return copy;
}
bool node_cache_equal(const struct node_cache *a, const struct node_cache *b) {
    return (a->observed == b->observed || (a->observed && b->observed && observed_node_equal(a->observed, b->observed))) && fragment_arena_equal(&a->arena, &b->arena) && node_key_equal(a->node, b->node) && cache_entry_option_x2_equal(&a->layouts, &b->layouts) && (a->overflow == b->overflow || (a->overflow && b->overflow && cache_overflow_equal(a->overflow, b->overflow))) && (a->intrinsics == b->intrinsics || (a->intrinsics && b->intrinsics && intrinsic_cache_equal(a->intrinsics, b->intrinsics)));
}
int node_cache_compare(const struct node_cache *a, const struct node_cache *b) {
    int order = (!a->observed || !b->observed ? !!a->observed - !!b->observed : observed_node_compare(a->observed, b->observed));
    if (!order) order = fragment_arena_compare(&a->arena, &b->arena);
    if (!order) order = node_key_compare(a->node, b->node);
    if (!order) order = cache_entry_option_x2_compare(&a->layouts, &b->layouts);
    if (!order) order = (!a->overflow || !b->overflow ? !!a->overflow - !!b->overflow : cache_overflow_compare(a->overflow, b->overflow));
    return order ? order : (!a->intrinsics || !b->intrinsics ? !!a->intrinsics - !!b->intrinsics : intrinsic_cache_compare(a->intrinsics, b->intrinsics));
}
struct compact_intrinsic_entry_option compact_intrinsic_entry_option_clone(struct compact_intrinsic_entry_option x) {
    struct compact_intrinsic_entry_option copy = x;
    if (copy.some) copy.value = compact_intrinsic_entry_clone(&copy.value);
    return copy;
}
bool compact_intrinsic_entry_option_equal(struct compact_intrinsic_entry_option a, struct compact_intrinsic_entry_option b) {
    return a.some == b.some && (!a.some || compact_intrinsic_entry_equal(&a.value, &b.value));
}
int compact_intrinsic_entry_option_compare(struct compact_intrinsic_entry_option a, struct compact_intrinsic_entry_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return compact_intrinsic_entry_compare(&a.value, &b.value);
}
struct compact_intrinsic_entry_option_x3 compact_intrinsic_entry_option_x3_clone(const struct compact_intrinsic_entry_option_x3 *x) {
    struct compact_intrinsic_entry_option_x3 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = compact_intrinsic_entry_option_clone(copy.at[i]);
    return copy;
}
bool compact_intrinsic_entry_option_x3_equal(const struct compact_intrinsic_entry_option_x3 *a, const struct compact_intrinsic_entry_option_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(compact_intrinsic_entry_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int compact_intrinsic_entry_option_x3_compare(const struct compact_intrinsic_entry_option_x3 *a, const struct compact_intrinsic_entry_option_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = compact_intrinsic_entry_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct compact_intrinsic_entry_option_x8 compact_intrinsic_entry_option_x8_clone(const struct compact_intrinsic_entry_option_x8 *x) {
    struct compact_intrinsic_entry_option_x8 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = compact_intrinsic_entry_option_clone(copy.at[i]);
    return copy;
}
bool compact_intrinsic_entry_option_x8_equal(const struct compact_intrinsic_entry_option_x8 *a, const struct compact_intrinsic_entry_option_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(compact_intrinsic_entry_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int compact_intrinsic_entry_option_x8_compare(const struct compact_intrinsic_entry_option_x8 *a, const struct compact_intrinsic_entry_option_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = compact_intrinsic_entry_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct intrinsic_overflow intrinsic_overflow_clone(const struct intrinsic_overflow *x) {
    struct intrinsic_overflow copy = *x;
    copy.indefinite = compact_intrinsic_entry_option_x3_clone(&copy.indefinite);
    copy.definite = compact_intrinsic_entry_option_x8_clone(&copy.definite);
    return copy;
}
bool intrinsic_overflow_equal(const struct intrinsic_overflow *a, const struct intrinsic_overflow *b) {
    return compact_intrinsic_entry_option_x3_equal(&a->indefinite, &b->indefinite) && compact_intrinsic_entry_option_x8_equal(&a->definite, &b->definite);
}
int intrinsic_overflow_compare(const struct intrinsic_overflow *a, const struct intrinsic_overflow *b) {
    int order = compact_intrinsic_entry_option_x3_compare(&a->indefinite, &b->indefinite);
    return order ? order : compact_intrinsic_entry_option_x8_compare(&a->definite, &b->definite);
}
struct intrinsic_cache intrinsic_cache_clone(const struct intrinsic_cache *x) {
    struct intrinsic_cache copy = *x;
    copy.indefinite0 = compact_intrinsic_entry_option_clone(copy.indefinite0);
    copy.overflow = copy.overflow ? BOX(intrinsic_overflow_clone(copy.overflow)) : nullptr;
    return copy;
}
bool intrinsic_cache_equal(const struct intrinsic_cache *a, const struct intrinsic_cache *b) {
    return compact_intrinsic_entry_option_equal(a->indefinite0, b->indefinite0) && (a->overflow == b->overflow || (a->overflow && b->overflow && intrinsic_overflow_equal(a->overflow, b->overflow)));
}
int intrinsic_cache_compare(const struct intrinsic_cache *a, const struct intrinsic_cache *b) {
    int order = compact_intrinsic_entry_option_compare(a->indefinite0, b->indefinite0);
    return order ? order : (!a->overflow || !b->overflow ? !!a->overflow - !!b->overflow : intrinsic_overflow_compare(a->overflow, b->overflow));
}
struct node_key_bool_layout_receipt_triple_list node_key_bool_layout_receipt_triple_list_clone(struct node_key_bool_layout_receipt_triple_list x) {
    struct node_key_bool_layout_receipt_triple_list copy = COPY(x);
    EACH (item, copy) *item = node_key_bool_layout_receipt_triple_clone(item);
    return copy;
}
bool node_key_bool_layout_receipt_triple_list_equal(struct node_key_bool_layout_receipt_triple_list a, struct node_key_bool_layout_receipt_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_key_bool_layout_receipt_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int node_key_bool_layout_receipt_triple_list_compare(struct node_key_bool_layout_receipt_triple_list a, struct node_key_bool_layout_receipt_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_key_bool_layout_receipt_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct fragment_arena_option fragment_arena_option_clone(struct fragment_arena_option x) {
    struct fragment_arena_option copy = x;
    if (copy.some) copy.value = fragment_arena_clone(&copy.value);
    return copy;
}
bool fragment_arena_option_equal(struct fragment_arena_option a, struct fragment_arena_option b) {
    return a.some == b.some && (!a.some || fragment_arena_equal(&a.value, &b.value));
}
int fragment_arena_option_compare(struct fragment_arena_option a, struct fragment_arena_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fragment_arena_compare(&a.value, &b.value);
}
struct receipts receipts_clone(const struct receipts *x) {
    struct receipts copy = *x;
    copy.list = node_key_bool_layout_receipt_triple_list_clone(copy.list);
    copy.arena = fragment_arena_option_clone(copy.arena);
    return copy;
}
bool receipts_equal(const struct receipts *a, const struct receipts *b) {
    return node_key_bool_layout_receipt_triple_list_equal(a->list, b->list) && fragment_arena_option_equal(a->arena, b->arena);
}
int receipts_compare(const struct receipts *a, const struct receipts *b) {
    int order = node_key_bool_layout_receipt_triple_list_compare(a->list, b->list);
    return order ? order : fragment_arena_option_compare(a->arena, b->arena);
}
struct node_key_u32_pair_list node_key_u32_pair_list_clone(struct node_key_u32_pair_list x) {
    struct node_key_u32_pair_list copy = COPY(x);
    return copy;
}
bool node_key_u32_pair_list_equal(struct node_key_u32_pair_list a, struct node_key_u32_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_key_u32_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int node_key_u32_pair_list_compare(struct node_key_u32_pair_list a, struct node_key_u32_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_key_u32_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct revalidation_result revalidation_result_clone(const struct revalidation_result *x) {
    struct revalidation_result copy = *x;
    copy.receipts = receipts_clone(&copy.receipts);
    copy.retired = node_key_u32_pair_list_clone(copy.retired);
    return copy;
}
bool revalidation_result_equal(const struct revalidation_result *a, const struct revalidation_result *b) {
    return receipts_equal(&a->receipts, &b->receipts) && node_key_u32_pair_list_equal(a->retired, b->retired) && a->full_roots == b->full_roots && a->short_circuits == b->short_circuits && a->nodes_revalidated == b->nodes_revalidated && a->spent == b->spent && a->child_questions == b->child_questions;
}
int revalidation_result_compare(const struct revalidation_result *a, const struct revalidation_result *b) {
    int order = receipts_compare(&a->receipts, &b->receipts);
    if (!order) order = node_key_u32_pair_list_compare(a->retired, b->retired);
    if (!order) order = (a->full_roots > b->full_roots) - (a->full_roots < b->full_roots);
    if (!order) order = (a->short_circuits > b->short_circuits) - (a->short_circuits < b->short_circuits);
    if (!order) order = (a->nodes_revalidated > b->nodes_revalidated) - (a->nodes_revalidated < b->nodes_revalidated);
    if (!order) order = (a->spent > b->spent) - (a->spent < b->spent);
    return order ? order : (a->child_questions > b->child_questions) - (a->child_questions < b->child_questions);
}
struct node_key_option node_key_option_clone(struct node_key_option x) {
    return x;
}
bool node_key_option_equal(struct node_key_option a, struct node_key_option b) {
    return a.some == b.some && (!a.some || node_key_equal(a.value, b.value));
}
int node_key_option_compare(struct node_key_option a, struct node_key_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return node_key_compare(a.value, b.value);
}
struct epoch_option epoch_option_clone(struct epoch_option x) {
    return x;
}
bool epoch_option_equal(struct epoch_option a, struct epoch_option b) {
    return a.some == b.some && (!a.some || epoch_equal(a.value, b.value));
}
int epoch_option_compare(struct epoch_option a, struct epoch_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return epoch_compare(a.value, b.value);
}
struct reparent_undo reparent_undo_clone(const struct reparent_undo *x) {
    return *x;
}
bool reparent_undo_equal(const struct reparent_undo *a, const struct reparent_undo *b) {
    return node_key_equal(a->key, b->key) && node_key_option_equal(a->old_parent, b->old_parent) && size_option_equal(a->old_index, b->old_index) && epoch_option_equal(a->old_parent_epoch, b->old_parent_epoch) && node_key_equal(a->new_parent, b->new_parent) && epoch_equal(a->new_parent_epoch, b->new_parent_epoch);
}
int reparent_undo_compare(const struct reparent_undo *a, const struct reparent_undo *b) {
    int order = node_key_compare(a->key, b->key);
    if (!order) order = node_key_option_compare(a->old_parent, b->old_parent);
    if (!order) order = size_option_compare(a->old_index, b->old_index);
    if (!order) order = epoch_option_compare(a->old_parent_epoch, b->old_parent_epoch);
    if (!order) order = node_key_compare(a->new_parent, b->new_parent);
    return order ? order : epoch_compare(a->new_parent_epoch, b->new_parent_epoch);
}
struct node_key_epoch_ordinal_triple_list node_key_epoch_ordinal_triple_list_clone(struct node_key_epoch_ordinal_triple_list x) {
    struct node_key_epoch_ordinal_triple_list copy = COPY(x);
    return copy;
}
bool node_key_epoch_ordinal_triple_list_equal(struct node_key_epoch_ordinal_triple_list a, struct node_key_epoch_ordinal_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_key_epoch_ordinal_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int node_key_epoch_ordinal_triple_list_compare(struct node_key_epoch_ordinal_triple_list a, struct node_key_epoch_ordinal_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_key_epoch_ordinal_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct removed_node removed_node_clone(const struct removed_node *x) {
    struct removed_node copy = *x;
    copy.node = copy.node ? BOX(tree_node_clone(copy.node)) : nullptr;
    copy.child_epochs = node_key_epoch_ordinal_triple_list_clone(copy.child_epochs);
    return copy;
}
bool removed_node_equal(const struct removed_node *a, const struct removed_node *b) {
    return node_key_equal(a->key, b->key) && node_key_option_equal(a->parent, b->parent) && epoch_option_equal(a->parent_epoch, b->parent_epoch) && size_option_equal(a->index, b->index) && (a->node == b->node || (a->node && b->node && tree_node_equal(a->node, b->node))) && node_key_epoch_ordinal_triple_list_equal(a->child_epochs, b->child_epochs) && a->has_leaf == b->has_leaf;
}
int removed_node_compare(const struct removed_node *a, const struct removed_node *b) {
    int order = node_key_compare(a->key, b->key);
    if (!order) order = node_key_option_compare(a->parent, b->parent);
    if (!order) order = epoch_option_compare(a->parent_epoch, b->parent_epoch);
    if (!order) order = size_option_compare(a->index, b->index);
    if (!order) order = (!a->node || !b->node ? !!a->node - !!b->node : tree_node_compare(a->node, b->node));
    if (!order) order = node_key_epoch_ordinal_triple_list_compare(a->child_epochs, b->child_epochs);
    return order ? order : (a->has_leaf > b->has_leaf) - (a->has_leaf < b->has_leaf);
}
struct space_id_solver_fragment_id_triple space_id_solver_fragment_id_triple_clone(const struct space_id_solver_fragment_id_triple *x) {
    return *x;
}
bool space_id_solver_fragment_id_triple_equal(const struct space_id_solver_fragment_id_triple *a, const struct space_id_solver_fragment_id_triple *b) {
    return space_id_equal(a->first, b->first) && a->second == b->second && fragment_id_equal(a->third, b->third);
}
int space_id_solver_fragment_id_triple_compare(const struct space_id_solver_fragment_id_triple *a, const struct space_id_solver_fragment_id_triple *b) {
    int order = space_id_compare(a->first, b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : fragment_id_compare(a->third, b->third);
}
struct space_id_solver_fragment_id_triple_option space_id_solver_fragment_id_triple_option_clone(struct space_id_solver_fragment_id_triple_option x) {
    return x;
}
bool space_id_solver_fragment_id_triple_option_equal(struct space_id_solver_fragment_id_triple_option a, struct space_id_solver_fragment_id_triple_option b) {
    return a.some == b.some && (!a.some || space_id_solver_fragment_id_triple_equal(&a.value, &b.value));
}
int space_id_solver_fragment_id_triple_option_compare(struct space_id_solver_fragment_id_triple_option a, struct space_id_solver_fragment_id_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return space_id_solver_fragment_id_triple_compare(&a.value, &b.value);
}
struct remove_undo remove_undo_clone(const struct remove_undo *x) {
    struct remove_undo copy = *x;
    copy.removed = removed_node_clone(&copy.removed);
    copy.observed = copy.observed ? BOX(observed_node_clone(copy.observed)) : nullptr;
    return copy;
}
bool remove_undo_equal(const struct remove_undo *a, const struct remove_undo *b) {
    return removed_node_equal(&a->removed, &b->removed) && (a->observed == b->observed || (a->observed && b->observed && observed_node_equal(a->observed, b->observed))) && space_id_solver_fragment_id_triple_option_equal(a->accepted_root, b->accepted_root);
}
int remove_undo_compare(const struct remove_undo *a, const struct remove_undo *b) {
    int order = removed_node_compare(&a->removed, &b->removed);
    if (!order) order = (!a->observed || !b->observed ? !!a->observed - !!b->observed : observed_node_compare(a->observed, b->observed));
    return order ? order : space_id_solver_fragment_id_triple_option_compare(a->accepted_root, b->accepted_root);
}
struct text_field_undo text_field_undo_clone(const struct text_field_undo *x) {
    struct text_field_undo copy = *x;
    switch (copy.kind) {
    case TEXT_FIELD_UNDO_TEXT:
        copy.text = SHARE(copy.text);
        break;
    case TEXT_FIELD_UNDO_TEXT_STYLE:
        copy.text_style = SHARE(copy.text_style);
        break;
    default:
        break;
    }
    return copy;
}
bool text_field_undo_equal(const struct text_field_undo *a, const struct text_field_undo *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case TEXT_FIELD_UNDO_TEXT:
        return (a->text == b->text || (a->text && b->text && stored_text_equal(a->text, b->text)));
    case TEXT_FIELD_UNDO_TEXT_STYLE:
        return (a->text_style == b->text_style || (a->text_style && b->text_style && style_text_style_equal(a->text_style, b->text_style)));
    case TEXT_FIELD_UNDO_PARAGRAPH_LIMIT:
        return u32_option_equal(a->paragraph_limit, b->paragraph_limit);
    default:
        return true;
    }
}
int text_field_undo_compare(const struct text_field_undo *a, const struct text_field_undo *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case TEXT_FIELD_UNDO_TEXT: {
        return (!a->text || !b->text ? !!a->text - !!b->text : stored_text_compare(a->text, b->text));
    }
    case TEXT_FIELD_UNDO_TEXT_STYLE: {
        return (!a->text_style || !b->text_style ? !!a->text_style - !!b->text_style : style_text_style_compare(a->text_style, b->text_style));
    }
    case TEXT_FIELD_UNDO_PARAGRAPH_LIMIT: {
        return u32_option_compare(a->paragraph_limit, b->paragraph_limit);
    }
    default:
        return 0;
    }
}
struct fragment_id_option fragment_id_option_clone(struct fragment_id_option x) {
    return x;
}
bool fragment_id_option_equal(struct fragment_id_option a, struct fragment_id_option b) {
    return a.some == b.some && (!a.some || fragment_id_equal(a.value, b.value));
}
int fragment_id_option_compare(struct fragment_id_option a, struct fragment_id_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fragment_id_compare(a.value, b.value);
}
struct calc_id calc_id_clone(struct calc_id x) {
    return x;
}
bool calc_id_equal(struct calc_id a, struct calc_id b) {
    return a.value == b.value;
}
int calc_id_compare(struct calc_id a, struct calc_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct use use_clone(struct use x) {
    return x;
}
bool use_equal(struct use a, struct use b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case USE_STORED:
        return a.stored.appended == b.stored.appended;
    default:
        return true;
    }
}
int use_compare(struct use a, struct use b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case USE_STORED: {
        return (a.stored.appended > b.stored.appended) - (a.stored.appended < b.stored.appended);
    }
    default:
        return 0;
    }
}
struct txn_undo txn_undo_clone(const struct txn_undo *x) {
    struct txn_undo copy = *x;
    switch (copy.kind) {
    case TXN_UNDO_INSERT:
        copy.insert.displaced = copy.insert.displaced ? BOX(node_key_node_cache_option_leaf_memo_option_triple_clone(copy.insert.displaced)) : nullptr;
        break;
    case TXN_UNDO_FIELDS:
        copy.fields.snapshot = copy.fields.snapshot ? BOX(node_fields_snapshot_clone(copy.fields.snapshot)) : nullptr;
        break;
    case TXN_UNDO_TEXT_FIELD:
        copy.text_field.field = text_field_undo_clone(&copy.text_field.field);
        break;
    case TXN_UNDO_REPARENT:
        copy.reparent = copy.reparent ? BOX(*copy.reparent) : nullptr;
        break;
    case TXN_UNDO_REMOVE:
        copy.remove = copy.remove ? BOX(remove_undo_clone(copy.remove)) : nullptr;
        break;
    case TXN_UNDO_OBSERVED:
        copy.observed.old = copy.observed.old ? BOX(observed_node_clone(copy.observed.old)) : nullptr;
        break;
    case TXN_UNDO_ACCEPTED_ROOT:
        copy.accepted_root.old = copy.accepted_root.old ? BOX(*copy.accepted_root.old) : nullptr;
        break;
    case TXN_UNDO_PATCHED_LIVE:
        copy.patched_live.old = copy.patched_live.old ? BOX(fragment_id_node_key_list_pair_clone(copy.patched_live.old)) : nullptr;
        break;
    case TXN_UNDO_PATCHED_CHAIN:
        copy.patched_chain = copy.patched_chain ? BOX(node_key_node_key_list_pair_clone(copy.patched_chain)) : nullptr;
        break;
    case TXN_UNDO_RECORDED:
        copy.recorded = copy.recorded ? BOX(deferred_resize_clone(copy.recorded)) : nullptr;
        break;
    default:
        break;
    }
    return copy;
}
bool txn_undo_equal(const struct txn_undo *a, const struct txn_undo *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case TXN_UNDO_INSERT:
        return node_key_equal(a->insert.key, b->insert.key) && a->insert.grew_slots == b->insert.grew_slots && (a->insert.displaced == b->insert.displaced || (a->insert.displaced && b->insert.displaced && node_key_node_cache_option_leaf_memo_option_triple_equal(a->insert.displaced, b->insert.displaced))) && node_key_equal(a->insert.parent, b->insert.parent) && epoch_equal(a->insert.parent_epoch, b->insert.parent_epoch);
    case TXN_UNDO_FIELDS:
        return node_key_equal(a->fields.key, b->fields.key) && (a->fields.snapshot == b->fields.snapshot || (a->fields.snapshot && b->fields.snapshot && node_fields_snapshot_equal(a->fields.snapshot, b->fields.snapshot)));
    case TXN_UNDO_TEXT_FIELD:
        return node_key_equal(a->text_field.key, b->text_field.key) && text_field_undo_equal(&a->text_field.field, &b->text_field.field) && epoch_equal(a->text_field.old_epoch, b->text_field.old_epoch);
    case TXN_UNDO_LEAF:
        return node_key_equal(a->leaf.key, b->leaf.key) && epoch_equal(a->leaf.epoch, b->leaf.epoch);
    case TXN_UNDO_EPOCH:
        return node_key_equal(a->epoch.key, b->epoch.key) && epoch_equal(a->epoch.old_epoch, b->epoch.old_epoch);
    case TXN_UNDO_REPARENT:
        return (a->reparent == b->reparent || (a->reparent && b->reparent && reparent_undo_equal(a->reparent, b->reparent)));
    case TXN_UNDO_REMOVE:
        return (a->remove == b->remove || (a->remove && b->remove && remove_undo_equal(a->remove, b->remove)));
    case TXN_UNDO_OBSERVED:
        return node_key_equal(a->observed.key, b->observed.key) && (a->observed.old == b->observed.old || (a->observed.old && b->observed.old && observed_node_equal(a->observed.old, b->observed.old)));
    case TXN_UNDO_OBSERVED_HEADER:
        return node_key_equal(a->observed_header.key, b->observed_header.key) && epoch_equal(a->observed_header.parent_epoch, b->observed_header.parent_epoch) && a->observed_header.parent_run == b->observed_header.parent_run;
    case TXN_UNDO_ACCEPTED_ROOT:
        return node_key_equal(a->accepted_root.key, b->accepted_root.key) && (a->accepted_root.old == b->accepted_root.old || (a->accepted_root.old && b->accepted_root.old && space_id_solver_fragment_id_triple_equal(a->accepted_root.old, b->accepted_root.old)));
    case TXN_UNDO_PATCHED_LIVE:
        return node_key_equal(a->patched_live.key, b->patched_live.key) && (a->patched_live.old == b->patched_live.old || (a->patched_live.old && b->patched_live.old && fragment_id_node_key_list_pair_equal(a->patched_live.old, b->patched_live.old)));
    case TXN_UNDO_PATCHED_FRAGMENT:
        return node_key_equal(a->patched_fragment.first, b->patched_fragment.first) && fragment_id_equal(a->patched_fragment.second, b->patched_fragment.second);
    case TXN_UNDO_PATCHED_CHAIN:
        return (a->patched_chain == b->patched_chain || (a->patched_chain && b->patched_chain && node_key_node_key_list_pair_equal(a->patched_chain, b->patched_chain)));
    case TXN_UNDO_ACCEPTED_LEGACY:
        return fragment_id_option_equal(a->accepted_legacy, b->accepted_legacy);
    case TXN_UNDO_CALCULATION:
        return calc_id_equal(a->calculation.first, b->calculation.first) && use_equal(a->calculation.second, b->calculation.second);
    case TXN_UNDO_RECORDED:
        return (a->recorded == b->recorded || (a->recorded && b->recorded && deferred_resize_equal(a->recorded, b->recorded)));
    default:
        return true;
    }
}
int txn_undo_compare(const struct txn_undo *a, const struct txn_undo *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case TXN_UNDO_INSERT: {
        int order = node_key_compare(a->insert.key, b->insert.key);
        if (!order) order = (a->insert.grew_slots > b->insert.grew_slots) - (a->insert.grew_slots < b->insert.grew_slots);
        if (!order) order = (!a->insert.displaced || !b->insert.displaced ? !!a->insert.displaced - !!b->insert.displaced : node_key_node_cache_option_leaf_memo_option_triple_compare(a->insert.displaced, b->insert.displaced));
        if (!order) order = node_key_compare(a->insert.parent, b->insert.parent);
        return order ? order : epoch_compare(a->insert.parent_epoch, b->insert.parent_epoch);
    }
    case TXN_UNDO_FIELDS: {
        int order = node_key_compare(a->fields.key, b->fields.key);
        return order ? order : (!a->fields.snapshot || !b->fields.snapshot ? !!a->fields.snapshot - !!b->fields.snapshot : node_fields_snapshot_compare(a->fields.snapshot, b->fields.snapshot));
    }
    case TXN_UNDO_TEXT_FIELD: {
        int order = node_key_compare(a->text_field.key, b->text_field.key);
        if (!order) order = text_field_undo_compare(&a->text_field.field, &b->text_field.field);
        return order ? order : epoch_compare(a->text_field.old_epoch, b->text_field.old_epoch);
    }
    case TXN_UNDO_LEAF: {
        int order = node_key_compare(a->leaf.key, b->leaf.key);
        return order ? order : epoch_compare(a->leaf.epoch, b->leaf.epoch);
    }
    case TXN_UNDO_EPOCH: {
        int order = node_key_compare(a->epoch.key, b->epoch.key);
        return order ? order : epoch_compare(a->epoch.old_epoch, b->epoch.old_epoch);
    }
    case TXN_UNDO_REPARENT: {
        return (!a->reparent || !b->reparent ? !!a->reparent - !!b->reparent : reparent_undo_compare(a->reparent, b->reparent));
    }
    case TXN_UNDO_REMOVE: {
        return (!a->remove || !b->remove ? !!a->remove - !!b->remove : remove_undo_compare(a->remove, b->remove));
    }
    case TXN_UNDO_OBSERVED: {
        int order = node_key_compare(a->observed.key, b->observed.key);
        return order ? order : (!a->observed.old || !b->observed.old ? !!a->observed.old - !!b->observed.old : observed_node_compare(a->observed.old, b->observed.old));
    }
    case TXN_UNDO_OBSERVED_HEADER: {
        int order = node_key_compare(a->observed_header.key, b->observed_header.key);
        if (!order) order = epoch_compare(a->observed_header.parent_epoch, b->observed_header.parent_epoch);
        return order ? order : (a->observed_header.parent_run > b->observed_header.parent_run) - (a->observed_header.parent_run < b->observed_header.parent_run);
    }
    case TXN_UNDO_ACCEPTED_ROOT: {
        int order = node_key_compare(a->accepted_root.key, b->accepted_root.key);
        return order ? order : (!a->accepted_root.old || !b->accepted_root.old ? !!a->accepted_root.old - !!b->accepted_root.old : space_id_solver_fragment_id_triple_compare(a->accepted_root.old, b->accepted_root.old));
    }
    case TXN_UNDO_PATCHED_LIVE: {
        int order = node_key_compare(a->patched_live.key, b->patched_live.key);
        return order ? order : (!a->patched_live.old || !b->patched_live.old ? !!a->patched_live.old - !!b->patched_live.old : fragment_id_node_key_list_pair_compare(a->patched_live.old, b->patched_live.old));
    }
    case TXN_UNDO_PATCHED_FRAGMENT: {
        int order = node_key_compare(a->patched_fragment.first, b->patched_fragment.first);
        return order ? order : fragment_id_compare(a->patched_fragment.second, b->patched_fragment.second);
    }
    case TXN_UNDO_PATCHED_CHAIN: {
        return (!a->patched_chain || !b->patched_chain ? !!a->patched_chain - !!b->patched_chain : node_key_node_key_list_pair_compare(a->patched_chain, b->patched_chain));
    }
    case TXN_UNDO_ACCEPTED_LEGACY: {
        return fragment_id_option_compare(a->accepted_legacy, b->accepted_legacy);
    }
    case TXN_UNDO_CALCULATION: {
        int order = calc_id_compare(a->calculation.first, b->calculation.first);
        return order ? order : use_compare(a->calculation.second, b->calculation.second);
    }
    case TXN_UNDO_RECORDED: {
        return (!a->recorded || !b->recorded ? !!a->recorded - !!b->recorded : deferred_resize_compare(a->recorded, b->recorded));
    }
    default:
        return 0;
    }
}
struct node_key_list_list node_key_list_list_clone(struct node_key_list_list x) {
    struct node_key_list_list copy = COPY(x);
    EACH (item, copy) *item = node_key_list_clone((*item));
    return copy;
}
bool node_key_list_list_equal(struct node_key_list_list a, struct node_key_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_key_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int node_key_list_list_compare(struct node_key_list_list a, struct node_key_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_key_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct node_key_list node_key_list_clone(struct node_key_list x) {
    struct node_key_list copy = COPY(x);
    return copy;
}
bool node_key_list_equal(struct node_key_list a, struct node_key_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_key_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int node_key_list_compare(struct node_key_list a, struct node_key_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_key_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct incremental_chunked_node_key incremental_chunked_node_key_clone(const struct incremental_chunked_node_key *x) {
    struct incremental_chunked_node_key copy = *x;
    copy.full = node_key_list_list_clone(copy.full);
    copy.top = node_key_list_clone(copy.top);
    return copy;
}
bool incremental_chunked_node_key_equal(const struct incremental_chunked_node_key *a, const struct incremental_chunked_node_key *b) {
    return node_key_list_list_equal(a->full, b->full) && node_key_list_equal(a->top, b->top);
}
int incremental_chunked_node_key_compare(const struct incremental_chunked_node_key *a, const struct incremental_chunked_node_key *b) {
    int order = node_key_list_list_compare(a->full, b->full);
    return order ? order : node_key_list_compare(a->top, b->top);
}
struct txn_undo_list_list txn_undo_list_list_clone(struct txn_undo_list_list x) {
    struct txn_undo_list_list copy = COPY(x);
    EACH (item, copy) *item = txn_undo_list_clone((*item));
    return copy;
}
bool txn_undo_list_list_equal(struct txn_undo_list_list a, struct txn_undo_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(txn_undo_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int txn_undo_list_list_compare(struct txn_undo_list_list a, struct txn_undo_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = txn_undo_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct txn_undo_list txn_undo_list_clone(struct txn_undo_list x) {
    struct txn_undo_list copy = COPY(x);
    EACH (item, copy) *item = txn_undo_clone(item);
    return copy;
}
bool txn_undo_list_equal(struct txn_undo_list a, struct txn_undo_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(txn_undo_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int txn_undo_list_compare(struct txn_undo_list a, struct txn_undo_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = txn_undo_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct incremental_chunked_txn_undo incremental_chunked_txn_undo_clone(const struct incremental_chunked_txn_undo *x) {
    struct incremental_chunked_txn_undo copy = *x;
    copy.full = txn_undo_list_list_clone(copy.full);
    copy.top = txn_undo_list_clone(copy.top);
    return copy;
}
bool incremental_chunked_txn_undo_equal(const struct incremental_chunked_txn_undo *a, const struct incremental_chunked_txn_undo *b) {
    return txn_undo_list_list_equal(a->full, b->full) && txn_undo_list_equal(a->top, b->top);
}
int incremental_chunked_txn_undo_compare(const struct incremental_chunked_txn_undo *a, const struct incremental_chunked_txn_undo *b) {
    int order = txn_undo_list_list_compare(a->full, b->full);
    return order ? order : txn_undo_list_compare(a->top, b->top);
}
struct txn_end txn_end_clone(struct txn_end x) {
    return x;
}
bool txn_end_equal(struct txn_end a, struct txn_end b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case TXN_END_ROLLBACK:
        return a.rollback == b.rollback;
    default:
        return true;
    }
}
int txn_end_compare(struct txn_end a, struct txn_end b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case TXN_END_ROLLBACK: {
        return (a.rollback > b.rollback) - (a.rollback < b.rollback);
    }
    default:
        return 0;
    }
}
struct txn_end_option txn_end_option_clone(struct txn_end_option x) {
    return x;
}
bool txn_end_option_equal(struct txn_end_option a, struct txn_end_option b) {
    return a.some == b.some && (!a.some || txn_end_equal(a.value, b.value));
}
int txn_end_option_compare(struct txn_end_option a, struct txn_end_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return txn_end_compare(a.value, b.value);
}
struct node_key_x8 node_key_x8_clone(const struct node_key_x8 *x) {
    return *x;
}
bool node_key_x8_equal(const struct node_key_x8 *a, const struct node_key_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(node_key_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int node_key_x8_compare(const struct node_key_x8 *a, const struct node_key_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = node_key_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct mark_page_box_list mark_page_box_list_clone(struct mark_page_box_list x) {
    struct mark_page_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(*(*item)) : nullptr;
    return copy;
}
bool mark_page_box_list_equal(struct mark_page_box_list a, struct mark_page_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && mark_page_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int mark_page_box_list_compare(struct mark_page_box_list a, struct mark_page_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : mark_page_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pages_mark_list_list pages_mark_list_list_clone(struct pages_mark_list_list x) {
    struct pages_mark_list_list copy = COPY(x);
    EACH (item, copy) *item = pages_mark_list_clone((*item));
    return copy;
}
bool pages_mark_list_list_equal(struct pages_mark_list_list a, struct pages_mark_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(pages_mark_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int pages_mark_list_list_compare(struct pages_mark_list_list a, struct pages_mark_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = pages_mark_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct node_marks node_marks_clone(const struct node_marks *x) {
    struct node_marks copy = *x;
    copy.dense = mark_page_box_list_clone(copy.dense);
    copy.touched = u8_list_clone(copy.touched);
    copy.chunks = pages_mark_list_list_clone(copy.chunks);
    return copy;
}
bool node_marks_equal(const struct node_marks *a, const struct node_marks *b) {
    return node_key_x8_equal(&a->inline_, &b->inline_) && a->inline_len == b->inline_len && mark_page_box_list_equal(a->dense, b->dense) && u8_list_equal(a->touched, b->touched) && pages_mark_list_list_equal(a->chunks, b->chunks) && a->entries == b->entries && a->count == b->count;
}
int node_marks_compare(const struct node_marks *a, const struct node_marks *b) {
    int order = node_key_x8_compare(&a->inline_, &b->inline_);
    if (!order) order = (a->inline_len > b->inline_len) - (a->inline_len < b->inline_len);
    if (!order) order = mark_page_box_list_compare(a->dense, b->dense);
    if (!order) order = u8_list_compare(a->touched, b->touched);
    if (!order) order = pages_mark_list_list_compare(a->chunks, b->chunks);
    if (!order) order = (a->entries > b->entries) - (a->entries < b->entries);
    return order ? order : (a->count > b->count) - (a->count < b->count);
}
struct retiring_list retiring_list_clone(struct retiring_list x) {
    struct retiring_list copy = COPY(x);
    EACH (item, copy) *item = retiring_clone(item);
    return copy;
}
bool retiring_list_equal(struct retiring_list a, struct retiring_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(retiring_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int retiring_list_compare(struct retiring_list a, struct retiring_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = retiring_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct incremental_removing incremental_removing_clone(const struct incremental_removing *x) {
    struct incremental_removing copy = *x;
    copy.undo = copy.undo ? BOX(remove_undo_clone(copy.undo)) : nullptr;
    copy.crossed = node_key_list_clone(copy.crossed);
    return copy;
}
bool incremental_removing_equal(const struct incremental_removing *a, const struct incremental_removing *b) {
    return (a->undo == b->undo || (a->undo && b->undo && remove_undo_equal(a->undo, b->undo))) && node_key_list_equal(a->crossed, b->crossed);
}
int incremental_removing_compare(const struct incremental_removing *a, const struct incremental_removing *b) {
    int order = (!a->undo || !b->undo ? !!a->undo - !!b->undo : remove_undo_compare(a->undo, b->undo));
    return order ? order : node_key_list_compare(a->crossed, b->crossed);
}
struct incremental_removing_option incremental_removing_option_clone(struct incremental_removing_option x) {
    struct incremental_removing_option copy = x;
    if (copy.some) copy.value = incremental_removing_clone(&copy.value);
    return copy;
}
bool incremental_removing_option_equal(struct incremental_removing_option a, struct incremental_removing_option b) {
    return a.some == b.some && (!a.some || incremental_removing_equal(&a.value, &b.value));
}
int incremental_removing_option_compare(struct incremental_removing_option a, struct incremental_removing_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return incremental_removing_compare(&a.value, &b.value);
}
struct pages_page_u64_box_list pages_page_u64_box_list_clone(struct pages_page_u64_box_list x) {
    struct pages_page_u64_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(pages_page_u64_clone((*item))) : nullptr;
    return copy;
}
bool pages_page_u64_box_list_equal(struct pages_page_u64_box_list a, struct pages_page_u64_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && pages_page_u64_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int pages_page_u64_box_list_compare(struct pages_page_u64_box_list a, struct pages_page_u64_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : pages_page_u64_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_pages_pages_u64 layout_pages_pages_u64_clone(const struct layout_pages_pages_u64 *x) {
    struct layout_pages_pages_u64 copy = *x;
    copy.index = page_index_clone(&copy.index);
    copy.pages = pages_page_u64_box_list_clone(copy.pages);
    return copy;
}
bool layout_pages_pages_u64_equal(const struct layout_pages_pages_u64 *a, const struct layout_pages_pages_u64 *b) {
    return page_index_equal(&a->index, &b->index) && pages_page_u64_box_list_equal(a->pages, b->pages) && a->live == b->live && a->overflow == b->overflow && u32_u32_pair_equal(a->recent, b->recent) && a->dense == b->dense;
}
int layout_pages_pages_u64_compare(const struct layout_pages_pages_u64 *a, const struct layout_pages_pages_u64 *b) {
    int order = page_index_compare(&a->index, &b->index);
    if (!order) order = pages_page_u64_box_list_compare(a->pages, b->pages);
    if (!order) order = (a->live > b->live) - (a->live < b->live);
    if (!order) order = (a->overflow > b->overflow) - (a->overflow < b->overflow);
    if (!order) order = u32_u32_pair_compare(a->recent, b->recent);
    return order ? order : (a->dense > b->dense) - (a->dense < b->dense);
}
struct size_node_key_pair_list size_node_key_pair_list_clone(struct size_node_key_pair_list x) {
    struct size_node_key_pair_list copy = COPY(x);
    return copy;
}
bool size_node_key_pair_list_equal(struct size_node_key_pair_list a, struct size_node_key_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_node_key_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_node_key_pair_list_compare(struct size_node_key_pair_list a, struct size_node_key_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_node_key_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct observed_entry_list observed_entry_list_clone(struct observed_entry_list x) {
    struct observed_entry_list copy = COPY(x);
    EACH (item, copy) *item = observed_entry_clone(item);
    return copy;
}
bool observed_entry_list_equal(struct observed_entry_list a, struct observed_entry_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(observed_entry_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int observed_entry_list_compare(struct observed_entry_list a, struct observed_entry_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = observed_entry_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct node_key_bool_pair node_key_bool_pair_clone(struct node_key_bool_pair x) {
    return x;
}
bool node_key_bool_pair_equal(struct node_key_bool_pair a, struct node_key_bool_pair b) {
    return node_key_equal(a.first, b.first) && a.second == b.second;
}
int node_key_bool_pair_compare(struct node_key_bool_pair a, struct node_key_bool_pair b) {
    int order = node_key_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct node_key_bool_pair_option node_key_bool_pair_option_clone(struct node_key_bool_pair_option x) {
    return x;
}
bool node_key_bool_pair_option_equal(struct node_key_bool_pair_option a, struct node_key_bool_pair_option b) {
    return a.some == b.some && (!a.some || node_key_bool_pair_equal(a.value, b.value));
}
int node_key_bool_pair_option_compare(struct node_key_bool_pair_option a, struct node_key_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return node_key_bool_pair_compare(a.value, b.value);
}
struct node_key_epoch_u64_u8_triple_map node_key_epoch_u64_u8_triple_map_clone(struct node_key_epoch_u64_u8_triple_map x) {
    struct node_key_epoch_u64_u8_triple_map copy = COPY(x);
    return copy;
}
bool node_key_epoch_u64_u8_triple_map_equal(struct node_key_epoch_u64_u8_triple_map a, struct node_key_epoch_u64_u8_triple_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_key_equal(a.at[i].key, b.at[i].key) && epoch_u64_u8_triple_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int node_key_epoch_u64_u8_triple_map_compare(struct node_key_epoch_u64_u8_triple_map a, struct node_key_epoch_u64_u8_triple_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_key_compare(a.at[i].key, b.at[i].key);
        if (!order) order = epoch_u64_u8_triple_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pending_questions pending_questions_clone(const struct pending_questions *x) {
    struct pending_questions copy = *x;
    copy.few = node_key_epoch_u64_u8_triple_map_clone(copy.few);
    copy.rest = copy.rest ? BOX(layout_pages_pages_epoch_u64_u8_triple_clone(copy.rest)) : nullptr;
    return copy;
}
bool pending_questions_equal(const struct pending_questions *a, const struct pending_questions *b) {
    return node_key_epoch_u64_u8_triple_map_equal(a->few, b->few) && (a->rest == b->rest || (a->rest && b->rest && layout_pages_pages_epoch_u64_u8_triple_equal(a->rest, b->rest)));
}
int pending_questions_compare(const struct pending_questions *a, const struct pending_questions *b) {
    int order = node_key_epoch_u64_u8_triple_map_compare(a->few, b->few);
    return order ? order : (!a->rest || !b->rest ? !!a->rest - !!b->rest : layout_pages_pages_epoch_u64_u8_triple_compare(a->rest, b->rest));
}
struct txn_state txn_state_clone(const struct txn_state *x) {
    struct txn_state copy = *x;
    copy.ancestor_undo = copy.ancestor_undo ? BOX(*copy.ancestor_undo) : nullptr;
    copy.dirty = incremental_chunked_node_key_clone(&copy.dirty);
    copy.dirty_set = node_marks_clone(&copy.dirty_set);
    copy.undo = incremental_chunked_txn_undo_clone(&copy.undo);
    copy.observed_saved = node_marks_clone(&copy.observed_saved);
    copy.roots_saved = node_marks_clone(&copy.roots_saved);
    copy.patched_saved = node_marks_clone(&copy.patched_saved);
    copy.removed_on_commit = node_key_list_clone(copy.removed_on_commit);
    copy.recycled = node_marks_clone(&copy.recycled);
    copy.retired = node_key_u32_pair_list_clone(copy.retired);
    copy.retiring = retiring_list_clone(copy.retiring);
    copy.removing = incremental_removing_option_clone(copy.removing);
    copy.isolated = layout_pages_pages_u64_clone(&copy.isolated);
    copy.scratch_heap = size_node_key_pair_list_clone(copy.scratch_heap);
    copy.scratch_queued = node_marks_clone(&copy.scratch_queued);
    copy.scratch_answers = observed_entry_list_clone(copy.scratch_answers);
    copy.pending_obs = pending_questions_clone(&copy.pending_obs);
    return copy;
}
bool txn_state_equal(const struct txn_state *a, const struct txn_state *b) {
    return txn_end_option_equal(a->ending, b->ending) && (a->ancestor_undo == b->ancestor_undo || (a->ancestor_undo && b->ancestor_undo && ancestor_undo_equal(a->ancestor_undo, b->ancestor_undo))) && a->validating == b->validating && a->active == b->active && a->turn_begun == b->turn_begun && a->flushed_since_turn == b->flushed_since_turn && incremental_chunked_node_key_equal(&a->dirty, &b->dirty) && a->other_dirty == b->other_dirty && node_marks_equal(&a->dirty_set, &b->dirty_set) && incremental_chunked_txn_undo_equal(&a->undo, &b->undo) && node_marks_equal(&a->observed_saved, &b->observed_saved) && node_marks_equal(&a->roots_saved, &b->roots_saved) && node_marks_equal(&a->patched_saved, &b->patched_saved) && a->legacy_saved == b->legacy_saved && node_key_list_equal(a->removed_on_commit, b->removed_on_commit) && a->calculations == b->calculations && a->initial_slots == b->initial_slots && node_marks_equal(&a->recycled, &b->recycled) && node_key_u32_pair_list_equal(a->retired, b->retired) && retiring_list_equal(a->retiring, b->retiring) && incremental_removing_option_equal(a->removing, b->removing) && layout_pages_pages_u64_equal(&a->isolated, &b->isolated) && size_node_key_pair_list_equal(a->scratch_heap, b->scratch_heap) && node_marks_equal(&a->scratch_queued, &b->scratch_queued) && observed_entry_list_equal(a->scratch_answers, b->scratch_answers) && node_key_bool_pair_option_equal(a->walked, b->walked) && a->as_wide == b->as_wide && a->spent_alone == b->spent_alone && a->moved == b->moved && a->framed == b->framed && pending_questions_equal(&a->pending_obs, &b->pending_obs) && a->run_before == b->run_before;
}
int txn_state_compare(const struct txn_state *a, const struct txn_state *b) {
    int order = txn_end_option_compare(a->ending, b->ending);
    if (!order) order = (!a->ancestor_undo || !b->ancestor_undo ? !!a->ancestor_undo - !!b->ancestor_undo : ancestor_undo_compare(a->ancestor_undo, b->ancestor_undo));
    if (!order) order = (a->validating > b->validating) - (a->validating < b->validating);
    if (!order) order = (a->active > b->active) - (a->active < b->active);
    if (!order) order = (a->turn_begun > b->turn_begun) - (a->turn_begun < b->turn_begun);
    if (!order) order = (a->flushed_since_turn > b->flushed_since_turn) - (a->flushed_since_turn < b->flushed_since_turn);
    if (!order) order = incremental_chunked_node_key_compare(&a->dirty, &b->dirty);
    if (!order) order = (a->other_dirty > b->other_dirty) - (a->other_dirty < b->other_dirty);
    if (!order) order = node_marks_compare(&a->dirty_set, &b->dirty_set);
    if (!order) order = incremental_chunked_txn_undo_compare(&a->undo, &b->undo);
    if (!order) order = node_marks_compare(&a->observed_saved, &b->observed_saved);
    if (!order) order = node_marks_compare(&a->roots_saved, &b->roots_saved);
    if (!order) order = node_marks_compare(&a->patched_saved, &b->patched_saved);
    if (!order) order = (a->legacy_saved > b->legacy_saved) - (a->legacy_saved < b->legacy_saved);
    if (!order) order = node_key_list_compare(a->removed_on_commit, b->removed_on_commit);
    if (!order) order = (a->calculations > b->calculations) - (a->calculations < b->calculations);
    if (!order) order = (a->initial_slots > b->initial_slots) - (a->initial_slots < b->initial_slots);
    if (!order) order = node_marks_compare(&a->recycled, &b->recycled);
    if (!order) order = node_key_u32_pair_list_compare(a->retired, b->retired);
    if (!order) order = retiring_list_compare(a->retiring, b->retiring);
    if (!order) order = incremental_removing_option_compare(a->removing, b->removing);
    if (!order) order = layout_pages_pages_u64_compare(&a->isolated, &b->isolated);
    if (!order) order = size_node_key_pair_list_compare(a->scratch_heap, b->scratch_heap);
    if (!order) order = node_marks_compare(&a->scratch_queued, &b->scratch_queued);
    if (!order) order = observed_entry_list_compare(a->scratch_answers, b->scratch_answers);
    if (!order) order = node_key_bool_pair_option_compare(a->walked, b->walked);
    if (!order) order = (a->as_wide > b->as_wide) - (a->as_wide < b->as_wide);
    if (!order) order = (a->spent_alone > b->spent_alone) - (a->spent_alone < b->spent_alone);
    if (!order) order = (a->moved > b->moved) - (a->moved < b->moved);
    if (!order) order = (a->framed > b->framed) - (a->framed < b->framed);
    if (!order) order = pending_questions_compare(&a->pending_obs, &b->pending_obs);
    return order ? order : (a->run_before > b->run_before) - (a->run_before < b->run_before);
}
struct txn_state txn_state_default(void) {
    return (struct txn_state){.dirty = incremental_chunked_node_key_default(), .undo = incremental_chunked_txn_undo_default(), .isolated = layout_pages_pages_u64_default()};
}
struct retiring retiring_clone(const struct retiring *x) {
    struct retiring copy = *x;
    switch (copy.kind) {
    case RETIRING_CHILDREN:
        copy.children = released_clone(&copy.children);
        break;
    default:
        break;
    }
    return copy;
}
bool retiring_equal(const struct retiring *a, const struct retiring *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case RETIRING_HELD:
        return fragment_id_equal(a->held, b->held);
    case RETIRING_FRAGMENT:
        return fragment_id_equal(a->fragment, b->fragment);
    case RETIRING_CHILDREN:
        return released_equal(&a->children, &b->children);
    case RETIRING_BOUNDARY:
        return node_key_equal(a->boundary, b->boundary);
    default:
        return true;
    }
}
int retiring_compare(const struct retiring *a, const struct retiring *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case RETIRING_HELD: {
        return fragment_id_compare(a->held, b->held);
    }
    case RETIRING_FRAGMENT: {
        return fragment_id_compare(a->fragment, b->fragment);
    }
    case RETIRING_CHILDREN: {
        return released_compare(&a->children, &b->children);
    }
    case RETIRING_BOUNDARY: {
        return node_key_compare(a->boundary, b->boundary);
    }
    default:
        return 0;
    }
}
struct calculations_lengths calculations_lengths_clone(struct calculations_lengths x) {
    return x;
}
bool calculations_lengths_equal(struct calculations_lengths a, struct calculations_lengths b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case CALCULATIONS_LENGTHS_BOX:
        return (a.box == b.box || (a.box && b.box && style_box_style_equal(a.box, b.box)));
    case CALCULATIONS_LENGTHS_TEXT:
        return (a.text == b.text || (a.text && b.text && style_text_style_equal(a.text, b.text)));
    default:
        return true;
    }
}
int calculations_lengths_compare(struct calculations_lengths a, struct calculations_lengths b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case CALCULATIONS_LENGTHS_BOX: {
        return (!a.box || !b.box ? !!a.box - !!b.box : style_box_style_compare(a.box, b.box));
    }
    case CALCULATIONS_LENGTHS_TEXT: {
        return (!a.text || !b.text ? !!a.text - !!b.text : style_text_style_compare(a.text, b.text));
    }
    default:
        return 0;
    }
}
struct calc_id_layout_calculations_record_map calc_id_layout_calculations_record_map_clone(struct calc_id_layout_calculations_record_map x) {
    struct calc_id_layout_calculations_record_map copy = COPY(x);
    return copy;
}
bool calc_id_layout_calculations_record_map_equal(struct calc_id_layout_calculations_record_map a, struct calc_id_layout_calculations_record_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(calc_id_equal(a.at[i].key, b.at[i].key) && layout_calculations_record_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int calc_id_layout_calculations_record_map_compare(struct calc_id_layout_calculations_record_map a, struct calc_id_layout_calculations_record_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = calc_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = layout_calculations_record_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_calc_id_list_map size_calc_id_list_map_clone(struct size_calc_id_list_map x) {
    struct size_calc_id_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = calc_id_list_clone(item->value);
    }
    return copy;
}
bool size_calc_id_list_map_equal(struct size_calc_id_list_map a, struct size_calc_id_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && calc_id_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int size_calc_id_list_map_compare(struct size_calc_id_list_map a, struct size_calc_id_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = calc_id_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct calculations_owners calculations_owners_clone(const struct calculations_owners *x) {
    struct calculations_owners copy = *x;
    copy.records = calc_id_layout_calculations_record_map_clone(copy.records);
    copy.spare = size_calc_id_list_map_clone(copy.spare);
    return copy;
}
bool calculations_owners_equal(const struct calculations_owners *a, const struct calculations_owners *b) {
    return true && calc_id_layout_calculations_record_map_equal(a->records, b->records) && size_calc_id_list_map_equal(a->spare, b->spare) && a->kept == b->kept;
}
int calculations_owners_compare(const struct calculations_owners *a, const struct calculations_owners *b) {
    int order = 0;
    if (!order) order = calc_id_layout_calculations_record_map_compare(a->records, b->records);
    if (!order) order = size_calc_id_list_map_compare(a->spare, b->spare);
    return order ? order : (a->kept > b->kept) - (a->kept < b->kept);
}
struct layout_calculations_record layout_calculations_record_clone(const struct layout_calculations_record *x) {
    return *x;
}
bool layout_calculations_record_equal(const struct layout_calculations_record *a, const struct layout_calculations_record *b) {
    return a->hash == b->hash && a->len == b->len && a->users == b->users;
}
int layout_calculations_record_compare(const struct layout_calculations_record *a, const struct layout_calculations_record *b) {
    int order = (a->hash > b->hash) - (a->hash < b->hash);
    if (!order) order = (a->len > b->len) - (a->len < b->len);
    return order ? order : (a->users > b->users) - (a->users < b->users);
}
struct bookmark bookmark_clone(const struct bookmark *x) {
    struct bookmark copy = *x;
    copy.overlays = size_set_clone(copy.overlays);
    copy.scroll = copy.scroll ? BOX(*copy.scroll) : nullptr;
    return copy;
}
bool bookmark_equal(const struct bookmark *a, const struct bookmark *b) {
    return fragment_id_equal(a->fragment, b->fragment) && a->serial == b->serial && a->first == b->first && a->end == b->end && size_set_equal(a->overlays, b->overlays) && (a->scroll == b->scroll || (a->scroll && b->scroll && children_scroll_rows_equal(a->scroll, b->scroll)));
}
int bookmark_compare(const struct bookmark *a, const struct bookmark *b) {
    int order = fragment_id_compare(a->fragment, b->fragment);
    if (!order) order = (a->serial > b->serial) - (a->serial < b->serial);
    if (!order) order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->end > b->end) - (a->end < b->end);
    if (!order) order = size_set_compare(a->overlays, b->overlays);
    return order ? order : (!a->scroll || !b->scroll ? !!a->scroll - !!b->scroll : children_scroll_rows_compare(a->scroll, b->scroll));
}
struct scroll_content scroll_content_clone(struct scroll_content x) {
    return x;
}
bool scroll_content_equal(struct scroll_content a, struct scroll_content b) {
    return i64_x4_equal(&a.bounds, &b.bounds);
}
int scroll_content_compare(struct scroll_content a, struct scroll_content b) {
    return i64_x4_compare(&a.bounds, &b.bounds);
}
struct children_scroll_rows children_scroll_rows_clone(const struct children_scroll_rows *x) {
    return *x;
}
bool children_scroll_rows_equal(const struct children_scroll_rows *a, const struct children_scroll_rows *b) {
    return scroll_content_equal(a->content, b->content) && baselines_equal(a->baselines, b->baselines) && epoch_equal(a->epoch, b->epoch);
}
int children_scroll_rows_compare(const struct children_scroll_rows *a, const struct children_scroll_rows *b) {
    int order = scroll_content_compare(a->content, b->content);
    if (!order) order = baselines_compare(a->baselines, b->baselines);
    return order ? order : epoch_compare(a->epoch, b->epoch);
}
struct bookmarks bookmarks_clone(const struct bookmarks *x) {
    return *x;
}
bool bookmarks_equal(const struct bookmarks *a, const struct bookmarks *b) {
    return a->value == b->value;
}
int bookmarks_compare(const struct bookmarks *a, const struct bookmarks *b) {
    return 0;
}
struct saved saved_clone(const struct saved *x) {
    struct saved copy = *x;
    copy.children = child_list_clone(&copy.children);
    return copy;
}
bool saved_equal(const struct saved *a, const struct saved *b) {
    return child_list_equal(&a->children, &b->children) && a->first == b->first && a->end == b->end && a->next == b->next;
}
int saved_compare(const struct saved *a, const struct saved *b) {
    int order = child_list_compare(&a->children, &b->children);
    if (!order) order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->end > b->end) - (a->end < b->end);
    return order ? order : (a->next > b->next) - (a->next < b->next);
}
struct child_resume child_resume_clone(const struct child_resume *x) {
    struct child_resume copy = *x;
    copy.children = child_list_clone(&copy.children);
    return copy;
}
bool child_resume_equal(const struct child_resume *a, const struct child_resume *b) {
    return a->tree == b->tree && (a->arena == b->arena || (a->arena && b->arena && fragment_arena_equal(a->arena, b->arena))) && node_key_equal(a->node, b->node) && child_list_equal(&a->children, &b->children) && a->first == b->first && a->end == b->end;
}
int child_resume_compare(const struct child_resume *a, const struct child_resume *b) {
    int order = 0;
    if (!order) order = (!a->arena || !b->arena ? !!a->arena - !!b->arena : fragment_arena_compare(a->arena, b->arena));
    if (!order) order = node_key_compare(a->node, b->node);
    if (!order) order = child_list_compare(&a->children, &b->children);
    if (!order) order = (a->first > b->first) - (a->first < b->first);
    return order ? order : (a->end > b->end) - (a->end < b->end);
}
struct completed_children completed_children_clone(const struct completed_children *x) {
    return *x;
}
bool completed_children_equal(const struct completed_children *a, const struct completed_children *b) {
    return (a->arena == b->arena || (a->arena && b->arena && fragment_arena_equal(a->arena, b->arena))) && (a->bookmarks == b->bookmarks || (a->bookmarks && b->bookmarks && bookmarks_equal(a->bookmarks, b->bookmarks))) && node_key_equal(a->node, b->node) && fragment_id_equal(a->fragment, b->fragment) && a->serial == b->serial;
}
int completed_children_compare(const struct completed_children *a, const struct completed_children *b) {
    int order = (!a->arena || !b->arena ? !!a->arena - !!b->arena : fragment_arena_compare(a->arena, b->arena));
    if (!order) order = (!a->bookmarks || !b->bookmarks ? !!a->bookmarks - !!b->bookmarks : bookmarks_compare(a->bookmarks, b->bookmarks));
    if (!order) order = node_key_compare(a->node, b->node);
    if (!order) order = fragment_id_compare(a->fragment, b->fragment);
    return order ? order : (a->serial > b->serial) - (a->serial < b->serial);
}
struct child_answers child_answers_clone(const struct child_answers *x) {
    return *x;
}
bool child_answers_equal(const struct child_answers *a, const struct child_answers *b) {
    return a->serial == b->serial && (a->caches == b->caches || (a->caches && b->caches && layout_pages_pages_node_cache_equal(a->caches, b->caches)));
}
int child_answers_compare(const struct child_answers *a, const struct child_answers *b) {
    int order = (a->serial > b->serial) - (a->serial < b->serial);
    return order ? order : (!a->caches || !b->caches ? !!a->caches - !!b->caches : layout_pages_pages_node_cache_compare(a->caches, b->caches));
}
struct saved_children saved_children_clone(const struct saved_children *x) {
    return *x;
}
bool saved_children_equal(const struct saved_children *a, const struct saved_children *b) {
    return a->tree == b->tree && (a->state == b->state || (a->state && b->state && job_state_equal(a->state, b->state))) && (a->mark == b->mark || (a->mark && b->mark && bookmark_equal(a->mark, b->mark))) && node_key_equal(a->node, b->node) && space_id_equal(a->space, b->space) && (a->read == b->read || (a->read && b->read && any_equal((*a->read), (*b->read))));
}
int saved_children_compare(const struct saved_children *a, const struct saved_children *b) {
    int order = 0;
    if (!order) order = (!a->state || !b->state ? !!a->state - !!b->state : job_state_compare(a->state, b->state));
    if (!order) order = (!a->mark || !b->mark ? !!a->mark - !!b->mark : bookmark_compare(a->mark, b->mark));
    if (!order) order = node_key_compare(a->node, b->node);
    if (!order) order = space_id_compare(a->space, b->space);
    return order ? order : (!a->read || !b->read ? !!a->read - !!b->read : any_compare((*a->read), (*b->read)));
}
struct deferred_edits deferred_edits_clone(const struct deferred_edits *x) {
    return *x;
}
bool deferred_edits_equal(const struct deferred_edits *a, const struct deferred_edits *b) {
    return u8_x2_equal(&a->value, &b->value);
}
int deferred_edits_compare(const struct deferred_edits *a, const struct deferred_edits *b) {
    return u8_x2_compare(&a->value, &b->value);
}
struct deferred_resize_list deferred_resize_list_clone(struct deferred_resize_list x) {
    struct deferred_resize_list copy = COPY(x);
    EACH (item, copy) *item = deferred_resize_clone(item);
    return copy;
}
bool deferred_resize_list_equal(struct deferred_resize_list a, struct deferred_resize_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(deferred_resize_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int deferred_resize_list_compare(struct deferred_resize_list a, struct deferred_resize_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = deferred_resize_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct deferred_deferred deferred_deferred_clone(const struct deferred_deferred *x) {
    struct deferred_deferred copy = *x;
    copy.roots = node_key_list_clone(copy.roots);
    copy.waiting = deferred_resize_list_clone(copy.waiting);
    return copy;
}
bool deferred_deferred_equal(const struct deferred_deferred *a, const struct deferred_deferred *b) {
    return node_key_list_equal(a->roots, b->roots) && node_key_option_equal(a->collecting, b->collecting) && a->resizes == b->resizes && deferred_edits_equal(&a->edits, &b->edits) && node_key_option_equal(a->settling, b->settling) && deferred_resize_list_equal(a->waiting, b->waiting);
}
int deferred_deferred_compare(const struct deferred_deferred *a, const struct deferred_deferred *b) {
    int order = node_key_list_compare(a->roots, b->roots);
    if (!order) order = node_key_option_compare(a->collecting, b->collecting);
    if (!order) order = (a->resizes > b->resizes) - (a->resizes < b->resizes);
    if (!order) order = deferred_edits_compare(&a->edits, &b->edits);
    if (!order) order = node_key_option_compare(a->settling, b->settling);
    return order ? order : deferred_resize_list_compare(a->waiting, b->waiting);
}
struct cold_obs_list cold_obs_list_clone(struct cold_obs_list x) {
    struct cold_obs_list copy = COPY(x);
    return copy;
}
bool cold_obs_list_equal(struct cold_obs_list a, struct cold_obs_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(cold_obs_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int cold_obs_list_compare(struct cold_obs_list a, struct cold_obs_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = cold_obs_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct deferred_resize deferred_resize_clone(const struct deferred_resize *x) {
    struct deferred_resize copy = *x;
    copy.below = cold_obs_list_clone(copy.below);
    copy.records = cold_obs_list_clone(copy.records);
    return copy;
}
bool deferred_resize_equal(const struct deferred_resize *a, const struct deferred_resize *b) {
    return node_key_equal(a->root, b->root) && fragment_id_equal(a->layout, b->layout) && cold_obs_list_equal(a->below, b->below) && cold_obs_list_equal(a->records, b->records) && a->of_turn == b->of_turn;
}
int deferred_resize_compare(const struct deferred_resize *a, const struct deferred_resize *b) {
    int order = node_key_compare(a->root, b->root);
    if (!order) order = fragment_id_compare(a->layout, b->layout);
    if (!order) order = cold_obs_list_compare(a->below, b->below);
    if (!order) order = cold_obs_list_compare(a->records, b->records);
    return order ? order : (a->of_turn > b->of_turn) - (a->of_turn < b->of_turn);
}
struct deferred_runs deferred_runs_clone(const struct deferred_runs *x) {
    struct deferred_runs copy = *x;
    copy.new = bool_list_clone(copy.new);
    copy.old = u64_set_clone(copy.old);
    return copy;
}
bool deferred_runs_equal(const struct deferred_runs *a, const struct deferred_runs *b) {
    return a->base == b->base && bool_list_equal(a->new, b->new) && u64_set_equal(a->old, b->old);
}
int deferred_runs_compare(const struct deferred_runs *a, const struct deferred_runs *b) {
    int order = (a->base > b->base) - (a->base < b->base);
    if (!order) order = bool_list_compare(a->new, b->new);
    return order ? order : u64_set_compare(a->old, b->old);
}
struct observe_caller observe_caller_clone(struct observe_caller x) {
    return x;
}
bool observe_caller_equal(struct observe_caller a, struct observe_caller b) {
    return node_key_equal(a.node, b.node) && a.solver == b.solver && epoch_equal(a.epoch, b.epoch) && a.run == b.run && a.joined == b.joined && a.earlier == b.earlier && a.measuring == b.measuring;
}
int observe_caller_compare(struct observe_caller a, struct observe_caller b) {
    int order = node_key_compare(a.node, b.node);
    if (!order) order = (a.solver > b.solver) - (a.solver < b.solver);
    if (!order) order = epoch_compare(a.epoch, b.epoch);
    if (!order) order = (a.run > b.run) - (a.run < b.run);
    if (!order) order = (a.joined > b.joined) - (a.joined < b.joined);
    if (!order) order = (a.earlier > b.earlier) - (a.earlier < b.earlier);
    return order ? order : (a.measuring > b.measuring) - (a.measuring < b.measuring);
}
struct observe_kept observe_kept_clone(const struct observe_kept *x) {
    return *x;
}
bool observe_kept_equal(const struct observe_kept *a, const struct observe_kept *b) {
    return a->questions == b->questions && a->same_run == b->same_run && a->replaced == b->replaced;
}
int observe_kept_compare(const struct observe_kept *a, const struct observe_kept *b) {
    int order = (a->questions > b->questions) - (a->questions < b->questions);
    if (!order) order = (a->same_run > b->same_run) - (a->same_run < b->same_run);
    return order ? order : (a->replaced > b->replaced) - (a->replaced < b->replaced);
}
struct space_name space_name_clone(struct space_name x) {
    return x;
}
bool space_name_equal(struct space_name a, struct space_name b) {
    return a.value == b.value;
}
int space_name_compare(struct space_name a, struct space_name b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct observe_asked observe_asked_clone(struct observe_asked x) {
    return x;
}
bool observe_asked_equal(struct observe_asked a, struct observe_asked b) {
    return space_name_equal(a.value, b.value);
}
int observe_asked_compare(struct observe_asked a, struct observe_asked b) {
    return space_name_compare(a.value, b.value);
}
struct observed_entry observed_entry_clone(const struct observed_entry *x) {
    struct observed_entry copy = *x;
    switch (copy.kind) {
    case OBSERVED_ENTRY_INTRINSIC:
        copy.intrinsic.second = SHARE(copy.intrinsic.second);
        break;
    case OBSERVED_ENTRY_ALLOWS:
        copy.allows.second = SHARE(copy.allows.second);
        break;
    default:
        break;
    }
    return copy;
}
bool observed_entry_equal(const struct observed_entry *a, const struct observed_entry *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case OBSERVED_ENTRY_BOX:
        return a->box.first == b->box.first && a->box.second == b->box.second && observe_asked_equal(a->box.third, b->box.third) && fragment_id_equal(a->box.fourth, b->box.fourth);
    case OBSERVED_ENTRY_INTRINSIC:
        return a->intrinsic.first == b->intrinsic.first && (a->intrinsic.second == b->intrinsic.second || (a->intrinsic.second && b->intrinsic.second && intrinsic_answer_equal(a->intrinsic.second, b->intrinsic.second)));
    case OBSERVED_ENTRY_ALLOWS:
        return a->allows.first == b->allows.first && (a->allows.second == b->allows.second || (a->allows.second && b->allows.second && intrinsic_answer_equal(a->allows.second, b->allows.second)));
    default:
        return true;
    }
}
int observed_entry_compare(const struct observed_entry *a, const struct observed_entry *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case OBSERVED_ENTRY_BOX: {
        int order = (a->box.first > b->box.first) - (a->box.first < b->box.first);
        if (!order) order = (a->box.second > b->box.second) - (a->box.second < b->box.second);
        if (!order) order = observe_asked_compare(a->box.third, b->box.third);
        return order ? order : fragment_id_compare(a->box.fourth, b->box.fourth);
    }
    case OBSERVED_ENTRY_INTRINSIC: {
        int order = (a->intrinsic.first > b->intrinsic.first) - (a->intrinsic.first < b->intrinsic.first);
        return order ? order : (!a->intrinsic.second || !b->intrinsic.second ? !!a->intrinsic.second - !!b->intrinsic.second : intrinsic_answer_compare(a->intrinsic.second, b->intrinsic.second));
    }
    case OBSERVED_ENTRY_ALLOWS: {
        int order = (a->allows.first > b->allows.first) - (a->allows.first < b->allows.first);
        return order ? order : (!a->allows.second || !b->allows.second ? !!a->allows.second - !!b->allows.second : intrinsic_answer_compare(a->allows.second, b->allows.second));
    }
    default:
        return 0;
    }
}
struct intrinsic_answer intrinsic_answer_clone(const struct intrinsic_answer *x) {
    struct intrinsic_answer copy = *x;
    copy.input = compact_intrinsic_key_clone(&copy.input);
    return copy;
}
bool intrinsic_answer_equal(const struct intrinsic_answer *a, const struct intrinsic_answer *b) {
    return compact_intrinsic_key_equal(&a->input, &b->input) && min_max_sizes_equal(a->sizes, b->sizes);
}
int intrinsic_answer_compare(const struct intrinsic_answer *a, const struct intrinsic_answer *b) {
    int order = compact_intrinsic_key_compare(&a->input, &b->input);
    return order ? order : min_max_sizes_compare(a->sizes, b->sizes);
}
struct observed_entry_x2 observed_entry_x2_clone(const struct observed_entry_x2 *x) {
    struct observed_entry_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = observed_entry_clone(&copy.at[i]);
    return copy;
}
bool observed_entry_x2_equal(const struct observed_entry_x2 *a, const struct observed_entry_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(observed_entry_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int observed_entry_x2_compare(const struct observed_entry_x2 *a, const struct observed_entry_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = observed_entry_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct observed_questions observed_questions_clone(const struct observed_questions *x) {
    struct observed_questions copy = *x;
    switch (copy.kind) {
    case OBSERVED_QUESTIONS_ONE:
        copy.one = observed_entry_clone(&copy.one);
        break;
    case OBSERVED_QUESTIONS_TWO:
        copy.two = observed_entry_x2_clone(&copy.two);
        break;
    case OBSERVED_QUESTIONS_MANY:
        copy.many = observed_entry_list_clone(copy.many);
        break;
    default:
        break;
    }
    return copy;
}
bool observed_questions_equal(const struct observed_questions *a, const struct observed_questions *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case OBSERVED_QUESTIONS_ONE:
        return observed_entry_equal(&a->one, &b->one);
    case OBSERVED_QUESTIONS_TWO:
        return observed_entry_x2_equal(&a->two, &b->two);
    case OBSERVED_QUESTIONS_MANY:
        return observed_entry_list_equal(a->many, b->many);
    default:
        return true;
    }
}
int observed_questions_compare(const struct observed_questions *a, const struct observed_questions *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case OBSERVED_QUESTIONS_ONE: {
        return observed_entry_compare(&a->one, &b->one);
    }
    case OBSERVED_QUESTIONS_TWO: {
        return observed_entry_x2_compare(&a->two, &b->two);
    }
    case OBSERVED_QUESTIONS_MANY: {
        return observed_entry_list_compare(a->many, b->many);
    }
    default:
        return 0;
    }
}
struct observed_node observed_node_clone(const struct observed_node *x) {
    struct observed_node copy = *x;
    copy.questions = observed_questions_clone(&copy.questions);
    return copy;
}
bool observed_node_equal(const struct observed_node *a, const struct observed_node *b) {
    return node_key_equal(a->parent_raw, b->parent_raw) && epoch_equal(a->parent_epoch, b->parent_epoch) && a->parent_run == b->parent_run && a->run_serial == b->run_serial && observed_questions_equal(&a->questions, &b->questions) && fragment_id_equal(a->accepted_raw, b->accepted_raw) && a->standing == b->standing && a->missed == b->missed && a->held == b->held && a->flags == b->flags;
}
int observed_node_compare(const struct observed_node *a, const struct observed_node *b) {
    int order = node_key_compare(a->parent_raw, b->parent_raw);
    if (!order) order = epoch_compare(a->parent_epoch, b->parent_epoch);
    if (!order) order = (a->parent_run > b->parent_run) - (a->parent_run < b->parent_run);
    if (!order) order = (a->run_serial > b->run_serial) - (a->run_serial < b->run_serial);
    if (!order) order = observed_questions_compare(&a->questions, &b->questions);
    if (!order) order = fragment_id_compare(a->accepted_raw, b->accepted_raw);
    if (!order) order = (a->standing > b->standing) - (a->standing < b->standing);
    if (!order) order = (a->missed > b->missed) - (a->missed < b->missed);
    if (!order) order = (a->held > b->held) - (a->held < b->held);
    return order ? order : (a->flags > b->flags) - (a->flags < b->flags);
}
struct held_fragment held_fragment_clone(const struct held_fragment *x) {
    struct held_fragment copy = *x;
    copy.first = fragment_arena_clone(&copy.first);
    return copy;
}
bool held_fragment_equal(const struct held_fragment *a, const struct held_fragment *b) {
    return fragment_arena_equal(&a->first, &b->first) && fragment_id_equal(a->second, b->second);
}
int held_fragment_compare(const struct held_fragment *a, const struct held_fragment *b) {
    int order = fragment_arena_compare(&a->first, &b->first);
    return order ? order : fragment_id_compare(a->second, b->second);
}
struct held_answers held_answers_clone(const struct held_answers *x) {
    struct held_answers copy = *x;
    copy.arena = fragment_arena_clone(&copy.arena);
    return copy;
}
bool held_answers_equal(const struct held_answers *a, const struct held_answers *b) {
    return fragment_arena_equal(&a->arena, &b->arena) && (a->answers == b->answers || (a->answers && b->answers && observed_entry_list_equal((*a->answers), (*b->answers)))) && a->held == b->held;
}
int held_answers_compare(const struct held_answers *a, const struct held_answers *b) {
    int order = fragment_arena_compare(&a->arena, &b->arena);
    if (!order) order = (!a->answers || !b->answers ? !!a->answers - !!b->answers : observed_entry_list_compare((*a->answers), (*b->answers)));
    return order ? order : (a->held > b->held) - (a->held < b->held);
}
struct job_budget job_budget_clone(struct job_budget x) {
    return x;
}
bool job_budget_equal(struct job_budget a, struct job_budget b) {
    return a.remaining == b.remaining && a.spent == b.spent;
}
int job_budget_compare(struct job_budget a, struct job_budget b) {
    int order = (a.remaining > b.remaining) - (a.remaining < b.remaining);
    return order ? order : (a.spent > b.spent) - (a.spent < b.spent);
}
struct layout_checkpoints layout_checkpoints_clone(const struct layout_checkpoints *x) {
    return *x;
}
bool layout_checkpoints_equal(const struct layout_checkpoints *a, const struct layout_checkpoints *b) {
    return job_budget_equal(a->value, b->value);
}
int layout_checkpoints_compare(const struct layout_checkpoints *a, const struct layout_checkpoints *b) {
    return job_budget_compare(a->value, b->value);
}
struct layout_work layout_work_clone(struct layout_work x) {
    return x;
}
bool layout_work_equal(struct layout_work a, struct layout_work b) {
    (void)a;
    (void)b;
    return true;
}
int layout_work_compare(struct layout_work a, struct layout_work b) {
    (void)a;
    (void)b;
    return 0;
}
struct receipt_op_list receipt_op_list_clone(struct receipt_op_list x) {
    struct receipt_op_list copy = COPY(x);
    EACH (item, copy) *item = receipt_op_clone(item);
    return copy;
}
bool receipt_op_list_equal(struct receipt_op_list a, struct receipt_op_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(receipt_op_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int receipt_op_list_compare(struct receipt_op_list a, struct receipt_op_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = receipt_op_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_receipt layout_receipt_clone(const struct layout_receipt *x) {
    struct layout_receipt copy = *x;
    copy.ops = receipt_op_list_clone(copy.ops);
    return copy;
}
bool layout_receipt_equal(const struct layout_receipt *a, const struct layout_receipt *b) {
    return fragment_id_option_equal(a->base_root, b->base_root) && fragment_id_equal(a->new_root, b->new_root) && receipt_op_list_equal(a->ops, b->ops);
}
int layout_receipt_compare(const struct layout_receipt *a, const struct layout_receipt *b) {
    int order = fragment_id_option_compare(a->base_root, b->base_root);
    if (!order) order = fragment_id_compare(a->new_root, b->new_root);
    return order ? order : receipt_op_list_compare(a->ops, b->ops);
}
struct accepted_layout accepted_layout_clone(const struct accepted_layout *x) {
    struct accepted_layout copy = *x;
    copy.receipt = layout_receipt_clone(&copy.receipt);
    return copy;
}
bool accepted_layout_equal(const struct accepted_layout *a, const struct accepted_layout *b) {
    return fragment_id_equal(a->root, b->root) && layout_receipt_equal(&a->receipt, &b->receipt);
}
int accepted_layout_compare(const struct accepted_layout *a, const struct accepted_layout *b) {
    int order = fragment_id_compare(a->root, b->root);
    return order ? order : layout_receipt_compare(&a->receipt, &b->receipt);
}
struct shape_ticket_shape_input_pair_list shape_ticket_shape_input_pair_list_clone(struct shape_ticket_shape_input_pair_list x) {
    struct shape_ticket_shape_input_pair_list copy = COPY(x);
    EACH (item, copy) *item = shape_ticket_shape_input_pair_clone(item);
    return copy;
}
bool shape_ticket_shape_input_pair_list_equal(struct shape_ticket_shape_input_pair_list a, struct shape_ticket_shape_input_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(shape_ticket_shape_input_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int shape_ticket_shape_input_pair_list_compare(struct shape_ticket_shape_input_pair_list a, struct shape_ticket_shape_input_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = shape_ticket_shape_input_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct shape_batch shape_batch_clone(const struct shape_batch *x) {
    struct shape_batch copy = *x;
    copy.requests = shape_ticket_shape_input_pair_list_clone(copy.requests);
    return copy;
}
bool shape_batch_equal(const struct shape_batch *a, const struct shape_batch *b) {
    return shape_ticket_shape_input_pair_list_equal(a->requests, b->requests);
}
int shape_batch_compare(const struct shape_batch *a, const struct shape_batch *b) {
    return shape_ticket_shape_input_pair_list_compare(a->requests, b->requests);
}
struct layout_refusal layout_refusal_clone(struct layout_refusal x) {
    return x;
}
bool layout_refusal_equal(struct layout_refusal a, struct layout_refusal b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case LAYOUT_REFUSAL_UNLINKED_SOLVER:
        return slice_equal(a.unlinked_solver, b.unlinked_solver);
    case LAYOUT_REFUSAL_UNSUPPORTED_FRAGMENTATION:
        return slice_equal(a.unsupported_fragmentation, b.unsupported_fragmentation);
    case LAYOUT_REFUSAL_GRID_TRACK_LIMIT:
        return a.grid_track_limit.maximum == b.grid_track_limit.maximum;
    case LAYOUT_REFUSAL_INVALID_LENGTH:
        return a.invalid_length == b.invalid_length;
    case LAYOUT_REFUSAL_LEAF:
        return a.leaf == b.leaf;
    default:
        return true;
    }
}
int layout_refusal_compare(struct layout_refusal a, struct layout_refusal b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case LAYOUT_REFUSAL_UNLINKED_SOLVER: {
        return slice_compare(a.unlinked_solver, b.unlinked_solver);
    }
    case LAYOUT_REFUSAL_UNSUPPORTED_FRAGMENTATION: {
        return slice_compare(a.unsupported_fragmentation, b.unsupported_fragmentation);
    }
    case LAYOUT_REFUSAL_GRID_TRACK_LIMIT: {
        return (a.grid_track_limit.maximum > b.grid_track_limit.maximum) - (a.grid_track_limit.maximum < b.grid_track_limit.maximum);
    }
    case LAYOUT_REFUSAL_INVALID_LENGTH: {
        return (a.invalid_length > b.invalid_length) - (a.invalid_length < b.invalid_length);
    }
    case LAYOUT_REFUSAL_LEAF: {
        return (a.leaf > b.leaf) - (a.leaf < b.leaf);
    }
    default:
        return 0;
    }
}
struct poll poll_clone(const struct poll *x) {
    struct poll copy = *x;
    switch (copy.kind) {
    case POLL_NEEDS_SHAPING:
        copy.needs_shaping = shape_batch_clone(&copy.needs_shaping);
        break;
    case POLL_DONE:
        copy.done = accepted_layout_clone(&copy.done);
        break;
    default:
        break;
    }
    return copy;
}
bool poll_equal(const struct poll *a, const struct poll *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case POLL_NEEDS_SHAPING:
        return shape_batch_equal(&a->needs_shaping, &b->needs_shaping);
    case POLL_DONE:
        return accepted_layout_equal(&a->done, &b->done);
    case POLL_REFUSED:
        return layout_refusal_equal(a->refused, b->refused);
    default:
        return true;
    }
}
int poll_compare(const struct poll *a, const struct poll *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case POLL_NEEDS_SHAPING: {
        return shape_batch_compare(&a->needs_shaping, &b->needs_shaping);
    }
    case POLL_DONE: {
        return accepted_layout_compare(&a->done, &b->done);
    }
    case POLL_REFUSED: {
        return layout_refusal_compare(a->refused, b->refused);
    }
    default:
        return 0;
    }
}
struct question_kind question_kind_clone(const struct question_kind *x) {
    return *x;
}
bool question_kind_equal(const struct question_kind *a, const struct question_kind *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case QUESTION_KIND_LAYOUT:
        return constraint_space_equal(&a->layout, &b->layout);
    case QUESTION_KIND_MEASURE:
        return constraint_space_equal(&a->measure, &b->measure);
    case QUESTION_KIND_INTRINSIC:
        return intrinsic_input_equal(&a->intrinsic, &b->intrinsic);
    default:
        return true;
    }
}
int question_kind_compare(const struct question_kind *a, const struct question_kind *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case QUESTION_KIND_LAYOUT: {
        return constraint_space_compare(&a->layout, &b->layout);
    }
    case QUESTION_KIND_MEASURE: {
        return constraint_space_compare(&a->measure, &b->measure);
    }
    case QUESTION_KIND_INTRINSIC: {
        return intrinsic_input_compare(&a->intrinsic, &b->intrinsic);
    }
    default:
        return 0;
    }
}
struct frame_answer frame_answer_clone(struct frame_answer x) {
    return x;
}
bool frame_answer_equal(struct frame_answer a, struct frame_answer b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case FRAME_ANSWER_LAYOUT:
        return fragment_id_equal(a.layout, b.layout);
    case FRAME_ANSWER_INTRINSIC:
        return min_max_sizes_equal(a.intrinsic, b.intrinsic);
    default:
        return true;
    }
}
int frame_answer_compare(struct frame_answer a, struct frame_answer b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case FRAME_ANSWER_LAYOUT: {
        return fragment_id_compare(a.layout, b.layout);
    }
    case FRAME_ANSWER_INTRINSIC: {
        return min_max_sizes_compare(a.intrinsic, b.intrinsic);
    }
    default:
        return 0;
    }
}
struct job_question job_question_clone(const struct job_question *x) {
    return *x;
}
bool job_question_equal(const struct job_question *a, const struct job_question *b) {
    return a->solver == b->solver && node_key_equal(a->node, b->node) && question_kind_equal(&a->kind, &b->kind);
}
int job_question_compare(const struct job_question *a, const struct job_question *b) {
    int order = (a->solver > b->solver) - (a->solver < b->solver);
    if (!order) order = node_key_compare(a->node, b->node);
    return order ? order : question_kind_compare(&a->kind, &b->kind);
}
struct leaf_factory leaf_factory_clone(const struct leaf_factory *x) {
    return *x;
}
bool leaf_factory_equal(const struct leaf_factory *a, const struct leaf_factory *b) {
    return a->frame == b->frame && a->answer == b->answer && a->apply_offer == b->apply_offer;
}
int leaf_factory_compare(const struct leaf_factory *a, const struct leaf_factory *b) {
    int order = 0;
    if (!order) order = 0;
    return order ? order : 0;
}
struct solver_registry solver_registry_clone(const struct solver_registry *x) {
    return *x;
}
bool solver_registry_equal(const struct solver_registry *a, const struct solver_registry *b) {
    return a->block == b->block && a->flex == b->flex && a->grid == b->grid && a->table == b->table && a->sticky == b->sticky && a->columns == b->columns && a->shapes == b->shapes && a->balance == b->balance && a->configured == b->configured && a->configured_active == b->configured_active && (a->leaf == b->leaf || (a->leaf && b->leaf && leaf_factory_equal(a->leaf, b->leaf)));
}
int solver_registry_compare(const struct solver_registry *a, const struct solver_registry *b) {
    int order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    return order ? order : (!a->leaf || !b->leaf ? !!a->leaf - !!b->leaf : leaf_factory_compare(a->leaf, b->leaf));
}
struct child_answers_option child_answers_option_clone(struct child_answers_option x) {
    return x;
}
bool child_answers_option_equal(struct child_answers_option a, struct child_answers_option b) {
    return a.some == b.some && (!a.some || child_answers_equal(&a.value, &b.value));
}
int child_answers_option_compare(struct child_answers_option a, struct child_answers_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return child_answers_compare(&a.value, &b.value);
}
struct space_id_epoch_pair_option space_id_epoch_pair_option_clone(struct space_id_epoch_pair_option x) {
    return x;
}
bool space_id_epoch_pair_option_equal(struct space_id_epoch_pair_option a, struct space_id_epoch_pair_option b) {
    return a.some == b.some && (!a.some || space_id_epoch_pair_equal(&a.value, &b.value));
}
int space_id_epoch_pair_option_compare(struct space_id_epoch_pair_option a, struct space_id_epoch_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return space_id_epoch_pair_compare(&a.value, &b.value);
}
struct frame_answer_layout_refusal_result frame_answer_layout_refusal_result_clone(const struct frame_answer_layout_refusal_result *x) {
    return *x;
}
bool frame_answer_layout_refusal_result_equal(const struct frame_answer_layout_refusal_result *a, const struct frame_answer_layout_refusal_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? frame_answer_equal(a->value, b->value) : layout_refusal_equal(a->error, b->error);
}
int frame_answer_layout_refusal_result_compare(const struct frame_answer_layout_refusal_result *a, const struct frame_answer_layout_refusal_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? frame_answer_compare(a->value, b->value) : layout_refusal_compare(a->error, b->error);
}
struct frame_answer_layout_refusal_result_option frame_answer_layout_refusal_result_option_clone(struct frame_answer_layout_refusal_result_option x) {
    return x;
}
bool frame_answer_layout_refusal_result_option_equal(struct frame_answer_layout_refusal_result_option a, struct frame_answer_layout_refusal_result_option b) {
    return a.some == b.some && (!a.some || frame_answer_layout_refusal_result_equal(&a.value, &b.value));
}
int frame_answer_layout_refusal_result_option_compare(struct frame_answer_layout_refusal_result_option a, struct frame_answer_layout_refusal_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return frame_answer_layout_refusal_result_compare(&a.value, &b.value);
}
struct height_proof_option height_proof_option_clone(struct height_proof_option x) {
    return x;
}
bool height_proof_option_equal(struct height_proof_option a, struct height_proof_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int height_proof_option_compare(struct height_proof_option a, struct height_proof_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct shaped_run_shared_shape_failure_result_list shaped_run_shared_shape_failure_result_list_clone(struct shaped_run_shared_shape_failure_result_list x) {
    struct shaped_run_shared_shape_failure_result_list copy = COPY(x);
    EACH (item, copy) *item = shaped_run_shared_shape_failure_result_clone(item);
    return copy;
}
bool shaped_run_shared_shape_failure_result_list_equal(struct shaped_run_shared_shape_failure_result_list a, struct shaped_run_shared_shape_failure_result_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(shaped_run_shared_shape_failure_result_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int shaped_run_shared_shape_failure_result_list_compare(struct shaped_run_shared_shape_failure_result_list a, struct shaped_run_shared_shape_failure_result_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = shaped_run_shared_shape_failure_result_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct step_context step_context_clone(const struct step_context *x) {
    struct step_context copy = *x;
    copy.shaping = shaped_run_shared_shape_failure_result_list_clone(copy.shaping);
    return copy;
}
bool step_context_equal(const struct step_context *a, const struct step_context *b) {
    return child_answers_option_equal(a->prior, b->prior) && a->tree == b->tree && (a->arena == b->arena || (a->arena && b->arena && fragment_arena_equal(a->arena, b->arena))) && node_key_equal(a->node, b->node) && space_id_epoch_pair_option_equal(a->key, b->key) && frame_answer_layout_refusal_result_option_equal(a->child, b->child) && height_proof_option_equal(a->child_proof, b->child_proof) && estimate_revision_option_equal(a->provisional, b->provisional) && shaped_run_shared_shape_failure_result_list_equal(a->shaping, b->shaping) && (a->inline_cache == b->inline_cache || (a->inline_cache && b->inline_cache && inline_cache_slot_equal(a->inline_cache, b->inline_cache)));
}
int step_context_compare(const struct step_context *a, const struct step_context *b) {
    int order = child_answers_option_compare(a->prior, b->prior);
    if (!order) order = 0;
    if (!order) order = (!a->arena || !b->arena ? !!a->arena - !!b->arena : fragment_arena_compare(a->arena, b->arena));
    if (!order) order = node_key_compare(a->node, b->node);
    if (!order) order = space_id_epoch_pair_option_compare(a->key, b->key);
    if (!order) order = frame_answer_layout_refusal_result_option_compare(a->child, b->child);
    if (!order) order = height_proof_option_compare(a->child_proof, b->child_proof);
    if (!order) order = estimate_revision_option_compare(a->provisional, b->provisional);
    if (!order) order = shaped_run_shared_shape_failure_result_list_compare(a->shaping, b->shaping);
    return order ? order : (!a->inline_cache || !b->inline_cache ? !!a->inline_cache - !!b->inline_cache : inline_cache_slot_compare(a->inline_cache, b->inline_cache));
}
struct node_key_shape_input_pair_list node_key_shape_input_pair_list_clone(struct node_key_shape_input_pair_list x) {
    struct node_key_shape_input_pair_list copy = COPY(x);
    EACH (item, copy) *item = node_key_shape_input_pair_clone(item);
    return copy;
}
bool node_key_shape_input_pair_list_equal(struct node_key_shape_input_pair_list a, struct node_key_shape_input_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_key_shape_input_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int node_key_shape_input_pair_list_compare(struct node_key_shape_input_pair_list a, struct node_key_shape_input_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_key_shape_input_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct frame_step frame_step_clone(const struct frame_step *x) {
    struct frame_step copy = *x;
    switch (copy.kind) {
    case FRAME_STEP_SHAPE:
        copy.shape = node_key_shape_input_pair_list_clone(copy.shape);
        break;
    default:
        break;
    }
    return copy;
}
bool frame_step_equal(const struct frame_step *a, const struct frame_step *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case FRAME_STEP_ASK:
        return job_question_equal(&a->ask, &b->ask);
    case FRAME_STEP_SHAPE:
        return node_key_shape_input_pair_list_equal(a->shape, b->shape);
    case FRAME_STEP_FINISH:
        return frame_answer_equal(a->finish, b->finish);
    case FRAME_STEP_REFUSE:
        return layout_refusal_equal(a->refuse, b->refuse);
    default:
        return true;
    }
}
int frame_step_compare(const struct frame_step *a, const struct frame_step *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FRAME_STEP_ASK: {
        return job_question_compare(&a->ask, &b->ask);
    }
    case FRAME_STEP_SHAPE: {
        return node_key_shape_input_pair_list_compare(a->shape, b->shape);
    }
    case FRAME_STEP_FINISH: {
        return frame_answer_compare(a->finish, b->finish);
    }
    case FRAME_STEP_REFUSE: {
        return layout_refusal_compare(a->refuse, b->refuse);
    }
    default:
        return 0;
    }
}
struct cache_input cache_input_clone(const struct cache_input *x) {
    return *x;
}
bool cache_input_equal(const struct cache_input *a, const struct cache_input *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CACHE_INPUT_BOX:
        return a->box.first == b->box.first && space_id_equal(a->box.second, b->box.second) && epoch_equal(a->box.third, b->box.third);
    case CACHE_INPUT_INTRINSIC:
        return intrinsic_input_equal(&a->intrinsic, &b->intrinsic);
    default:
        return true;
    }
}
int cache_input_compare(const struct cache_input *a, const struct cache_input *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CACHE_INPUT_BOX: {
        int order = (a->box.first > b->box.first) - (a->box.first < b->box.first);
        if (!order) order = space_id_compare(a->box.second, b->box.second);
        return order ? order : epoch_compare(a->box.third, b->box.third);
    }
    case CACHE_INPUT_INTRINSIC: {
        return intrinsic_input_compare(&a->intrinsic, &b->intrinsic);
    }
    default:
        return 0;
    }
}
struct observe_caller_option observe_caller_option_clone(struct observe_caller_option x) {
    return x;
}
bool observe_caller_option_equal(struct observe_caller_option a, struct observe_caller_option b) {
    return a.some == b.some && (!a.some || observe_caller_equal(a.value, b.value));
}
int observe_caller_option_compare(struct observe_caller_option a, struct observe_caller_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return observe_caller_compare(a.value, b.value);
}
struct active_frame active_frame_clone(const struct active_frame *x) {
    struct active_frame copy = *x;
    copy.shaping = shaped_run_shared_shape_failure_result_list_clone(copy.shaping);
    return copy;
}
bool active_frame_equal(const struct active_frame *a, const struct active_frame *b) {
    return a->poolable == b->poolable && a->solver_id == b->solver_id && node_key_equal(a->node, b->node) && observe_caller_option_equal(a->caller, b->caller) && a->run_serial == b->run_serial && u64_option_equal(a->joins, b->joins) && cache_input_equal(&a->input, &b->input) && a->solver == b->solver && shaped_run_shared_shape_failure_result_list_equal(a->shaping, b->shaping) && estimate_revision_option_equal(a->provisional, b->provisional);
}
int active_frame_compare(const struct active_frame *a, const struct active_frame *b) {
    int order = (a->poolable > b->poolable) - (a->poolable < b->poolable);
    if (!order) order = (a->solver_id > b->solver_id) - (a->solver_id < b->solver_id);
    if (!order) order = node_key_compare(a->node, b->node);
    if (!order) order = observe_caller_option_compare(a->caller, b->caller);
    if (!order) order = (a->run_serial > b->run_serial) - (a->run_serial < b->run_serial);
    if (!order) order = u64_option_compare(a->joins, b->joins);
    if (!order) order = cache_input_compare(&a->input, &b->input);
    if (!order) order = 0;
    if (!order) order = shaped_run_shared_shape_failure_result_list_compare(a->shaping, b->shaping);
    return order ? order : estimate_revision_option_compare(a->provisional, b->provisional);
}
struct shape_ticket_size_shape_input_pair_map shape_ticket_size_shape_input_pair_map_clone(struct shape_ticket_size_shape_input_pair_map x) {
    struct shape_ticket_size_shape_input_pair_map copy = COPY(x);
    EACH (item, copy) {
        item->value = size_shape_input_pair_clone(&item->value);
    }
    return copy;
}
bool shape_ticket_size_shape_input_pair_map_equal(struct shape_ticket_size_shape_input_pair_map a, struct shape_ticket_size_shape_input_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(shape_ticket_equal(&a.at[i].key, &b.at[i].key) && size_shape_input_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int shape_ticket_size_shape_input_pair_map_compare(struct shape_ticket_size_shape_input_pair_map a, struct shape_ticket_size_shape_input_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = shape_ticket_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = size_shape_input_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct shape_paragraph shape_paragraph_clone(const struct shape_paragraph *x) {
    struct shape_paragraph copy = *x;
    copy.value = SHARE(copy.value);
    return copy;
}
int shape_paragraph_compare(const struct shape_paragraph *a, const struct shape_paragraph *b) {
    return (!a->value || !b->value ? !!a->value - !!b->value : paragraph_bytes_compare(a->value, b->value));
}
struct shape_paragraph_shape_paragraph_pair shape_paragraph_shape_paragraph_pair_clone(const struct shape_paragraph_shape_paragraph_pair *x) {
    struct shape_paragraph_shape_paragraph_pair copy = *x;
    copy.first = shape_paragraph_clone(&copy.first);
    copy.second = shape_paragraph_clone(&copy.second);
    return copy;
}
bool shape_paragraph_shape_paragraph_pair_equal(const struct shape_paragraph_shape_paragraph_pair *a, const struct shape_paragraph_shape_paragraph_pair *b) {
    return shape_paragraph_equal(&a->first, &b->first) && shape_paragraph_equal(&a->second, &b->second);
}
int shape_paragraph_shape_paragraph_pair_compare(const struct shape_paragraph_shape_paragraph_pair *a, const struct shape_paragraph_shape_paragraph_pair *b) {
    int order = shape_paragraph_compare(&a->first, &b->first);
    return order ? order : shape_paragraph_compare(&a->second, &b->second);
}
struct shape_paragraph_shape_paragraph_pair_option shape_paragraph_shape_paragraph_pair_option_clone(struct shape_paragraph_shape_paragraph_pair_option x) {
    struct shape_paragraph_shape_paragraph_pair_option copy = x;
    if (copy.some) copy.value = shape_paragraph_shape_paragraph_pair_clone(&copy.value);
    return copy;
}
bool shape_paragraph_shape_paragraph_pair_option_equal(struct shape_paragraph_shape_paragraph_pair_option a, struct shape_paragraph_shape_paragraph_pair_option b) {
    return a.some == b.some && (!a.some || shape_paragraph_shape_paragraph_pair_equal(&a.value, &b.value));
}
int shape_paragraph_shape_paragraph_pair_option_compare(struct shape_paragraph_shape_paragraph_pair_option a, struct shape_paragraph_shape_paragraph_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return shape_paragraph_shape_paragraph_pair_compare(&a.value, &b.value);
}
struct font_instance font_instance_clone(struct font_instance x) {
    return x;
}
bool font_instance_equal(struct font_instance a, struct font_instance b) {
    return a.first == b.first && a.second == b.second;
}
int font_instance_compare(struct font_instance a, struct font_instance b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct feature_set_id feature_set_id_clone(struct feature_set_id x) {
    return x;
}
bool feature_set_id_equal(struct feature_set_id a, struct feature_set_id b) {
    return a.value == b.value;
}
int feature_set_id_compare(struct feature_set_id a, struct feature_set_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct bidi_level bidi_level_clone(struct bidi_level x) {
    return x;
}
bool bidi_level_equal(struct bidi_level a, struct bidi_level b) {
    return a.value == b.value;
}
int bidi_level_compare(struct bidi_level a, struct bidi_level b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct shaper_script shaper_script_clone(struct shaper_script x) {
    return x;
}
bool shaper_script_equal(struct shaper_script a, struct shaper_script b) {
    return a.value == b.value;
}
int shaper_script_compare(struct shaper_script a, struct shaper_script b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct lang lang_clone(struct lang x) {
    return x;
}
bool lang_equal(struct lang a, struct lang b) {
    return a.value == b.value;
}
int lang_compare(struct lang a, struct lang b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct shape_input shape_input_clone(const struct shape_input *x) {
    struct shape_input copy = *x;
    copy.paragraph = shape_paragraph_clone(&copy.paragraph);
    return copy;
}
bool shape_input_equal(const struct shape_input *a, const struct shape_input *b) {
    return shape_paragraph_equal(&a->paragraph, &b->paragraph) && size_range_equal(a->target, b->target) && size_range_equal(a->context, b->context) && font_instance_equal(a->font, b->font) && feature_set_id_equal(a->features, b->features) && bidi_level_equal(a->level, b->level) && shaper_script_equal(a->script, b->script) && lang_equal(a->lang, b->lang) && a->metric_revision == b->metric_revision;
}
struct node_key_shape_input_shape_paragraph_size_tuple node_key_shape_input_shape_paragraph_size_tuple_clone(const struct node_key_shape_input_shape_paragraph_size_tuple *x) {
    struct node_key_shape_input_shape_paragraph_size_tuple copy = *x;
    copy.second = shape_input_clone(&copy.second);
    copy.third = shape_paragraph_clone(&copy.third);
    return copy;
}
bool node_key_shape_input_shape_paragraph_size_tuple_equal(const struct node_key_shape_input_shape_paragraph_size_tuple *a, const struct node_key_shape_input_shape_paragraph_size_tuple *b) {
    return node_key_equal(a->first, b->first) && shape_input_equal(&a->second, &b->second) && shape_paragraph_equal(&a->third, &b->third) && a->fourth == b->fourth;
}
int node_key_shape_input_shape_paragraph_size_tuple_compare(const struct node_key_shape_input_shape_paragraph_size_tuple *a, const struct node_key_shape_input_shape_paragraph_size_tuple *b) {
    int order = node_key_compare(a->first, b->first);
    if (!order) order = shape_input_compare(&a->second, &b->second);
    if (!order) order = shape_paragraph_compare(&a->third, &b->third);
    return order ? order : (a->fourth > b->fourth) - (a->fourth < b->fourth);
}
struct node_key_shape_input_shape_paragraph_size_tuple_option node_key_shape_input_shape_paragraph_size_tuple_option_clone(struct node_key_shape_input_shape_paragraph_size_tuple_option x) {
    struct node_key_shape_input_shape_paragraph_size_tuple_option copy = x;
    if (copy.some) copy.value = node_key_shape_input_shape_paragraph_size_tuple_clone(&copy.value);
    return copy;
}
bool node_key_shape_input_shape_paragraph_size_tuple_option_equal(struct node_key_shape_input_shape_paragraph_size_tuple_option a, struct node_key_shape_input_shape_paragraph_size_tuple_option b) {
    return a.some == b.some && (!a.some || node_key_shape_input_shape_paragraph_size_tuple_equal(&a.value, &b.value));
}
int node_key_shape_input_shape_paragraph_size_tuple_option_compare(struct node_key_shape_input_shape_paragraph_size_tuple_option a, struct node_key_shape_input_shape_paragraph_size_tuple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return node_key_shape_input_shape_paragraph_size_tuple_compare(&a.value, &b.value);
}
struct shape_paragraph_option shape_paragraph_option_clone(struct shape_paragraph_option x) {
    struct shape_paragraph_option copy = x;
    if (copy.some) copy.value = shape_paragraph_clone(&copy.value);
    return copy;
}
bool shape_paragraph_option_equal(struct shape_paragraph_option a, struct shape_paragraph_option b) {
    return a.some == b.some && (!a.some || shape_paragraph_equal(&a.value, &b.value));
}
int shape_paragraph_option_compare(struct shape_paragraph_option a, struct shape_paragraph_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return shape_paragraph_compare(&a.value, &b.value);
}
struct posting posting_clone(const struct posting *x) {
    struct posting copy = *x;
    copy.inputs = node_key_shape_input_pair_list_clone(copy.inputs);
    copy.batch = shape_batch_clone(&copy.batch);
    copy.tickets = shape_ticket_size_shape_input_pair_map_clone(copy.tickets);
    copy.shared_text = shape_paragraph_shape_paragraph_pair_option_clone(copy.shared_text);
    copy.held = node_key_shape_input_shape_paragraph_size_tuple_option_clone(copy.held);
    copy.distinct = shape_paragraph_option_clone(copy.distinct);
    return copy;
}
bool posting_equal(const struct posting *a, const struct posting *b) {
    return node_key_shape_input_pair_list_equal(a->inputs, b->inputs) && shape_batch_equal(&a->batch, &b->batch) && shape_ticket_size_shape_input_pair_map_equal(a->tickets, b->tickets) && shape_paragraph_shape_paragraph_pair_option_equal(a->shared_text, b->shared_text) && node_key_shape_input_shape_paragraph_size_tuple_option_equal(a->held, b->held) && shape_paragraph_option_equal(a->distinct, b->distinct);
}
int posting_compare(const struct posting *a, const struct posting *b) {
    int order = node_key_shape_input_pair_list_compare(a->inputs, b->inputs);
    if (!order) order = shape_batch_compare(&a->batch, &b->batch);
    if (!order) order = shape_ticket_size_shape_input_pair_map_compare(a->tickets, b->tickets);
    if (!order) order = shape_paragraph_shape_paragraph_pair_option_compare(a->shared_text, b->shared_text);
    if (!order) order = node_key_shape_input_shape_paragraph_size_tuple_option_compare(a->held, b->held);
    return order ? order : shape_paragraph_option_compare(a->distinct, b->distinct);
}
struct active_frame_list active_frame_list_clone(struct active_frame_list x) {
    struct active_frame_list copy = COPY(x);
    EACH (item, copy) *item = active_frame_clone(item);
    return copy;
}
bool active_frame_list_equal(struct active_frame_list a, struct active_frame_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(active_frame_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int active_frame_list_compare(struct active_frame_list a, struct active_frame_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = active_frame_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct solver_frame_mut_list solver_frame_mut_list_clone(struct solver_frame_mut_list x) {
    struct solver_frame_mut_list copy = COPY(x);
    return copy;
}
bool solver_frame_mut_list_equal(struct solver_frame_mut_list a, struct solver_frame_mut_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int solver_frame_mut_list_compare(struct solver_frame_mut_list a, struct solver_frame_mut_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = 0;
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct solver_frame_mut_list_x3 solver_frame_mut_list_x3_clone(const struct solver_frame_mut_list_x3 *x) {
    struct solver_frame_mut_list_x3 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = solver_frame_mut_list_clone(copy.at[i]);
    return copy;
}
bool solver_frame_mut_list_x3_equal(const struct solver_frame_mut_list_x3 *a, const struct solver_frame_mut_list_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(solver_frame_mut_list_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int solver_frame_mut_list_x3_compare(const struct solver_frame_mut_list_x3 *a, const struct solver_frame_mut_list_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = solver_frame_mut_list_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct job_question_option job_question_option_clone(struct job_question_option x) {
    return x;
}
bool job_question_option_equal(struct job_question_option a, struct job_question_option b) {
    return a.some == b.some && (!a.some || job_question_equal(&a.value, &b.value));
}
int job_question_option_compare(struct job_question_option a, struct job_question_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return job_question_compare(&a.value, &b.value);
}
struct question_kind_option question_kind_option_clone(struct question_kind_option x) {
    return x;
}
bool question_kind_option_equal(struct question_kind_option a, struct question_kind_option b) {
    return a.some == b.some && (!a.some || question_kind_equal(&a.value, &b.value));
}
int question_kind_option_compare(struct question_kind_option a, struct question_kind_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return question_kind_compare(&a.value, &b.value);
}
struct pages_page_u32_bool_min_max_sizes_pair_option_pair_box_list pages_page_u32_bool_min_max_sizes_pair_option_pair_box_list_clone(struct pages_page_u32_bool_min_max_sizes_pair_option_pair_box_list x) {
    struct pages_page_u32_bool_min_max_sizes_pair_option_pair_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(pages_page_u32_bool_min_max_sizes_pair_option_pair_clone((*item))) : nullptr;
    return copy;
}
bool pages_page_u32_bool_min_max_sizes_pair_option_pair_box_list_equal(struct pages_page_u32_bool_min_max_sizes_pair_option_pair_box_list a, struct pages_page_u32_bool_min_max_sizes_pair_option_pair_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && pages_page_u32_bool_min_max_sizes_pair_option_pair_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int pages_page_u32_bool_min_max_sizes_pair_option_pair_box_list_compare(struct pages_page_u32_bool_min_max_sizes_pair_option_pair_box_list a, struct pages_page_u32_bool_min_max_sizes_pair_option_pair_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : pages_page_u32_bool_min_max_sizes_pair_option_pair_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_clone(const struct layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair *x) {
    struct layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair copy = *x;
    copy.index = page_index_clone(&copy.index);
    copy.pages = pages_page_u32_bool_min_max_sizes_pair_option_pair_box_list_clone(copy.pages);
    return copy;
}
bool layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_equal(const struct layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair *a, const struct layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair *b) {
    return page_index_equal(&a->index, &b->index) && pages_page_u32_bool_min_max_sizes_pair_option_pair_box_list_equal(a->pages, b->pages) && a->live == b->live && a->overflow == b->overflow && u32_u32_pair_equal(a->recent, b->recent) && a->dense == b->dense;
}
int layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_compare(const struct layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair *a, const struct layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair *b) {
    int order = page_index_compare(&a->index, &b->index);
    if (!order) order = pages_page_u32_bool_min_max_sizes_pair_option_pair_box_list_compare(a->pages, b->pages);
    if (!order) order = (a->live > b->live) - (a->live < b->live);
    if (!order) order = (a->overflow > b->overflow) - (a->overflow < b->overflow);
    if (!order) order = u32_u32_pair_compare(a->recent, b->recent);
    return order ? order : (a->dense > b->dense) - (a->dense < b->dense);
}
struct width_memos width_memos_clone(const struct width_memos *x) {
    struct width_memos copy = *x;
    copy.pages = layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_clone(&copy.pages);
    return copy;
}
bool width_memos_equal(const struct width_memos *a, const struct width_memos *b) {
    return layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_equal(&a->pages, &b->pages) && a->run == b->run;
}
int width_memos_compare(const struct width_memos *a, const struct width_memos *b) {
    int order = layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_compare(&a->pages, &b->pages);
    return order ? order : (a->run > b->run) - (a->run < b->run);
}
struct width_memos width_memos_default(void) {
    return (struct width_memos){.pages = layout_pages_pages_u32_bool_min_max_sizes_pair_option_pair_default()};
}
struct epoch_env_revision_pair epoch_env_revision_pair_clone(struct epoch_env_revision_pair x) {
    return x;
}
bool epoch_env_revision_pair_equal(struct epoch_env_revision_pair a, struct epoch_env_revision_pair b) {
    return epoch_equal(a.first, b.first) && env_revision_equal(a.second, b.second);
}
int epoch_env_revision_pair_compare(struct epoch_env_revision_pair a, struct epoch_env_revision_pair b) {
    int order = epoch_compare(a.first, b.first);
    return order ? order : env_revision_compare(a.second, b.second);
}
struct node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple_list node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple_list_clone(struct node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple_list x) {
    struct node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple_list copy = COPY(x);
    EACH (item, copy) *item = node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple_clone(item);
    return copy;
}
bool node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple_list_equal(struct node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple_list a, struct node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple_list_compare(struct node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple_list a, struct node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct node_key_fragment_id_pair_list node_key_fragment_id_pair_list_clone(struct node_key_fragment_id_pair_list x) {
    struct node_key_fragment_id_pair_list copy = COPY(x);
    return copy;
}
bool node_key_fragment_id_pair_list_equal(struct node_key_fragment_id_pair_list a, struct node_key_fragment_id_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_key_fragment_id_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int node_key_fragment_id_pair_list_compare(struct node_key_fragment_id_pair_list a, struct node_key_fragment_id_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_key_fragment_id_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct fragment_id_u64_pair_list fragment_id_u64_pair_list_clone(struct fragment_id_u64_pair_list x) {
    struct fragment_id_u64_pair_list copy = COPY(x);
    return copy;
}
bool fragment_id_u64_pair_list_equal(struct fragment_id_u64_pair_list a, struct fragment_id_u64_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(fragment_id_u64_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int fragment_id_u64_pair_list_compare(struct fragment_id_u64_pair_list a, struct fragment_id_u64_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = fragment_id_u64_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct cold_obs_sink cold_obs_sink_clone(const struct cold_obs_sink *x) {
    struct cold_obs_sink copy = *x;
    copy.records = cold_obs_list_clone(copy.records);
    copy.bookmarks = node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple_list_clone(copy.bookmarks);
    copy.kept = node_key_fragment_id_pair_list_clone(copy.kept);
    copy.measured = fragment_id_u64_pair_list_clone(copy.measured);
    return copy;
}
bool cold_obs_sink_equal(const struct cold_obs_sink *a, const struct cold_obs_sink *b) {
    return cold_obs_list_equal(a->records, b->records) && node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple_list_equal(a->bookmarks, b->bookmarks) && node_key_fragment_id_pair_list_equal(a->kept, b->kept) && fragment_id_u64_pair_list_equal(a->measured, b->measured) && a->any_measured == b->any_measured && a->pass_serial == b->pass_serial && a->last_serial == b->last_serial && a->drained_questions == b->drained_questions;
}
int cold_obs_sink_compare(const struct cold_obs_sink *a, const struct cold_obs_sink *b) {
    int order = cold_obs_list_compare(a->records, b->records);
    if (!order) order = node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple_list_compare(a->bookmarks, b->bookmarks);
    if (!order) order = node_key_fragment_id_pair_list_compare(a->kept, b->kept);
    if (!order) order = fragment_id_u64_pair_list_compare(a->measured, b->measured);
    if (!order) order = (a->any_measured > b->any_measured) - (a->any_measured < b->any_measured);
    if (!order) order = (a->pass_serial > b->pass_serial) - (a->pass_serial < b->pass_serial);
    if (!order) order = (a->last_serial > b->last_serial) - (a->last_serial < b->last_serial);
    return order ? order : (a->drained_questions > b->drained_questions) - (a->drained_questions < b->drained_questions);
}
struct job_work job_work_clone(const struct job_work *x) {
    struct job_work copy = *x;
    copy.release = SHARE(copy.release);
    copy.stack = active_frame_list_clone(copy.stack);
    copy.frame_pool = solver_frame_mut_list_x3_clone(&copy.frame_pool);
    copy.diff = copy.diff ? BOX(receipt_diff_job_clone(copy.diff)) : nullptr;
    copy.cold_declined = node_marks_clone(&copy.cold_declined);
    copy.intrinsic_memos = width_memos_clone(&copy.intrinsic_memos);
    copy.cold_obs = cold_obs_sink_clone(&copy.cold_obs);
    copy.batch = copy.batch ? BOX(*copy.batch) : nullptr;
    return copy;
}
bool job_work_equal(const struct job_work *a, const struct job_work *b) {
    return (a->release == b->release || (a->release && b->release && job_work_box_list_equal((*a->release), (*b->release)))) && active_frame_list_equal(a->stack, b->stack) && solver_frame_mut_list_x3_equal(&a->frame_pool, &b->frame_pool) && frame_answer_layout_refusal_result_option_equal(a->answer, b->answer) && height_proof_option_equal(a->answer_proof, b->answer_proof) && job_question_option_equal(a->pending_ask, b->pending_ask) && question_kind_option_equal(a->root_cold, b->root_cold) && (a->diff == b->diff || (a->diff && b->diff && receipt_diff_job_equal(a->diff, b->diff))) && fragment_id_option_equal(a->root, b->root) && a->preserve_layout_root == b->preserve_layout_root && a->record_observations == b->record_observations && node_marks_equal(&a->cold_declined, &b->cold_declined) && width_memos_equal(&a->intrinsic_memos, &b->intrinsic_memos) && epoch_env_revision_pair_equal(a->memos_of, b->memos_of) && a->keeps_widths == b->keeps_widths && cold_obs_sink_equal(&a->cold_obs, &b->cold_obs) && any_equal(a->resuming, b->resuming) && u64_option_equal(a->joins, b->joins) && a->nested == b->nested && a->cold_depth == b->cold_depth && a->next_run == b->next_run && a->posting == b->posting && a->requested == b->requested && a->received == b->received && (a->batch == b->batch || (a->batch && b->batch && job_batch_equal(a->batch, b->batch)));
}
int job_work_compare(const struct job_work *a, const struct job_work *b) {
    int order = (!a->release || !b->release ? !!a->release - !!b->release : job_work_box_list_compare((*a->release), (*b->release)));
    if (!order) order = active_frame_list_compare(a->stack, b->stack);
    if (!order) order = solver_frame_mut_list_x3_compare(&a->frame_pool, &b->frame_pool);
    if (!order) order = frame_answer_layout_refusal_result_option_compare(a->answer, b->answer);
    if (!order) order = height_proof_option_compare(a->answer_proof, b->answer_proof);
    if (!order) order = job_question_option_compare(a->pending_ask, b->pending_ask);
    if (!order) order = question_kind_option_compare(a->root_cold, b->root_cold);
    if (!order) order = (!a->diff || !b->diff ? !!a->diff - !!b->diff : receipt_diff_job_compare(a->diff, b->diff));
    if (!order) order = fragment_id_option_compare(a->root, b->root);
    if (!order) order = (a->preserve_layout_root > b->preserve_layout_root) - (a->preserve_layout_root < b->preserve_layout_root);
    if (!order) order = (a->record_observations > b->record_observations) - (a->record_observations < b->record_observations);
    if (!order) order = node_marks_compare(&a->cold_declined, &b->cold_declined);
    if (!order) order = width_memos_compare(&a->intrinsic_memos, &b->intrinsic_memos);
    if (!order) order = epoch_env_revision_pair_compare(a->memos_of, b->memos_of);
    if (!order) order = (a->keeps_widths > b->keeps_widths) - (a->keeps_widths < b->keeps_widths);
    if (!order) order = cold_obs_sink_compare(&a->cold_obs, &b->cold_obs);
    if (!order) order = any_compare(a->resuming, b->resuming);
    if (!order) order = u64_option_compare(a->joins, b->joins);
    if (!order) order = (a->nested > b->nested) - (a->nested < b->nested);
    if (!order) order = (a->cold_depth > b->cold_depth) - (a->cold_depth < b->cold_depth);
    if (!order) order = (a->next_run > b->next_run) - (a->next_run < b->next_run);
    if (!order) order = 0;
    if (!order) order = (a->requested > b->requested) - (a->requested < b->requested);
    if (!order) order = (a->received > b->received) - (a->received < b->received);
    return order ? order : (!a->batch || !b->batch ? !!a->batch - !!b->batch : job_batch_compare(a->batch, b->batch));
}
struct job_work job_work_default(void) {
    return (struct job_work){.intrinsic_memos = width_memos_default()};
}
struct job_batch job_batch_clone(const struct job_batch *x) {
    return *x;
}
bool job_batch_equal(const struct job_batch *a, const struct job_batch *b) {
    return a->left == b->left && job_question_option_equal(a->root, b->root);
}
int job_batch_compare(const struct job_batch *a, const struct job_batch *b) {
    int order = (a->left > b->left) - (a->left < b->left);
    return order ? order : job_question_option_compare(a->root, b->root);
}
struct subtree_deps subtree_deps_clone(struct subtree_deps x) {
    return x;
}
bool subtree_deps_equal(struct subtree_deps a, struct subtree_deps b) {
    return u32_x2_equal(&a.percentage, &b.percentage) && u32_x2_equal(&a.calc, &b.calc) && a.available_block == b.available_block && a.viewport == b.viewport && a.clearance == b.clearance && a.nan_lengths == b.nan_lengths;
}
int subtree_deps_compare(struct subtree_deps a, struct subtree_deps b) {
    int order = u32_x2_compare(&a.percentage, &b.percentage);
    if (!order) order = u32_x2_compare(&a.calc, &b.calc);
    if (!order) order = (a.available_block > b.available_block) - (a.available_block < b.available_block);
    if (!order) order = (a.viewport > b.viewport) - (a.viewport < b.viewport);
    if (!order) order = (a.clearance > b.clearance) - (a.clearance < b.clearance);
    return order ? order : (a.nan_lengths > b.nan_lengths) - (a.nan_lengths < b.nan_lengths);
}
struct u32_tree_node_box_pair_list u32_tree_node_box_pair_list_clone(struct u32_tree_node_box_pair_list x) {
    struct u32_tree_node_box_pair_list copy = COPY(x);
    EACH (item, copy) *item = u32_tree_node_box_pair_clone(item);
    return copy;
}
bool u32_tree_node_box_pair_list_equal(struct u32_tree_node_box_pair_list a, struct u32_tree_node_box_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_tree_node_box_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_tree_node_box_pair_list_compare(struct u32_tree_node_box_pair_list a, struct u32_tree_node_box_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_tree_node_box_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct node_key_list_option node_key_list_option_clone(struct node_key_list_option x) {
    struct node_key_list_option copy = x;
    if (copy.some) copy.value = node_key_list_clone(copy.value);
    return copy;
}
bool node_key_list_option_equal(struct node_key_list_option a, struct node_key_list_option b) {
    return a.some == b.some && (!a.some || node_key_list_equal(a.value, b.value));
}
int node_key_list_option_compare(struct node_key_list_option a, struct node_key_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return node_key_list_compare(a.value, b.value);
}
struct text_source_id text_source_id_clone(const struct text_source_id *x) {
    struct text_source_id copy = *x;
    copy.value = SHARE(copy.value);
    return copy;
}
int text_source_id_compare(const struct text_source_id *a, const struct text_source_id *b) {
    return (!a->value || !b->value ? !!a->value - !!b->value : ((*a->value) > (*b->value)) - ((*a->value) < (*b->value)));
}
struct text_source_id text_source_id_default(void) {
    return (struct text_source_id){.value = BOX((uint64_t)0)};
}
struct text_source_id_option text_source_id_option_clone(struct text_source_id_option x) {
    struct text_source_id_option copy = x;
    if (copy.some) copy.value = text_source_id_clone(&copy.value);
    return copy;
}
bool text_source_id_option_equal(struct text_source_id_option a, struct text_source_id_option b) {
    return a.some == b.some && (!a.some || text_source_id_equal(&a.value, &b.value));
}
int text_source_id_option_compare(struct text_source_id_option a, struct text_source_id_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return text_source_id_compare(&a.value, &b.value);
}
struct calc_expression_list calc_expression_list_clone(struct calc_expression_list x) {
    struct calc_expression_list copy = COPY(x);
    return copy;
}
bool calc_expression_list_equal(struct calc_expression_list a, struct calc_expression_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(calc_expression_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int calc_expression_list_compare(struct calc_expression_list a, struct calc_expression_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = calc_expression_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct calc_table calc_table_clone(const struct calc_table *x) {
    struct calc_table copy = *x;
    copy.expressions = calc_expression_list_clone(copy.expressions);
    return copy;
}
bool calc_table_equal(const struct calc_table *a, const struct calc_table *b) {
    return calc_expression_list_equal(a->expressions, b->expressions) && a->compare == b->compare && a->owners == b->owners;
}
int calc_table_compare(const struct calc_table *a, const struct calc_table *b) {
    int order = calc_expression_list_compare(a->expressions, b->expressions);
    if (!order) order = 0;
    return order ? order : 0;
}
struct shared_style_meta_list shared_style_meta_list_clone(struct shared_style_meta_list x) {
    struct shared_style_meta_list copy = COPY(x);
    EACH (item, copy) *item = shared_style_meta_clone(item);
    return copy;
}
bool shared_style_meta_list_equal(struct shared_style_meta_list a, struct shared_style_meta_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(shared_style_meta_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int shared_style_meta_list_compare(struct shared_style_meta_list a, struct shared_style_meta_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = shared_style_meta_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct simple_tree simple_tree_clone(const struct simple_tree *x) {
    struct simple_tree copy = *x;
    copy.slots = u32_tree_node_box_pair_list_clone(copy.slots);
    copy.free = u32_list_clone(copy.free);
    copy.removed = node_key_list_option_clone(copy.removed);
    copy.text_identity = text_source_id_option_clone(copy.text_identity);
    copy.calc = calc_table_clone(&copy.calc);
    copy.shared_deps = shared_style_meta_list_clone(copy.shared_deps);
    copy.plain_text = SHARE(copy.plain_text);
    return copy;
}
bool simple_tree_equal(const struct simple_tree *a, const struct simple_tree *b) {
    return subtree_deps_equal(a->anonymous_deps, b->anonymous_deps) && a->leaves == b->leaves && u32_tree_node_box_pair_list_equal(a->slots, b->slots) && u32_list_equal(a->free, b->free) && a->min_generation == b->min_generation && a->trim_cursor == b->trim_cursor && node_key_list_option_equal(a->removed, b->removed) && epoch_equal(a->turn, b->turn) && a->natural_gen == b->natural_gen && text_source_id_option_equal(a->text_identity, b->text_identity) && calc_table_equal(&a->calc, &b->calc) && shared_style_meta_list_equal(a->shared_deps, b->shared_deps) && (a->plain_text == b->plain_text || (a->plain_text && b->plain_text && style_text_style_equal(a->plain_text, b->plain_text)));
}
int simple_tree_compare(const struct simple_tree *a, const struct simple_tree *b) {
    int order = subtree_deps_compare(a->anonymous_deps, b->anonymous_deps);
    if (!order) order = 0;
    if (!order) order = u32_tree_node_box_pair_list_compare(a->slots, b->slots);
    if (!order) order = u32_list_compare(a->free, b->free);
    if (!order) order = (a->min_generation > b->min_generation) - (a->min_generation < b->min_generation);
    if (!order) order = (a->trim_cursor > b->trim_cursor) - (a->trim_cursor < b->trim_cursor);
    if (!order) order = node_key_list_option_compare(a->removed, b->removed);
    if (!order) order = epoch_compare(a->turn, b->turn);
    if (!order) order = (a->natural_gen > b->natural_gen) - (a->natural_gen < b->natural_gen);
    if (!order) order = text_source_id_option_compare(a->text_identity, b->text_identity);
    if (!order) order = calc_table_compare(&a->calc, &b->calc);
    if (!order) order = shared_style_meta_list_compare(a->shared_deps, b->shared_deps);
    return order ? order : (!a->plain_text || !b->plain_text ? !!a->plain_text - !!b->plain_text : style_text_style_compare(a->plain_text, b->plain_text));
}
struct simple_tree simple_tree_default(void) {
    return (struct simple_tree){.plain_text = BOX(style_text_style_default())};
}
struct simple_tree_write_list simple_tree_write_list_clone(struct simple_tree_write_list x) {
    struct simple_tree_write_list copy = COPY(x);
    return copy;
}
bool simple_tree_write_list_equal(struct simple_tree_write_list a, struct simple_tree_write_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(simple_tree_write_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int simple_tree_write_list_compare(struct simple_tree_write_list a, struct simple_tree_write_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = simple_tree_write_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pages_page_node_cache_box_list pages_page_node_cache_box_list_clone(struct pages_page_node_cache_box_list x) {
    struct pages_page_node_cache_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(pages_page_node_cache_clone((*item))) : nullptr;
    return copy;
}
bool pages_page_node_cache_box_list_equal(struct pages_page_node_cache_box_list a, struct pages_page_node_cache_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && pages_page_node_cache_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int pages_page_node_cache_box_list_compare(struct pages_page_node_cache_box_list a, struct pages_page_node_cache_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : pages_page_node_cache_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_pages_pages_node_cache layout_pages_pages_node_cache_clone(const struct layout_pages_pages_node_cache *x) {
    struct layout_pages_pages_node_cache copy = *x;
    copy.index = page_index_clone(&copy.index);
    copy.pages = pages_page_node_cache_box_list_clone(copy.pages);
    return copy;
}
bool layout_pages_pages_node_cache_equal(const struct layout_pages_pages_node_cache *a, const struct layout_pages_pages_node_cache *b) {
    return page_index_equal(&a->index, &b->index) && pages_page_node_cache_box_list_equal(a->pages, b->pages) && a->live == b->live && a->overflow == b->overflow && u32_u32_pair_equal(a->recent, b->recent) && a->dense == b->dense;
}
int layout_pages_pages_node_cache_compare(const struct layout_pages_pages_node_cache *a, const struct layout_pages_pages_node_cache *b) {
    int order = page_index_compare(&a->index, &b->index);
    if (!order) order = pages_page_node_cache_box_list_compare(a->pages, b->pages);
    if (!order) order = (a->live > b->live) - (a->live < b->live);
    if (!order) order = (a->overflow > b->overflow) - (a->overflow < b->overflow);
    if (!order) order = u32_u32_pair_compare(a->recent, b->recent);
    return order ? order : (a->dense > b->dense) - (a->dense < b->dense);
}
struct pages_page_leaf_memo_box_list pages_page_leaf_memo_box_list_clone(struct pages_page_leaf_memo_box_list x) {
    struct pages_page_leaf_memo_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(pages_page_leaf_memo_clone((*item))) : nullptr;
    return copy;
}
bool pages_page_leaf_memo_box_list_equal(struct pages_page_leaf_memo_box_list a, struct pages_page_leaf_memo_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && pages_page_leaf_memo_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int pages_page_leaf_memo_box_list_compare(struct pages_page_leaf_memo_box_list a, struct pages_page_leaf_memo_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : pages_page_leaf_memo_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_pages_pages_leaf_memo layout_pages_pages_leaf_memo_clone(const struct layout_pages_pages_leaf_memo *x) {
    struct layout_pages_pages_leaf_memo copy = *x;
    copy.index = page_index_clone(&copy.index);
    copy.pages = pages_page_leaf_memo_box_list_clone(copy.pages);
    return copy;
}
bool layout_pages_pages_leaf_memo_equal(const struct layout_pages_pages_leaf_memo *a, const struct layout_pages_pages_leaf_memo *b) {
    return page_index_equal(&a->index, &b->index) && pages_page_leaf_memo_box_list_equal(a->pages, b->pages) && a->live == b->live && a->overflow == b->overflow && u32_u32_pair_equal(a->recent, b->recent) && a->dense == b->dense;
}
int layout_pages_pages_leaf_memo_compare(const struct layout_pages_pages_leaf_memo *a, const struct layout_pages_pages_leaf_memo *b) {
    int order = page_index_compare(&a->index, &b->index);
    if (!order) order = pages_page_leaf_memo_box_list_compare(a->pages, b->pages);
    if (!order) order = (a->live > b->live) - (a->live < b->live);
    if (!order) order = (a->overflow > b->overflow) - (a->overflow < b->overflow);
    if (!order) order = u32_u32_pair_compare(a->recent, b->recent);
    return order ? order : (a->dense > b->dense) - (a->dense < b->dense);
}
struct pages_page_space_id_solver_fragment_id_triple_box_list pages_page_space_id_solver_fragment_id_triple_box_list_clone(struct pages_page_space_id_solver_fragment_id_triple_box_list x) {
    struct pages_page_space_id_solver_fragment_id_triple_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(pages_page_space_id_solver_fragment_id_triple_clone((*item))) : nullptr;
    return copy;
}
bool pages_page_space_id_solver_fragment_id_triple_box_list_equal(struct pages_page_space_id_solver_fragment_id_triple_box_list a, struct pages_page_space_id_solver_fragment_id_triple_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && pages_page_space_id_solver_fragment_id_triple_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int pages_page_space_id_solver_fragment_id_triple_box_list_compare(struct pages_page_space_id_solver_fragment_id_triple_box_list a, struct pages_page_space_id_solver_fragment_id_triple_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : pages_page_space_id_solver_fragment_id_triple_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_pages_pages_space_id_solver_fragment_id_triple layout_pages_pages_space_id_solver_fragment_id_triple_clone(const struct layout_pages_pages_space_id_solver_fragment_id_triple *x) {
    struct layout_pages_pages_space_id_solver_fragment_id_triple copy = *x;
    copy.index = page_index_clone(&copy.index);
    copy.pages = pages_page_space_id_solver_fragment_id_triple_box_list_clone(copy.pages);
    return copy;
}
bool layout_pages_pages_space_id_solver_fragment_id_triple_equal(const struct layout_pages_pages_space_id_solver_fragment_id_triple *a, const struct layout_pages_pages_space_id_solver_fragment_id_triple *b) {
    return page_index_equal(&a->index, &b->index) && pages_page_space_id_solver_fragment_id_triple_box_list_equal(a->pages, b->pages) && a->live == b->live && a->overflow == b->overflow && u32_u32_pair_equal(a->recent, b->recent) && a->dense == b->dense;
}
int layout_pages_pages_space_id_solver_fragment_id_triple_compare(const struct layout_pages_pages_space_id_solver_fragment_id_triple *a, const struct layout_pages_pages_space_id_solver_fragment_id_triple *b) {
    int order = page_index_compare(&a->index, &b->index);
    if (!order) order = pages_page_space_id_solver_fragment_id_triple_box_list_compare(a->pages, b->pages);
    if (!order) order = (a->live > b->live) - (a->live < b->live);
    if (!order) order = (a->overflow > b->overflow) - (a->overflow < b->overflow);
    if (!order) order = u32_u32_pair_compare(a->recent, b->recent);
    return order ? order : (a->dense > b->dense) - (a->dense < b->dense);
}
struct pages_page_fragment_id_node_key_list_pair_box_list pages_page_fragment_id_node_key_list_pair_box_list_clone(struct pages_page_fragment_id_node_key_list_pair_box_list x) {
    struct pages_page_fragment_id_node_key_list_pair_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(pages_page_fragment_id_node_key_list_pair_clone((*item))) : nullptr;
    return copy;
}
bool pages_page_fragment_id_node_key_list_pair_box_list_equal(struct pages_page_fragment_id_node_key_list_pair_box_list a, struct pages_page_fragment_id_node_key_list_pair_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && pages_page_fragment_id_node_key_list_pair_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int pages_page_fragment_id_node_key_list_pair_box_list_compare(struct pages_page_fragment_id_node_key_list_pair_box_list a, struct pages_page_fragment_id_node_key_list_pair_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : pages_page_fragment_id_node_key_list_pair_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_pages_pages_fragment_id_node_key_list_pair layout_pages_pages_fragment_id_node_key_list_pair_clone(const struct layout_pages_pages_fragment_id_node_key_list_pair *x) {
    struct layout_pages_pages_fragment_id_node_key_list_pair copy = *x;
    copy.index = page_index_clone(&copy.index);
    copy.pages = pages_page_fragment_id_node_key_list_pair_box_list_clone(copy.pages);
    return copy;
}
bool layout_pages_pages_fragment_id_node_key_list_pair_equal(const struct layout_pages_pages_fragment_id_node_key_list_pair *a, const struct layout_pages_pages_fragment_id_node_key_list_pair *b) {
    return page_index_equal(&a->index, &b->index) && pages_page_fragment_id_node_key_list_pair_box_list_equal(a->pages, b->pages) && a->live == b->live && a->overflow == b->overflow && u32_u32_pair_equal(a->recent, b->recent) && a->dense == b->dense;
}
int layout_pages_pages_fragment_id_node_key_list_pair_compare(const struct layout_pages_pages_fragment_id_node_key_list_pair *a, const struct layout_pages_pages_fragment_id_node_key_list_pair *b) {
    int order = page_index_compare(&a->index, &b->index);
    if (!order) order = pages_page_fragment_id_node_key_list_pair_box_list_compare(a->pages, b->pages);
    if (!order) order = (a->live > b->live) - (a->live < b->live);
    if (!order) order = (a->overflow > b->overflow) - (a->overflow < b->overflow);
    if (!order) order = u32_u32_pair_compare(a->recent, b->recent);
    return order ? order : (a->dense > b->dense) - (a->dense < b->dense);
}
struct node_key_fragment_id_option_map node_key_fragment_id_option_map_clone(struct node_key_fragment_id_option_map x) {
    struct node_key_fragment_id_option_map copy = COPY(x);
    return copy;
}
bool node_key_fragment_id_option_map_equal(struct node_key_fragment_id_option_map a, struct node_key_fragment_id_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_key_equal(a.at[i].key, b.at[i].key) && fragment_id_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int node_key_fragment_id_option_map_compare(struct node_key_fragment_id_option_map a, struct node_key_fragment_id_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_key_compare(a.at[i].key, b.at[i].key);
        if (!order) order = fragment_id_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pages_page_u32_box_list pages_page_u32_box_list_clone(struct pages_page_u32_box_list x) {
    struct pages_page_u32_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(pages_page_u32_clone((*item))) : nullptr;
    return copy;
}
bool pages_page_u32_box_list_equal(struct pages_page_u32_box_list a, struct pages_page_u32_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && pages_page_u32_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int pages_page_u32_box_list_compare(struct pages_page_u32_box_list a, struct pages_page_u32_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : pages_page_u32_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_pages_pages_u32 layout_pages_pages_u32_clone(const struct layout_pages_pages_u32 *x) {
    struct layout_pages_pages_u32 copy = *x;
    copy.index = page_index_clone(&copy.index);
    copy.pages = pages_page_u32_box_list_clone(copy.pages);
    return copy;
}
bool layout_pages_pages_u32_equal(const struct layout_pages_pages_u32 *a, const struct layout_pages_pages_u32 *b) {
    return page_index_equal(&a->index, &b->index) && pages_page_u32_box_list_equal(a->pages, b->pages) && a->live == b->live && a->overflow == b->overflow && u32_u32_pair_equal(a->recent, b->recent) && a->dense == b->dense;
}
int layout_pages_pages_u32_compare(const struct layout_pages_pages_u32 *a, const struct layout_pages_pages_u32 *b) {
    int order = page_index_compare(&a->index, &b->index);
    if (!order) order = pages_page_u32_box_list_compare(a->pages, b->pages);
    if (!order) order = (a->live > b->live) - (a->live < b->live);
    if (!order) order = (a->overflow > b->overflow) - (a->overflow < b->overflow);
    if (!order) order = u32_u32_pair_compare(a->recent, b->recent);
    return order ? order : (a->dense > b->dense) - (a->dense < b->dense);
}
struct node_key_layout_refusal_pair node_key_layout_refusal_pair_clone(struct node_key_layout_refusal_pair x) {
    return x;
}
bool node_key_layout_refusal_pair_equal(struct node_key_layout_refusal_pair a, struct node_key_layout_refusal_pair b) {
    return node_key_equal(a.first, b.first) && layout_refusal_equal(a.second, b.second);
}
int node_key_layout_refusal_pair_compare(struct node_key_layout_refusal_pair a, struct node_key_layout_refusal_pair b) {
    int order = node_key_compare(a.first, b.first);
    return order ? order : layout_refusal_compare(a.second, b.second);
}
struct node_key_layout_refusal_pair_option node_key_layout_refusal_pair_option_clone(struct node_key_layout_refusal_pair_option x) {
    return x;
}
bool node_key_layout_refusal_pair_option_equal(struct node_key_layout_refusal_pair_option a, struct node_key_layout_refusal_pair_option b) {
    return a.some == b.some && (!a.some || node_key_layout_refusal_pair_equal(a.value, b.value));
}
int node_key_layout_refusal_pair_option_compare(struct node_key_layout_refusal_pair_option a, struct node_key_layout_refusal_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return node_key_layout_refusal_pair_compare(a.value, b.value);
}
struct pages_page_declined_box_list pages_page_declined_box_list_clone(struct pages_page_declined_box_list x) {
    struct pages_page_declined_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(pages_page_declined_clone((*item))) : nullptr;
    return copy;
}
bool pages_page_declined_box_list_equal(struct pages_page_declined_box_list a, struct pages_page_declined_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && pages_page_declined_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int pages_page_declined_box_list_compare(struct pages_page_declined_box_list a, struct pages_page_declined_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : pages_page_declined_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_pages_pages_declined layout_pages_pages_declined_clone(const struct layout_pages_pages_declined *x) {
    struct layout_pages_pages_declined copy = *x;
    copy.index = page_index_clone(&copy.index);
    copy.pages = pages_page_declined_box_list_clone(copy.pages);
    return copy;
}
bool layout_pages_pages_declined_equal(const struct layout_pages_pages_declined *a, const struct layout_pages_pages_declined *b) {
    return page_index_equal(&a->index, &b->index) && pages_page_declined_box_list_equal(a->pages, b->pages) && a->live == b->live && a->overflow == b->overflow && u32_u32_pair_equal(a->recent, b->recent) && a->dense == b->dense;
}
int layout_pages_pages_declined_compare(const struct layout_pages_pages_declined *a, const struct layout_pages_pages_declined *b) {
    int order = page_index_compare(&a->index, &b->index);
    if (!order) order = pages_page_declined_box_list_compare(a->pages, b->pages);
    if (!order) order = (a->live > b->live) - (a->live < b->live);
    if (!order) order = (a->overflow > b->overflow) - (a->overflow < b->overflow);
    if (!order) order = u32_u32_pair_compare(a->recent, b->recent);
    return order ? order : (a->dense > b->dense) - (a->dense < b->dense);
}
struct node_key_u64_pair node_key_u64_pair_clone(struct node_key_u64_pair x) {
    return x;
}
bool node_key_u64_pair_equal(struct node_key_u64_pair a, struct node_key_u64_pair b) {
    return node_key_equal(a.first, b.first) && a.second == b.second;
}
int node_key_u64_pair_compare(struct node_key_u64_pair a, struct node_key_u64_pair b) {
    int order = node_key_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct node_key_u64_pair_option node_key_u64_pair_option_clone(struct node_key_u64_pair_option x) {
    return x;
}
bool node_key_u64_pair_option_equal(struct node_key_u64_pair_option a, struct node_key_u64_pair_option b) {
    return a.some == b.some && (!a.some || node_key_u64_pair_equal(a.value, b.value));
}
int node_key_u64_pair_option_compare(struct node_key_u64_pair_option a, struct node_key_u64_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return node_key_u64_pair_compare(a.value, b.value);
}
struct solver_frame_mut_x3 solver_frame_mut_x3_clone(const struct solver_frame_mut_x3 *x) {
    return *x;
}
bool solver_frame_mut_x3_equal(const struct solver_frame_mut_x3 *a, const struct solver_frame_mut_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int solver_frame_mut_x3_compare(const struct solver_frame_mut_x3 *a, const struct solver_frame_mut_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = 0;
        if (order) return order;
    }
    return 0;
}
struct inline_cache_slot inline_cache_slot_clone(const struct inline_cache_slot *x) {
    return *x;
}
bool inline_cache_slot_equal(const struct inline_cache_slot *a, const struct inline_cache_slot *b) {
    return a->value == b->value;
}
int inline_cache_slot_compare(const struct inline_cache_slot *a, const struct inline_cache_slot *b) {
    return 0;
}
struct job_state job_state_clone(const struct job_state *x) {
    struct job_state copy = *x;
    copy.arena = fragment_arena_clone(&copy.arena);
    copy.caches = layout_pages_pages_node_cache_clone(&copy.caches);
    copy.leaf_memos = layout_pages_pages_leaf_memo_clone(&copy.leaf_memos);
    copy.accepted_roots = layout_pages_pages_space_id_solver_fragment_id_triple_clone(&copy.accepted_roots);
    copy.patched_live = layout_pages_pages_fragment_id_node_key_list_pair_clone(&copy.patched_live);
    copy.placed = node_key_fragment_id_option_map_clone(copy.placed);
    copy.patched_above = layout_pages_pages_u32_clone(&copy.patched_above);
    copy.declined = layout_pages_pages_declined_clone(&copy.declined);
    copy.txn = txn_state_clone(&copy.txn);
    copy.current = copy.current ? BOX(job_work_clone(copy.current)) : nullptr;
    copy.spare_work = copy.spare_work ? BOX(job_work_clone(copy.spare_work)) : nullptr;
    copy.retired = SHARE(copy.retired);
    copy.deferred = deferred_deferred_clone(&copy.deferred);
    return copy;
}
bool job_state_equal(const struct job_state *a, const struct job_state *b) {
    return a->session == b->session && a->generation == b->generation && a->serial == b->serial && fragment_arena_equal(&a->arena, &b->arena) && layout_pages_pages_node_cache_equal(&a->caches, &b->caches) && layout_pages_pages_leaf_memo_equal(&a->leaf_memos, &b->leaf_memos) && epoch_equal(a->memos_from, b->memos_from) && layout_pages_pages_space_id_solver_fragment_id_triple_equal(&a->accepted_roots, &b->accepted_roots) && layout_pages_pages_fragment_id_node_key_list_pair_equal(&a->patched_live, &b->patched_live) && node_key_fragment_id_option_map_equal(a->placed, b->placed) && layout_pages_pages_u32_equal(&a->patched_above, &b->patched_above) && a->any_patched_descendant == b->any_patched_descendant && node_key_layout_refusal_pair_option_equal(a->refused, b->refused) && a->any_standing == b->any_standing && a->any_general == b->any_general && a->any_handed_over == b->any_handed_over && layout_pages_pages_declined_equal(&a->declined, &b->declined) && u64_option_equal(a->declined_under, b->declined_under) && node_key_u64_pair_option_equal(a->unchanging, b->unchanging) && txn_state_equal(&a->txn, &b->txn) && bookmarks_equal(&a->bookmarks, &b->bookmarks) && a->pass_serial == b->pass_serial && a->last_root_run_serial == b->last_root_run_serial && (a->current == b->current || (a->current && b->current && job_work_equal(a->current, b->current))) && (a->spare_work == b->spare_work || (a->spare_work && b->spare_work && job_work_equal(a->spare_work, b->spare_work))) && solver_frame_mut_x3_equal(&a->cold_dispatch, &b->cold_dispatch) && u8_x3_equal(&a->builtin_solvers, &b->builtin_solvers) && (a->retired == b->retired || (a->retired && b->retired && job_work_box_list_equal((*a->retired), (*b->retired)))) && a->reclaim_next == b->reclaim_next && fragment_id_option_equal(a->accepted, b->accepted) && a->cancellations == b->cancellations && a->shaping == b->shaping && a->shaper == b->shaper && inline_cache_slot_equal(&a->inline_cache, &b->inline_cache) && a->caches_peak == b->caches_peak && deferred_deferred_equal(&a->deferred, &b->deferred);
}
int job_state_compare(const struct job_state *a, const struct job_state *b) {
    int order = (a->session > b->session) - (a->session < b->session);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = (a->serial > b->serial) - (a->serial < b->serial);
    if (!order) order = fragment_arena_compare(&a->arena, &b->arena);
    if (!order) order = layout_pages_pages_node_cache_compare(&a->caches, &b->caches);
    if (!order) order = layout_pages_pages_leaf_memo_compare(&a->leaf_memos, &b->leaf_memos);
    if (!order) order = epoch_compare(a->memos_from, b->memos_from);
    if (!order) order = layout_pages_pages_space_id_solver_fragment_id_triple_compare(&a->accepted_roots, &b->accepted_roots);
    if (!order) order = layout_pages_pages_fragment_id_node_key_list_pair_compare(&a->patched_live, &b->patched_live);
    if (!order) order = node_key_fragment_id_option_map_compare(a->placed, b->placed);
    if (!order) order = layout_pages_pages_u32_compare(&a->patched_above, &b->patched_above);
    if (!order) order = (a->any_patched_descendant > b->any_patched_descendant) - (a->any_patched_descendant < b->any_patched_descendant);
    if (!order) order = node_key_layout_refusal_pair_option_compare(a->refused, b->refused);
    if (!order) order = (a->any_standing > b->any_standing) - (a->any_standing < b->any_standing);
    if (!order) order = (a->any_general > b->any_general) - (a->any_general < b->any_general);
    if (!order) order = (a->any_handed_over > b->any_handed_over) - (a->any_handed_over < b->any_handed_over);
    if (!order) order = layout_pages_pages_declined_compare(&a->declined, &b->declined);
    if (!order) order = u64_option_compare(a->declined_under, b->declined_under);
    if (!order) order = node_key_u64_pair_option_compare(a->unchanging, b->unchanging);
    if (!order) order = txn_state_compare(&a->txn, &b->txn);
    if (!order) order = bookmarks_compare(&a->bookmarks, &b->bookmarks);
    if (!order) order = (a->pass_serial > b->pass_serial) - (a->pass_serial < b->pass_serial);
    if (!order) order = (a->last_root_run_serial > b->last_root_run_serial) - (a->last_root_run_serial < b->last_root_run_serial);
    if (!order) order = (!a->current || !b->current ? !!a->current - !!b->current : job_work_compare(a->current, b->current));
    if (!order) order = (!a->spare_work || !b->spare_work ? !!a->spare_work - !!b->spare_work : job_work_compare(a->spare_work, b->spare_work));
    if (!order) order = solver_frame_mut_x3_compare(&a->cold_dispatch, &b->cold_dispatch);
    if (!order) order = u8_x3_compare(&a->builtin_solvers, &b->builtin_solvers);
    if (!order) order = (!a->retired || !b->retired ? !!a->retired - !!b->retired : job_work_box_list_compare((*a->retired), (*b->retired)));
    if (!order) order = (a->reclaim_next > b->reclaim_next) - (a->reclaim_next < b->reclaim_next);
    if (!order) order = fragment_id_option_compare(a->accepted, b->accepted);
    if (!order) order = (a->cancellations > b->cancellations) - (a->cancellations < b->cancellations);
    if (!order) order = 0;
    if (!order) order = 0;
    if (!order) order = inline_cache_slot_compare(&a->inline_cache, &b->inline_cache);
    if (!order) order = (a->caches_peak > b->caches_peak) - (a->caches_peak < b->caches_peak);
    return order ? order : deferred_deferred_compare(&a->deferred, &b->deferred);
}
struct job_state job_state_default(void) {
    return (struct job_state){.arena = fragment_arena_default(), .caches = layout_pages_pages_node_cache_default(), .leaf_memos = layout_pages_pages_leaf_memo_default(), .accepted_roots = layout_pages_pages_space_id_solver_fragment_id_triple_default(), .patched_live = layout_pages_pages_fragment_id_node_key_list_pair_default(), .patched_above = layout_pages_pages_u32_default(), .declined = layout_pages_pages_declined_default(), .txn = txn_state_default(), .retired = BOX((struct job_work_box_list){})};
}
struct layout_job layout_job_clone(const struct layout_job *x) {
    struct layout_job copy = *x;
    copy.tree = simple_tree_clone(&copy.tree);
    copy.writes = simple_tree_write_list_clone(copy.writes);
    copy.state = job_state_clone(&copy.state);
    return copy;
}
bool layout_job_equal(const struct layout_job *a, const struct layout_job *b) {
    return simple_tree_equal(&a->tree, &b->tree) && solver_registry_equal(&a->registry, &b->registry) && simple_tree_write_list_equal(a->writes, b->writes) && a->applying == b->applying && job_state_equal(&a->state, &b->state);
}
int layout_job_compare(const struct layout_job *a, const struct layout_job *b) {
    int order = simple_tree_compare(&a->tree, &b->tree);
    if (!order) order = solver_registry_compare(&a->registry, &b->registry);
    if (!order) order = simple_tree_write_list_compare(a->writes, b->writes);
    if (!order) order = (a->applying > b->applying) - (a->applying < b->applying);
    return order ? order : job_state_compare(&a->state, &b->state);
}
struct asking_simple_tree asking_simple_tree_clone(const struct asking_simple_tree *x) {
    return *x;
}
bool asking_simple_tree_equal(const struct asking_simple_tree *a, const struct asking_simple_tree *b) {
    return (a->tree == b->tree || (a->tree && b->tree && simple_tree_equal(a->tree, b->tree))) && (a->registry == b->registry || (a->registry && b->registry && solver_registry_equal(a->registry, b->registry))) && (a->state == b->state || (a->state && b->state && job_state_equal(a->state, b->state)));
}
int asking_simple_tree_compare(const struct asking_simple_tree *a, const struct asking_simple_tree *b) {
    int order = (!a->tree || !b->tree ? !!a->tree - !!b->tree : simple_tree_compare(a->tree, b->tree));
    if (!order) order = (!a->registry || !b->registry ? !!a->registry - !!b->registry : solver_registry_compare(a->registry, b->registry));
    return order ? order : (!a->state || !b->state ? !!a->state - !!b->state : job_state_compare(a->state, b->state));
}
struct min_max_sizes_option min_max_sizes_option_clone(struct min_max_sizes_option x) {
    return x;
}
bool min_max_sizes_option_equal(struct min_max_sizes_option a, struct min_max_sizes_option b) {
    return a.some == b.some && (!a.some || min_max_sizes_equal(a.value, b.value));
}
int min_max_sizes_option_compare(struct min_max_sizes_option a, struct min_max_sizes_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return min_max_sizes_compare(a.value, b.value);
}
struct cold_obs cold_obs_clone(const struct cold_obs *x) {
    return *x;
}
bool cold_obs_equal(const struct cold_obs *a, const struct cold_obs *b) {
    return node_key_equal(a->parent, b->parent) && a->parent_solver == b->parent_solver && a->parent_run == b->parent_run && node_key_equal(a->child, b->child) && a->child_solver == b->child_solver && u64_option_equal(a->child_run, b->child_run) && fragment_id_equal(a->fragment, b->fragment) && a->ineligible == b->ineligible && a->measure_unconstrained_block == b->measure_unconstrained_block && a->content_kept == b->content_kept && min_max_sizes_option_equal(a->intrinsic_sizes, b->intrinsic_sizes) && a->max_content_only == b->max_content_only && a->allows == b->allows && a->held == b->held;
}
int cold_obs_compare(const struct cold_obs *a, const struct cold_obs *b) {
    int order = node_key_compare(a->parent, b->parent);
    if (!order) order = (a->parent_solver > b->parent_solver) - (a->parent_solver < b->parent_solver);
    if (!order) order = (a->parent_run > b->parent_run) - (a->parent_run < b->parent_run);
    if (!order) order = node_key_compare(a->child, b->child);
    if (!order) order = (a->child_solver > b->child_solver) - (a->child_solver < b->child_solver);
    if (!order) order = u64_option_compare(a->child_run, b->child_run);
    if (!order) order = fragment_id_compare(a->fragment, b->fragment);
    if (!order) order = (a->ineligible > b->ineligible) - (a->ineligible < b->ineligible);
    if (!order) order = (a->measure_unconstrained_block > b->measure_unconstrained_block) - (a->measure_unconstrained_block < b->measure_unconstrained_block);
    if (!order) order = (a->content_kept > b->content_kept) - (a->content_kept < b->content_kept);
    if (!order) order = min_max_sizes_option_compare(a->intrinsic_sizes, b->intrinsic_sizes);
    if (!order) order = (a->max_content_only > b->max_content_only) - (a->max_content_only < b->max_content_only);
    if (!order) order = (a->allows > b->allows) - (a->allows < b->allows);
    return order ? order : (a->held > b->held) - (a->held < b->held);
}
struct cold_context cold_context_clone(const struct cold_context *x) {
    return *x;
}
bool cold_context_equal(const struct cold_context *a, const struct cold_context *b) {
    return (a->leaf_memos == b->leaf_memos || (a->leaf_memos && b->leaf_memos && layout_pages_pages_leaf_memo_equal(a->leaf_memos, b->leaf_memos))) && (a->intrinsic_memos == b->intrinsic_memos || (a->intrinsic_memos && b->intrinsic_memos && width_memos_equal(a->intrinsic_memos, b->intrinsic_memos))) && fragment_id_option_equal(a->prev, b->prev) && a->transient_decline == b->transient_decline && node_key_option_equal(a->misfit, b->misfit) && a->recording == b->recording && a->patches == b->patches && a->bookmarks == b->bookmarks && (a->registry == b->registry || (a->registry && b->registry && solver_registry_equal(a->registry, b->registry))) && (a->state == b->state || (a->state && b->state && job_state_equal(a->state, b->state))) && (a->work == b->work || (a->work && b->work && job_work_equal(a->work, b->work))) && a->general == b->general && u64_option_equal(a->known, b->known) && a->any_known == b->any_known && node_key_equal(a->root, b->root) && bool_option_equal(a->may_change, b->may_change) && a->general_held == b->general_held && a->answers_taken == b->answers_taken && a->prev_holds_taken == b->prev_holds_taken && a->prev_of_this_run == b->prev_of_this_run && layout_unit_equal(a->enough, b->enough);
}
int cold_context_compare(const struct cold_context *a, const struct cold_context *b) {
    int order = (!a->leaf_memos || !b->leaf_memos ? !!a->leaf_memos - !!b->leaf_memos : layout_pages_pages_leaf_memo_compare(a->leaf_memos, b->leaf_memos));
    if (!order) order = (!a->intrinsic_memos || !b->intrinsic_memos ? !!a->intrinsic_memos - !!b->intrinsic_memos : width_memos_compare(a->intrinsic_memos, b->intrinsic_memos));
    if (!order) order = fragment_id_option_compare(a->prev, b->prev);
    if (!order) order = (a->transient_decline > b->transient_decline) - (a->transient_decline < b->transient_decline);
    if (!order) order = node_key_option_compare(a->misfit, b->misfit);
    if (!order) order = (a->recording > b->recording) - (a->recording < b->recording);
    if (!order) order = (a->patches > b->patches) - (a->patches < b->patches);
    if (!order) order = (a->bookmarks > b->bookmarks) - (a->bookmarks < b->bookmarks);
    if (!order) order = (!a->registry || !b->registry ? !!a->registry - !!b->registry : solver_registry_compare(a->registry, b->registry));
    if (!order) order = (!a->state || !b->state ? !!a->state - !!b->state : job_state_compare(a->state, b->state));
    if (!order) order = (!a->work || !b->work ? !!a->work - !!b->work : job_work_compare(a->work, b->work));
    if (!order) order = 0;
    if (!order) order = u64_option_compare(a->known, b->known);
    if (!order) order = (a->any_known > b->any_known) - (a->any_known < b->any_known);
    if (!order) order = node_key_compare(a->root, b->root);
    if (!order) order = bool_option_compare(a->may_change, b->may_change);
    if (!order) order = (a->general_held > b->general_held) - (a->general_held < b->general_held);
    if (!order) order = (a->answers_taken > b->answers_taken) - (a->answers_taken < b->answers_taken);
    if (!order) order = (a->prev_holds_taken > b->prev_holds_taken) - (a->prev_holds_taken < b->prev_holds_taken);
    if (!order) order = (a->prev_of_this_run > b->prev_of_this_run) - (a->prev_of_this_run < b->prev_of_this_run);
    return order ? order : layout_unit_compare(a->enough, b->enough);
}
struct declined declined_clone(struct declined x) {
    return x;
}
bool declined_equal(struct declined a, struct declined b) {
    return a.streak == b.streak && a.left == b.left && u64_option_equal(a.misfit, b.misfit) && a.at_given_height == b.at_given_height;
}
int declined_compare(struct declined a, struct declined b) {
    int order = (a.streak > b.streak) - (a.streak < b.streak);
    if (!order) order = (a.left > b.left) - (a.left < b.left);
    if (!order) order = u64_option_compare(a.misfit, b.misfit);
    return order ? order : (a.at_given_height > b.at_given_height) - (a.at_given_height < b.at_given_height);
}
struct fragment_id_fragment_id_pair_set fragment_id_fragment_id_pair_set_clone(struct fragment_id_fragment_id_pair_set x) {
    struct fragment_id_fragment_id_pair_set copy = COPY(x);
    return copy;
}
bool fragment_id_fragment_id_pair_set_equal(struct fragment_id_fragment_id_pair_set a, struct fragment_id_fragment_id_pair_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(fragment_id_fragment_id_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int fragment_id_fragment_id_pair_set_compare(struct fragment_id_fragment_id_pair_set a, struct fragment_id_fragment_id_pair_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = fragment_id_fragment_id_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct runs_shared runs_shared_clone(const struct runs_shared *x) {
    struct runs_shared copy = *x;
    copy.second = u64_list_clone(copy.second);
    copy.third = fragment_id_fragment_id_pair_set_clone(copy.third);
    return copy;
}
bool runs_shared_equal(const struct runs_shared *a, const struct runs_shared *b) {
    return a->first == b->first && u64_list_equal(a->second, b->second) && fragment_id_fragment_id_pair_set_equal(a->third, b->third);
}
int runs_shared_compare(const struct runs_shared *a, const struct runs_shared *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = u64_list_compare(a->second, b->second);
    return order ? order : fragment_id_fragment_id_pair_set_compare(a->third, b->third);
}
struct shape_ticket shape_ticket_clone(const struct shape_ticket *x) {
    return *x;
}
bool shape_ticket_equal(const struct shape_ticket *a, const struct shape_ticket *b) {
    return a->session == b->session && a->generation == b->generation && a->job_id == b->job_id && node_key_equal(a->node, b->node) && epoch_equal(a->epoch, b->epoch) && a->run_index == b->run_index;
}
int shape_ticket_compare(const struct shape_ticket *a, const struct shape_ticket *b) {
    int order = (a->session > b->session) - (a->session < b->session);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = (a->job_id > b->job_id) - (a->job_id < b->job_id);
    if (!order) order = node_key_compare(a->node, b->node);
    if (!order) order = epoch_compare(a->epoch, b->epoch);
    return order ? order : (a->run_index > b->run_index) - (a->run_index < b->run_index);
}
struct glyph_list glyph_list_clone(struct glyph_list x) {
    struct glyph_list copy = COPY(x);
    return copy;
}
bool glyph_list_equal(struct glyph_list a, struct glyph_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(glyph_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int glyph_list_compare(struct glyph_list a, struct glyph_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = glyph_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct shaped_run shaped_run_clone(const struct shaped_run *x) {
    struct shaped_run copy = *x;
    copy.glyphs = glyph_list_clone(copy.glyphs);
    copy.unsafe_to_break = bool_list_option_clone(copy.unsafe_to_break);
    copy.unsafe_to_concat = bool_list_option_clone(copy.unsafe_to_concat);
    return copy;
}
bool shaped_run_equal(const struct shaped_run *a, const struct shaped_run *b) {
    return glyph_list_equal(a->glyphs, b->glyphs) && font_instance_equal(a->font, b->font) && bool_list_option_equal(a->unsafe_to_break, b->unsafe_to_break) && bool_list_option_equal(a->unsafe_to_concat, b->unsafe_to_concat);
}
int shaped_run_compare(const struct shaped_run *a, const struct shaped_run *b) {
    int order = glyph_list_compare(a->glyphs, b->glyphs);
    if (!order) order = font_instance_compare(a->font, b->font);
    if (!order) order = bool_list_option_compare(a->unsafe_to_break, b->unsafe_to_break);
    return order ? order : bool_list_option_compare(a->unsafe_to_concat, b->unsafe_to_concat);
}
struct checking_shape checking_shape_clone(const struct checking_shape *x) {
    struct checking_shape copy = *x;
    copy.input = shape_input_clone(&copy.input);
    copy.run = shaped_run_clone(&copy.run);
    return copy;
}
bool checking_shape_equal(const struct checking_shape *a, const struct checking_shape *b) {
    return shape_ticket_equal(&a->ticket, &b->ticket) && a->index == b->index && shape_input_equal(&a->input, &b->input) && shaped_run_equal(&a->run, &b->run) && a->checked == b->checked;
}
int checking_shape_compare(const struct checking_shape *a, const struct checking_shape *b) {
    int order = shape_ticket_compare(&a->ticket, &b->ticket);
    if (!order) order = (a->index > b->index) - (a->index < b->index);
    if (!order) order = shape_input_compare(&a->input, &b->input);
    if (!order) order = shaped_run_compare(&a->run, &b->run);
    return order ? order : (a->checked > b->checked) - (a->checked < b->checked);
}
struct u64_shape_ticket_size_shape_input_pair_map_map u64_shape_ticket_size_shape_input_pair_map_map_clone(struct u64_shape_ticket_size_shape_input_pair_map_map x) {
    struct u64_shape_ticket_size_shape_input_pair_map_map copy = COPY(x);
    EACH (item, copy) {
        item->value = shape_ticket_size_shape_input_pair_map_clone(item->value);
    }
    return copy;
}
bool u64_shape_ticket_size_shape_input_pair_map_map_equal(struct u64_shape_ticket_size_shape_input_pair_map_map a, struct u64_shape_ticket_size_shape_input_pair_map_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && shape_ticket_size_shape_input_pair_map_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u64_shape_ticket_size_shape_input_pair_map_map_compare(struct u64_shape_ticket_size_shape_input_pair_map_map a, struct u64_shape_ticket_size_shape_input_pair_map_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = shape_ticket_size_shape_input_pair_map_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct checking_shape_list checking_shape_list_clone(struct checking_shape_list x) {
    struct checking_shape_list copy = COPY(x);
    EACH (item, copy) *item = checking_shape_clone(item);
    return copy;
}
bool checking_shape_list_equal(struct checking_shape_list a, struct checking_shape_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(checking_shape_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int checking_shape_list_compare(struct checking_shape_list a, struct checking_shape_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = checking_shape_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct shape_input_shared_shaped_run_shared_map shape_input_shared_shaped_run_shared_map_clone(struct shape_input_shared_shaped_run_shared_map x) {
    struct shape_input_shared_shaped_run_shared_map copy = COPY(x);
    EACH (item, copy) {
        item->key = SHARE(item->key);
        item->value = SHARE(item->value);
    }
    return copy;
}
bool shape_input_shared_shaped_run_shared_map_equal(struct shape_input_shared_shaped_run_shared_map a, struct shape_input_shared_shaped_run_shared_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i].key == b.at[i].key || (a.at[i].key && b.at[i].key && shape_input_equal(a.at[i].key, b.at[i].key))) && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && shaped_run_equal(a.at[i].value, b.at[i].value))))) return false;
    return true;
}
int shape_input_shared_shaped_run_shared_map_compare(struct shape_input_shared_shaped_run_shared_map a, struct shape_input_shared_shaped_run_shared_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i].key || !b.at[i].key ? !!a.at[i].key - !!b.at[i].key : shape_input_compare(a.at[i].key, b.at[i].key));
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : shaped_run_compare(a.at[i].value, b.at[i].value));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct shape_input_shared_list shape_input_shared_list_clone(struct shape_input_shared_list x) {
    struct shape_input_shared_list copy = COPY(x);
    EACH (item, copy) *item = SHARE((*item));
    return copy;
}
bool shape_input_shared_list_equal(struct shape_input_shared_list a, struct shape_input_shared_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && shape_input_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int shape_input_shared_list_compare(struct shape_input_shared_list a, struct shape_input_shared_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : shape_input_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_shape_paragraph_u32_pair_map u64_shape_paragraph_u32_pair_map_clone(struct u64_shape_paragraph_u32_pair_map x) {
    struct u64_shape_paragraph_u32_pair_map copy = COPY(x);
    EACH (item, copy) {
        item->value = shape_paragraph_u32_pair_clone(&item->value);
    }
    return copy;
}
bool u64_shape_paragraph_u32_pair_map_equal(struct u64_shape_paragraph_u32_pair_map a, struct u64_shape_paragraph_u32_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && shape_paragraph_u32_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_shape_paragraph_u32_pair_map_compare(struct u64_shape_paragraph_u32_pair_map a, struct u64_shape_paragraph_u32_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = shape_paragraph_u32_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct shape_tables shape_tables_clone(const struct shape_tables *x) {
    struct shape_tables copy = *x;
    copy.pending = u64_shape_ticket_size_shape_input_pair_map_map_clone(copy.pending);
    copy.checking = checking_shape_list_clone(copy.checking);
    copy.shapes = shape_input_shared_shaped_run_shared_map_clone(copy.shapes);
    copy.shape_order = shape_input_shared_list_clone(copy.shape_order);
    copy.texts = u64_shape_paragraph_u32_pair_map_clone(copy.texts);
    return copy;
}
bool shape_tables_equal(const struct shape_tables *a, const struct shape_tables *b) {
    return u64_shape_ticket_size_shape_input_pair_map_map_equal(a->pending, b->pending) && checking_shape_list_equal(a->checking, b->checking) && shape_input_shared_shaped_run_shared_map_equal(a->shapes, b->shapes) && shape_input_shared_list_equal(a->shape_order, b->shape_order) && u64_shape_paragraph_u32_pair_map_equal(a->texts, b->texts);
}
int shape_tables_compare(const struct shape_tables *a, const struct shape_tables *b) {
    int order = u64_shape_ticket_size_shape_input_pair_map_map_compare(a->pending, b->pending);
    if (!order) order = checking_shape_list_compare(a->checking, b->checking);
    if (!order) order = shape_input_shared_shaped_run_shared_map_compare(a->shapes, b->shapes);
    if (!order) order = shape_input_shared_list_compare(a->shape_order, b->shape_order);
    return order ? order : u64_shape_paragraph_u32_pair_map_compare(a->texts, b->texts);
}
struct lane_item_record lane_item_record_clone(struct lane_item_record x) {
    return x;
}
bool lane_item_record_equal(struct lane_item_record a, struct lane_item_record b) {
    return a.start_lane == b.start_lane && a.span == b.span && a.stack_start == b.stack_start && a.outer_stack == b.outer_stack;
}
int lane_item_record_compare(struct lane_item_record a, struct lane_item_record b) {
    int order = (a.start_lane > b.start_lane) - (a.start_lane < b.start_lane);
    if (!order) order = (a.span > b.span) - (a.span < b.span);
    if (!order) order = (a.stack_start > b.stack_start) - (a.stack_start < b.stack_start);
    return order ? order : (a.outer_stack > b.outer_stack) - (a.outer_stack < b.outer_stack);
}
struct lane_item_record_list_shared_list lane_item_record_list_shared_list_clone(struct lane_item_record_list_shared_list x) {
    struct lane_item_record_list_shared_list copy = COPY(x);
    EACH (item, copy) *item = SHARE((*item));
    return copy;
}
bool lane_item_record_list_shared_list_equal(struct lane_item_record_list_shared_list a, struct lane_item_record_list_shared_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && lane_item_record_list_equal((*a.at[i]), (*b.at[i])))))) return false;
    return true;
}
int lane_item_record_list_shared_list_compare(struct lane_item_record_list_shared_list a, struct lane_item_record_list_shared_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : lane_item_record_list_compare((*a.at[i]), (*b.at[i])));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct lane_item_list lane_item_list_clone(const struct lane_item_list *x) {
    struct lane_item_list copy = *x;
    copy.chunks = lane_item_record_list_shared_list_clone(copy.chunks);
    return copy;
}
bool lane_item_list_equal(const struct lane_item_list *a, const struct lane_item_list *b) {
    return lane_item_record_list_shared_list_equal(a->chunks, b->chunks) && a->len == b->len;
}
int lane_item_list_compare(const struct lane_item_list *a, const struct lane_item_list *b) {
    int order = lane_item_record_list_shared_list_compare(a->chunks, b->chunks);
    return order ? order : (a->len > b->len) - (a->len < b->len);
}
struct lane_checkpoint lane_checkpoint_clone(const struct lane_checkpoint *x) {
    struct lane_checkpoint copy = *x;
    copy.ends = i64_list_clone(copy.ends);
    return copy;
}
bool lane_checkpoint_equal(const struct lane_checkpoint *a, const struct lane_checkpoint *b) {
    return a->item_idx == b->item_idx && a->cursor == b->cursor && i64_list_equal(a->ends, b->ends) && baselines_equal(a->baselines, b->baselines);
}
int lane_checkpoint_compare(const struct lane_checkpoint *a, const struct lane_checkpoint *b) {
    int order = (a->item_idx > b->item_idx) - (a->item_idx < b->item_idx);
    if (!order) order = (a->cursor > b->cursor) - (a->cursor < b->cursor);
    if (!order) order = i64_list_compare(a->ends, b->ends);
    return order ? order : baselines_compare(a->baselines, b->baselines);
}
struct grid_alignment grid_alignment_clone(struct grid_alignment x) {
    return x;
}
bool grid_alignment_equal(struct grid_alignment a, struct grid_alignment b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case GRID_ALIGNMENT_STANDARD:
        return a.standard == b.standard;
    case GRID_ALIGNMENT_SAFE:
        return a.safe == b.safe;
    case GRID_ALIGNMENT_UNSAFE:
        return a.unsafe == b.unsafe;
    case GRID_ALIGNMENT_SELF_START:
        return a.self_start.safe == b.self_start.safe;
    case GRID_ALIGNMENT_SELF_END:
        return a.self_end.safe == b.self_end.safe;
    case GRID_ALIGNMENT_LEFT:
        return a.left.safe == b.left.safe;
    case GRID_ALIGNMENT_RIGHT:
        return a.right.safe == b.right.safe;
    default:
        return true;
    }
}
int grid_alignment_compare(struct grid_alignment a, struct grid_alignment b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case GRID_ALIGNMENT_STANDARD: {
        return (a.standard > b.standard) - (a.standard < b.standard);
    }
    case GRID_ALIGNMENT_SAFE: {
        return (a.safe > b.safe) - (a.safe < b.safe);
    }
    case GRID_ALIGNMENT_UNSAFE: {
        return (a.unsafe > b.unsafe) - (a.unsafe < b.unsafe);
    }
    case GRID_ALIGNMENT_SELF_START: {
        return (a.self_start.safe > b.self_start.safe) - (a.self_start.safe < b.self_start.safe);
    }
    case GRID_ALIGNMENT_SELF_END: {
        return (a.self_end.safe > b.self_end.safe) - (a.self_end.safe < b.self_end.safe);
    }
    case GRID_ALIGNMENT_LEFT: {
        return (a.left.safe > b.left.safe) - (a.left.safe < b.left.safe);
    }
    case GRID_ALIGNMENT_RIGHT: {
        return (a.right.safe > b.right.safe) - (a.right.safe < b.right.safe);
    }
    default:
        return 0;
    }
}
struct lanes_shape lanes_shape_clone(const struct lanes_shape *x) {
    return *x;
}
bool lanes_shape_equal(const struct lanes_shape *a, const struct lanes_shape *b) {
    return layout_unit_equal(a->grid_gap, b->grid_gap) && layout_unit_equal(a->stack_gap, b->stack_gap) && layout_unit_option_equal(a->stack_basis, b->stack_basis) && a->tolerance == b->tolerance && layout_point_equal(a->content_start, b->content_start) && layout_sides_equal(a->padding, b->padding) && layout_sides_equal(a->border, b->border) && grid_alignment_equal(a->justify_items, b->justify_items) && a->align_items == b->align_items;
}
int lanes_shape_compare(const struct lanes_shape *a, const struct lanes_shape *b) {
    int order = layout_unit_compare(a->grid_gap, b->grid_gap);
    if (!order) order = layout_unit_compare(a->stack_gap, b->stack_gap);
    if (!order) order = layout_unit_option_compare(a->stack_basis, b->stack_basis);
    if (!order) order = (a->tolerance > b->tolerance) - (a->tolerance < b->tolerance);
    if (!order) order = layout_point_compare(a->content_start, b->content_start);
    if (!order) order = layout_sides_compare(a->padding, b->padding);
    if (!order) order = layout_sides_compare(a->border, b->border);
    if (!order) order = grid_alignment_compare(a->justify_items, b->justify_items);
    return order ? order : (a->align_items > b->align_items) - (a->align_items < b->align_items);
}
struct lane_checkpoint_shared_list lane_checkpoint_shared_list_clone(struct lane_checkpoint_shared_list x) {
    struct lane_checkpoint_shared_list copy = COPY(x);
    EACH (item, copy) *item = SHARE((*item));
    return copy;
}
bool lane_checkpoint_shared_list_equal(struct lane_checkpoint_shared_list a, struct lane_checkpoint_shared_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && lane_checkpoint_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int lane_checkpoint_shared_list_compare(struct lane_checkpoint_shared_list a, struct lane_checkpoint_shared_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : lane_checkpoint_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct lanes_record lanes_record_clone(const struct lanes_record *x) {
    struct lanes_record copy = *x;
    copy.tracks = i64_layout_unit_bool_triple_list_clone(copy.tracks);
    copy.checkpoints = lane_checkpoint_shared_list_clone(copy.checkpoints);
    copy.tail = SHARE(copy.tail);
    copy.items = lane_item_list_clone(&copy.items);
    return copy;
}
bool lanes_record_equal(const struct lanes_record *a, const struct lanes_record *b) {
    return fragment_id_equal(a->fragment, b->fragment) && space_id_equal(a->space, b->space) && lanes_shape_equal(&a->shape, &b->shape) && i64_layout_unit_bool_triple_list_equal(a->tracks, b->tracks) && lane_checkpoint_shared_list_equal(a->checkpoints, b->checkpoints) && a->overflow_contained == b->overflow_contained && (a->tail == b->tail || (a->tail && b->tail && lane_checkpoint_equal(a->tail, b->tail))) && lane_item_list_equal(&a->items, &b->items);
}
int lanes_record_compare(const struct lanes_record *a, const struct lanes_record *b) {
    int order = fragment_id_compare(a->fragment, b->fragment);
    if (!order) order = space_id_compare(a->space, b->space);
    if (!order) order = lanes_shape_compare(&a->shape, &b->shape);
    if (!order) order = i64_layout_unit_bool_triple_list_compare(a->tracks, b->tracks);
    if (!order) order = lane_checkpoint_shared_list_compare(a->checkpoints, b->checkpoints);
    if (!order) order = (a->overflow_contained > b->overflow_contained) - (a->overflow_contained < b->overflow_contained);
    if (!order) order = (!a->tail || !b->tail ? !!a->tail - !!b->tail : lane_checkpoint_compare(a->tail, b->tail));
    return order ? order : lane_item_list_compare(&a->items, &b->items);
}
struct pages_page_measure_leaf_mut_box_list pages_page_measure_leaf_mut_box_list_clone(struct pages_page_measure_leaf_mut_box_list x) {
    struct pages_page_measure_leaf_mut_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(pages_page_measure_leaf_mut_clone((*item))) : nullptr;
    return copy;
}
bool pages_page_measure_leaf_mut_box_list_equal(struct pages_page_measure_leaf_mut_box_list a, struct pages_page_measure_leaf_mut_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && pages_page_measure_leaf_mut_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int pages_page_measure_leaf_mut_box_list_compare(struct pages_page_measure_leaf_mut_box_list a, struct pages_page_measure_leaf_mut_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : pages_page_measure_leaf_mut_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_pages_pages_measure_leaf_mut layout_pages_pages_measure_leaf_mut_clone(const struct layout_pages_pages_measure_leaf_mut *x) {
    struct layout_pages_pages_measure_leaf_mut copy = *x;
    copy.index = page_index_clone(&copy.index);
    copy.pages = pages_page_measure_leaf_mut_box_list_clone(copy.pages);
    return copy;
}
bool layout_pages_pages_measure_leaf_mut_equal(const struct layout_pages_pages_measure_leaf_mut *a, const struct layout_pages_pages_measure_leaf_mut *b) {
    return page_index_equal(&a->index, &b->index) && pages_page_measure_leaf_mut_box_list_equal(a->pages, b->pages) && a->live == b->live && a->overflow == b->overflow && u32_u32_pair_equal(a->recent, b->recent) && a->dense == b->dense;
}
int layout_pages_pages_measure_leaf_mut_compare(const struct layout_pages_pages_measure_leaf_mut *a, const struct layout_pages_pages_measure_leaf_mut *b) {
    int order = page_index_compare(&a->index, &b->index);
    if (!order) order = pages_page_measure_leaf_mut_box_list_compare(a->pages, b->pages);
    if (!order) order = (a->live > b->live) - (a->live < b->live);
    if (!order) order = (a->overflow > b->overflow) - (a->overflow < b->overflow);
    if (!order) order = u32_u32_pair_compare(a->recent, b->recent);
    return order ? order : (a->dense > b->dense) - (a->dense < b->dense);
}
struct measure_leaf_mut_list measure_leaf_mut_list_clone(struct measure_leaf_mut_list x) {
    struct measure_leaf_mut_list copy = COPY(x);
    return copy;
}
bool measure_leaf_mut_list_equal(struct measure_leaf_mut_list a, struct measure_leaf_mut_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int measure_leaf_mut_list_compare(struct measure_leaf_mut_list a, struct measure_leaf_mut_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = 0;
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct measured_leaves measured_leaves_clone(const struct measured_leaves *x) {
    struct measured_leaves copy = *x;
    copy.entries = layout_pages_pages_measure_leaf_mut_clone(&copy.entries);
    copy.saved = measure_leaf_mut_list_clone(copy.saved);
    return copy;
}
bool measured_leaves_equal(const struct measured_leaves *a, const struct measured_leaves *b) {
    return layout_pages_pages_measure_leaf_mut_equal(&a->entries, &b->entries) && measure_leaf_mut_list_equal(a->saved, b->saved);
}
int measured_leaves_compare(const struct measured_leaves *a, const struct measured_leaves *b) {
    int order = layout_pages_pages_measure_leaf_mut_compare(&a->entries, &b->entries);
    return order ? order : measure_leaf_mut_list_compare(a->saved, b->saved);
}
struct measured_leaves measured_leaves_default(void) {
    return (struct measured_leaves){.entries = layout_pages_pages_measure_leaf_mut_default()};
}
struct leaf_query leaf_query_clone(struct leaf_query x) {
    return x;
}
bool leaf_query_equal(struct leaf_query a, struct leaf_query b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case LEAF_QUERY_INTRINSIC:
        return a.intrinsic.max_content_only == b.intrinsic.max_content_only;
    default:
        return true;
    }
}
int leaf_query_compare(struct leaf_query a, struct leaf_query b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case LEAF_QUERY_INTRINSIC: {
        return (a.intrinsic.max_content_only > b.intrinsic.max_content_only) - (a.intrinsic.max_content_only < b.intrinsic.max_content_only);
    }
    default:
        return 0;
    }
}
struct leaf_frame leaf_frame_clone(const struct leaf_frame *x) {
    return *x;
}
bool leaf_frame_equal(const struct leaf_frame *a, const struct leaf_frame *b) {
    return a->source == b->source && constraint_space_equal(&a->space, &b->space) && leaf_query_equal(a->query, b->query);
}
int leaf_frame_compare(const struct leaf_frame *a, const struct leaf_frame *b) {
    int order = 0;
    if (!order) order = constraint_space_compare(&a->space, &b->space);
    return order ? order : leaf_query_compare(a->query, b->query);
}
struct leaf_constraints leaf_constraints_clone(const struct leaf_constraints *x) {
    return *x;
}
bool leaf_constraints_equal(const struct leaf_constraints *a, const struct leaf_constraints *b) {
    return layout_unit_x2_equal(&a->min, &b->min) && layout_unit_x2_equal(&a->max, &b->max) && layout_unit_option_x2_equal(&a->known, &b->known);
}
int leaf_constraints_compare(const struct leaf_constraints *a, const struct leaf_constraints *b) {
    int order = layout_unit_x2_compare(&a->min, &b->min);
    if (!order) order = layout_unit_x2_compare(&a->max, &b->max);
    return order ? order : layout_unit_option_x2_compare(&a->known, &b->known);
}
struct leaf_sizing leaf_sizing_clone(struct leaf_sizing x) {
    return x;
}
bool leaf_sizing_equal(struct leaf_sizing a, struct leaf_sizing b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case LEAF_SIZING_BLOCK:
        return u8_x2_equal(&a.block.em, &b.block.em);
    case LEAF_SIZING_REPLACED:
        return a.replaced.ratio_from_host == b.replaced.ratio_from_host;
    default:
        return true;
    }
}
int leaf_sizing_compare(struct leaf_sizing a, struct leaf_sizing b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case LEAF_SIZING_BLOCK: {
        return u8_x2_compare(&a.block.em, &b.block.em);
    }
    case LEAF_SIZING_REPLACED: {
        return (a.replaced.ratio_from_host > b.replaced.ratio_from_host) - (a.replaced.ratio_from_host < b.replaced.ratio_from_host);
    }
    default:
        return 0;
    }
}
struct min_max_sizes_x2 min_max_sizes_x2_clone(const struct min_max_sizes_x2 *x) {
    return *x;
}
bool min_max_sizes_x2_equal(const struct min_max_sizes_x2 *a, const struct min_max_sizes_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(min_max_sizes_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int min_max_sizes_x2_compare(const struct min_max_sizes_x2 *a, const struct min_max_sizes_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = min_max_sizes_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct leaf_metrics leaf_metrics_clone(const struct leaf_metrics *x) {
    return *x;
}
bool leaf_metrics_equal(const struct leaf_metrics *a, const struct leaf_metrics *b) {
    return layout_unit_x2_equal(&a->size, &b->size) && a->has_natural_size == b->has_natural_size && a->compresses == b->compresses && min_max_sizes_x2_equal(&a->contributions, &b->contributions) && f64_option_equal(a->ratio, b->ratio) && layout_unit_option_equal(a->baseline, b->baseline) && layout_unit_equal(a->widest_line, b->widest_line);
}
int leaf_metrics_compare(const struct leaf_metrics *a, const struct leaf_metrics *b) {
    int order = layout_unit_x2_compare(&a->size, &b->size);
    if (!order) order = (a->has_natural_size > b->has_natural_size) - (a->has_natural_size < b->has_natural_size);
    if (!order) order = (a->compresses > b->compresses) - (a->compresses < b->compresses);
    if (!order) order = min_max_sizes_x2_compare(&a->contributions, &b->contributions);
    if (!order) order = f64_option_compare(a->ratio, b->ratio);
    if (!order) order = layout_unit_option_compare(a->baseline, b->baseline);
    return order ? order : layout_unit_compare(a->widest_line, b->widest_line);
}
struct default_hasher default_hasher_clone(const struct default_hasher *x) {
    return *x;
}
bool default_hasher_equal(const struct default_hasher *a, const struct default_hasher *b) {
    return a->value == b->value;
}
int default_hasher_compare(const struct default_hasher *a, const struct default_hasher *b) {
    return (a->value > b->value) - (a->value < b->value);
}
struct line_glyph_list line_glyph_list_clone(struct line_glyph_list x) {
    struct line_glyph_list copy = COPY(x);
    return copy;
}
bool line_glyph_list_equal(struct line_glyph_list a, struct line_glyph_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(line_glyph_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int line_glyph_list_compare(struct line_glyph_list a, struct line_glyph_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = line_glyph_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct line_text_range_list line_text_range_list_clone(struct line_text_range_list x) {
    struct line_text_range_list copy = COPY(x);
    return copy;
}
bool line_text_range_list_equal(struct line_text_range_list a, struct line_text_range_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(line_text_range_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int line_text_range_list_compare(struct line_text_range_list a, struct line_text_range_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = line_text_range_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct line_selection_extension line_selection_extension_clone(const struct line_selection_extension *x) {
    return *x;
}
bool line_selection_extension_equal(const struct line_selection_extension *a, const struct line_selection_extension *b) {
    return size_range_equal(a->source, b->source) && layout_unit_equal(a->advance, b->advance);
}
int line_selection_extension_compare(const struct line_selection_extension *a, const struct line_selection_extension *b) {
    int order = size_range_compare(a->source, b->source);
    return order ? order : layout_unit_compare(a->advance, b->advance);
}
struct line_selection_extension_option line_selection_extension_option_clone(struct line_selection_extension_option x) {
    return x;
}
bool line_selection_extension_option_equal(struct line_selection_extension_option a, struct line_selection_extension_option b) {
    return a.some == b.some && (!a.some || line_selection_extension_equal(&a.value, &b.value));
}
int line_selection_extension_option_compare(struct line_selection_extension_option a, struct line_selection_extension_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return line_selection_extension_compare(&a.value, &b.value);
}
struct line_atomic_list line_atomic_list_clone(struct line_atomic_list x) {
    struct line_atomic_list copy = COPY(x);
    return copy;
}
bool line_atomic_list_equal(struct line_atomic_list a, struct line_atomic_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(line_atomic_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int line_atomic_list_compare(struct line_atomic_list a, struct line_atomic_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = line_atomic_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct line_record line_record_clone(const struct line_record *x) {
    struct line_record copy = *x;
    copy.glyphs = line_glyph_list_clone(copy.glyphs);
    copy.text_ranges = line_text_range_list_clone(copy.text_ranges);
    copy.atomics = line_atomic_list_clone(copy.atomics);
    return copy;
}
bool line_record_equal(const struct line_record *a, const struct line_record *b) {
    return size_range_equal(a->bytes, b->bytes) && size_range_equal(a->source, b->source) && layout_point_equal(a->origin, b->origin) && layout_unit_equal(a->height, b->height) && layout_unit_equal(a->baseline, b->baseline) && layout_unit_equal(a->used, b->used) && a->forced == b->forced && line_glyph_list_equal(a->glyphs, b->glyphs) && line_text_range_list_equal(a->text_ranges, b->text_ranges) && line_selection_extension_option_equal(a->selection_extension, b->selection_extension) && layout_unit_x2_equal(&a->inline_extent, &b->inline_extent) && line_atomic_list_equal(a->atomics, b->atomics);
}
int line_record_compare(const struct line_record *a, const struct line_record *b) {
    int order = size_range_compare(a->bytes, b->bytes);
    if (!order) order = size_range_compare(a->source, b->source);
    if (!order) order = layout_point_compare(a->origin, b->origin);
    if (!order) order = layout_unit_compare(a->height, b->height);
    if (!order) order = layout_unit_compare(a->baseline, b->baseline);
    if (!order) order = layout_unit_compare(a->used, b->used);
    if (!order) order = (a->forced > b->forced) - (a->forced < b->forced);
    if (!order) order = line_glyph_list_compare(a->glyphs, b->glyphs);
    if (!order) order = line_text_range_list_compare(a->text_ranges, b->text_ranges);
    if (!order) order = line_selection_extension_option_compare(a->selection_extension, b->selection_extension);
    if (!order) order = layout_unit_x2_compare(&a->inline_extent, &b->inline_extent);
    return order ? order : line_atomic_list_compare(a->atomics, b->atomics);
}
struct line_text_range line_text_range_clone(const struct line_text_range *x) {
    return *x;
}
bool line_text_range_equal(const struct line_text_range *a, const struct line_text_range *b) {
    return a->character == b->character && size_range_equal(a->source, b->source) && layout_point_equal(a->position, b->position) && layout_unit_equal(a->width, b->width);
}
int line_text_range_compare(const struct line_text_range *a, const struct line_text_range *b) {
    int order = (a->character > b->character) - (a->character < b->character);
    if (!order) order = size_range_compare(a->source, b->source);
    if (!order) order = layout_point_compare(a->position, b->position);
    return order ? order : layout_unit_compare(a->width, b->width);
}
struct glyph glyph_clone(struct glyph x) {
    return x;
}
bool glyph_equal(struct glyph a, struct glyph b) {
    return a.id == b.id && a.advance == b.advance && a.x_offset == b.x_offset && a.y_offset == b.y_offset && a.cluster == b.cluster;
}
int glyph_compare(struct glyph a, struct glyph b) {
    int order = (a.id > b.id) - (a.id < b.id);
    if (!order) order = (a.advance > b.advance) - (a.advance < b.advance);
    if (!order) order = (a.x_offset > b.x_offset) - (a.x_offset < b.x_offset);
    if (!order) order = (a.y_offset > b.y_offset) - (a.y_offset < b.y_offset);
    return order ? order : (a.cluster > b.cluster) - (a.cluster < b.cluster);
}
struct line_glyph line_glyph_clone(const struct line_glyph *x) {
    return *x;
}
int line_glyph_compare(const struct line_glyph *a, const struct line_glyph *b) {
    int order = glyph_compare(a->glyph, b->glyph);
    if (!order) order = (a->face > b->face) - (a->face < b->face);
    if (!order) order = size_range_compare(a->source, b->source);
    return order ? order : layout_point_compare(a->position, b->position);
}
struct line_atomic line_atomic_clone(const struct line_atomic *x) {
    return *x;
}
bool line_atomic_equal(const struct line_atomic *a, const struct line_atomic *b) {
    return node_key_equal(a->node, b->node) && size_range_equal(a->source, b->source) && layout_rect_equal(a->bounds, b->bounds);
}
int line_atomic_compare(const struct line_atomic *a, const struct line_atomic *b) {
    int order = node_key_compare(a->node, b->node);
    if (!order) order = size_range_compare(a->source, b->source);
    return order ? order : layout_rect_compare(a->bounds, b->bounds);
}
struct lines_hash lines_hash_clone(const struct lines_hash *x) {
    return *x;
}
bool lines_hash_equal(const struct lines_hash *a, const struct lines_hash *b) {
    return default_hasher_equal(&a->hasher, &b->hasher) && a->lines == b->lines && a->glyphs == b->glyphs && a->rest == b->rest;
}
int lines_hash_compare(const struct lines_hash *a, const struct lines_hash *b) {
    int order = default_hasher_compare(&a->hasher, &b->hasher);
    if (!order) order = (a->lines > b->lines) - (a->lines < b->lines);
    if (!order) order = (a->glyphs > b->glyphs) - (a->glyphs < b->glyphs);
    return order ? order : (a->rest > b->rest) - (a->rest < b->rest);
}
struct lines_hash lines_hash_default(void) {
    return (struct lines_hash){.hasher = default_hasher_default()};
}
struct line_record_list line_record_list_clone(struct line_record_list x) {
    struct line_record_list copy = COPY(x);
    EACH (item, copy) *item = line_record_clone(item);
    return copy;
}
bool line_record_list_equal(struct line_record_list a, struct line_record_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(line_record_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int line_record_list_compare(struct line_record_list a, struct line_record_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = line_record_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct line_record_list_option line_record_list_option_clone(struct line_record_list_option x) {
    struct line_record_list_option copy = x;
    if (copy.some) copy.value = line_record_list_clone(copy.value);
    return copy;
}
bool line_record_list_option_equal(struct line_record_list_option a, struct line_record_list_option b) {
    return a.some == b.some && (!a.some || line_record_list_equal(a.value, b.value));
}
int line_record_list_option_compare(struct line_record_list_option a, struct line_record_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return line_record_list_compare(a.value, b.value);
}
struct line_intern line_intern_clone(const struct line_intern *x) {
    struct line_intern copy = *x;
    copy.records = line_record_list_option_clone(copy.records);
    copy.hashing = copy.hashing ? BOX(*copy.hashing) : nullptr;
    copy.within = SHARE(copy.within);
    return copy;
}
bool line_intern_equal(const struct line_intern *a, const struct line_intern *b) {
    return line_record_list_option_equal(a->records, b->records) && a->hash == b->hash && (a->hashing == b->hashing || (a->hashing && b->hashing && lines_hash_equal(a->hashing, b->hashing))) && (a->within == b->within || (a->within && b->within && fragment_storage_equal(a->within, b->within))) && lines_id_option_equal(a->after, b->after) && lines_id_option_equal(a->candidate, b->candidate) && a->line == b->line && a->field == b->field;
}
int line_intern_compare(const struct line_intern *a, const struct line_intern *b) {
    int order = line_record_list_option_compare(a->records, b->records);
    if (!order) order = (a->hash > b->hash) - (a->hash < b->hash);
    if (!order) order = (!a->hashing || !b->hashing ? !!a->hashing - !!b->hashing : lines_hash_compare(a->hashing, b->hashing));
    if (!order) order = (!a->within || !b->within ? !!a->within - !!b->within : fragment_storage_compare(a->within, b->within));
    if (!order) order = lines_id_option_compare(a->after, b->after);
    if (!order) order = lines_id_option_compare(a->candidate, b->candidate);
    if (!order) order = (a->line > b->line) - (a->line < b->line);
    return order ? order : (a->field > b->field) - (a->field < b->field);
}
struct lines_entry lines_entry_clone(const struct lines_entry *x) {
    struct lines_entry copy = *x;
    copy.records = SHARE(copy.records);
    return copy;
}
bool lines_entry_equal(const struct lines_entry *a, const struct lines_entry *b) {
    return (a->records == b->records || (a->records && b->records && line_record_list_equal((*a->records), (*b->records)))) && a->hash == b->hash && a->references == b->references;
}
int lines_entry_compare(const struct lines_entry *a, const struct lines_entry *b) {
    int order = (!a->records || !b->records ? !!a->records - !!b->records : line_record_list_compare((*a->records), (*b->records)));
    if (!order) order = (a->hash > b->hash) - (a->hash < b->hash);
    return order ? order : (a->references > b->references) - (a->references < b->references);
}
struct u64_lines_id_pair_set u64_lines_id_pair_set_clone(struct u64_lines_id_pair_set x) {
    struct u64_lines_id_pair_set copy = COPY(x);
    return copy;
}
bool u64_lines_id_pair_set_equal(struct u64_lines_id_pair_set a, struct u64_lines_id_pair_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_lines_id_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u64_lines_id_pair_set_compare(struct u64_lines_id_pair_set a, struct u64_lines_id_pair_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_lines_id_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pages_page_lines_entry_box_list pages_page_lines_entry_box_list_clone(struct pages_page_lines_entry_box_list x) {
    struct pages_page_lines_entry_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(pages_page_lines_entry_clone((*item))) : nullptr;
    return copy;
}
bool pages_page_lines_entry_box_list_equal(struct pages_page_lines_entry_box_list a, struct pages_page_lines_entry_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && pages_page_lines_entry_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int pages_page_lines_entry_box_list_compare(struct pages_page_lines_entry_box_list a, struct pages_page_lines_entry_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : pages_page_lines_entry_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_pages_pages_lines_entry layout_pages_pages_lines_entry_clone(const struct layout_pages_pages_lines_entry *x) {
    struct layout_pages_pages_lines_entry copy = *x;
    copy.index = page_index_clone(&copy.index);
    copy.pages = pages_page_lines_entry_box_list_clone(copy.pages);
    return copy;
}
bool layout_pages_pages_lines_entry_equal(const struct layout_pages_pages_lines_entry *a, const struct layout_pages_pages_lines_entry *b) {
    return page_index_equal(&a->index, &b->index) && pages_page_lines_entry_box_list_equal(a->pages, b->pages) && a->live == b->live && a->overflow == b->overflow && u32_u32_pair_equal(a->recent, b->recent) && a->dense == b->dense;
}
int layout_pages_pages_lines_entry_compare(const struct layout_pages_pages_lines_entry *a, const struct layout_pages_pages_lines_entry *b) {
    int order = page_index_compare(&a->index, &b->index);
    if (!order) order = pages_page_lines_entry_box_list_compare(a->pages, b->pages);
    if (!order) order = (a->live > b->live) - (a->live < b->live);
    if (!order) order = (a->overflow > b->overflow) - (a->overflow < b->overflow);
    if (!order) order = u32_u32_pair_compare(a->recent, b->recent);
    return order ? order : (a->dense > b->dense) - (a->dense < b->dense);
}
struct interned_lines interned_lines_clone(const struct interned_lines *x) {
    struct interned_lines copy = *x;
    copy.by_hash = u64_lines_id_pair_set_clone(copy.by_hash);
    copy.values = layout_pages_pages_lines_entry_clone(&copy.values);
    return copy;
}
bool interned_lines_equal(const struct interned_lines *a, const struct interned_lines *b) {
    return a->next == b->next && u64_lines_id_pair_set_equal(a->by_hash, b->by_hash) && layout_pages_pages_lines_entry_equal(&a->values, &b->values);
}
int interned_lines_compare(const struct interned_lines *a, const struct interned_lines *b) {
    int order = (a->next > b->next) - (a->next < b->next);
    if (!order) order = u64_lines_id_pair_set_compare(a->by_hash, b->by_hash);
    return order ? order : layout_pages_pages_lines_entry_compare(&a->values, &b->values);
}
struct interned_lines interned_lines_default(void) {
    return (struct interned_lines){.values = layout_pages_pages_lines_entry_default()};
}
struct parent parent_clone(struct parent x) {
    return x;
}
bool parent_equal(struct parent a, struct parent b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case PARENT_FLEX:
        return (a.flex.first == b.flex.first || (a.flex.first && b.flex.first && fragment_arena_equal(a.flex.first, b.flex.first))) && u64_option_equal(a.flex.second, b.flex.second);
    case PARENT_GRID:
        return (a.grid == b.grid || (a.grid && b.grid && fragment_arena_equal(a.grid, b.grid)));
    default:
        return true;
    }
}
int parent_compare(struct parent a, struct parent b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case PARENT_FLEX: {
        int order = (!a.flex.first || !b.flex.first ? !!a.flex.first - !!b.flex.first : fragment_arena_compare(a.flex.first, b.flex.first));
        return order ? order : u64_option_compare(a.flex.second, b.flex.second);
    }
    case PARENT_GRID: {
        return (!a.grid || !b.grid ? !!a.grid - !!b.grid : fragment_arena_compare(a.grid, b.grid));
    }
    default:
        return 0;
    }
}
struct fragment_u32_pair_option_list fragment_u32_pair_option_list_clone(struct fragment_u32_pair_option_list x) {
    struct fragment_u32_pair_option_list copy = COPY(x);
    EACH (item, copy) *item = fragment_u32_pair_option_clone((*item));
    return copy;
}
bool fragment_u32_pair_option_list_equal(struct fragment_u32_pair_option_list a, struct fragment_u32_pair_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(fragment_u32_pair_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int fragment_u32_pair_option_list_compare(struct fragment_u32_pair_option_list a, struct fragment_u32_pair_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = fragment_u32_pair_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pages_page_fragment_u32_pair pages_page_fragment_u32_pair_clone(const struct pages_page_fragment_u32_pair *x) {
    struct pages_page_fragment_u32_pair copy = *x;
    copy.slots = fragment_u32_pair_option_list_clone(copy.slots);
    copy.tags = u64_list_clone(copy.tags);
    return copy;
}
bool pages_page_fragment_u32_pair_equal(const struct pages_page_fragment_u32_pair *a, const struct pages_page_fragment_u32_pair *b) {
    return a->number == b->number && fragment_u32_pair_option_list_equal(a->slots, b->slots) && u64_list_equal(a->tags, b->tags) && a->live == b->live;
}
int pages_page_fragment_u32_pair_compare(const struct pages_page_fragment_u32_pair *a, const struct pages_page_fragment_u32_pair *b) {
    int order = (a->number > b->number) - (a->number < b->number);
    if (!order) order = fragment_u32_pair_option_list_compare(a->slots, b->slots);
    if (!order) order = u64_list_compare(a->tags, b->tags);
    return order ? order : (a->live > b->live) - (a->live < b->live);
}
struct u64_constraint_space_size_triple_option_list u64_constraint_space_size_triple_option_list_clone(struct u64_constraint_space_size_triple_option_list x) {
    struct u64_constraint_space_size_triple_option_list copy = COPY(x);
    return copy;
}
bool u64_constraint_space_size_triple_option_list_equal(struct u64_constraint_space_size_triple_option_list a, struct u64_constraint_space_size_triple_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_constraint_space_size_triple_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u64_constraint_space_size_triple_option_list_compare(struct u64_constraint_space_size_triple_option_list a, struct u64_constraint_space_size_triple_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_constraint_space_size_triple_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pages_page_u64_constraint_space_size_triple pages_page_u64_constraint_space_size_triple_clone(const struct pages_page_u64_constraint_space_size_triple *x) {
    struct pages_page_u64_constraint_space_size_triple copy = *x;
    copy.slots = u64_constraint_space_size_triple_option_list_clone(copy.slots);
    copy.tags = u64_list_clone(copy.tags);
    return copy;
}
bool pages_page_u64_constraint_space_size_triple_equal(const struct pages_page_u64_constraint_space_size_triple *a, const struct pages_page_u64_constraint_space_size_triple *b) {
    return a->number == b->number && u64_constraint_space_size_triple_option_list_equal(a->slots, b->slots) && u64_list_equal(a->tags, b->tags) && a->live == b->live;
}
int pages_page_u64_constraint_space_size_triple_compare(const struct pages_page_u64_constraint_space_size_triple *a, const struct pages_page_u64_constraint_space_size_triple *b) {
    int order = (a->number > b->number) - (a->number < b->number);
    if (!order) order = u64_constraint_space_size_triple_option_list_compare(a->slots, b->slots);
    if (!order) order = u64_list_compare(a->tags, b->tags);
    return order ? order : (a->live > b->live) - (a->live < b->live);
}
struct u64_exclusion_space_size_triple_option_list u64_exclusion_space_size_triple_option_list_clone(struct u64_exclusion_space_size_triple_option_list x) {
    struct u64_exclusion_space_size_triple_option_list copy = COPY(x);
    EACH (item, copy) *item = u64_exclusion_space_size_triple_option_clone((*item));
    return copy;
}
bool u64_exclusion_space_size_triple_option_list_equal(struct u64_exclusion_space_size_triple_option_list a, struct u64_exclusion_space_size_triple_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_exclusion_space_size_triple_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u64_exclusion_space_size_triple_option_list_compare(struct u64_exclusion_space_size_triple_option_list a, struct u64_exclusion_space_size_triple_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_exclusion_space_size_triple_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pages_page_u64_exclusion_space_size_triple pages_page_u64_exclusion_space_size_triple_clone(const struct pages_page_u64_exclusion_space_size_triple *x) {
    struct pages_page_u64_exclusion_space_size_triple copy = *x;
    copy.slots = u64_exclusion_space_size_triple_option_list_clone(copy.slots);
    copy.tags = u64_list_clone(copy.tags);
    return copy;
}
bool pages_page_u64_exclusion_space_size_triple_equal(const struct pages_page_u64_exclusion_space_size_triple *a, const struct pages_page_u64_exclusion_space_size_triple *b) {
    return a->number == b->number && u64_exclusion_space_size_triple_option_list_equal(a->slots, b->slots) && u64_list_equal(a->tags, b->tags) && a->live == b->live;
}
int pages_page_u64_exclusion_space_size_triple_compare(const struct pages_page_u64_exclusion_space_size_triple *a, const struct pages_page_u64_exclusion_space_size_triple *b) {
    int order = (a->number > b->number) - (a->number < b->number);
    if (!order) order = u64_exclusion_space_size_triple_option_list_compare(a->slots, b->slots);
    if (!order) order = u64_list_compare(a->tags, b->tags);
    return order ? order : (a->live > b->live) - (a->live < b->live);
}
struct pages_page_u64_u8_list_size_triple pages_page_u64_u8_list_size_triple_clone(const struct pages_page_u64_u8_list_size_triple *x) {
    struct pages_page_u64_u8_list_size_triple copy = *x;
    copy.slots = u64_u8_list_size_triple_option_list_clone(copy.slots);
    copy.tags = u64_list_clone(copy.tags);
    return copy;
}
bool pages_page_u64_u8_list_size_triple_equal(const struct pages_page_u64_u8_list_size_triple *a, const struct pages_page_u64_u8_list_size_triple *b) {
    return a->number == b->number && u64_u8_list_size_triple_option_list_equal(a->slots, b->slots) && u64_list_equal(a->tags, b->tags) && a->live == b->live;
}
int pages_page_u64_u8_list_size_triple_compare(const struct pages_page_u64_u8_list_size_triple *a, const struct pages_page_u64_u8_list_size_triple *b) {
    int order = (a->number > b->number) - (a->number < b->number);
    if (!order) order = u64_u8_list_size_triple_option_list_compare(a->slots, b->slots);
    if (!order) order = u64_list_compare(a->tags, b->tags);
    return order ? order : (a->live > b->live) - (a->live < b->live);
}
struct pages_page_u64_u32_pair pages_page_u64_u32_pair_clone(const struct pages_page_u64_u32_pair *x) {
    struct pages_page_u64_u32_pair copy = *x;
    copy.slots = u64_u32_pair_option_list_clone(copy.slots);
    copy.tags = u64_list_clone(copy.tags);
    return copy;
}
bool pages_page_u64_u32_pair_equal(const struct pages_page_u64_u32_pair *a, const struct pages_page_u64_u32_pair *b) {
    return a->number == b->number && u64_u32_pair_option_list_equal(a->slots, b->slots) && u64_list_equal(a->tags, b->tags) && a->live == b->live;
}
int pages_page_u64_u32_pair_compare(const struct pages_page_u64_u32_pair *a, const struct pages_page_u64_u32_pair *b) {
    int order = (a->number > b->number) - (a->number < b->number);
    if (!order) order = u64_u32_pair_option_list_compare(a->slots, b->slots);
    if (!order) order = u64_list_compare(a->tags, b->tags);
    return order ? order : (a->live > b->live) - (a->live < b->live);
}
struct pages_page_u64 pages_page_u64_clone(const struct pages_page_u64 *x) {
    struct pages_page_u64 copy = *x;
    copy.slots = u64_option_list_clone(copy.slots);
    copy.tags = u64_list_clone(copy.tags);
    return copy;
}
bool pages_page_u64_equal(const struct pages_page_u64 *a, const struct pages_page_u64 *b) {
    return a->number == b->number && u64_option_list_equal(a->slots, b->slots) && u64_list_equal(a->tags, b->tags) && a->live == b->live;
}
int pages_page_u64_compare(const struct pages_page_u64 *a, const struct pages_page_u64 *b) {
    int order = (a->number > b->number) - (a->number < b->number);
    if (!order) order = u64_option_list_compare(a->slots, b->slots);
    if (!order) order = u64_list_compare(a->tags, b->tags);
    return order ? order : (a->live > b->live) - (a->live < b->live);
}
struct epoch_u64_u8_triple_option_list epoch_u64_u8_triple_option_list_clone(struct epoch_u64_u8_triple_option_list x) {
    struct epoch_u64_u8_triple_option_list copy = COPY(x);
    return copy;
}
bool epoch_u64_u8_triple_option_list_equal(struct epoch_u64_u8_triple_option_list a, struct epoch_u64_u8_triple_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(epoch_u64_u8_triple_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int epoch_u64_u8_triple_option_list_compare(struct epoch_u64_u8_triple_option_list a, struct epoch_u64_u8_triple_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = epoch_u64_u8_triple_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pages_page_epoch_u64_u8_triple pages_page_epoch_u64_u8_triple_clone(const struct pages_page_epoch_u64_u8_triple *x) {
    struct pages_page_epoch_u64_u8_triple copy = *x;
    copy.slots = epoch_u64_u8_triple_option_list_clone(copy.slots);
    copy.tags = u64_list_clone(copy.tags);
    return copy;
}
bool pages_page_epoch_u64_u8_triple_equal(const struct pages_page_epoch_u64_u8_triple *a, const struct pages_page_epoch_u64_u8_triple *b) {
    return a->number == b->number && epoch_u64_u8_triple_option_list_equal(a->slots, b->slots) && u64_list_equal(a->tags, b->tags) && a->live == b->live;
}
int pages_page_epoch_u64_u8_triple_compare(const struct pages_page_epoch_u64_u8_triple *a, const struct pages_page_epoch_u64_u8_triple *b) {
    int order = (a->number > b->number) - (a->number < b->number);
    if (!order) order = epoch_u64_u8_triple_option_list_compare(a->slots, b->slots);
    if (!order) order = u64_list_compare(a->tags, b->tags);
    return order ? order : (a->live > b->live) - (a->live < b->live);
}
struct node_cache_option_list node_cache_option_list_clone(struct node_cache_option_list x) {
    struct node_cache_option_list copy = COPY(x);
    EACH (item, copy) *item = node_cache_option_clone((*item));
    return copy;
}
bool node_cache_option_list_equal(struct node_cache_option_list a, struct node_cache_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_cache_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int node_cache_option_list_compare(struct node_cache_option_list a, struct node_cache_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_cache_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pages_page_node_cache pages_page_node_cache_clone(const struct pages_page_node_cache *x) {
    struct pages_page_node_cache copy = *x;
    copy.slots = node_cache_option_list_clone(copy.slots);
    copy.tags = u64_list_clone(copy.tags);
    return copy;
}
bool pages_page_node_cache_equal(const struct pages_page_node_cache *a, const struct pages_page_node_cache *b) {
    return a->number == b->number && node_cache_option_list_equal(a->slots, b->slots) && u64_list_equal(a->tags, b->tags) && a->live == b->live;
}
int pages_page_node_cache_compare(const struct pages_page_node_cache *a, const struct pages_page_node_cache *b) {
    int order = (a->number > b->number) - (a->number < b->number);
    if (!order) order = node_cache_option_list_compare(a->slots, b->slots);
    if (!order) order = u64_list_compare(a->tags, b->tags);
    return order ? order : (a->live > b->live) - (a->live < b->live);
}
struct leaf_memo_option_list leaf_memo_option_list_clone(struct leaf_memo_option_list x) {
    struct leaf_memo_option_list copy = COPY(x);
    return copy;
}
bool leaf_memo_option_list_equal(struct leaf_memo_option_list a, struct leaf_memo_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(leaf_memo_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int leaf_memo_option_list_compare(struct leaf_memo_option_list a, struct leaf_memo_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = leaf_memo_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pages_page_leaf_memo pages_page_leaf_memo_clone(const struct pages_page_leaf_memo *x) {
    struct pages_page_leaf_memo copy = *x;
    copy.slots = leaf_memo_option_list_clone(copy.slots);
    copy.tags = u64_list_clone(copy.tags);
    return copy;
}
bool pages_page_leaf_memo_equal(const struct pages_page_leaf_memo *a, const struct pages_page_leaf_memo *b) {
    return a->number == b->number && leaf_memo_option_list_equal(a->slots, b->slots) && u64_list_equal(a->tags, b->tags) && a->live == b->live;
}
int pages_page_leaf_memo_compare(const struct pages_page_leaf_memo *a, const struct pages_page_leaf_memo *b) {
    int order = (a->number > b->number) - (a->number < b->number);
    if (!order) order = leaf_memo_option_list_compare(a->slots, b->slots);
    if (!order) order = u64_list_compare(a->tags, b->tags);
    return order ? order : (a->live > b->live) - (a->live < b->live);
}
struct space_id_solver_fragment_id_triple_option_list space_id_solver_fragment_id_triple_option_list_clone(struct space_id_solver_fragment_id_triple_option_list x) {
    struct space_id_solver_fragment_id_triple_option_list copy = COPY(x);
    return copy;
}
bool space_id_solver_fragment_id_triple_option_list_equal(struct space_id_solver_fragment_id_triple_option_list a, struct space_id_solver_fragment_id_triple_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(space_id_solver_fragment_id_triple_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int space_id_solver_fragment_id_triple_option_list_compare(struct space_id_solver_fragment_id_triple_option_list a, struct space_id_solver_fragment_id_triple_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = space_id_solver_fragment_id_triple_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pages_page_space_id_solver_fragment_id_triple pages_page_space_id_solver_fragment_id_triple_clone(const struct pages_page_space_id_solver_fragment_id_triple *x) {
    struct pages_page_space_id_solver_fragment_id_triple copy = *x;
    copy.slots = space_id_solver_fragment_id_triple_option_list_clone(copy.slots);
    copy.tags = u64_list_clone(copy.tags);
    return copy;
}
bool pages_page_space_id_solver_fragment_id_triple_equal(const struct pages_page_space_id_solver_fragment_id_triple *a, const struct pages_page_space_id_solver_fragment_id_triple *b) {
    return a->number == b->number && space_id_solver_fragment_id_triple_option_list_equal(a->slots, b->slots) && u64_list_equal(a->tags, b->tags) && a->live == b->live;
}
int pages_page_space_id_solver_fragment_id_triple_compare(const struct pages_page_space_id_solver_fragment_id_triple *a, const struct pages_page_space_id_solver_fragment_id_triple *b) {
    int order = (a->number > b->number) - (a->number < b->number);
    if (!order) order = space_id_solver_fragment_id_triple_option_list_compare(a->slots, b->slots);
    if (!order) order = u64_list_compare(a->tags, b->tags);
    return order ? order : (a->live > b->live) - (a->live < b->live);
}
struct fragment_id_node_key_list_pair_option_list fragment_id_node_key_list_pair_option_list_clone(struct fragment_id_node_key_list_pair_option_list x) {
    struct fragment_id_node_key_list_pair_option_list copy = COPY(x);
    EACH (item, copy) *item = fragment_id_node_key_list_pair_option_clone((*item));
    return copy;
}
bool fragment_id_node_key_list_pair_option_list_equal(struct fragment_id_node_key_list_pair_option_list a, struct fragment_id_node_key_list_pair_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(fragment_id_node_key_list_pair_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int fragment_id_node_key_list_pair_option_list_compare(struct fragment_id_node_key_list_pair_option_list a, struct fragment_id_node_key_list_pair_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = fragment_id_node_key_list_pair_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pages_page_fragment_id_node_key_list_pair pages_page_fragment_id_node_key_list_pair_clone(const struct pages_page_fragment_id_node_key_list_pair *x) {
    struct pages_page_fragment_id_node_key_list_pair copy = *x;
    copy.slots = fragment_id_node_key_list_pair_option_list_clone(copy.slots);
    copy.tags = u64_list_clone(copy.tags);
    return copy;
}
bool pages_page_fragment_id_node_key_list_pair_equal(const struct pages_page_fragment_id_node_key_list_pair *a, const struct pages_page_fragment_id_node_key_list_pair *b) {
    return a->number == b->number && fragment_id_node_key_list_pair_option_list_equal(a->slots, b->slots) && u64_list_equal(a->tags, b->tags) && a->live == b->live;
}
int pages_page_fragment_id_node_key_list_pair_compare(const struct pages_page_fragment_id_node_key_list_pair *a, const struct pages_page_fragment_id_node_key_list_pair *b) {
    int order = (a->number > b->number) - (a->number < b->number);
    if (!order) order = fragment_id_node_key_list_pair_option_list_compare(a->slots, b->slots);
    if (!order) order = u64_list_compare(a->tags, b->tags);
    return order ? order : (a->live > b->live) - (a->live < b->live);
}
struct pages_page_u32 pages_page_u32_clone(const struct pages_page_u32 *x) {
    struct pages_page_u32 copy = *x;
    copy.slots = u32_option_list_clone(copy.slots);
    copy.tags = u64_list_clone(copy.tags);
    return copy;
}
bool pages_page_u32_equal(const struct pages_page_u32 *a, const struct pages_page_u32 *b) {
    return a->number == b->number && u32_option_list_equal(a->slots, b->slots) && u64_list_equal(a->tags, b->tags) && a->live == b->live;
}
int pages_page_u32_compare(const struct pages_page_u32 *a, const struct pages_page_u32 *b) {
    int order = (a->number > b->number) - (a->number < b->number);
    if (!order) order = u32_option_list_compare(a->slots, b->slots);
    if (!order) order = u64_list_compare(a->tags, b->tags);
    return order ? order : (a->live > b->live) - (a->live < b->live);
}
struct declined_option_list declined_option_list_clone(struct declined_option_list x) {
    struct declined_option_list copy = COPY(x);
    return copy;
}
bool declined_option_list_equal(struct declined_option_list a, struct declined_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(declined_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int declined_option_list_compare(struct declined_option_list a, struct declined_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = declined_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pages_page_declined pages_page_declined_clone(const struct pages_page_declined *x) {
    struct pages_page_declined copy = *x;
    copy.slots = declined_option_list_clone(copy.slots);
    copy.tags = u64_list_clone(copy.tags);
    return copy;
}
bool pages_page_declined_equal(const struct pages_page_declined *a, const struct pages_page_declined *b) {
    return a->number == b->number && declined_option_list_equal(a->slots, b->slots) && u64_list_equal(a->tags, b->tags) && a->live == b->live;
}
int pages_page_declined_compare(const struct pages_page_declined *a, const struct pages_page_declined *b) {
    int order = (a->number > b->number) - (a->number < b->number);
    if (!order) order = declined_option_list_compare(a->slots, b->slots);
    if (!order) order = u64_list_compare(a->tags, b->tags);
    return order ? order : (a->live > b->live) - (a->live < b->live);
}
struct receipt_edge_option_list receipt_edge_option_list_clone(struct receipt_edge_option_list x) {
    struct receipt_edge_option_list copy = COPY(x);
    return copy;
}
bool receipt_edge_option_list_equal(struct receipt_edge_option_list a, struct receipt_edge_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(receipt_edge_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int receipt_edge_option_list_compare(struct receipt_edge_option_list a, struct receipt_edge_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = receipt_edge_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pages_page_receipt_edge pages_page_receipt_edge_clone(const struct pages_page_receipt_edge *x) {
    struct pages_page_receipt_edge copy = *x;
    copy.slots = receipt_edge_option_list_clone(copy.slots);
    copy.tags = u64_list_clone(copy.tags);
    return copy;
}
bool pages_page_receipt_edge_equal(const struct pages_page_receipt_edge *a, const struct pages_page_receipt_edge *b) {
    return a->number == b->number && receipt_edge_option_list_equal(a->slots, b->slots) && u64_list_equal(a->tags, b->tags) && a->live == b->live;
}
int pages_page_receipt_edge_compare(const struct pages_page_receipt_edge *a, const struct pages_page_receipt_edge *b) {
    int order = (a->number > b->number) - (a->number < b->number);
    if (!order) order = receipt_edge_option_list_compare(a->slots, b->slots);
    if (!order) order = u64_list_compare(a->tags, b->tags);
    return order ? order : (a->live > b->live) - (a->live < b->live);
}
struct u32_bool_min_max_sizes_pair_option_pair_option_list u32_bool_min_max_sizes_pair_option_pair_option_list_clone(struct u32_bool_min_max_sizes_pair_option_pair_option_list x) {
    struct u32_bool_min_max_sizes_pair_option_pair_option_list copy = COPY(x);
    return copy;
}
bool u32_bool_min_max_sizes_pair_option_pair_option_list_equal(struct u32_bool_min_max_sizes_pair_option_pair_option_list a, struct u32_bool_min_max_sizes_pair_option_pair_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_bool_min_max_sizes_pair_option_pair_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_bool_min_max_sizes_pair_option_pair_option_list_compare(struct u32_bool_min_max_sizes_pair_option_pair_option_list a, struct u32_bool_min_max_sizes_pair_option_pair_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_bool_min_max_sizes_pair_option_pair_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pages_page_u32_bool_min_max_sizes_pair_option_pair pages_page_u32_bool_min_max_sizes_pair_option_pair_clone(const struct pages_page_u32_bool_min_max_sizes_pair_option_pair *x) {
    struct pages_page_u32_bool_min_max_sizes_pair_option_pair copy = *x;
    copy.slots = u32_bool_min_max_sizes_pair_option_pair_option_list_clone(copy.slots);
    copy.tags = u64_list_clone(copy.tags);
    return copy;
}
bool pages_page_u32_bool_min_max_sizes_pair_option_pair_equal(const struct pages_page_u32_bool_min_max_sizes_pair_option_pair *a, const struct pages_page_u32_bool_min_max_sizes_pair_option_pair *b) {
    return a->number == b->number && u32_bool_min_max_sizes_pair_option_pair_option_list_equal(a->slots, b->slots) && u64_list_equal(a->tags, b->tags) && a->live == b->live;
}
int pages_page_u32_bool_min_max_sizes_pair_option_pair_compare(const struct pages_page_u32_bool_min_max_sizes_pair_option_pair *a, const struct pages_page_u32_bool_min_max_sizes_pair_option_pair *b) {
    int order = (a->number > b->number) - (a->number < b->number);
    if (!order) order = u32_bool_min_max_sizes_pair_option_pair_option_list_compare(a->slots, b->slots);
    if (!order) order = u64_list_compare(a->tags, b->tags);
    return order ? order : (a->live > b->live) - (a->live < b->live);
}
struct bookmark_box_list bookmark_box_list_clone(struct bookmark_box_list x) {
    struct bookmark_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(bookmark_clone((*item))) : nullptr;
    return copy;
}
bool bookmark_box_list_equal(struct bookmark_box_list a, struct bookmark_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && bookmark_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int bookmark_box_list_compare(struct bookmark_box_list a, struct bookmark_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : bookmark_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pages_page_bookmark_box pages_page_bookmark_box_clone(const struct pages_page_bookmark_box *x) {
    struct pages_page_bookmark_box copy = *x;
    copy.slots = bookmark_box_list_clone(copy.slots);
    copy.tags = u64_list_clone(copy.tags);
    return copy;
}
bool pages_page_bookmark_box_equal(const struct pages_page_bookmark_box *a, const struct pages_page_bookmark_box *b) {
    return a->number == b->number && bookmark_box_list_equal(a->slots, b->slots) && u64_list_equal(a->tags, b->tags) && a->live == b->live;
}
int pages_page_bookmark_box_compare(const struct pages_page_bookmark_box *a, const struct pages_page_bookmark_box *b) {
    int order = (a->number > b->number) - (a->number < b->number);
    if (!order) order = bookmark_box_list_compare(a->slots, b->slots);
    if (!order) order = u64_list_compare(a->tags, b->tags);
    return order ? order : (a->live > b->live) - (a->live < b->live);
}
struct lines_entry_option_list lines_entry_option_list_clone(struct lines_entry_option_list x) {
    struct lines_entry_option_list copy = COPY(x);
    EACH (item, copy) *item = lines_entry_option_clone((*item));
    return copy;
}
bool lines_entry_option_list_equal(struct lines_entry_option_list a, struct lines_entry_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(lines_entry_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int lines_entry_option_list_compare(struct lines_entry_option_list a, struct lines_entry_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = lines_entry_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pages_page_lines_entry pages_page_lines_entry_clone(const struct pages_page_lines_entry *x) {
    struct pages_page_lines_entry copy = *x;
    copy.slots = lines_entry_option_list_clone(copy.slots);
    copy.tags = u64_list_clone(copy.tags);
    return copy;
}
bool pages_page_lines_entry_equal(const struct pages_page_lines_entry *a, const struct pages_page_lines_entry *b) {
    return a->number == b->number && lines_entry_option_list_equal(a->slots, b->slots) && u64_list_equal(a->tags, b->tags) && a->live == b->live;
}
int pages_page_lines_entry_compare(const struct pages_page_lines_entry *a, const struct pages_page_lines_entry *b) {
    int order = (a->number > b->number) - (a->number < b->number);
    if (!order) order = lines_entry_option_list_compare(a->slots, b->slots);
    if (!order) order = u64_list_compare(a->tags, b->tags);
    return order ? order : (a->live > b->live) - (a->live < b->live);
}
struct measure_leaf_mut_option_list measure_leaf_mut_option_list_clone(struct measure_leaf_mut_option_list x) {
    struct measure_leaf_mut_option_list copy = COPY(x);
    return copy;
}
bool measure_leaf_mut_option_list_equal(struct measure_leaf_mut_option_list a, struct measure_leaf_mut_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(measure_leaf_mut_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int measure_leaf_mut_option_list_compare(struct measure_leaf_mut_option_list a, struct measure_leaf_mut_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = measure_leaf_mut_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pages_page_measure_leaf_mut pages_page_measure_leaf_mut_clone(const struct pages_page_measure_leaf_mut *x) {
    struct pages_page_measure_leaf_mut copy = *x;
    copy.slots = measure_leaf_mut_option_list_clone(copy.slots);
    copy.tags = u64_list_clone(copy.tags);
    return copy;
}
bool pages_page_measure_leaf_mut_equal(const struct pages_page_measure_leaf_mut *a, const struct pages_page_measure_leaf_mut *b) {
    return a->number == b->number && measure_leaf_mut_option_list_equal(a->slots, b->slots) && u64_list_equal(a->tags, b->tags) && a->live == b->live;
}
int pages_page_measure_leaf_mut_compare(const struct pages_page_measure_leaf_mut *a, const struct pages_page_measure_leaf_mut *b) {
    int order = (a->number > b->number) - (a->number < b->number);
    if (!order) order = measure_leaf_mut_option_list_compare(a->slots, b->slots);
    if (!order) order = u64_list_compare(a->tags, b->tags);
    return order ? order : (a->live > b->live) - (a->live < b->live);
}
struct pages_page_epoch_u64_u8_triple_box_list pages_page_epoch_u64_u8_triple_box_list_clone(struct pages_page_epoch_u64_u8_triple_box_list x) {
    struct pages_page_epoch_u64_u8_triple_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(pages_page_epoch_u64_u8_triple_clone((*item))) : nullptr;
    return copy;
}
bool pages_page_epoch_u64_u8_triple_box_list_equal(struct pages_page_epoch_u64_u8_triple_box_list a, struct pages_page_epoch_u64_u8_triple_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && pages_page_epoch_u64_u8_triple_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int pages_page_epoch_u64_u8_triple_box_list_compare(struct pages_page_epoch_u64_u8_triple_box_list a, struct pages_page_epoch_u64_u8_triple_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : pages_page_epoch_u64_u8_triple_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_pages_pages_epoch_u64_u8_triple layout_pages_pages_epoch_u64_u8_triple_clone(const struct layout_pages_pages_epoch_u64_u8_triple *x) {
    struct layout_pages_pages_epoch_u64_u8_triple copy = *x;
    copy.index = page_index_clone(&copy.index);
    copy.pages = pages_page_epoch_u64_u8_triple_box_list_clone(copy.pages);
    return copy;
}
bool layout_pages_pages_epoch_u64_u8_triple_equal(const struct layout_pages_pages_epoch_u64_u8_triple *a, const struct layout_pages_pages_epoch_u64_u8_triple *b) {
    return page_index_equal(&a->index, &b->index) && pages_page_epoch_u64_u8_triple_box_list_equal(a->pages, b->pages) && a->live == b->live && a->overflow == b->overflow && u32_u32_pair_equal(a->recent, b->recent) && a->dense == b->dense;
}
int layout_pages_pages_epoch_u64_u8_triple_compare(const struct layout_pages_pages_epoch_u64_u8_triple *a, const struct layout_pages_pages_epoch_u64_u8_triple *b) {
    int order = page_index_compare(&a->index, &b->index);
    if (!order) order = pages_page_epoch_u64_u8_triple_box_list_compare(a->pages, b->pages);
    if (!order) order = (a->live > b->live) - (a->live < b->live);
    if (!order) order = (a->overflow > b->overflow) - (a->overflow < b->overflow);
    if (!order) order = u32_u32_pair_compare(a->recent, b->recent);
    return order ? order : (a->dense > b->dense) - (a->dense < b->dense);
}
struct pages_page_receipt_edge_box_list pages_page_receipt_edge_box_list_clone(struct pages_page_receipt_edge_box_list x) {
    struct pages_page_receipt_edge_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(pages_page_receipt_edge_clone((*item))) : nullptr;
    return copy;
}
bool pages_page_receipt_edge_box_list_equal(struct pages_page_receipt_edge_box_list a, struct pages_page_receipt_edge_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && pages_page_receipt_edge_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int pages_page_receipt_edge_box_list_compare(struct pages_page_receipt_edge_box_list a, struct pages_page_receipt_edge_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : pages_page_receipt_edge_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_pages_pages_receipt_edge layout_pages_pages_receipt_edge_clone(const struct layout_pages_pages_receipt_edge *x) {
    struct layout_pages_pages_receipt_edge copy = *x;
    copy.index = page_index_clone(&copy.index);
    copy.pages = pages_page_receipt_edge_box_list_clone(copy.pages);
    return copy;
}
bool layout_pages_pages_receipt_edge_equal(const struct layout_pages_pages_receipt_edge *a, const struct layout_pages_pages_receipt_edge *b) {
    return page_index_equal(&a->index, &b->index) && pages_page_receipt_edge_box_list_equal(a->pages, b->pages) && a->live == b->live && a->overflow == b->overflow && u32_u32_pair_equal(a->recent, b->recent) && a->dense == b->dense;
}
int layout_pages_pages_receipt_edge_compare(const struct layout_pages_pages_receipt_edge *a, const struct layout_pages_pages_receipt_edge *b) {
    int order = page_index_compare(&a->index, &b->index);
    if (!order) order = pages_page_receipt_edge_box_list_compare(a->pages, b->pages);
    if (!order) order = (a->live > b->live) - (a->live < b->live);
    if (!order) order = (a->overflow > b->overflow) - (a->overflow < b->overflow);
    if (!order) order = u32_u32_pair_compare(a->recent, b->recent);
    return order ? order : (a->dense > b->dense) - (a->dense < b->dense);
}
struct pages_page_bookmark_box_box_list pages_page_bookmark_box_box_list_clone(struct pages_page_bookmark_box_box_list x) {
    struct pages_page_bookmark_box_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(pages_page_bookmark_box_clone((*item))) : nullptr;
    return copy;
}
bool pages_page_bookmark_box_box_list_equal(struct pages_page_bookmark_box_box_list a, struct pages_page_bookmark_box_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && pages_page_bookmark_box_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int pages_page_bookmark_box_box_list_compare(struct pages_page_bookmark_box_box_list a, struct pages_page_bookmark_box_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : pages_page_bookmark_box_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_pages_pages_bookmark_box layout_pages_pages_bookmark_box_clone(const struct layout_pages_pages_bookmark_box *x) {
    struct layout_pages_pages_bookmark_box copy = *x;
    copy.index = page_index_clone(&copy.index);
    copy.pages = pages_page_bookmark_box_box_list_clone(copy.pages);
    return copy;
}
bool layout_pages_pages_bookmark_box_equal(const struct layout_pages_pages_bookmark_box *a, const struct layout_pages_pages_bookmark_box *b) {
    return page_index_equal(&a->index, &b->index) && pages_page_bookmark_box_box_list_equal(a->pages, b->pages) && a->live == b->live && a->overflow == b->overflow && u32_u32_pair_equal(a->recent, b->recent) && a->dense == b->dense;
}
int layout_pages_pages_bookmark_box_compare(const struct layout_pages_pages_bookmark_box *a, const struct layout_pages_pages_bookmark_box *b) {
    int order = page_index_compare(&a->index, &b->index);
    if (!order) order = pages_page_bookmark_box_box_list_compare(a->pages, b->pages);
    if (!order) order = (a->live > b->live) - (a->live < b->live);
    if (!order) order = (a->overflow > b->overflow) - (a->overflow < b->overflow);
    if (!order) order = u32_u32_pair_compare(a->recent, b->recent);
    return order ? order : (a->dense > b->dense) - (a->dense < b->dense);
}
struct dense_chunk dense_chunk_clone(const struct dense_chunk *x) {
    struct dense_chunk copy = *x;
    copy.slots = u32_list_clone(copy.slots);
    return copy;
}
bool dense_chunk_equal(const struct dense_chunk *a, const struct dense_chunk *b) {
    return u32_list_equal(a->slots, b->slots) && a->live == b->live;
}
int dense_chunk_compare(const struct dense_chunk *a, const struct dense_chunk *b) {
    int order = u32_list_compare(a->slots, b->slots);
    return order ? order : (a->live > b->live) - (a->live < b->live);
}
struct mark_page mark_page_clone(const struct mark_page *x) {
    return *x;
}
bool mark_page_equal(const struct mark_page *a, const struct mark_page *b) {
    return u64_x4_equal(&a->bits, &b->bits) && u32_x256_equal(&a->gens, &b->gens);
}
int mark_page_compare(const struct mark_page *a, const struct mark_page *b) {
    int order = u64_x4_compare(&a->bits, &b->bits);
    return order ? order : u32_x256_compare(&a->gens, &b->gens);
}
struct pages_mark pages_mark_clone(struct pages_mark x) {
    return x;
}
bool pages_mark_equal(struct pages_mark a, struct pages_mark b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case PAGES_MARK_LEAF:
        return a.leaf.word == b.leaf.word && a.leaf.bits == b.leaf.bits;
    case PAGES_MARK_BRANCH:
        return a.branch.bit == b.branch.bit && size_x2_equal(&a.branch.children, &b.branch.children);
    default:
        return true;
    }
}
int pages_mark_compare(struct pages_mark a, struct pages_mark b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case PAGES_MARK_LEAF: {
        int order = (a.leaf.word > b.leaf.word) - (a.leaf.word < b.leaf.word);
        return order ? order : (a.leaf.bits > b.leaf.bits) - (a.leaf.bits < b.leaf.bits);
    }
    case PAGES_MARK_BRANCH: {
        int order = (a.branch.bit > b.branch.bit) - (a.branch.bit < b.branch.bit);
        return order ? order : size_x2_compare(&a.branch.children, &b.branch.children);
    }
    default:
        return 0;
    }
}
struct dir_node dir_node_clone(const struct dir_node *x) {
    return *x;
}
bool dir_node_equal(const struct dir_node *a, const struct dir_node *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case DIR_NODE_LEAF:
        return a->leaf.number == b->leaf.number && a->leaf.slot == b->leaf.slot && a->leaf.parent == b->leaf.parent;
    case DIR_NODE_BRANCH:
        return a->branch.mask == b->branch.mask && a->branch.parent == b->branch.parent && u32_x2_equal(&a->branch.children, &b->branch.children);
    default:
        return true;
    }
}
int dir_node_compare(const struct dir_node *a, const struct dir_node *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case DIR_NODE_LEAF: {
        int order = (a->leaf.number > b->leaf.number) - (a->leaf.number < b->leaf.number);
        if (!order) order = (a->leaf.slot > b->leaf.slot) - (a->leaf.slot < b->leaf.slot);
        return order ? order : (a->leaf.parent > b->leaf.parent) - (a->leaf.parent < b->leaf.parent);
    }
    case DIR_NODE_BRANCH: {
        int order = (a->branch.mask > b->branch.mask) - (a->branch.mask < b->branch.mask);
        if (!order) order = (a->branch.parent > b->branch.parent) - (a->branch.parent < b->branch.parent);
        return order ? order : u32_x2_compare(&a->branch.children, &b->branch.children);
    }
    default:
        return 0;
    }
}
struct dir_node_list_list dir_node_list_list_clone(struct dir_node_list_list x) {
    struct dir_node_list_list copy = COPY(x);
    EACH (item, copy) *item = dir_node_list_clone((*item));
    return copy;
}
bool dir_node_list_list_equal(struct dir_node_list_list a, struct dir_node_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(dir_node_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int dir_node_list_list_compare(struct dir_node_list_list a, struct dir_node_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = dir_node_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct sparse_index sparse_index_clone(const struct sparse_index *x) {
    struct sparse_index copy = *x;
    copy.chunks = dir_node_list_list_clone(copy.chunks);
    return copy;
}
bool sparse_index_equal(const struct sparse_index *a, const struct sparse_index *b) {
    return dir_node_list_list_equal(a->chunks, b->chunks) && a->entries == b->entries && a->root == b->root;
}
int sparse_index_compare(const struct sparse_index *a, const struct sparse_index *b) {
    int order = dir_node_list_list_compare(a->chunks, b->chunks);
    if (!order) order = (a->entries > b->entries) - (a->entries < b->entries);
    return order ? order : (a->root > b->root) - (a->root < b->root);
}
struct paint_entry paint_entry_clone(struct paint_entry x) {
    return x;
}
bool paint_entry_equal(struct paint_entry a, struct paint_entry b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case PAINT_ENTRY_BOX:
        return a.box == b.box;
    case PAINT_ENTRY_GROUP:
        return a.group == b.group;
    default:
        return true;
    }
}
int paint_entry_compare(struct paint_entry a, struct paint_entry b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case PAINT_ENTRY_BOX: {
        return (a.box > b.box) - (a.box < b.box);
    }
    case PAINT_ENTRY_GROUP: {
        return (a.group > b.group) - (a.group < b.group);
    }
    default:
        return 0;
    }
}
struct positioned_margins positioned_margins_clone(const struct positioned_margins *x) {
    return *x;
}
bool positioned_margins_equal(const struct positioned_margins *a, const struct positioned_margins *b) {
    return layout_unit_option_x4_equal(&a->placement, &b->placement) && layout_unit_x4_equal(&a->sizing, &b->sizing);
}
int positioned_margins_compare(const struct positioned_margins *a, const struct positioned_margins *b) {
    int order = layout_unit_option_x4_compare(&a->placement, &b->placement);
    return order ? order : layout_unit_x4_compare(&a->sizing, &b->sizing);
}
struct positioned_axis positioned_axis_clone(struct positioned_axis x) {
    return x;
}
bool positioned_axis_equal(struct positioned_axis a, struct positioned_axis b) {
    return layout_unit_equal(a.available, b.available) && layout_unit_equal(a.room, b.room) && a.auto_ == b.auto_;
}
int positioned_axis_compare(struct positioned_axis a, struct positioned_axis b) {
    int order = layout_unit_compare(a.available, b.available);
    if (!order) order = layout_unit_compare(a.room, b.room);
    return order ? order : (a.auto_ > b.auto_) - (a.auto_ < b.auto_);
}
struct ratio_aspect_ratio ratio_aspect_ratio_clone(struct ratio_aspect_ratio x) {
    return x;
}
bool ratio_aspect_ratio_equal(struct ratio_aspect_ratio a, struct ratio_aspect_ratio b) {
    return a.width == b.width && a.height == b.height && a.content_box == b.content_box;
}
int ratio_aspect_ratio_compare(struct ratio_aspect_ratio a, struct ratio_aspect_ratio b) {
    int order = (a.width > b.width) - (a.width < b.width);
    if (!order) order = (a.height > b.height) - (a.height < b.height);
    return order ? order : (a.content_box > b.content_box) - (a.content_box < b.content_box);
}
struct block_fit block_fit_clone(const struct block_fit *x) {
    return *x;
}
bool block_fit_equal(const struct block_fit *a, const struct block_fit *b) {
    return layout_unit_option_equal(a->target, b->target) && layout_unit_x2_equal(&a->limits, &b->limits);
}
int block_fit_compare(const struct block_fit *a, const struct block_fit *b) {
    int order = layout_unit_option_compare(a->target, b->target);
    return order ? order : layout_unit_x2_compare(&a->limits, &b->limits);
}
struct ratio_block ratio_block_clone(const struct ratio_block *x) {
    return *x;
}
bool ratio_block_equal(const struct ratio_block *a, const struct ratio_block *b) {
    return ratio_aspect_ratio_equal(a->ratio, b->ratio) && layout_unit_x2_equal(&a->edges, &b->edges) && block_fit_equal(&a->fit, &b->fit);
}
int ratio_block_compare(const struct ratio_block *a, const struct ratio_block *b) {
    int order = ratio_aspect_ratio_compare(a->ratio, b->ratio);
    if (!order) order = layout_unit_x2_compare(&a->edges, &b->edges);
    return order ? order : block_fit_compare(&a->fit, &b->fit);
}
struct ratio_block_option ratio_block_option_clone(struct ratio_block_option x) {
    return x;
}
bool ratio_block_option_equal(struct ratio_block_option a, struct ratio_block_option b) {
    return a.some == b.some && (!a.some || ratio_block_equal(&a.value, &b.value));
}
int ratio_block_option_compare(struct ratio_block_option a, struct ratio_block_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ratio_block_compare(&a.value, &b.value);
}
struct inline_bounds inline_bounds_clone(const struct inline_bounds *x) {
    return *x;
}
bool inline_bounds_equal(const struct inline_bounds *a, const struct inline_bounds *b) {
    return layout_unit_option_equal(a->preferred, b->preferred) && layout_unit_x2_equal(&a->intrinsic, &b->intrinsic) && layout_unit_x2_equal(&a->transferred, &b->transferred) && layout_unit_x2_equal(&a->limits, &b->limits) && a->content_min == b->content_min && ratio_block_option_equal(a->block, b->block);
}
int inline_bounds_compare(const struct inline_bounds *a, const struct inline_bounds *b) {
    int order = layout_unit_option_compare(a->preferred, b->preferred);
    if (!order) order = layout_unit_x2_compare(&a->intrinsic, &b->intrinsic);
    if (!order) order = layout_unit_x2_compare(&a->transferred, &b->transferred);
    if (!order) order = layout_unit_x2_compare(&a->limits, &b->limits);
    if (!order) order = (a->content_min > b->content_min) - (a->content_min < b->content_min);
    return order ? order : ratio_block_option_compare(a->block, b->block);
}
struct inline_bounds_option inline_bounds_option_clone(struct inline_bounds_option x) {
    return x;
}
bool inline_bounds_option_equal(struct inline_bounds_option a, struct inline_bounds_option b) {
    return a.some == b.some && (!a.some || inline_bounds_equal(&a.value, &b.value));
}
int inline_bounds_option_compare(struct inline_bounds_option a, struct inline_bounds_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return inline_bounds_compare(&a.value, &b.value);
}
struct positioned_inline_fit positioned_inline_fit_clone(const struct positioned_inline_fit *x) {
    return *x;
}
bool positioned_inline_fit_equal(const struct positioned_inline_fit *a, const struct positioned_inline_fit *b) {
    return layout_unit_option_equal(a->block, b->block) && inline_bounds_option_equal(a->bounds, b->bounds);
}
int positioned_inline_fit_compare(const struct positioned_inline_fit *a, const struct positioned_inline_fit *b) {
    int order = layout_unit_option_compare(a->block, b->block);
    return order ? order : inline_bounds_option_compare(a->bounds, b->bounds);
}
struct positioned_inline_fit_option positioned_inline_fit_option_clone(struct positioned_inline_fit_option x) {
    return x;
}
bool positioned_inline_fit_option_equal(struct positioned_inline_fit_option a, struct positioned_inline_fit_option b) {
    return a.some == b.some && (!a.some || positioned_inline_fit_equal(&a.value, &b.value));
}
int positioned_inline_fit_option_compare(struct positioned_inline_fit_option a, struct positioned_inline_fit_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return positioned_inline_fit_compare(&a.value, &b.value);
}
struct positioned_fit positioned_fit_clone(const struct positioned_fit *x) {
    return *x;
}
bool positioned_fit_equal(const struct positioned_fit *a, const struct positioned_fit *b) {
    return constraint_space_equal(&a->space, &b->space) && positioned_inline_fit_option_equal(a->inline_, b->inline_);
}
int positioned_fit_compare(const struct positioned_fit *a, const struct positioned_fit *b) {
    int order = constraint_space_compare(&a->space, &b->space);
    return order ? order : positioned_inline_fit_option_compare(a->inline_, b->inline_);
}
struct receipt_geometry receipt_geometry_clone(const struct receipt_geometry *x) {
    struct receipt_geometry copy = *x;
    copy.scroll = SHARE(copy.scroll);
    return copy;
}
bool receipt_geometry_equal(const struct receipt_geometry *a, const struct receipt_geometry *b) {
    return layout_size_equal(a->size, b->size) && layout_rect_equal(a->overflow, b->overflow) && (a->scroll == b->scroll || (a->scroll && b->scroll && scroll_geometry_equal((*a->scroll), (*b->scroll)))) && layout_sides_equal(a->padding, b->padding) && layout_sides_equal(a->border, b->border) && lines_id_option_equal(a->lines, b->lines) && baselines_equal(a->baselines, b->baselines);
}
int receipt_geometry_compare(const struct receipt_geometry *a, const struct receipt_geometry *b) {
    int order = layout_size_compare(a->size, b->size);
    if (!order) order = layout_rect_compare(a->overflow, b->overflow);
    if (!order) order = (!a->scroll || !b->scroll ? !!a->scroll - !!b->scroll : scroll_geometry_compare((*a->scroll), (*b->scroll)));
    if (!order) order = layout_sides_compare(a->padding, b->padding);
    if (!order) order = layout_sides_compare(a->border, b->border);
    if (!order) order = lines_id_option_compare(a->lines, b->lines);
    return order ? order : baselines_compare(a->baselines, b->baselines);
}
struct node_key_u32_pair node_key_u32_pair_clone(struct node_key_u32_pair x) {
    return x;
}
bool node_key_u32_pair_equal(struct node_key_u32_pair a, struct node_key_u32_pair b) {
    return node_key_equal(a.first, b.first) && a.second == b.second;
}
int node_key_u32_pair_compare(struct node_key_u32_pair a, struct node_key_u32_pair b) {
    int order = node_key_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct node_key_u32_pair_option node_key_u32_pair_option_clone(struct node_key_u32_pair_option x) {
    return x;
}
bool node_key_u32_pair_option_equal(struct node_key_u32_pair_option a, struct node_key_u32_pair_option b) {
    return a.some == b.some && (!a.some || node_key_u32_pair_equal(a.value, b.value));
}
int node_key_u32_pair_option_compare(struct node_key_u32_pair_option a, struct node_key_u32_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return node_key_u32_pair_compare(a.value, b.value);
}
struct layout_receipt_placement layout_receipt_placement_clone(const struct layout_receipt_placement *x) {
    return *x;
}
bool layout_receipt_placement_equal(const struct layout_receipt_placement *a, const struct layout_receipt_placement *b) {
    return node_key_u32_pair_option_equal(a->parent, b->parent) && layout_point_equal(a->offset, b->offset) && a->ordinal == b->ordinal;
}
int layout_receipt_placement_compare(const struct layout_receipt_placement *a, const struct layout_receipt_placement *b) {
    int order = node_key_u32_pair_option_compare(a->parent, b->parent);
    if (!order) order = layout_point_compare(a->offset, b->offset);
    return order ? order : (a->ordinal > b->ordinal) - (a->ordinal < b->ordinal);
}
struct scene_record scene_record_clone(const struct scene_record *x) {
    struct scene_record copy = *x;
    copy.geometry = receipt_geometry_clone(&copy.geometry);
    return copy;
}
bool scene_record_equal(const struct scene_record *a, const struct scene_record *b) {
    return receipt_geometry_equal(&a->geometry, &b->geometry) && layout_receipt_placement_equal(&a->placement, &b->placement);
}
int scene_record_compare(const struct scene_record *a, const struct scene_record *b) {
    int order = receipt_geometry_compare(&a->geometry, &b->geometry);
    return order ? order : layout_receipt_placement_compare(&a->placement, &b->placement);
}
struct receipt_op receipt_op_clone(const struct receipt_op *x) {
    struct receipt_op copy = *x;
    switch (copy.kind) {
    case RECEIPT_OP_INSERT:
        copy.insert.record = scene_record_clone(&copy.insert.record);
        break;
    case RECEIPT_OP_UPDATE:
        copy.update.geometry = receipt_geometry_clone(&copy.update.geometry);
        break;
    default:
        break;
    }
    return copy;
}
bool receipt_op_equal(const struct receipt_op *a, const struct receipt_op *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case RECEIPT_OP_INSERT:
        return node_key_u32_pair_equal(a->insert.key, b->insert.key) && scene_record_equal(&a->insert.record, &b->insert.record);
    case RECEIPT_OP_UPDATE:
        return node_key_u32_pair_equal(a->update.key, b->update.key) && receipt_geometry_equal(&a->update.geometry, &b->update.geometry);
    case RECEIPT_OP_REPLACE:
        return node_key_u32_pair_equal(a->replace.key, b->replace.key) && node_key_u32_pair_option_equal(a->replace.parent, b->replace.parent) && layout_point_equal(a->replace.offset, b->replace.offset);
    case RECEIPT_OP_REMOVE:
        return node_key_u32_pair_equal(a->remove.key, b->remove.key);
    case RECEIPT_OP_REORDER:
        return node_key_u32_pair_equal(a->reorder.key, b->reorder.key) && a->reorder.ordinal == b->reorder.ordinal;
    default:
        return true;
    }
}
int receipt_op_compare(const struct receipt_op *a, const struct receipt_op *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case RECEIPT_OP_INSERT: {
        int order = node_key_u32_pair_compare(a->insert.key, b->insert.key);
        return order ? order : scene_record_compare(&a->insert.record, &b->insert.record);
    }
    case RECEIPT_OP_UPDATE: {
        int order = node_key_u32_pair_compare(a->update.key, b->update.key);
        return order ? order : receipt_geometry_compare(&a->update.geometry, &b->update.geometry);
    }
    case RECEIPT_OP_REPLACE: {
        int order = node_key_u32_pair_compare(a->replace.key, b->replace.key);
        if (!order) order = node_key_u32_pair_option_compare(a->replace.parent, b->replace.parent);
        return order ? order : layout_point_compare(a->replace.offset, b->replace.offset);
    }
    case RECEIPT_OP_REMOVE: {
        return node_key_u32_pair_compare(a->remove.key, b->remove.key);
    }
    case RECEIPT_OP_REORDER: {
        int order = node_key_u32_pair_compare(a->reorder.key, b->reorder.key);
        return order ? order : (a->reorder.ordinal > b->reorder.ordinal) - (a->reorder.ordinal < b->reorder.ordinal);
    }
    default:
        return 0;
    }
}
struct receipt_visit receipt_visit_clone(const struct receipt_visit *x) {
    return *x;
}
bool receipt_visit_equal(const struct receipt_visit *a, const struct receipt_visit *b) {
    return fragment_id_equal(a->id, b->id) && layout_receipt_placement_equal(&a->place, &b->place);
}
int receipt_visit_compare(const struct receipt_visit *a, const struct receipt_visit *b) {
    int order = fragment_id_compare(a->id, b->id);
    return order ? order : layout_receipt_placement_compare(&a->place, &b->place);
}
struct receipt_edge receipt_edge_clone(const struct receipt_edge *x) {
    return *x;
}
bool receipt_edge_equal(const struct receipt_edge *a, const struct receipt_edge *b) {
    return receipt_visit_equal(&a->visit, &b->visit) && a->side == b->side;
}
int receipt_edge_compare(const struct receipt_edge *a, const struct receipt_edge *b) {
    int order = receipt_visit_compare(&a->visit, &b->visit);
    return order ? order : (a->side > b->side) - (a->side < b->side);
}
struct node_key_u32_pair_receipt_edge_pair_list node_key_u32_pair_receipt_edge_pair_list_clone(struct node_key_u32_pair_receipt_edge_pair_list x) {
    struct node_key_u32_pair_receipt_edge_pair_list copy = COPY(x);
    return copy;
}
bool node_key_u32_pair_receipt_edge_pair_list_equal(struct node_key_u32_pair_receipt_edge_pair_list a, struct node_key_u32_pair_receipt_edge_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_key_u32_pair_receipt_edge_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int node_key_u32_pair_receipt_edge_pair_list_compare(struct node_key_u32_pair_receipt_edge_pair_list a, struct node_key_u32_pair_receipt_edge_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_key_u32_pair_receipt_edge_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct edge_table edge_table_clone(const struct edge_table *x) {
    struct edge_table copy = *x;
    switch (copy.kind) {
    case EDGE_TABLE_SMALL:
        copy.small = node_key_u32_pair_receipt_edge_pair_list_clone(copy.small);
        break;
    case EDGE_TABLE_PAGED:
        copy.paged.pages = layout_pages_pages_receipt_edge_clone(&copy.paged.pages);
        break;
    default:
        break;
    }
    return copy;
}
bool edge_table_equal(const struct edge_table *a, const struct edge_table *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case EDGE_TABLE_SMALL:
        return node_key_u32_pair_receipt_edge_pair_list_equal(a->small, b->small);
    case EDGE_TABLE_PAGED:
        return layout_pages_pages_receipt_edge_equal(&a->paged.pages, &b->paged.pages) && a->paged.changes == b->paged.changes;
    default:
        return true;
    }
}
int edge_table_compare(const struct edge_table *a, const struct edge_table *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case EDGE_TABLE_SMALL: {
        return node_key_u32_pair_receipt_edge_pair_list_compare(a->small, b->small);
    }
    case EDGE_TABLE_PAGED: {
        int order = layout_pages_pages_receipt_edge_compare(&a->paged.pages, &b->paged.pages);
        return order ? order : (a->paged.changes > b->paged.changes) - (a->paged.changes < b->paged.changes);
    }
    default:
        return 0;
    }
}
struct fragment_id_node_key_u32_pair_pair_list fragment_id_node_key_u32_pair_pair_list_clone(struct fragment_id_node_key_u32_pair_pair_list x) {
    struct fragment_id_node_key_u32_pair_pair_list copy = COPY(x);
    return copy;
}
bool fragment_id_node_key_u32_pair_pair_list_equal(struct fragment_id_node_key_u32_pair_pair_list a, struct fragment_id_node_key_u32_pair_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(fragment_id_node_key_u32_pair_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int fragment_id_node_key_u32_pair_pair_list_compare(struct fragment_id_node_key_u32_pair_pair_list a, struct fragment_id_node_key_u32_pair_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = fragment_id_node_key_u32_pair_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct unmatched unmatched_clone(const struct unmatched *x) {
    struct unmatched copy = *x;
    copy.table = edge_table_clone(&copy.table);
    copy.by_id = fragment_id_node_key_u32_pair_pair_list_clone(copy.by_id);
    return copy;
}
bool unmatched_equal(const struct unmatched *a, const struct unmatched *b) {
    return edge_table_equal(&a->table, &b->table) && fragment_id_node_key_u32_pair_pair_list_equal(a->by_id, b->by_id) && size_x2_equal(&a->counts, &b->counts);
}
int unmatched_compare(const struct unmatched *a, const struct unmatched *b) {
    int order = edge_table_compare(&a->table, &b->table);
    if (!order) order = fragment_id_node_key_u32_pair_pair_list_compare(a->by_id, b->by_id);
    return order ? order : size_x2_compare(&a->counts, &b->counts);
}
struct fragment_id_option_x2 fragment_id_option_x2_clone(const struct fragment_id_option_x2 *x) {
    return *x;
}
bool fragment_id_option_x2_equal(const struct fragment_id_option_x2 *a, const struct fragment_id_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(fragment_id_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int fragment_id_option_x2_compare(const struct fragment_id_option_x2 *a, const struct fragment_id_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = fragment_id_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct receipt_children receipt_children_clone(const struct receipt_children *x) {
    return *x;
}
bool receipt_children_equal(const struct receipt_children *a, const struct receipt_children *b) {
    return fragment_id_option_x2_equal(&a->ids, &b->ids) && a->index == b->index;
}
int receipt_children_compare(const struct receipt_children *a, const struct receipt_children *b) {
    int order = fragment_id_option_x2_compare(&a->ids, &b->ids);
    return order ? order : (a->index > b->index) - (a->index < b->index);
}
struct diff_overrides diff_overrides_clone(const struct diff_overrides *x) {
    return *x;
}
bool diff_overrides_equal(const struct diff_overrides *a, const struct diff_overrides *b) {
    return (a->live == b->live || (a->live && b->live && layout_pages_pages_fragment_id_node_key_list_pair_equal(a->live, b->live))) && (a->above == b->above || (a->above && b->above && layout_pages_pages_u32_equal(a->above, b->above))) && (a->consumed == b->consumed || (a->consumed && b->consumed && node_key_list_equal((*a->consumed), (*b->consumed))));
}
int diff_overrides_compare(const struct diff_overrides *a, const struct diff_overrides *b) {
    int order = (!a->live || !b->live ? !!a->live - !!b->live : layout_pages_pages_fragment_id_node_key_list_pair_compare(a->live, b->live));
    if (!order) order = (!a->above || !b->above ? !!a->above - !!b->above : layout_pages_pages_u32_compare(a->above, b->above));
    return order ? order : (!a->consumed || !b->consumed ? !!a->consumed - !!b->consumed : node_key_list_compare((*a->consumed), (*b->consumed)));
}
struct receipt_op_list_list receipt_op_list_list_clone(struct receipt_op_list_list x) {
    struct receipt_op_list_list copy = COPY(x);
    EACH (item, copy) *item = receipt_op_list_clone((*item));
    return copy;
}
bool receipt_op_list_list_equal(struct receipt_op_list_list a, struct receipt_op_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(receipt_op_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int receipt_op_list_list_compare(struct receipt_op_list_list a, struct receipt_op_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = receipt_op_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct operations operations_clone(const struct operations *x) {
    struct operations copy = *x;
    copy.chunks = receipt_op_list_list_clone(copy.chunks);
    copy.tail = receipt_op_list_clone(copy.tail);
    copy.collected = receipt_op_list_clone(copy.collected);
    return copy;
}
bool operations_equal(const struct operations *a, const struct operations *b) {
    return receipt_op_list_list_equal(a->chunks, b->chunks) && receipt_op_list_equal(a->tail, b->tail) && receipt_op_list_equal(a->collected, b->collected) && a->next == b->next && a->direct == b->direct;
}
int operations_compare(const struct operations *a, const struct operations *b) {
    int order = receipt_op_list_list_compare(a->chunks, b->chunks);
    if (!order) order = receipt_op_list_compare(a->tail, b->tail);
    if (!order) order = receipt_op_list_compare(a->collected, b->collected);
    if (!order) order = (a->next > b->next) - (a->next < b->next);
    return order ? order : (a->direct > b->direct) - (a->direct < b->direct);
}
struct receipt_walk receipt_walk_clone(const struct receipt_walk *x) {
    return *x;
}
bool receipt_walk_equal(const struct receipt_walk *a, const struct receipt_walk *b) {
    return (a->store == b->store || (a->store && b->store && fragment_storage_equal(a->store, b->store))) && (a->patches == b->patches || (a->patches && b->patches && diff_overrides_option_equal((*a->patches), (*b->patches)))) && (a->ops == b->ops || (a->ops && b->ops && operations_equal(a->ops, b->ops))) && (a->lists == b->lists || (a->lists && b->lists && receipt_children_list_equal((*a->lists), (*b->lists)))) && a->room == b->room;
}
int receipt_walk_compare(const struct receipt_walk *a, const struct receipt_walk *b) {
    int order = (!a->store || !b->store ? !!a->store - !!b->store : fragment_storage_compare(a->store, b->store));
    if (!order) order = (!a->patches || !b->patches ? !!a->patches - !!b->patches : diff_overrides_option_compare((*a->patches), (*b->patches)));
    if (!order) order = (!a->ops || !b->ops ? !!a->ops - !!b->ops : operations_compare(a->ops, b->ops));
    if (!order) order = (!a->lists || !b->lists ? !!a->lists - !!b->lists : receipt_children_list_compare((*a->lists), (*b->lists)));
    return order ? order : (a->room > b->room) - (a->room < b->room);
}
struct receipt_diff_job receipt_diff_job_clone(const struct receipt_diff_job *x) {
    struct receipt_diff_job copy = *x;
    copy.arena = fragment_arena_clone(&copy.arena);
    copy.ops = operations_clone(&copy.ops);
    copy.lists = receipt_children_list_clone(copy.lists);
    copy.unmatched = unmatched_clone(&copy.unmatched);
    return copy;
}
bool receipt_diff_job_equal(const struct receipt_diff_job *a, const struct receipt_diff_job *b) {
    return fragment_arena_equal(&a->arena, &b->arena) && fragment_id_option_equal(a->base, b->base) && fragment_id_equal(a->root, b->root) && operations_equal(&a->ops, &b->ops) && a->started == b->started && receipt_children_list_equal(a->lists, b->lists) && unmatched_equal(&a->unmatched, &b->unmatched) && a->finished == b->finished;
}
int receipt_diff_job_compare(const struct receipt_diff_job *a, const struct receipt_diff_job *b) {
    int order = fragment_arena_compare(&a->arena, &b->arena);
    if (!order) order = fragment_id_option_compare(a->base, b->base);
    if (!order) order = fragment_id_compare(a->root, b->root);
    if (!order) order = operations_compare(&a->ops, &b->ops);
    if (!order) order = (a->started > b->started) - (a->started < b->started);
    if (!order) order = receipt_children_list_compare(a->lists, b->lists);
    if (!order) order = unmatched_compare(&a->unmatched, &b->unmatched);
    return order ? order : (a->finished > b->finished) - (a->finished < b->finished);
}
struct layout_job_box_list layout_job_box_list_clone(struct layout_job_box_list x) {
    struct layout_job_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(layout_job_clone((*item))) : nullptr;
    return copy;
}
bool layout_job_box_list_equal(struct layout_job_box_list a, struct layout_job_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && layout_job_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int layout_job_box_list_compare(struct layout_job_box_list a, struct layout_job_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : layout_job_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_releases layout_releases_clone(const struct layout_releases *x) {
    struct layout_releases copy = *x;
    copy.waiting = layout_job_box_list_clone(copy.waiting);
    copy.active = copy.active ? BOX(layout_job_clone(copy.active)) : nullptr;
    return copy;
}
bool layout_releases_equal(const struct layout_releases *a, const struct layout_releases *b) {
    return layout_job_box_list_equal(a->waiting, b->waiting) && (a->active == b->active || (a->active && b->active && layout_job_equal(a->active, b->active)));
}
int layout_releases_compare(const struct layout_releases *a, const struct layout_releases *b) {
    int order = layout_job_box_list_compare(a->waiting, b->waiting);
    return order ? order : (!a->active || !b->active ? !!a->active - !!b->active : layout_job_compare(a->active, b->active));
}
struct live_job_simple_tree_layout_releases live_job_simple_tree_layout_releases_clone(const struct live_job_simple_tree_layout_releases *x) {
    struct live_job_simple_tree_layout_releases copy = *x;
    copy.job = copy.job ? BOX(layout_job_clone(copy.job)) : nullptr;
    copy.owner = layout_releases_clone(&copy.owner);
    return copy;
}
bool live_job_simple_tree_layout_releases_equal(const struct live_job_simple_tree_layout_releases *a, const struct live_job_simple_tree_layout_releases *b) {
    return (a->job == b->job || (a->job && b->job && layout_job_equal(a->job, b->job))) && layout_releases_equal(&a->owner, &b->owner);
}
int live_job_simple_tree_layout_releases_compare(const struct live_job_simple_tree_layout_releases *a, const struct live_job_simple_tree_layout_releases *b) {
    int order = (!a->job || !b->job ? !!a->job - !!b->job : layout_job_compare(a->job, b->job));
    return order ? order : layout_releases_compare(&a->owner, &b->owner);
}
struct scroll_geometry scroll_geometry_clone(struct scroll_geometry x) {
    return x;
}
bool scroll_geometry_equal(struct scroll_geometry a, struct scroll_geometry b) {
    return layout_rect_equal(a.port, b.port) && layout_rect_equal(a.overflow, b.overflow);
}
int scroll_geometry_compare(struct scroll_geometry a, struct scroll_geometry b) {
    int order = layout_rect_compare(a.port, b.port);
    return order ? order : layout_rect_compare(a.overflow, b.overflow);
}
struct font_metrics font_metrics_clone(struct font_metrics x) {
    return x;
}
bool font_metrics_equal(struct font_metrics a, struct font_metrics b) {
    return a.ascent == b.ascent && a.descent == b.descent && a.line_gap == b.line_gap && a.x_height == b.x_height && a.alphabetic_baseline == b.alphabetic_baseline && a.ideographic_baseline == b.ideographic_baseline && a.hanging_baseline == b.hanging_baseline;
}
int font_metrics_compare(struct font_metrics a, struct font_metrics b) {
    int order = (a.ascent > b.ascent) - (a.ascent < b.ascent);
    if (!order) order = (a.descent > b.descent) - (a.descent < b.descent);
    if (!order) order = (a.line_gap > b.line_gap) - (a.line_gap < b.line_gap);
    if (!order) order = (a.x_height > b.x_height) - (a.x_height < b.x_height);
    if (!order) order = (a.alphabetic_baseline > b.alphabetic_baseline) - (a.alphabetic_baseline < b.alphabetic_baseline);
    if (!order) order = (a.ideographic_baseline > b.ideographic_baseline) - (a.ideographic_baseline < b.ideographic_baseline);
    return order ? order : (a.hanging_baseline > b.hanging_baseline) - (a.hanging_baseline < b.hanging_baseline);
}
struct paragraph_bytes paragraph_bytes_clone(const struct paragraph_bytes *x) {
    return *x;
}
bool paragraph_bytes_equal(const struct paragraph_bytes *a, const struct paragraph_bytes *b) {
    return slice_equal(a->text, b->text) && a->hash == b->hash;
}
int paragraph_bytes_compare(const struct paragraph_bytes *a, const struct paragraph_bytes *b) {
    int order = slice_compare(a->text, b->text);
    return order ? order : (a->hash > b->hash) - (a->hash < b->hash);
}
struct shape_request shape_request_clone(const struct shape_request *x) {
    return *x;
}
bool shape_request_equal(const struct shape_request *a, const struct shape_request *b) {
    return slice_equal(a->paragraph, b->paragraph) && (a->shared == b->shared || (a->shared && b->shared && shape_paragraph_equal(a->shared, b->shared))) && size_range_equal(a->target, b->target) && size_range_equal(a->context, b->context) && font_instance_equal(a->font, b->font) && feature_set_id_equal(a->features, b->features) && bidi_level_equal(a->level, b->level) && shaper_script_equal(a->script, b->script) && lang_equal(a->lang, b->lang);
}
int shape_request_compare(const struct shape_request *a, const struct shape_request *b) {
    int order = slice_compare(a->paragraph, b->paragraph);
    if (!order) order = (!a->shared || !b->shared ? !!a->shared - !!b->shared : shape_paragraph_compare(a->shared, b->shared));
    if (!order) order = size_range_compare(a->target, b->target);
    if (!order) order = size_range_compare(a->context, b->context);
    if (!order) order = font_instance_compare(a->font, b->font);
    if (!order) order = feature_set_id_compare(a->features, b->features);
    if (!order) order = bidi_level_compare(a->level, b->level);
    if (!order) order = shaper_script_compare(a->script, b->script);
    return order ? order : lang_compare(a->lang, b->lang);
}
struct shaper_capabilities shaper_capabilities_clone(struct shaper_capabilities x) {
    return x;
}
bool shaper_capabilities_equal(struct shaper_capabilities a, struct shaper_capabilities b) {
    return a.range_in_context == b.range_in_context && a.unsafe_to_break == b.unsafe_to_break && a.unsafe_to_concat == b.unsafe_to_concat;
}
int shaper_capabilities_compare(struct shaper_capabilities a, struct shaper_capabilities b) {
    int order = (a.range_in_context > b.range_in_context) - (a.range_in_context < b.range_in_context);
    if (!order) order = (a.unsafe_to_break > b.unsafe_to_break) - (a.unsafe_to_break < b.unsafe_to_break);
    return order ? order : (a.unsafe_to_concat > b.unsafe_to_concat) - (a.unsafe_to_concat < b.unsafe_to_concat);
}
struct segmentation segmentation_clone(const struct segmentation *x) {
    struct segmentation copy = *x;
    copy.boundaries = size_list_clone(copy.boundaries);
    return copy;
}
bool segmentation_equal(const struct segmentation *a, const struct segmentation *b) {
    return size_list_equal(a->boundaries, b->boundaries) && slice_equal(a->provider, b->provider) && slice_equal(a->version, b->version);
}
int segmentation_compare(const struct segmentation *a, const struct segmentation *b) {
    int order = size_list_compare(a->boundaries, b->boundaries);
    if (!order) order = slice_compare(a->provider, b->provider);
    return order ? order : slice_compare(a->version, b->version);
}
struct deterministic_shaper deterministic_shaper_clone(const struct deterministic_shaper *x) {
    return *x;
}
bool deterministic_shaper_equal(const struct deterministic_shaper *a, const struct deterministic_shaper *b) {
    return a->em == b->em;
}
int deterministic_shaper_compare(const struct deterministic_shaper *a, const struct deterministic_shaper *b) {
    return (a->em > b->em) - (a->em < b->em);
}
struct fast_hasher fast_hasher_clone(const struct fast_hasher *x) {
    return *x;
}
bool fast_hasher_equal(const struct fast_hasher *a, const struct fast_hasher *b) {
    return a->value == b->value;
}
int fast_hasher_compare(const struct fast_hasher *a, const struct fast_hasher *b) {
    return (a->value > b->value) - (a->value < b->value);
}
struct exclusion_rect exclusion_rect_clone(struct exclusion_rect x) {
    return x;
}
bool exclusion_rect_equal(struct exclusion_rect a, struct exclusion_rect b) {
    return layout_rect_equal(a.rect, b.rect) && a.side == b.side;
}
int exclusion_rect_compare(struct exclusion_rect a, struct exclusion_rect b) {
    int order = layout_rect_compare(a.rect, b.rect);
    return order ? order : (a.side > b.side) - (a.side < b.side);
}
struct exclusion_rect_list exclusion_rect_list_clone(struct exclusion_rect_list x) {
    struct exclusion_rect_list copy = COPY(x);
    return copy;
}
bool exclusion_rect_list_equal(struct exclusion_rect_list a, struct exclusion_rect_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(exclusion_rect_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int exclusion_rect_list_compare(struct exclusion_rect_list a, struct exclusion_rect_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = exclusion_rect_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct exclusion_space exclusion_space_clone(const struct exclusion_space *x) {
    struct exclusion_space copy = *x;
    copy.rects = exclusion_rect_list_clone(copy.rects);
    return copy;
}
bool exclusion_space_equal(const struct exclusion_space *a, const struct exclusion_space *b) {
    return exclusion_rect_list_equal(a->rects, b->rects) && layout_unit_option_equal(a->bands_from, b->bands_from);
}
int exclusion_space_compare(const struct exclusion_space *a, const struct exclusion_space *b) {
    int order = exclusion_rect_list_compare(a->rects, b->rects);
    return order ? order : layout_unit_option_compare(a->bands_from, b->bands_from);
}
struct sticky_context sticky_context_clone(const struct sticky_context *x) {
    return *x;
}
bool sticky_context_equal(const struct sticky_context *a, const struct sticky_context *b) {
    return writing_equal(a->writing, b->writing) && node_key_option_equal(a->scroller, b->scroller) && layout_unit_x4_equal(&a->port, &b->port) && layout_unit_x4_equal(&a->limits, &b->limits) && a->nested_sticky == b->nested_sticky && slice_option_equal(a->excluded, b->excluded);
}
int sticky_context_compare(const struct sticky_context *a, const struct sticky_context *b) {
    int order = writing_compare(a->writing, b->writing);
    if (!order) order = node_key_option_compare(a->scroller, b->scroller);
    if (!order) order = layout_unit_x4_compare(&a->port, &b->port);
    if (!order) order = layout_unit_x4_compare(&a->limits, &b->limits);
    if (!order) order = (a->nested_sticky > b->nested_sticky) - (a->nested_sticky < b->nested_sticky);
    return order ? order : slice_option_compare(a->excluded, b->excluded);
}
struct length_value length_value_clone(struct length_value x) {
    return x;
}
bool length_value_equal(struct length_value a, struct length_value b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case LENGTH_VALUE_PX:
        return a.px == b.px;
    case LENGTH_VALUE_PERCENT:
        return a.percent == b.percent;
    case LENGTH_VALUE_AUTHORED_PERCENT:
        return authored_percentage_equal(a.authored_percent, b.authored_percent);
    case LENGTH_VALUE_CALC:
        return calc_id_equal(a.calc, b.calc);
    case LENGTH_VALUE_KEYWORD:
        return a.keyword == b.keyword;
    default:
        return true;
    }
}
int length_value_compare(struct length_value a, struct length_value b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case LENGTH_VALUE_PX: {
        return (a.px > b.px) - (a.px < b.px);
    }
    case LENGTH_VALUE_PERCENT: {
        return (a.percent > b.percent) - (a.percent < b.percent);
    }
    case LENGTH_VALUE_AUTHORED_PERCENT: {
        return authored_percentage_compare(a.authored_percent, b.authored_percent);
    }
    case LENGTH_VALUE_CALC: {
        return calc_id_compare(a.calc, b.calc);
    }
    case LENGTH_VALUE_KEYWORD: {
        return (a.keyword > b.keyword) - (a.keyword < b.keyword);
    }
    default:
        return 0;
    }
}
struct style_vertical_align style_vertical_align_clone(struct style_vertical_align x) {
    return x;
}
bool style_vertical_align_equal(struct style_vertical_align a, struct style_vertical_align b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case STYLE_VERTICAL_ALIGN_LENGTH:
        return length_value_equal(a.length, b.length);
    default:
        return true;
    }
}
int style_vertical_align_compare(struct style_vertical_align a, struct style_vertical_align b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case STYLE_VERTICAL_ALIGN_LENGTH: {
        return length_value_compare(a.length, b.length);
    }
    default:
        return 0;
    }
}
struct length_value_x2 length_value_x2_clone(const struct length_value_x2 *x) {
    return *x;
}
bool length_value_x2_equal(const struct length_value_x2 *a, const struct length_value_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(length_value_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int length_value_x2_compare(const struct length_value_x2 *a, const struct length_value_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = length_value_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct grid_track_size grid_track_size_clone(const struct grid_track_size *x) {
    struct grid_track_size copy = *x;
    switch (copy.kind) {
    case GRID_TRACK_SIZE_MIN_MAX:
        copy.min_max = copy.min_max ? BOX(grid_track_size_grid_track_size_pair_clone(copy.min_max)) : nullptr;
        break;
    default:
        break;
    }
    return copy;
}
bool grid_track_size_equal(const struct grid_track_size *a, const struct grid_track_size *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case GRID_TRACK_SIZE_LENGTH:
        return length_value_equal(a->length, b->length);
    case GRID_TRACK_SIZE_FR:
        return a->fr == b->fr;
    case GRID_TRACK_SIZE_MIN_MAX:
        return (a->min_max == b->min_max || (a->min_max && b->min_max && grid_track_size_grid_track_size_pair_equal(a->min_max, b->min_max)));
    case GRID_TRACK_SIZE_FIT_CONTENT:
        return length_value_equal(a->fit_content, b->fit_content);
    case GRID_TRACK_SIZE_MIN_LENGTH:
        return length_value_x2_equal(&a->min_length, &b->min_length);
    default:
        return true;
    }
}
int grid_track_size_compare(const struct grid_track_size *a, const struct grid_track_size *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case GRID_TRACK_SIZE_LENGTH: {
        return length_value_compare(a->length, b->length);
    }
    case GRID_TRACK_SIZE_FR: {
        return (a->fr > b->fr) - (a->fr < b->fr);
    }
    case GRID_TRACK_SIZE_MIN_MAX: {
        return (!a->min_max || !b->min_max ? !!a->min_max - !!b->min_max : grid_track_size_grid_track_size_pair_compare(a->min_max, b->min_max));
    }
    case GRID_TRACK_SIZE_FIT_CONTENT: {
        return length_value_compare(a->fit_content, b->fit_content);
    }
    case GRID_TRACK_SIZE_MIN_LENGTH: {
        return length_value_x2_compare(&a->min_length, &b->min_length);
    }
    default:
        return 0;
    }
}
struct grid_track_size_list grid_track_size_list_clone(struct grid_track_size_list x) {
    struct grid_track_size_list copy = COPY(x);
    EACH (item, copy) *item = grid_track_size_clone(item);
    return copy;
}
bool grid_track_size_list_equal(struct grid_track_size_list a, struct grid_track_size_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(grid_track_size_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int grid_track_size_list_compare(struct grid_track_size_list a, struct grid_track_size_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = grid_track_size_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct grid_style grid_style_clone(const struct grid_style *x) {
    struct grid_style copy = *x;
    copy.columns = grid_track_size_list_clone(copy.columns);
    copy.rows = grid_track_size_list_clone(copy.rows);
    return copy;
}
bool grid_style_equal(const struct grid_style *a, const struct grid_style *b) {
    return grid_track_size_list_equal(a->columns, b->columns) && grid_track_size_list_equal(a->rows, b->rows);
}
int grid_style_compare(const struct grid_style *a, const struct grid_style *b) {
    int order = grid_track_size_list_compare(a->columns, b->columns);
    return order ? order : grid_track_size_list_compare(a->rows, b->rows);
}
struct style_grid_auto_flow style_grid_auto_flow_clone(struct style_grid_auto_flow x) {
    return x;
}
bool style_grid_auto_flow_equal(struct style_grid_auto_flow a, struct style_grid_auto_flow b) {
    return a.axis == b.axis && a.packing == b.packing;
}
int style_grid_auto_flow_compare(struct style_grid_auto_flow a, struct style_grid_auto_flow b) {
    int order = (a.axis > b.axis) - (a.axis < b.axis);
    return order ? order : (a.packing > b.packing) - (a.packing < b.packing);
}
struct style_grid_line style_grid_line_clone(struct style_grid_line x) {
    return x;
}
bool style_grid_line_equal(struct style_grid_line a, struct style_grid_line b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case STYLE_GRID_LINE_LINE:
        return a.line == b.line;
    case STYLE_GRID_LINE_SPAN:
        return a.span == b.span;
    default:
        return true;
    }
}
int style_grid_line_compare(struct style_grid_line a, struct style_grid_line b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case STYLE_GRID_LINE_LINE: {
        return (a.line > b.line) - (a.line < b.line);
    }
    case STYLE_GRID_LINE_SPAN: {
        return (a.span > b.span) - (a.span < b.span);
    }
    default:
        return 0;
    }
}
struct grid_flow_tolerance grid_flow_tolerance_clone(struct grid_flow_tolerance x) {
    return x;
}
bool grid_flow_tolerance_equal(struct grid_flow_tolerance a, struct grid_flow_tolerance b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case GRID_FLOW_TOLERANCE_LENGTH:
        return length_value_equal(a.length, b.length);
    default:
        return true;
    }
}
int grid_flow_tolerance_compare(struct grid_flow_tolerance a, struct grid_flow_tolerance b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case GRID_FLOW_TOLERANCE_LENGTH: {
        return length_value_compare(a.length, b.length);
    }
    default:
        return 0;
    }
}
struct grid_track_size_list_x2 grid_track_size_list_x2_clone(const struct grid_track_size_list_x2 *x) {
    struct grid_track_size_list_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = grid_track_size_list_clone(copy.at[i]);
    return copy;
}
bool grid_track_size_list_x2_equal(const struct grid_track_size_list_x2 *a, const struct grid_track_size_list_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(grid_track_size_list_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int grid_track_size_list_x2_compare(const struct grid_track_size_list_x2 *a, const struct grid_track_size_list_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = grid_track_size_list_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct grid_auto_repeat grid_auto_repeat_clone(const struct grid_auto_repeat *x) {
    struct grid_auto_repeat copy = *x;
    copy.tracks = grid_track_size_list_clone(copy.tracks);
    return copy;
}
bool grid_auto_repeat_equal(const struct grid_auto_repeat *a, const struct grid_auto_repeat *b) {
    return a->at == b->at && grid_track_size_list_equal(a->tracks, b->tracks) && a->fit == b->fit;
}
int grid_auto_repeat_compare(const struct grid_auto_repeat *a, const struct grid_auto_repeat *b) {
    int order = (a->at > b->at) - (a->at < b->at);
    if (!order) order = grid_track_size_list_compare(a->tracks, b->tracks);
    return order ? order : (a->fit > b->fit) - (a->fit < b->fit);
}
struct grid_auto_repeat_option grid_auto_repeat_option_clone(struct grid_auto_repeat_option x) {
    struct grid_auto_repeat_option copy = x;
    if (copy.some) copy.value = grid_auto_repeat_clone(&copy.value);
    return copy;
}
bool grid_auto_repeat_option_equal(struct grid_auto_repeat_option a, struct grid_auto_repeat_option b) {
    return a.some == b.some && (!a.some || grid_auto_repeat_equal(&a.value, &b.value));
}
int grid_auto_repeat_option_compare(struct grid_auto_repeat_option a, struct grid_auto_repeat_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return grid_auto_repeat_compare(&a.value, &b.value);
}
struct grid_auto_repeat_option_x2 grid_auto_repeat_option_x2_clone(const struct grid_auto_repeat_option_x2 *x) {
    struct grid_auto_repeat_option_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = grid_auto_repeat_option_clone(copy.at[i]);
    return copy;
}
bool grid_auto_repeat_option_x2_equal(const struct grid_auto_repeat_option_x2 *a, const struct grid_auto_repeat_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(grid_auto_repeat_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int grid_auto_repeat_option_x2_compare(const struct grid_auto_repeat_option_x2 *a, const struct grid_auto_repeat_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = grid_auto_repeat_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct grid_container_style grid_container_style_clone(const struct grid_container_style *x) {
    struct grid_container_style copy = *x;
    copy.auto_tracks = grid_track_size_list_x2_clone(&copy.auto_tracks);
    copy.auto_repeat = grid_auto_repeat_option_x2_clone(&copy.auto_repeat);
    return copy;
}
bool grid_container_style_equal(const struct grid_container_style *a, const struct grid_container_style *b) {
    return style_grid_auto_flow_equal(a->auto_flow, b->auto_flow) && grid_track_size_list_x2_equal(&a->auto_tracks, &b->auto_tracks) && grid_auto_repeat_option_x2_equal(&a->auto_repeat, &b->auto_repeat) && grid_alignment_equal(a->justify_items, b->justify_items) && a->legacy_text_align == b->legacy_text_align && grid_alignment_equal(a->align_items, b->align_items) && grid_flow_tolerance_equal(a->flow_tolerance, b->flow_tolerance) && a->projected_subgrid == b->projected_subgrid && u32_option_equal(a->track_limit, b->track_limit);
}
int grid_container_style_compare(const struct grid_container_style *a, const struct grid_container_style *b) {
    int order = style_grid_auto_flow_compare(a->auto_flow, b->auto_flow);
    if (!order) order = grid_track_size_list_x2_compare(&a->auto_tracks, &b->auto_tracks);
    if (!order) order = grid_auto_repeat_option_x2_compare(&a->auto_repeat, &b->auto_repeat);
    if (!order) order = grid_alignment_compare(a->justify_items, b->justify_items);
    if (!order) order = (a->legacy_text_align > b->legacy_text_align) - (a->legacy_text_align < b->legacy_text_align);
    if (!order) order = grid_alignment_compare(a->align_items, b->align_items);
    if (!order) order = grid_flow_tolerance_compare(a->flow_tolerance, b->flow_tolerance);
    if (!order) order = (a->projected_subgrid > b->projected_subgrid) - (a->projected_subgrid < b->projected_subgrid);
    return order ? order : u32_option_compare(a->track_limit, b->track_limit);
}
struct grid_container_style grid_container_style_default(void) {
    return (struct grid_container_style){.justify_items = grid_alignment_default(), .align_items = grid_alignment_default()};
}
struct style_grid_line_x2 style_grid_line_x2_clone(const struct style_grid_line_x2 *x) {
    return *x;
}
bool style_grid_line_x2_equal(const struct style_grid_line_x2 *a, const struct style_grid_line_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(style_grid_line_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int style_grid_line_x2_compare(const struct style_grid_line_x2 *a, const struct style_grid_line_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = style_grid_line_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct style_grid_line_x2_x2 style_grid_line_x2_x2_clone(const struct style_grid_line_x2_x2 *x) {
    return *x;
}
bool style_grid_line_x2_x2_equal(const struct style_grid_line_x2_x2 *a, const struct style_grid_line_x2_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(style_grid_line_x2_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int style_grid_line_x2_x2_compare(const struct style_grid_line_x2_x2 *a, const struct style_grid_line_x2_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = style_grid_line_x2_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct grid_item_style grid_item_style_clone(const struct grid_item_style *x) {
    return *x;
}
bool grid_item_style_equal(const struct grid_item_style *a, const struct grid_item_style *b) {
    return style_grid_line_x2_x2_equal(&a->placement, &b->placement) && grid_alignment_equal(a->justify_self, b->justify_self) && grid_alignment_equal(a->align_self, b->align_self);
}
int grid_item_style_compare(const struct grid_item_style *a, const struct grid_item_style *b) {
    int order = style_grid_line_x2_x2_compare(&a->placement, &b->placement);
    if (!order) order = grid_alignment_compare(a->justify_self, b->justify_self);
    return order ? order : grid_alignment_compare(a->align_self, b->align_self);
}
struct grid_item_style grid_item_style_default(void) {
    return (struct grid_item_style){.justify_self = grid_alignment_default(), .align_self = grid_alignment_default()};
}
struct flex_item_keywords flex_item_keywords_clone(struct flex_item_keywords x) {
    return x;
}
bool flex_item_keywords_equal(struct flex_item_keywords a, struct flex_item_keywords b) {
    return a.value == b.value;
}
int flex_item_keywords_compare(struct flex_item_keywords a, struct flex_item_keywords b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct flex_outset flex_outset_clone(const struct flex_outset *x) {
    return *x;
}
bool flex_outset_equal(const struct flex_outset *a, const struct flex_outset *b) {
    return layout_unit_x4_equal(&a->by, &b->by) && layout_unit_equal(a->fixed, b->fixed);
}
int flex_outset_compare(const struct flex_outset *a, const struct flex_outset *b) {
    int order = layout_unit_x4_compare(&a->by, &b->by);
    return order ? order : layout_unit_compare(a->fixed, b->fixed);
}
struct size_containment size_containment_clone(struct size_containment x) {
    return x;
}
bool size_containment_equal(struct size_containment a, struct size_containment b) {
    return layout_unit_option_equal(a.inline_, b.inline_) && layout_unit_option_equal(a.block, b.block);
}
int size_containment_compare(struct size_containment a, struct size_containment b) {
    int order = layout_unit_option_compare(a.inline_, b.inline_);
    return order ? order : layout_unit_option_compare(a.block, b.block);
}
struct column_break_x2 column_break_x2_clone(const struct column_break_x2 *x) {
    return *x;
}
bool column_break_x2_equal(const struct column_break_x2 *a, const struct column_break_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int column_break_x2_compare(const struct column_break_x2 *a, const struct column_break_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct column_style column_style_clone(const struct column_style *x) {
    return *x;
}
bool column_style_equal(const struct column_style *a, const struct column_style *b) {
    return u16_option_equal(a->count, b->count) && layout_unit_option_equal(a->width, b->width) && length_value_equal(a->gap, b->gap) && a->fill == b->fill && a->spans_all == b->spans_all && a->avoid_inside == b->avoid_inside && column_break_x2_equal(&a->breaks, &b->breaks) && a->clone_decorations == b->clone_decorations;
}
int column_style_compare(const struct column_style *a, const struct column_style *b) {
    int order = u16_option_compare(a->count, b->count);
    if (!order) order = layout_unit_option_compare(a->width, b->width);
    if (!order) order = length_value_compare(a->gap, b->gap);
    if (!order) order = (a->fill > b->fill) - (a->fill < b->fill);
    if (!order) order = (a->spans_all > b->spans_all) - (a->spans_all < b->spans_all);
    if (!order) order = (a->avoid_inside > b->avoid_inside) - (a->avoid_inside < b->avoid_inside);
    if (!order) order = column_break_x2_compare(&a->breaks, &b->breaks);
    return order ? order : (a->clone_decorations > b->clone_decorations) - (a->clone_decorations < b->clone_decorations);
}
struct size_containment_option size_containment_option_clone(struct size_containment_option x) {
    return x;
}
bool size_containment_option_equal(struct size_containment_option a, struct size_containment_option b) {
    return a.some == b.some && (!a.some || size_containment_equal(a.value, b.value));
}
int size_containment_option_compare(struct size_containment_option a, struct size_containment_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_containment_compare(a.value, b.value);
}
struct block_style block_style_clone(const struct block_style *x) {
    return *x;
}
bool block_style_equal(const struct block_style *a, const struct block_style *b) {
    return column_style_equal(&a->columns, &b->columns) && size_containment_option_equal(a->size_containment, b->size_containment);
}
int block_style_compare(const struct block_style *a, const struct block_style *b) {
    int order = column_style_compare(&a->columns, &b->columns);
    return order ? order : size_containment_option_compare(a->size_containment, b->size_containment);
}
struct box_part_option box_part_option_clone(struct box_part_option x) {
    return x;
}
bool box_part_option_equal(struct box_part_option a, struct box_part_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int box_part_option_compare(struct box_part_option a, struct box_part_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct length_value_x4 length_value_x4_clone(const struct length_value_x4 *x) {
    return *x;
}
bool length_value_x4_equal(const struct length_value_x4 *a, const struct length_value_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(length_value_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int length_value_x4_compare(const struct length_value_x4 *a, const struct length_value_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = length_value_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct overflow_x2 overflow_x2_clone(const struct overflow_x2 *x) {
    return *x;
}
bool overflow_x2_equal(const struct overflow_x2 *a, const struct overflow_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int overflow_x2_compare(const struct overflow_x2 *a, const struct overflow_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct ratio_aspect_ratio_option ratio_aspect_ratio_option_clone(struct ratio_aspect_ratio_option x) {
    return x;
}
bool ratio_aspect_ratio_option_equal(struct ratio_aspect_ratio_option a, struct ratio_aspect_ratio_option b) {
    return a.some == b.some && (!a.some || ratio_aspect_ratio_equal(a.value, b.value));
}
int ratio_aspect_ratio_option_compare(struct ratio_aspect_ratio_option a, struct ratio_aspect_ratio_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ratio_aspect_ratio_compare(a.value, b.value);
}
struct style_box_style style_box_style_clone(const struct style_box_style *x) {
    struct style_box_style copy = *x;
    copy.flex_outset = copy.flex_outset ? BOX(*copy.flex_outset) : nullptr;
    copy.block = copy.block ? BOX(*copy.block) : nullptr;
    copy.grid = grid_style_clone(&copy.grid);
    copy.grid_container = grid_container_style_clone(&copy.grid_container);
    return copy;
}
bool style_box_style_equal(const struct style_box_style *a, const struct style_box_style *b) {
    return a->display == b->display && writing_equal(a->writing, b->writing) && a->text_orientation == b->text_orientation && a->box_sizing == b->box_sizing && leaf_sizing_equal(a->leaf_sizing, b->leaf_sizing) && a->position == b->position && a->contains_fixed == b->contains_fixed && a->hypothetical_inline == b->hypothetical_inline && box_part_option_equal(a->part, b->part) && length_value_x2_equal(&a->size, &b->size) && length_value_x2_equal(&a->min_size, &b->min_size) && length_value_x2_equal(&a->max_size, &b->max_size) && length_value_x4_equal(&a->margin, &b->margin) && bool_x4_equal(&a->trimmed_margins, &b->trimmed_margins) && length_value_x4_equal(&a->padding, &b->padding) && layout_sides_equal(a->border, b->border) && length_value_x4_equal(&a->inset, &b->inset) && a->float_ == b->float_ && a->clear == b->clear && overflow_x2_equal(&a->overflow, &b->overflow) && layout_sides_equal(a->scrollbar_gutter, b->scrollbar_gutter) && a->flex_direction == b->flex_direction && a->flex_wrap == b->flex_wrap && a->flex_grow == b->flex_grow && a->flex_shrink == b->flex_shrink && length_value_equal(a->flex_basis, b->flex_basis) && (a->flex_outset == b->flex_outset || (a->flex_outset && b->flex_outset && flex_outset_equal(a->flex_outset, b->flex_outset))) && flex_item_keywords_equal(a->flex_item_keywords, b->flex_item_keywords) && a->justify_content == b->justify_content && a->align_items == b->align_items && a->align_self == b->align_self && a->align_content == b->align_content && length_value_x2_equal(&a->gap, &b->gap) && (a->block == b->block || (a->block && b->block && block_style_equal(a->block, b->block))) && a->order == b->order && ratio_aspect_ratio_option_equal(a->aspect_ratio, b->aspect_ratio) && grid_style_equal(&a->grid, &b->grid) && grid_container_style_equal(&a->grid_container, &b->grid_container) && grid_item_style_equal(&a->grid_item, &b->grid_item) && layout_sides_equal(a->absolute_clearance, b->absolute_clearance) && a->inset_credit == b->inset_credit && subtree_deps_equal(a->resolved_deps, b->resolved_deps);
}
int style_box_style_compare(const struct style_box_style *a, const struct style_box_style *b) {
    int order = (a->display > b->display) - (a->display < b->display);
    if (!order) order = writing_compare(a->writing, b->writing);
    if (!order) order = (a->text_orientation > b->text_orientation) - (a->text_orientation < b->text_orientation);
    if (!order) order = (a->box_sizing > b->box_sizing) - (a->box_sizing < b->box_sizing);
    if (!order) order = leaf_sizing_compare(a->leaf_sizing, b->leaf_sizing);
    if (!order) order = (a->position > b->position) - (a->position < b->position);
    if (!order) order = (a->contains_fixed > b->contains_fixed) - (a->contains_fixed < b->contains_fixed);
    if (!order) order = (a->hypothetical_inline > b->hypothetical_inline) - (a->hypothetical_inline < b->hypothetical_inline);
    if (!order) order = box_part_option_compare(a->part, b->part);
    if (!order) order = length_value_x2_compare(&a->size, &b->size);
    if (!order) order = length_value_x2_compare(&a->min_size, &b->min_size);
    if (!order) order = length_value_x2_compare(&a->max_size, &b->max_size);
    if (!order) order = length_value_x4_compare(&a->margin, &b->margin);
    if (!order) order = bool_x4_compare(&a->trimmed_margins, &b->trimmed_margins);
    if (!order) order = length_value_x4_compare(&a->padding, &b->padding);
    if (!order) order = layout_sides_compare(a->border, b->border);
    if (!order) order = length_value_x4_compare(&a->inset, &b->inset);
    if (!order) order = (a->float_ > b->float_) - (a->float_ < b->float_);
    if (!order) order = (a->clear > b->clear) - (a->clear < b->clear);
    if (!order) order = overflow_x2_compare(&a->overflow, &b->overflow);
    if (!order) order = layout_sides_compare(a->scrollbar_gutter, b->scrollbar_gutter);
    if (!order) order = (a->flex_direction > b->flex_direction) - (a->flex_direction < b->flex_direction);
    if (!order) order = (a->flex_wrap > b->flex_wrap) - (a->flex_wrap < b->flex_wrap);
    if (!order) order = (a->flex_grow > b->flex_grow) - (a->flex_grow < b->flex_grow);
    if (!order) order = (a->flex_shrink > b->flex_shrink) - (a->flex_shrink < b->flex_shrink);
    if (!order) order = length_value_compare(a->flex_basis, b->flex_basis);
    if (!order) order = (!a->flex_outset || !b->flex_outset ? !!a->flex_outset - !!b->flex_outset : flex_outset_compare(a->flex_outset, b->flex_outset));
    if (!order) order = flex_item_keywords_compare(a->flex_item_keywords, b->flex_item_keywords);
    if (!order) order = (a->justify_content > b->justify_content) - (a->justify_content < b->justify_content);
    if (!order) order = (a->align_items > b->align_items) - (a->align_items < b->align_items);
    if (!order) order = (a->align_self > b->align_self) - (a->align_self < b->align_self);
    if (!order) order = (a->align_content > b->align_content) - (a->align_content < b->align_content);
    if (!order) order = length_value_x2_compare(&a->gap, &b->gap);
    if (!order) order = (!a->block || !b->block ? !!a->block - !!b->block : block_style_compare(a->block, b->block));
    if (!order) order = (a->order > b->order) - (a->order < b->order);
    if (!order) order = ratio_aspect_ratio_option_compare(a->aspect_ratio, b->aspect_ratio);
    if (!order) order = grid_style_compare(&a->grid, &b->grid);
    if (!order) order = grid_container_style_compare(&a->grid_container, &b->grid_container);
    if (!order) order = grid_item_style_compare(&a->grid_item, &b->grid_item);
    if (!order) order = layout_sides_compare(a->absolute_clearance, b->absolute_clearance);
    if (!order) order = (a->inset_credit > b->inset_credit) - (a->inset_credit < b->inset_credit);
    return order ? order : subtree_deps_compare(a->resolved_deps, b->resolved_deps);
}
struct style_font_style style_font_style_clone(const struct style_font_style *x) {
    return *x;
}
bool style_font_style_equal(const struct style_font_style *a, const struct style_font_style *b) {
    return font_instance_equal(a->font, b->font) && a->size == b->size && a->weight == b->weight && feature_set_id_equal(a->features, b->features);
}
int style_font_style_compare(const struct style_font_style *a, const struct style_font_style *b) {
    int order = font_instance_compare(a->font, b->font);
    if (!order) order = (a->size > b->size) - (a->size < b->size);
    if (!order) order = (a->weight > b->weight) - (a->weight < b->weight);
    return order ? order : feature_set_id_compare(a->features, b->features);
}
struct shared_text_properties shared_text_properties_clone(const struct shared_text_properties *x) {
    struct shared_text_properties copy = *x;
    copy.value = SHARE(copy.value);
    return copy;
}
int shared_text_properties_compare(const struct shared_text_properties *a, const struct shared_text_properties *b) {
    return (!a->value || !b->value ? !!a->value - !!b->value : stored_text_properties_compare(a->value, b->value));
}
struct shared_text_properties_option shared_text_properties_option_clone(struct shared_text_properties_option x) {
    struct shared_text_properties_option copy = x;
    if (copy.some) copy.value = shared_text_properties_clone(&copy.value);
    return copy;
}
bool shared_text_properties_option_equal(struct shared_text_properties_option a, struct shared_text_properties_option b) {
    return a.some == b.some && (!a.some || shared_text_properties_equal(&a.value, &b.value));
}
int shared_text_properties_option_compare(struct shared_text_properties_option a, struct shared_text_properties_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return shared_text_properties_compare(&a.value, &b.value);
}
struct line_count line_count_clone(struct line_count x) {
    return x;
}
bool line_count_equal(struct line_count a, struct line_count b) {
    return a.value == b.value;
}
int line_count_compare(struct line_count a, struct line_count b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct style_text_style style_text_style_clone(const struct style_text_style *x) {
    struct style_text_style copy = *x;
    copy.properties = shared_text_properties_option_clone(copy.properties);
    return copy;
}
bool style_text_style_equal(const struct style_text_style *a, const struct style_text_style *b) {
    return style_font_style_equal(&a->font, &b->font) && lang_equal(a->lang, b->lang) && a->white_space == b->white_space && a->line_break == b->line_break && a->word_break == b->word_break && a->overflow_wrap == b->overflow_wrap && a->text_wrap == b->text_wrap && a->text_align == b->text_align && style_vertical_align_equal(a->vertical_align, b->vertical_align) && a->unicode_bidi == b->unicode_bidi && layout_unit_equal(a->letter_spacing, b->letter_spacing) && layout_unit_equal(a->word_spacing, b->word_spacing) && layout_unit_option_equal(a->line_height, b->line_height) && shared_text_properties_option_equal(a->properties, b->properties) && line_count_equal(a->orphans, b->orphans) && line_count_equal(a->widows, b->widows);
}
int style_text_style_compare(const struct style_text_style *a, const struct style_text_style *b) {
    int order = style_font_style_compare(&a->font, &b->font);
    if (!order) order = lang_compare(a->lang, b->lang);
    if (!order) order = (a->white_space > b->white_space) - (a->white_space < b->white_space);
    if (!order) order = (a->line_break > b->line_break) - (a->line_break < b->line_break);
    if (!order) order = (a->word_break > b->word_break) - (a->word_break < b->word_break);
    if (!order) order = (a->overflow_wrap > b->overflow_wrap) - (a->overflow_wrap < b->overflow_wrap);
    if (!order) order = (a->text_wrap > b->text_wrap) - (a->text_wrap < b->text_wrap);
    if (!order) order = (a->text_align > b->text_align) - (a->text_align < b->text_align);
    if (!order) order = style_vertical_align_compare(a->vertical_align, b->vertical_align);
    if (!order) order = (a->unicode_bidi > b->unicode_bidi) - (a->unicode_bidi < b->unicode_bidi);
    if (!order) order = layout_unit_compare(a->letter_spacing, b->letter_spacing);
    if (!order) order = layout_unit_compare(a->word_spacing, b->word_spacing);
    if (!order) order = layout_unit_option_compare(a->line_height, b->line_height);
    if (!order) order = shared_text_properties_option_compare(a->properties, b->properties);
    if (!order) order = line_count_compare(a->orphans, b->orphans);
    return order ? order : line_count_compare(a->widows, b->widows);
}
struct style_text_style style_text_style_default(void) {
    return (struct style_text_style){.font = style_font_style_default(), .orphans = line_count_default(), .widows = line_count_default()};
}
struct subtree_hints subtree_hints_clone(struct subtree_hints x) {
    return x;
}
bool subtree_hints_equal(struct subtree_hints a, struct subtree_hints b) {
    return a.unproven_natural_height == b.unproven_natural_height && a.intrinsic_depends_on_block == b.intrinsic_depends_on_block && a.node_flags == b.node_flags;
}
int subtree_hints_compare(struct subtree_hints a, struct subtree_hints b) {
    int order = (a.unproven_natural_height > b.unproven_natural_height) - (a.unproven_natural_height < b.unproven_natural_height);
    if (!order) order = (a.intrinsic_depends_on_block > b.intrinsic_depends_on_block) - (a.intrinsic_depends_on_block < b.intrinsic_depends_on_block);
    return order ? order : (a.node_flags > b.node_flags) - (a.node_flags < b.node_flags);
}
struct node_info node_info_clone(const struct node_info *x) {
    struct node_info copy = *x;
    copy.children = node_key_list_clone(copy.children);
    return copy;
}
bool node_info_equal(const struct node_info *a, const struct node_info *b) {
    return (a->style == b->style || (a->style && b->style && style_box_style_equal(a->style, b->style))) && node_key_list_equal(a->children, b->children) && subtree_deps_equal(a->deps, b->deps) && subtree_hints_equal(a->hints, b->hints) && epoch_equal(a->epoch, b->epoch) && epoch_equal(a->style_epoch, b->style_epoch) && a->has_text == b->has_text && a->has_leaf == b->has_leaf;
}
int node_info_compare(const struct node_info *a, const struct node_info *b) {
    int order = (!a->style || !b->style ? !!a->style - !!b->style : style_box_style_compare(a->style, b->style));
    if (!order) order = node_key_list_compare(a->children, b->children);
    if (!order) order = subtree_deps_compare(a->deps, b->deps);
    if (!order) order = subtree_hints_compare(a->hints, b->hints);
    if (!order) order = epoch_compare(a->epoch, b->epoch);
    if (!order) order = epoch_compare(a->style_epoch, b->style_epoch);
    if (!order) order = (a->has_text > b->has_text) - (a->has_text < b->has_text);
    return order ? order : (a->has_leaf > b->has_leaf) - (a->has_leaf < b->has_leaf);
}
struct text_version text_version_clone(struct text_version x) {
    return x;
}
bool text_version_equal(struct text_version a, struct text_version b) {
    return a.value == b.value;
}
int text_version_compare(struct text_version a, struct text_version b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct text_version_option text_version_option_clone(struct text_version_option x) {
    return x;
}
bool text_version_option_equal(struct text_version_option a, struct text_version_option b) {
    return a.some == b.some && (!a.some || text_version_equal(a.value, b.value));
}
int text_version_option_compare(struct text_version_option a, struct text_version_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return text_version_compare(a.value, b.value);
}
struct node_key_size_size_text_version_option_style_white_space_tuple node_key_size_size_text_version_option_style_white_space_tuple_clone(const struct node_key_size_size_text_version_option_style_white_space_tuple *x) {
    return *x;
}
bool node_key_size_size_text_version_option_style_white_space_tuple_equal(const struct node_key_size_size_text_version_option_style_white_space_tuple *a, const struct node_key_size_size_text_version_option_style_white_space_tuple *b) {
    return node_key_equal(a->first, b->first) && a->second == b->second && a->third == b->third && text_version_option_equal(a->fourth, b->fourth) && a->fifth == b->fifth;
}
int node_key_size_size_text_version_option_style_white_space_tuple_compare(const struct node_key_size_size_text_version_option_style_white_space_tuple *a, const struct node_key_size_size_text_version_option_style_white_space_tuple *b) {
    int order = node_key_compare(a->first, b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    if (!order) order = (a->third > b->third) - (a->third < b->third);
    if (!order) order = text_version_option_compare(a->fourth, b->fourth);
    return order ? order : (a->fifth > b->fifth) - (a->fifth < b->fifth);
}
struct text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair_clone(const struct text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair *x) {
    struct text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair copy = *x;
    copy.first = text_source_id_clone(&copy.first);
    return copy;
}
bool text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair_equal(const struct text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair *a, const struct text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair *b) {
    return text_source_id_equal(&a->first, &b->first) && node_key_size_size_text_version_option_style_white_space_tuple_equal(&a->second, &b->second);
}
int text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair_compare(const struct text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair *a, const struct text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair *b) {
    int order = text_source_id_compare(&a->first, &b->first);
    return order ? order : node_key_size_size_text_version_option_style_white_space_tuple_compare(&a->second, &b->second);
}
struct text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair_option text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair_option_clone(struct text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair_option x) {
    struct text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair_option copy = x;
    if (copy.some) copy.value = text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair_clone(&copy.value);
    return copy;
}
bool text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair_option_equal(struct text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair_option a, struct text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair_option b) {
    return a.some == b.some && (!a.some || text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair_equal(&a.value, &b.value));
}
int text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair_option_compare(struct text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair_option a, struct text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair_compare(&a.value, &b.value);
}
struct text_scan text_scan_clone(const struct text_scan *x) {
    struct text_scan copy = *x;
    copy.checkpoint = text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair_option_clone(copy.checkpoint);
    return copy;
}
bool text_scan_equal(const struct text_scan *a, const struct text_scan *b) {
    return a->offset == b->offset && text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair_option_equal(a->checkpoint, b->checkpoint);
}
int text_scan_compare(const struct text_scan *a, const struct text_scan *b) {
    int order = (a->offset > b->offset) - (a->offset < b->offset);
    return order ? order : text_source_id_node_key_size_size_text_version_option_style_white_space_tuple_pair_option_compare(a->checkpoint, b->checkpoint);
}
struct ordinal ordinal_clone(struct ordinal x) {
    return x;
}
bool ordinal_equal(struct ordinal a, struct ordinal b) {
    return a.at == b.at && a.length == b.length && a.offset == b.offset;
}
int ordinal_compare(struct ordinal a, struct ordinal b) {
    int order = (a.at > b.at) - (a.at < b.at);
    if (!order) order = (a.length > b.length) - (a.length < b.length);
    return order ? order : (a.offset > b.offset) - (a.offset < b.offset);
}
struct refusing_children refusing_children_clone(const struct refusing_children *x) {
    struct refusing_children copy = *x;
    copy.bits = copy.bits ? BOX(refusal_bits_clone(copy.bits)) : nullptr;
    return copy;
}
bool refusing_children_equal(const struct refusing_children *a, const struct refusing_children *b) {
    return (a->bits == b->bits || (a->bits && b->bits && refusal_bits_equal(a->bits, b->bits)));
}
int refusing_children_compare(const struct refusing_children *a, const struct refusing_children *b) {
    return (!a->bits || !b->bits ? !!a->bits - !!b->bits : refusal_bits_compare(a->bits, b->bits));
}
struct keyword_uses keyword_uses_clone(struct keyword_uses x) {
    return x;
}
bool keyword_uses_equal(struct keyword_uses a, struct keyword_uses b) {
    return a.items == b.items && a.unread == b.unread;
}
int keyword_uses_compare(struct keyword_uses a, struct keyword_uses b) {
    int order = (a.items > b.items) - (a.items < b.items);
    return order ? order : (a.unread > b.unread) - (a.unread < b.unread);
}
struct style_box_style_box_option style_box_style_box_option_clone(struct style_box_style_box_option x) {
    struct style_box_style_box_option copy = x;
    if (copy.some) copy.value = copy.value ? BOX(style_box_style_clone(copy.value)) : nullptr;
    return copy;
}
bool style_box_style_box_option_equal(struct style_box_style_box_option a, struct style_box_style_box_option b) {
    return a.some == b.some && (!a.some || (a.value == b.value || (a.value && b.value && style_box_style_equal(a.value, b.value))));
}
int style_box_style_box_option_compare(struct style_box_style_box_option a, struct style_box_style_box_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (!a.value || !b.value ? !!a.value - !!b.value : style_box_style_compare(a.value, b.value));
}
struct tree_node tree_node_clone(const struct tree_node *x) {
    struct tree_node copy = *x;
    copy.children = node_key_list_clone(copy.children);
    copy.style = SHARE(copy.style);
    copy.text_style = SHARE(copy.text_style);
    copy.text = SHARE(copy.text);
    copy.refusal = copy.refusal ? BOX(*copy.refusal) : nullptr;
    copy.refusing_children = refusing_children_clone(&copy.refusing_children);
    copy.anonymous = style_box_style_box_option_clone(copy.anonymous);
    return copy;
}
bool tree_node_equal(const struct tree_node *a, const struct tree_node *b) {
    return node_key_option_equal(a->parent, b->parent) && node_key_list_equal(a->children, b->children) && ordinal_equal(a->ordinal, b->ordinal) && (a->style == b->style || (a->style && b->style && style_box_style_equal(a->style, b->style))) && (a->text_style == b->text_style || (a->text_style && b->text_style && style_text_style_equal(a->text_style, b->text_style))) && (a->text == b->text || (a->text && b->text && stored_text_equal(a->text, b->text))) && u32_option_equal(a->paragraph_limit, b->paragraph_limit) && epoch_equal(a->epoch, b->epoch) && epoch_equal(a->style_epoch, b->style_epoch) && subtree_deps_equal(a->deps, b->deps) && subtree_hints_equal(a->hints, b->hints) && a->has_leaf == b->has_leaf && a->unsupported_boxes == b->unsupported_boxes && (a->refusal == b->refusal || (a->refusal && b->refusal && layout_refusal_equal((*a->refusal), (*b->refusal)))) && refusing_children_equal(&a->refusing_children, &b->refusing_children) && keyword_uses_equal(a->keyword_children, b->keyword_children) && style_box_style_box_option_equal(a->anonymous, b->anonymous);
}
int tree_node_compare(const struct tree_node *a, const struct tree_node *b) {
    int order = node_key_option_compare(a->parent, b->parent);
    if (!order) order = node_key_list_compare(a->children, b->children);
    if (!order) order = ordinal_compare(a->ordinal, b->ordinal);
    if (!order) order = (!a->style || !b->style ? !!a->style - !!b->style : style_box_style_compare(a->style, b->style));
    if (!order) order = (!a->text_style || !b->text_style ? !!a->text_style - !!b->text_style : style_text_style_compare(a->text_style, b->text_style));
    if (!order) order = (!a->text || !b->text ? !!a->text - !!b->text : stored_text_compare(a->text, b->text));
    if (!order) order = u32_option_compare(a->paragraph_limit, b->paragraph_limit);
    if (!order) order = epoch_compare(a->epoch, b->epoch);
    if (!order) order = epoch_compare(a->style_epoch, b->style_epoch);
    if (!order) order = subtree_deps_compare(a->deps, b->deps);
    if (!order) order = subtree_hints_compare(a->hints, b->hints);
    if (!order) order = (a->has_leaf > b->has_leaf) - (a->has_leaf < b->has_leaf);
    if (!order) order = (a->unsupported_boxes > b->unsupported_boxes) - (a->unsupported_boxes < b->unsupported_boxes);
    if (!order) order = (!a->refusal || !b->refusal ? !!a->refusal - !!b->refusal : layout_refusal_compare((*a->refusal), (*b->refusal)));
    if (!order) order = refusing_children_compare(&a->refusing_children, &b->refusing_children);
    if (!order) order = keyword_uses_compare(a->keyword_children, b->keyword_children);
    return order ? order : style_box_style_box_option_compare(a->anonymous, b->anonymous);
}
struct stored_text stored_text_clone(const struct stored_text *x) {
    return *x;
}
bool stored_text_equal(const struct stored_text *a, const struct stored_text *b) {
    return slice_equal(a->bytes, b->bytes) && text_version_equal(a->version, b->version) && a->class == b->class;
}
int stored_text_compare(const struct stored_text *a, const struct stored_text *b) {
    int order = slice_compare(a->bytes, b->bytes);
    if (!order) order = text_version_compare(a->version, b->version);
    return order ? order : (a->class > b->class) - (a->class < b->class);
}
struct refusal_walk refusal_walk_clone(const struct refusal_walk *x) {
    return *x;
}
bool refusal_walk_equal(const struct refusal_walk *a, const struct refusal_walk *b) {
    return node_key_option_equal(a->next, b->next) && node_key_bool_pair_option_equal(a->flag, b->flag) && a->old == b->old && a->new == b->new;
}
int refusal_walk_compare(const struct refusal_walk *a, const struct refusal_walk *b) {
    int order = node_key_option_compare(a->next, b->next);
    if (!order) order = node_key_bool_pair_option_compare(a->flag, b->flag);
    if (!order) order = (a->old > b->old) - (a->old < b->old);
    return order ? order : (a->new > b->new) - (a->new < b->new);
}
struct refusal_bits refusal_bits_clone(const struct refusal_bits *x) {
    struct refusal_bits copy = *x;
    copy.words = u64_list_clone(copy.words);
    return copy;
}
bool refusal_bits_equal(const struct refusal_bits *a, const struct refusal_bits *b) {
    return u64_list_equal(a->words, b->words) && a->count == b->count;
}
int refusal_bits_compare(const struct refusal_bits *a, const struct refusal_bits *b) {
    int order = u64_list_compare(a->words, b->words);
    return order ? order : (a->count > b->count) - (a->count < b->count);
}
struct flag_edit flag_edit_clone(const struct flag_edit *x) {
    return *x;
}
bool flag_edit_equal(const struct flag_edit *a, const struct flag_edit *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case FLAG_EDIT_SET:
        return a->set == b->set;
    case FLAG_EDIT_REMOVE:
        return a->remove.first == b->remove.first && a->remove.second == b->remove.second;
    case FLAG_EDIT_TRUNCATE:
        return a->truncate == b->truncate;
    default:
        return true;
    }
}
int flag_edit_compare(const struct flag_edit *a, const struct flag_edit *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FLAG_EDIT_SET: {
        return (a->set > b->set) - (a->set < b->set);
    }
    case FLAG_EDIT_REMOVE: {
        int order = (a->remove.first > b->remove.first) - (a->remove.first < b->remove.first);
        return order ? order : (a->remove.second > b->remove.second) - (a->remove.second < b->remove.second);
    }
    case FLAG_EDIT_TRUNCATE: {
        return (a->truncate > b->truncate) - (a->truncate < b->truncate);
    }
    default:
        return 0;
    }
}
struct word_shift word_shift_clone(const struct word_shift *x) {
    return *x;
}
bool word_shift_equal(const struct word_shift *a, const struct word_shift *b) {
    return a->start == b->start && a->end == b->end && a->up == b->up && a->carry == b->carry && a->written == b->written;
}
int word_shift_compare(const struct word_shift *a, const struct word_shift *b) {
    int order = (a->start > b->start) - (a->start < b->start);
    if (!order) order = (a->end > b->end) - (a->end < b->end);
    if (!order) order = (a->up > b->up) - (a->up < b->up);
    if (!order) order = (a->carry > b->carry) - (a->carry < b->carry);
    return order ? order : (a->written > b->written) - (a->written < b->written);
}
struct word_shift_option word_shift_option_clone(struct word_shift_option x) {
    return x;
}
bool word_shift_option_equal(struct word_shift_option a, struct word_shift_option b) {
    return a.some == b.some && (!a.some || word_shift_equal(&a.value, &b.value));
}
int word_shift_option_compare(struct word_shift_option a, struct word_shift_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return word_shift_compare(&a.value, &b.value);
}
struct bitmap_edit bitmap_edit_clone(const struct bitmap_edit *x) {
    return *x;
}
bool bitmap_edit_equal(const struct bitmap_edit *a, const struct bitmap_edit *b) {
    return flag_edit_equal(&a->flag, &b->flag) && a->extend_to == b->extend_to && word_shift_option_equal(a->shift, b->shift);
}
int bitmap_edit_compare(const struct bitmap_edit *a, const struct bitmap_edit *b) {
    int order = flag_edit_compare(&a->flag, &b->flag);
    if (!order) order = (a->extend_to > b->extend_to) - (a->extend_to < b->extend_to);
    return order ? order : word_shift_option_compare(a->shift, b->shift);
}
struct raw_ops raw_ops_clone(const struct raw_ops *x) {
    return *x;
}
bool raw_ops_equal(const struct raw_ops *a, const struct raw_ops *b) {
    return a->scan == b->scan && a->restart == b->restart;
}
int raw_ops_compare(const struct raw_ops *a, const struct raw_ops *b) {
    int order = 0;
    return order ? order : 0;
}
struct node_key_size_pair_list node_key_size_pair_list_clone(struct node_key_size_pair_list x) {
    struct node_key_size_pair_list copy = COPY(x);
    return copy;
}
bool node_key_size_pair_list_equal(struct node_key_size_pair_list a, struct node_key_size_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_key_size_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int node_key_size_pair_list_compare(struct node_key_size_pair_list a, struct node_key_size_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_key_size_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct raw_cursor raw_cursor_clone(const struct raw_cursor *x) {
    struct raw_cursor copy = *x;
    copy.walk = node_key_size_pair_list_clone(copy.walk);
    copy.text = text_scan_clone(&copy.text);
    return copy;
}
bool raw_cursor_equal(const struct raw_cursor *a, const struct raw_cursor *b) {
    return node_key_size_pair_list_equal(a->walk, b->walk) && (a->ops == b->ops || (a->ops && b->ops && raw_ops_equal(a->ops, b->ops))) && text_scan_equal(&a->text, &b->text);
}
int raw_cursor_compare(const struct raw_cursor *a, const struct raw_cursor *b) {
    int order = node_key_size_pair_list_compare(a->walk, b->walk);
    if (!order) order = (!a->ops || !b->ops ? !!a->ops - !!b->ops : raw_ops_compare(a->ops, b->ops));
    return order ? order : text_scan_compare(&a->text, &b->text);
}
struct children_cursor children_cursor_clone(const struct children_cursor *x) {
    struct children_cursor copy = *x;
    switch (copy.kind) {
    case CHILDREN_CURSOR_MEASURED_NESTED:
        copy.measured_nested = copy.measured_nested ? BOX(node_key_size_pair_list_clone(*copy.measured_nested)) : nullptr;
        break;
    case CHILDREN_CURSOR_RAW:
        copy.raw = copy.raw ? BOX(raw_cursor_clone(copy.raw)) : nullptr;
        break;
    default:
        break;
    }
    return copy;
}
bool children_cursor_equal(const struct children_cursor *a, const struct children_cursor *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CHILDREN_CURSOR_MEASURED:
        return node_key_equal(a->measured.parent, b->measured.parent) && a->measured.index == b->measured.index;
    case CHILDREN_CURSOR_MEASURED_NESTED:
        return (a->measured_nested == b->measured_nested || (a->measured_nested && b->measured_nested && node_key_size_pair_list_equal((*a->measured_nested), (*b->measured_nested))));
    case CHILDREN_CURSOR_RAW_INLINE:
        return node_key_equal(a->raw_inline.parent, b->raw_inline.parent) && a->raw_inline.index == b->raw_inline.index;
    case CHILDREN_CURSOR_RAW:
        return (a->raw == b->raw || (a->raw && b->raw && raw_cursor_equal(a->raw, b->raw)));
    default:
        return true;
    }
}
int children_cursor_compare(const struct children_cursor *a, const struct children_cursor *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CHILDREN_CURSOR_MEASURED: {
        int order = node_key_compare(a->measured.parent, b->measured.parent);
        return order ? order : (a->measured.index > b->measured.index) - (a->measured.index < b->measured.index);
    }
    case CHILDREN_CURSOR_MEASURED_NESTED: {
        return (!a->measured_nested || !b->measured_nested ? !!a->measured_nested - !!b->measured_nested : node_key_size_pair_list_compare((*a->measured_nested), (*b->measured_nested)));
    }
    case CHILDREN_CURSOR_RAW_INLINE: {
        int order = node_key_compare(a->raw_inline.parent, b->raw_inline.parent);
        return order ? order : (a->raw_inline.index > b->raw_inline.index) - (a->raw_inline.index < b->raw_inline.index);
    }
    case CHILDREN_CURSOR_RAW: {
        return (!a->raw || !b->raw ? !!a->raw - !!b->raw : raw_cursor_compare(a->raw, b->raw));
    }
    default:
        return 0;
    }
}
struct box_children box_children_clone(const struct box_children *x) {
    struct box_children copy = *x;
    copy.value = children_cursor_clone(&copy.value);
    return copy;
}
bool box_children_equal(const struct box_children *a, const struct box_children *b) {
    return children_cursor_equal(&a->value, &b->value);
}
int box_children_compare(const struct box_children *a, const struct box_children *b) {
    return children_cursor_compare(&a->value, &b->value);
}
struct bitmap_operation bitmap_operation_clone(const struct bitmap_operation *x) {
    return *x;
}
bool bitmap_operation_equal(const struct bitmap_operation *a, const struct bitmap_operation *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case BITMAP_OPERATION_INSERT:
        return a->insert.first == b->insert.first && a->insert.second == b->insert.second;
    case BITMAP_OPERATION_REMOVE:
        return a->remove.first == b->remove.first && a->remove.second == b->remove.second;
    case BITMAP_OPERATION_MOVE:
        return a->move.x == b->move.x && a->move.y == b->move.y;
    default:
        return true;
    }
}
int bitmap_operation_compare(const struct bitmap_operation *a, const struct bitmap_operation *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case BITMAP_OPERATION_INSERT: {
        int order = (a->insert.first > b->insert.first) - (a->insert.first < b->insert.first);
        return order ? order : (a->insert.second > b->insert.second) - (a->insert.second < b->insert.second);
    }
    case BITMAP_OPERATION_REMOVE: {
        int order = (a->remove.first > b->remove.first) - (a->remove.first < b->remove.first);
        return order ? order : (a->remove.second > b->remove.second) - (a->remove.second < b->remove.second);
    }
    case BITMAP_OPERATION_MOVE: {
        int order = (a->move.x > b->move.x) - (a->move.x < b->move.x);
        return order ? order : (a->move.y > b->move.y) - (a->move.y < b->move.y);
    }
    default:
        return 0;
    }
}
struct inline_transfer inline_transfer_clone(const struct inline_transfer *x) {
    return *x;
}
bool inline_transfer_equal(const struct inline_transfer *a, const struct inline_transfer *b) {
    return layout_unit_option_equal(a->size, b->size) && layout_unit_x2_equal(&a->limits, &b->limits) && a->content_minimum == b->content_minimum;
}
int inline_transfer_compare(const struct inline_transfer *a, const struct inline_transfer *b) {
    int order = layout_unit_option_compare(a->size, b->size);
    if (!order) order = layout_unit_x2_compare(&a->limits, &b->limits);
    return order ? order : (a->content_minimum > b->content_minimum) - (a->content_minimum < b->content_minimum);
}
struct content_block_limits content_block_limits_clone(struct content_block_limits x) {
    return x;
}
bool content_block_limits_equal(struct content_block_limits a, struct content_block_limits b) {
    return a.minimum == b.minimum && a.maximum == b.maximum;
}
int content_block_limits_compare(struct content_block_limits a, struct content_block_limits b) {
    int order = (a.minimum > b.minimum) - (a.minimum < b.minimum);
    return order ? order : (a.maximum > b.maximum) - (a.maximum < b.maximum);
}
struct dependency_walk dependency_walk_clone(const struct dependency_walk *x) {
    return *x;
}
bool dependency_walk_equal(const struct dependency_walk *a, const struct dependency_walk *b) {
    return node_key_option_equal(a->next, b->next) && subtree_deps_equal(a->old, b->old) && subtree_deps_equal(a->new, b->new) && subtree_hints_equal(a->old_h, b->old_h) && subtree_hints_equal(a->new_h, b->new_h);
}
int dependency_walk_compare(const struct dependency_walk *a, const struct dependency_walk *b) {
    int order = node_key_option_compare(a->next, b->next);
    if (!order) order = subtree_deps_compare(a->old, b->old);
    if (!order) order = subtree_deps_compare(a->new, b->new);
    if (!order) order = subtree_hints_compare(a->old_h, b->old_h);
    return order ? order : subtree_hints_compare(a->new_h, b->new_h);
}
struct keyword_walk keyword_walk_clone(const struct keyword_walk *x) {
    return *x;
}
bool keyword_walk_equal(const struct keyword_walk *a, const struct keyword_walk *b) {
    return node_key_option_equal(a->next, b->next) && keyword_uses_equal(a->old, b->old) && keyword_uses_equal(a->new, b->new);
}
int keyword_walk_compare(const struct keyword_walk *a, const struct keyword_walk *b) {
    int order = node_key_option_compare(a->next, b->next);
    if (!order) order = keyword_uses_compare(a->old, b->old);
    return order ? order : keyword_uses_compare(a->new, b->new);
}
struct height_readers height_readers_clone(struct height_readers x) {
    return x;
}
bool height_readers_equal(struct height_readers a, struct height_readers b) {
    return a.own == b.own && a.excuse == b.excuse && a.inside == b.inside && a.counted == b.counted && a.grows == b.grows && a.offset == b.offset;
}
int height_readers_compare(struct height_readers a, struct height_readers b) {
    int order = (a.own > b.own) - (a.own < b.own);
    if (!order) order = (a.excuse > b.excuse) - (a.excuse < b.excuse);
    if (!order) order = (a.inside > b.inside) - (a.inside < b.inside);
    if (!order) order = (a.counted > b.counted) - (a.counted < b.counted);
    if (!order) order = (a.grows > b.grows) - (a.grows < b.grows);
    return order ? order : (a.offset > b.offset) - (a.offset < b.offset);
}
struct layout_refusal_option layout_refusal_option_clone(struct layout_refusal_option x) {
    return x;
}
bool layout_refusal_option_equal(struct layout_refusal_option a, struct layout_refusal_option b) {
    return a.some == b.some && (!a.some || layout_refusal_equal(a.value, b.value));
}
int layout_refusal_option_compare(struct layout_refusal_option a, struct layout_refusal_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_refusal_compare(a.value, b.value);
}
struct shared_style_meta shared_style_meta_clone(const struct shared_style_meta *x) {
    struct shared_style_meta copy = *x;
    copy.style = SHARE(copy.style);
    return copy;
}
bool shared_style_meta_equal(const struct shared_style_meta *a, const struct shared_style_meta *b) {
    return (a->style == b->style || (a->style && b->style && style_box_style_equal(a->style, b->style))) && subtree_deps_equal(a->deps, b->deps) && subtree_hints_equal(a->hints, b->hints) && layout_refusal_option_equal(a->refusal, b->refusal);
}
int shared_style_meta_compare(const struct shared_style_meta *a, const struct shared_style_meta *b) {
    int order = (!a->style || !b->style ? !!a->style - !!b->style : style_box_style_compare(a->style, b->style));
    if (!order) order = subtree_deps_compare(a->deps, b->deps);
    if (!order) order = subtree_hints_compare(a->hints, b->hints);
    return order ? order : layout_refusal_option_compare(a->refusal, b->refusal);
}
struct node_key_bitmap_edit_pair node_key_bitmap_edit_pair_clone(const struct node_key_bitmap_edit_pair *x) {
    return *x;
}
bool node_key_bitmap_edit_pair_equal(const struct node_key_bitmap_edit_pair *a, const struct node_key_bitmap_edit_pair *b) {
    return node_key_equal(a->first, b->first) && bitmap_edit_equal(&a->second, &b->second);
}
int node_key_bitmap_edit_pair_compare(const struct node_key_bitmap_edit_pair *a, const struct node_key_bitmap_edit_pair *b) {
    int order = node_key_compare(a->first, b->first);
    return order ? order : bitmap_edit_compare(&a->second, &b->second);
}
struct node_key_bitmap_edit_pair_option node_key_bitmap_edit_pair_option_clone(struct node_key_bitmap_edit_pair_option x) {
    return x;
}
bool node_key_bitmap_edit_pair_option_equal(struct node_key_bitmap_edit_pair_option a, struct node_key_bitmap_edit_pair_option b) {
    return a.some == b.some && (!a.some || node_key_bitmap_edit_pair_equal(&a.value, &b.value));
}
int node_key_bitmap_edit_pair_option_compare(struct node_key_bitmap_edit_pair_option a, struct node_key_bitmap_edit_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return node_key_bitmap_edit_pair_compare(&a.value, &b.value);
}
struct ancestor_undo ancestor_undo_clone(const struct ancestor_undo *x) {
    return *x;
}
bool ancestor_undo_equal(const struct ancestor_undo *a, const struct ancestor_undo *b) {
    return node_key_bitmap_edit_pair_option_equal(a->bitmap, b->bitmap) && refusal_walk_equal(&a->refusal, &b->refusal) && dependency_walk_equal(&a->deps, &b->deps) && keyword_walk_equal(&a->keywords, &b->keywords);
}
int ancestor_undo_compare(const struct ancestor_undo *a, const struct ancestor_undo *b) {
    int order = node_key_bitmap_edit_pair_option_compare(a->bitmap, b->bitmap);
    if (!order) order = refusal_walk_compare(&a->refusal, &b->refusal);
    if (!order) order = dependency_walk_compare(&a->deps, &b->deps);
    return order ? order : keyword_walk_compare(&a->keywords, &b->keywords);
}
struct node_key_epoch_pair node_key_epoch_pair_clone(struct node_key_epoch_pair x) {
    return x;
}
bool node_key_epoch_pair_equal(struct node_key_epoch_pair a, struct node_key_epoch_pair b) {
    return node_key_equal(a.first, b.first) && epoch_equal(a.second, b.second);
}
int node_key_epoch_pair_compare(struct node_key_epoch_pair a, struct node_key_epoch_pair b) {
    int order = node_key_compare(a.first, b.first);
    return order ? order : epoch_compare(a.second, b.second);
}
struct node_key_epoch_pair_option node_key_epoch_pair_option_clone(struct node_key_epoch_pair_option x) {
    return x;
}
bool node_key_epoch_pair_option_equal(struct node_key_epoch_pair_option a, struct node_key_epoch_pair_option b) {
    return a.some == b.some && (!a.some || node_key_epoch_pair_equal(a.value, b.value));
}
int node_key_epoch_pair_option_compare(struct node_key_epoch_pair_option a, struct node_key_epoch_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return node_key_epoch_pair_compare(a.value, b.value);
}
struct node_fields_snapshot node_fields_snapshot_clone(const struct node_fields_snapshot *x) {
    struct node_fields_snapshot copy = *x;
    copy.style = SHARE(copy.style);
    copy.text_style = SHARE(copy.text_style);
    copy.text = SHARE(copy.text);
    return copy;
}
bool node_fields_snapshot_equal(const struct node_fields_snapshot *a, const struct node_fields_snapshot *b) {
    return (a->style == b->style || (a->style && b->style && style_box_style_equal(a->style, b->style))) && (a->text_style == b->text_style || (a->text_style && b->text_style && style_text_style_equal(a->text_style, b->text_style))) && (a->text == b->text || (a->text && b->text && stored_text_equal(a->text, b->text))) && layout_refusal_option_equal(a->refusal, b->refusal) && u32_option_equal(a->paragraph_limit, b->paragraph_limit) && epoch_equal(a->epoch, b->epoch) && epoch_equal(a->style_epoch, b->style_epoch) && a->has_leaf == b->has_leaf && node_key_epoch_pair_option_equal(a->parent_epoch, b->parent_epoch);
}
int node_fields_snapshot_compare(const struct node_fields_snapshot *a, const struct node_fields_snapshot *b) {
    int order = (!a->style || !b->style ? !!a->style - !!b->style : style_box_style_compare(a->style, b->style));
    if (!order) order = (!a->text_style || !b->text_style ? !!a->text_style - !!b->text_style : style_text_style_compare(a->text_style, b->text_style));
    if (!order) order = (!a->text || !b->text ? !!a->text - !!b->text : stored_text_compare(a->text, b->text));
    if (!order) order = layout_refusal_option_compare(a->refusal, b->refusal);
    if (!order) order = u32_option_compare(a->paragraph_limit, b->paragraph_limit);
    if (!order) order = epoch_compare(a->epoch, b->epoch);
    if (!order) order = epoch_compare(a->style_epoch, b->style_epoch);
    if (!order) order = (a->has_leaf > b->has_leaf) - (a->has_leaf < b->has_leaf);
    return order ? order : node_key_epoch_pair_option_compare(a->parent_epoch, b->parent_epoch);
}
struct text_indent text_indent_clone(struct text_indent x) {
    return x;
}
bool text_indent_equal(struct text_indent a, struct text_indent b) {
    return length_value_equal(a.amount, b.amount) && a.hanging == b.hanging && a.each_line == b.each_line;
}
int text_indent_compare(struct text_indent a, struct text_indent b) {
    int order = length_value_compare(a.amount, b.amount);
    if (!order) order = (a.hanging > b.hanging) - (a.hanging < b.hanging);
    return order ? order : (a.each_line > b.each_line) - (a.each_line < b.each_line);
}
struct tab_size tab_size_clone(struct tab_size x) {
    return x;
}
bool tab_size_equal(struct tab_size a, struct tab_size b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case TAB_SIZE_SPACES:
        return a.spaces == b.spaces;
    case TAB_SIZE_LENGTH:
        return layout_unit_equal(a.length, b.length);
    default:
        return true;
    }
}
int tab_size_compare(struct tab_size a, struct tab_size b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case TAB_SIZE_SPACES: {
        return (a.spaces > b.spaces) - (a.spaces < b.spaces);
    }
    case TAB_SIZE_LENGTH: {
        return layout_unit_compare(a.length, b.length);
    }
    default:
        return 0;
    }
}
struct style_forms_text_transform style_forms_text_transform_clone(struct style_forms_text_transform x) {
    return x;
}
bool style_forms_text_transform_equal(struct style_forms_text_transform a, struct style_forms_text_transform b) {
    return a.case_ == b.case_ && a.full_width == b.full_width && a.full_size_kana == b.full_size_kana;
}
int style_forms_text_transform_compare(struct style_forms_text_transform a, struct style_forms_text_transform b) {
    int order = (a.case_ > b.case_) - (a.case_ < b.case_);
    if (!order) order = (a.full_width > b.full_width) - (a.full_width < b.full_width);
    return order ? order : (a.full_size_kana > b.full_size_kana) - (a.full_size_kana < b.full_size_kana);
}
struct tab_size_option tab_size_option_clone(struct tab_size_option x) {
    return x;
}
bool tab_size_option_equal(struct tab_size_option a, struct tab_size_option b) {
    return a.some == b.some && (!a.some || tab_size_equal(a.value, b.value));
}
int tab_size_option_compare(struct tab_size_option a, struct tab_size_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return tab_size_compare(a.value, b.value);
}
struct text_properties text_properties_clone(const struct text_properties *x) {
    return *x;
}
bool text_properties_equal(const struct text_properties *a, const struct text_properties *b) {
    return text_indent_equal(a->indent, b->indent) && tab_size_option_equal(a->tab_size, b->tab_size) && style_forms_text_transform_equal(a->transform, b->transform) && f32_option_equal(a->line_height_number, b->line_height_number);
}
int text_properties_compare(const struct text_properties *a, const struct text_properties *b) {
    int order = text_indent_compare(a->indent, b->indent);
    if (!order) order = tab_size_option_compare(a->tab_size, b->tab_size);
    if (!order) order = style_forms_text_transform_compare(a->transform, b->transform);
    return order ? order : f32_option_compare(a->line_height_number, b->line_height_number);
}
struct text_properties text_properties_default(void) {
    return (struct text_properties){.indent = text_indent_default()};
}
struct stored_text_properties stored_text_properties_clone(const struct stored_text_properties *x) {
    return *x;
}
bool stored_text_properties_equal(const struct stored_text_properties *a, const struct stored_text_properties *b) {
    return text_properties_equal(&a->values, &b->values) && a->check == b->check;
}
int stored_text_properties_compare(const struct stored_text_properties *a, const struct stored_text_properties *b) {
    int order = text_properties_compare(&a->values, &b->values);
    return order ? order : 0;
}
struct node_key_size_pair node_key_size_pair_clone(struct node_key_size_pair x) {
    return x;
}
bool node_key_size_pair_equal(struct node_key_size_pair a, struct node_key_size_pair b) {
    return node_key_equal(a.first, b.first) && a.second == b.second;
}
int node_key_size_pair_compare(struct node_key_size_pair a, struct node_key_size_pair b) {
    int order = node_key_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct node_key_u32_pair_size_map node_key_u32_pair_size_map_clone(struct node_key_u32_pair_size_map x) {
    struct node_key_u32_pair_size_map copy = COPY(x);
    return copy;
}
bool node_key_u32_pair_size_map_equal(struct node_key_u32_pair_size_map a, struct node_key_u32_pair_size_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_key_u32_pair_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int node_key_u32_pair_size_map_compare(struct node_key_u32_pair_size_map a, struct node_key_u32_pair_size_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_key_u32_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct style_text_style_list style_text_style_list_clone(struct style_text_style_list x) {
    struct style_text_style_list copy = COPY(x);
    EACH (item, copy) *item = style_text_style_clone(item);
    return copy;
}
bool style_text_style_list_equal(struct style_text_style_list a, struct style_text_style_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(style_text_style_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int style_text_style_list_compare(struct style_text_style_list a, struct style_text_style_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = style_text_style_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct writing_option writing_option_clone(struct writing_option x) {
    return x;
}
bool writing_option_equal(struct writing_option a, struct writing_option b) {
    return a.some == b.some && (!a.some || writing_equal(a.value, b.value));
}
int writing_option_compare(struct writing_option a, struct writing_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return writing_compare(a.value, b.value);
}
struct dir_node_list dir_node_list_clone(struct dir_node_list x) {
    struct dir_node_list copy = COPY(x);
    return copy;
}
bool dir_node_list_equal(struct dir_node_list a, struct dir_node_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(dir_node_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int dir_node_list_compare(struct dir_node_list a, struct dir_node_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = dir_node_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct fragment_u32_pair fragment_u32_pair_clone(const struct fragment_u32_pair *x) {
    struct fragment_u32_pair copy = *x;
    copy.first = fragment_clone(&copy.first);
    return copy;
}
bool fragment_u32_pair_equal(const struct fragment_u32_pair *a, const struct fragment_u32_pair *b) {
    return fragment_equal(&a->first, &b->first) && a->second == b->second;
}
int fragment_u32_pair_compare(const struct fragment_u32_pair *a, const struct fragment_u32_pair *b) {
    int order = fragment_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct fragment_u32_pair_option fragment_u32_pair_option_clone(struct fragment_u32_pair_option x) {
    struct fragment_u32_pair_option copy = x;
    if (copy.some) copy.value = fragment_u32_pair_clone(&copy.value);
    return copy;
}
bool fragment_u32_pair_option_equal(struct fragment_u32_pair_option a, struct fragment_u32_pair_option b) {
    return a.some == b.some && (!a.some || fragment_u32_pair_equal(&a.value, &b.value));
}
int fragment_u32_pair_option_compare(struct fragment_u32_pair_option a, struct fragment_u32_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fragment_u32_pair_compare(&a.value, &b.value);
}
struct out_of_flow_list out_of_flow_list_clone(struct out_of_flow_list x) {
    struct out_of_flow_list copy = COPY(x);
    return copy;
}
bool out_of_flow_list_equal(struct out_of_flow_list a, struct out_of_flow_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(out_of_flow_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int out_of_flow_list_compare(struct out_of_flow_list a, struct out_of_flow_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = out_of_flow_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_constraint_space_size_triple u64_constraint_space_size_triple_clone(const struct u64_constraint_space_size_triple *x) {
    return *x;
}
bool u64_constraint_space_size_triple_equal(const struct u64_constraint_space_size_triple *a, const struct u64_constraint_space_size_triple *b) {
    return a->first == b->first && constraint_space_equal(&a->second, &b->second) && a->third == b->third;
}
int u64_constraint_space_size_triple_compare(const struct u64_constraint_space_size_triple *a, const struct u64_constraint_space_size_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = constraint_space_compare(&a->second, &b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct u64_constraint_space_size_triple_option u64_constraint_space_size_triple_option_clone(struct u64_constraint_space_size_triple_option x) {
    return x;
}
bool u64_constraint_space_size_triple_option_equal(struct u64_constraint_space_size_triple_option a, struct u64_constraint_space_size_triple_option b) {
    return a.some == b.some && (!a.some || u64_constraint_space_size_triple_equal(&a.value, &b.value));
}
int u64_constraint_space_size_triple_option_compare(struct u64_constraint_space_size_triple_option a, struct u64_constraint_space_size_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_constraint_space_size_triple_compare(&a.value, &b.value);
}
struct u64_exclusion_space_size_triple u64_exclusion_space_size_triple_clone(const struct u64_exclusion_space_size_triple *x) {
    struct u64_exclusion_space_size_triple copy = *x;
    copy.second = exclusion_space_clone(&copy.second);
    return copy;
}
bool u64_exclusion_space_size_triple_equal(const struct u64_exclusion_space_size_triple *a, const struct u64_exclusion_space_size_triple *b) {
    return a->first == b->first && exclusion_space_equal(&a->second, &b->second) && a->third == b->third;
}
int u64_exclusion_space_size_triple_compare(const struct u64_exclusion_space_size_triple *a, const struct u64_exclusion_space_size_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = exclusion_space_compare(&a->second, &b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct u64_exclusion_space_size_triple_option u64_exclusion_space_size_triple_option_clone(struct u64_exclusion_space_size_triple_option x) {
    struct u64_exclusion_space_size_triple_option copy = x;
    if (copy.some) copy.value = u64_exclusion_space_size_triple_clone(&copy.value);
    return copy;
}
bool u64_exclusion_space_size_triple_option_equal(struct u64_exclusion_space_size_triple_option a, struct u64_exclusion_space_size_triple_option b) {
    return a.some == b.some && (!a.some || u64_exclusion_space_size_triple_equal(&a.value, &b.value));
}
int u64_exclusion_space_size_triple_option_compare(struct u64_exclusion_space_size_triple_option a, struct u64_exclusion_space_size_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_exclusion_space_size_triple_compare(&a.value, &b.value);
}
struct column_record_option column_record_option_clone(struct column_record_option x) {
    struct column_record_option copy = x;
    if (copy.some) copy.value = column_record_clone(&copy.value);
    return copy;
}
bool column_record_option_equal(struct column_record_option a, struct column_record_option b) {
    return a.some == b.some && (!a.some || column_record_equal(&a.value, &b.value));
}
int column_record_option_compare(struct column_record_option a, struct column_record_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return column_record_compare(&a.value, &b.value);
}
struct lane_item_record_list lane_item_record_list_clone(struct lane_item_record_list x) {
    struct lane_item_record_list copy = COPY(x);
    return copy;
}
bool lane_item_record_list_equal(struct lane_item_record_list a, struct lane_item_record_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(lane_item_record_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int lane_item_record_list_compare(struct lane_item_record_list a, struct lane_item_record_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = lane_item_record_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct shape_failure_option shape_failure_option_clone(struct shape_failure_option x) {
    return x;
}
bool shape_failure_option_equal(struct shape_failure_option a, struct shape_failure_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int shape_failure_option_compare(struct shape_failure_option a, struct shape_failure_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct font_metrics_list font_metrics_list_clone(struct font_metrics_list x) {
    struct font_metrics_list copy = COPY(x);
    return copy;
}
bool font_metrics_list_equal(struct font_metrics_list a, struct font_metrics_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(font_metrics_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int font_metrics_list_compare(struct font_metrics_list a, struct font_metrics_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = font_metrics_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct segmentation_list segmentation_list_clone(struct segmentation_list x) {
    struct segmentation_list copy = COPY(x);
    EACH (item, copy) *item = segmentation_clone(item);
    return copy;
}
bool segmentation_list_equal(struct segmentation_list a, struct segmentation_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(segmentation_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int segmentation_list_compare(struct segmentation_list a, struct segmentation_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = segmentation_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct node_key_u32_pair_set node_key_u32_pair_set_clone(struct node_key_u32_pair_set x) {
    struct node_key_u32_pair_set copy = COPY(x);
    return copy;
}
bool node_key_u32_pair_set_equal(struct node_key_u32_pair_set a, struct node_key_u32_pair_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_key_u32_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int node_key_u32_pair_set_compare(struct node_key_u32_pair_set a, struct node_key_u32_pair_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_key_u32_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct live_job_simple_tree_layout_releases_option live_job_simple_tree_layout_releases_option_clone(struct live_job_simple_tree_layout_releases_option x) {
    struct live_job_simple_tree_layout_releases_option copy = x;
    if (copy.some) copy.value = live_job_simple_tree_layout_releases_clone(&copy.value);
    return copy;
}
bool live_job_simple_tree_layout_releases_option_equal(struct live_job_simple_tree_layout_releases_option a, struct live_job_simple_tree_layout_releases_option b) {
    return a.some == b.some && (!a.some || live_job_simple_tree_layout_releases_equal(&a.value, &b.value));
}
int live_job_simple_tree_layout_releases_option_compare(struct live_job_simple_tree_layout_releases_option a, struct live_job_simple_tree_layout_releases_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return live_job_simple_tree_layout_releases_compare(&a.value, &b.value);
}
struct measure_leaf_mut_option measure_leaf_mut_option_clone(struct measure_leaf_mut_option x) {
    return x;
}
bool measure_leaf_mut_option_equal(struct measure_leaf_mut_option a, struct measure_leaf_mut_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int measure_leaf_mut_option_compare(struct measure_leaf_mut_option a, struct measure_leaf_mut_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return 0;
}
struct u32_tree_node_box_pair u32_tree_node_box_pair_clone(const struct u32_tree_node_box_pair *x) {
    struct u32_tree_node_box_pair copy = *x;
    copy.second = copy.second ? BOX(tree_node_clone(copy.second)) : nullptr;
    return copy;
}
bool u32_tree_node_box_pair_equal(const struct u32_tree_node_box_pair *a, const struct u32_tree_node_box_pair *b) {
    return a->first == b->first && (a->second == b->second || (a->second && b->second && tree_node_equal(a->second, b->second)));
}
int u32_tree_node_box_pair_compare(const struct u32_tree_node_box_pair *a, const struct u32_tree_node_box_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : (!a->second || !b->second ? !!a->second - !!b->second : tree_node_compare(a->second, b->second));
}
struct grid_track_size_grid_track_size_pair grid_track_size_grid_track_size_pair_clone(const struct grid_track_size_grid_track_size_pair *x) {
    struct grid_track_size_grid_track_size_pair copy = *x;
    copy.first = grid_track_size_clone(&copy.first);
    copy.second = grid_track_size_clone(&copy.second);
    return copy;
}
bool grid_track_size_grid_track_size_pair_equal(const struct grid_track_size_grid_track_size_pair *a, const struct grid_track_size_grid_track_size_pair *b) {
    return grid_track_size_equal(&a->first, &b->first) && grid_track_size_equal(&a->second, &b->second);
}
int grid_track_size_grid_track_size_pair_compare(const struct grid_track_size_grid_track_size_pair *a, const struct grid_track_size_grid_track_size_pair *b) {
    int order = grid_track_size_compare(&a->first, &b->first);
    return order ? order : grid_track_size_compare(&a->second, &b->second);
}
struct pages_mark_list pages_mark_list_clone(struct pages_mark_list x) {
    struct pages_mark_list copy = COPY(x);
    return copy;
}
bool pages_mark_list_equal(struct pages_mark_list a, struct pages_mark_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(pages_mark_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int pages_mark_list_compare(struct pages_mark_list a, struct pages_mark_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = pages_mark_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct node_cache_option node_cache_option_clone(struct node_cache_option x) {
    struct node_cache_option copy = x;
    if (copy.some) copy.value = node_cache_clone(&copy.value);
    return copy;
}
bool node_cache_option_equal(struct node_cache_option a, struct node_cache_option b) {
    return a.some == b.some && (!a.some || node_cache_equal(&a.value, &b.value));
}
int node_cache_option_compare(struct node_cache_option a, struct node_cache_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return node_cache_compare(&a.value, &b.value);
}
struct leaf_memo_option leaf_memo_option_clone(struct leaf_memo_option x) {
    return x;
}
bool leaf_memo_option_equal(struct leaf_memo_option a, struct leaf_memo_option b) {
    return a.some == b.some && (!a.some || leaf_memo_equal(&a.value, &b.value));
}
int leaf_memo_option_compare(struct leaf_memo_option a, struct leaf_memo_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return leaf_memo_compare(&a.value, &b.value);
}
struct node_key_node_cache_option_leaf_memo_option_triple node_key_node_cache_option_leaf_memo_option_triple_clone(const struct node_key_node_cache_option_leaf_memo_option_triple *x) {
    struct node_key_node_cache_option_leaf_memo_option_triple copy = *x;
    copy.second = node_cache_option_clone(copy.second);
    return copy;
}
bool node_key_node_cache_option_leaf_memo_option_triple_equal(const struct node_key_node_cache_option_leaf_memo_option_triple *a, const struct node_key_node_cache_option_leaf_memo_option_triple *b) {
    return node_key_equal(a->first, b->first) && node_cache_option_equal(a->second, b->second) && leaf_memo_option_equal(a->third, b->third);
}
int node_key_node_cache_option_leaf_memo_option_triple_compare(const struct node_key_node_cache_option_leaf_memo_option_triple *a, const struct node_key_node_cache_option_leaf_memo_option_triple *b) {
    int order = node_key_compare(a->first, b->first);
    if (!order) order = node_cache_option_compare(a->second, b->second);
    return order ? order : leaf_memo_option_compare(a->third, b->third);
}
struct node_key_epoch_ordinal_triple node_key_epoch_ordinal_triple_clone(struct node_key_epoch_ordinal_triple x) {
    return x;
}
bool node_key_epoch_ordinal_triple_equal(struct node_key_epoch_ordinal_triple a, struct node_key_epoch_ordinal_triple b) {
    return node_key_equal(a.first, b.first) && epoch_equal(a.second, b.second) && ordinal_equal(a.third, b.third);
}
int node_key_epoch_ordinal_triple_compare(struct node_key_epoch_ordinal_triple a, struct node_key_epoch_ordinal_triple b) {
    int order = node_key_compare(a.first, b.first);
    if (!order) order = epoch_compare(a.second, b.second);
    return order ? order : ordinal_compare(a.third, b.third);
}
struct fragment_id_node_key_list_pair fragment_id_node_key_list_pair_clone(const struct fragment_id_node_key_list_pair *x) {
    struct fragment_id_node_key_list_pair copy = *x;
    copy.second = node_key_list_clone(copy.second);
    return copy;
}
bool fragment_id_node_key_list_pair_equal(const struct fragment_id_node_key_list_pair *a, const struct fragment_id_node_key_list_pair *b) {
    return fragment_id_equal(a->first, b->first) && node_key_list_equal(a->second, b->second);
}
int fragment_id_node_key_list_pair_compare(const struct fragment_id_node_key_list_pair *a, const struct fragment_id_node_key_list_pair *b) {
    int order = fragment_id_compare(a->first, b->first);
    return order ? order : node_key_list_compare(a->second, b->second);
}
struct node_key_node_key_list_pair node_key_node_key_list_pair_clone(const struct node_key_node_key_list_pair *x) {
    struct node_key_node_key_list_pair copy = *x;
    copy.second = node_key_list_clone(copy.second);
    return copy;
}
bool node_key_node_key_list_pair_equal(const struct node_key_node_key_list_pair *a, const struct node_key_node_key_list_pair *b) {
    return node_key_equal(a->first, b->first) && node_key_list_equal(a->second, b->second);
}
int node_key_node_key_list_pair_compare(const struct node_key_node_key_list_pair *a, const struct node_key_node_key_list_pair *b) {
    int order = node_key_compare(a->first, b->first);
    return order ? order : node_key_list_compare(a->second, b->second);
}
struct size_node_key_pair size_node_key_pair_clone(struct size_node_key_pair x) {
    return x;
}
bool size_node_key_pair_equal(struct size_node_key_pair a, struct size_node_key_pair b) {
    return a.first == b.first && node_key_equal(a.second, b.second);
}
int size_node_key_pair_compare(struct size_node_key_pair a, struct size_node_key_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : node_key_compare(a.second, b.second);
}
struct epoch_u64_u8_triple epoch_u64_u8_triple_clone(struct epoch_u64_u8_triple x) {
    return x;
}
bool epoch_u64_u8_triple_equal(struct epoch_u64_u8_triple a, struct epoch_u64_u8_triple b) {
    return epoch_equal(a.first, b.first) && a.second == b.second && a.third == b.third;
}
int epoch_u64_u8_triple_compare(struct epoch_u64_u8_triple a, struct epoch_u64_u8_triple b) {
    int order = epoch_compare(a.first, b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct epoch_u64_u8_triple_option epoch_u64_u8_triple_option_clone(struct epoch_u64_u8_triple_option x) {
    return x;
}
bool epoch_u64_u8_triple_option_equal(struct epoch_u64_u8_triple_option a, struct epoch_u64_u8_triple_option b) {
    return a.some == b.some && (!a.some || epoch_u64_u8_triple_equal(a.value, b.value));
}
int epoch_u64_u8_triple_option_compare(struct epoch_u64_u8_triple_option a, struct epoch_u64_u8_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return epoch_u64_u8_triple_compare(a.value, b.value);
}
struct bookmark_option bookmark_option_clone(struct bookmark_option x) {
    struct bookmark_option copy = x;
    if (copy.some) copy.value = bookmark_clone(&copy.value);
    return copy;
}
bool bookmark_option_equal(struct bookmark_option a, struct bookmark_option b) {
    return a.some == b.some && (!a.some || bookmark_equal(&a.value, &b.value));
}
int bookmark_option_compare(struct bookmark_option a, struct bookmark_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bookmark_compare(&a.value, &b.value);
}
struct slice_text_version_option_text_source_id_ref_triple slice_text_version_option_text_source_id_ref_triple_clone(const struct slice_text_version_option_text_source_id_ref_triple *x) {
    return *x;
}
bool slice_text_version_option_text_source_id_ref_triple_equal(const struct slice_text_version_option_text_source_id_ref_triple *a, const struct slice_text_version_option_text_source_id_ref_triple *b) {
    return slice_equal(a->first, b->first) && text_version_option_equal(a->second, b->second) && (a->third == b->third || (a->third && b->third && text_source_id_equal(a->third, b->third)));
}
int slice_text_version_option_text_source_id_ref_triple_compare(const struct slice_text_version_option_text_source_id_ref_triple *a, const struct slice_text_version_option_text_source_id_ref_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = text_version_option_compare(a->second, b->second);
    return order ? order : (!a->third || !b->third ? !!a->third - !!b->third : text_source_id_compare(a->third, b->third));
}
struct fragment_id_node_key_list_pair_option fragment_id_node_key_list_pair_option_clone(struct fragment_id_node_key_list_pair_option x) {
    struct fragment_id_node_key_list_pair_option copy = x;
    if (copy.some) copy.value = fragment_id_node_key_list_pair_clone(&copy.value);
    return copy;
}
bool fragment_id_node_key_list_pair_option_equal(struct fragment_id_node_key_list_pair_option a, struct fragment_id_node_key_list_pair_option b) {
    return a.some == b.some && (!a.some || fragment_id_node_key_list_pair_equal(&a.value, &b.value));
}
int fragment_id_node_key_list_pair_option_compare(struct fragment_id_node_key_list_pair_option a, struct fragment_id_node_key_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fragment_id_node_key_list_pair_compare(&a.value, &b.value);
}
struct declined_option declined_option_clone(struct declined_option x) {
    return x;
}
bool declined_option_equal(struct declined_option a, struct declined_option b) {
    return a.some == b.some && (!a.some || declined_equal(a.value, b.value));
}
int declined_option_compare(struct declined_option a, struct declined_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return declined_compare(a.value, b.value);
}
struct job_work_box_list job_work_box_list_clone(struct job_work_box_list x) {
    struct job_work_box_list copy = COPY(x);
    EACH (item, copy) *item = (*item) ? BOX(job_work_clone((*item))) : nullptr;
    return copy;
}
bool job_work_box_list_equal(struct job_work_box_list a, struct job_work_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && job_work_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int job_work_box_list_compare(struct job_work_box_list a, struct job_work_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : job_work_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct shaped_run_shared_shape_failure_result shaped_run_shared_shape_failure_result_clone(const struct shaped_run_shared_shape_failure_result *x) {
    struct shaped_run_shared_shape_failure_result copy = *x;
    if (copy.ok) copy.value = SHARE(copy.value);
    return copy;
}
bool shaped_run_shared_shape_failure_result_equal(const struct shaped_run_shared_shape_failure_result *a, const struct shaped_run_shared_shape_failure_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? (a->value == b->value || (a->value && b->value && shaped_run_equal(a->value, b->value))) : a->error == b->error;
}
int shaped_run_shared_shape_failure_result_compare(const struct shaped_run_shared_shape_failure_result *a, const struct shaped_run_shared_shape_failure_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? (!a->value || !b->value ? !!a->value - !!b->value : shaped_run_compare(a->value, b->value)) : (a->error > b->error) - (a->error < b->error);
}
struct node_key_u32_pair_receipt_edge_pair node_key_u32_pair_receipt_edge_pair_clone(const struct node_key_u32_pair_receipt_edge_pair *x) {
    return *x;
}
bool node_key_u32_pair_receipt_edge_pair_equal(const struct node_key_u32_pair_receipt_edge_pair *a, const struct node_key_u32_pair_receipt_edge_pair *b) {
    return node_key_u32_pair_equal(a->first, b->first) && receipt_edge_equal(&a->second, &b->second);
}
int node_key_u32_pair_receipt_edge_pair_compare(const struct node_key_u32_pair_receipt_edge_pair *a, const struct node_key_u32_pair_receipt_edge_pair *b) {
    int order = node_key_u32_pair_compare(a->first, b->first);
    return order ? order : receipt_edge_compare(&a->second, &b->second);
}
struct receipt_edge_option receipt_edge_option_clone(struct receipt_edge_option x) {
    return x;
}
bool receipt_edge_option_equal(struct receipt_edge_option a, struct receipt_edge_option b) {
    return a.some == b.some && (!a.some || receipt_edge_equal(&a.value, &b.value));
}
int receipt_edge_option_compare(struct receipt_edge_option a, struct receipt_edge_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return receipt_edge_compare(&a.value, &b.value);
}
struct fragment_id_node_key_u32_pair_pair fragment_id_node_key_u32_pair_pair_clone(struct fragment_id_node_key_u32_pair_pair x) {
    return x;
}
bool fragment_id_node_key_u32_pair_pair_equal(struct fragment_id_node_key_u32_pair_pair a, struct fragment_id_node_key_u32_pair_pair b) {
    return fragment_id_equal(a.first, b.first) && node_key_u32_pair_equal(a.second, b.second);
}
int fragment_id_node_key_u32_pair_pair_compare(struct fragment_id_node_key_u32_pair_pair a, struct fragment_id_node_key_u32_pair_pair b) {
    int order = fragment_id_compare(a.first, b.first);
    return order ? order : node_key_u32_pair_compare(a.second, b.second);
}
struct bool_min_max_sizes_pair bool_min_max_sizes_pair_clone(struct bool_min_max_sizes_pair x) {
    return x;
}
bool bool_min_max_sizes_pair_equal(struct bool_min_max_sizes_pair a, struct bool_min_max_sizes_pair b) {
    return a.first == b.first && min_max_sizes_equal(a.second, b.second);
}
int bool_min_max_sizes_pair_compare(struct bool_min_max_sizes_pair a, struct bool_min_max_sizes_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : min_max_sizes_compare(a.second, b.second);
}
struct bool_min_max_sizes_pair_option bool_min_max_sizes_pair_option_clone(struct bool_min_max_sizes_pair_option x) {
    return x;
}
bool bool_min_max_sizes_pair_option_equal(struct bool_min_max_sizes_pair_option a, struct bool_min_max_sizes_pair_option b) {
    return a.some == b.some && (!a.some || bool_min_max_sizes_pair_equal(a.value, b.value));
}
int bool_min_max_sizes_pair_option_compare(struct bool_min_max_sizes_pair_option a, struct bool_min_max_sizes_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bool_min_max_sizes_pair_compare(a.value, b.value);
}
struct u32_bool_min_max_sizes_pair_option_pair u32_bool_min_max_sizes_pair_option_pair_clone(struct u32_bool_min_max_sizes_pair_option_pair x) {
    return x;
}
bool u32_bool_min_max_sizes_pair_option_pair_equal(struct u32_bool_min_max_sizes_pair_option_pair a, struct u32_bool_min_max_sizes_pair_option_pair b) {
    return a.first == b.first && bool_min_max_sizes_pair_option_equal(a.second, b.second);
}
int u32_bool_min_max_sizes_pair_option_pair_compare(struct u32_bool_min_max_sizes_pair_option_pair a, struct u32_bool_min_max_sizes_pair_option_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : bool_min_max_sizes_pair_option_compare(a.second, b.second);
}
struct u32_bool_min_max_sizes_pair_option_pair_option u32_bool_min_max_sizes_pair_option_pair_option_clone(struct u32_bool_min_max_sizes_pair_option_pair_option x) {
    return x;
}
bool u32_bool_min_max_sizes_pair_option_pair_option_equal(struct u32_bool_min_max_sizes_pair_option_pair_option a, struct u32_bool_min_max_sizes_pair_option_pair_option b) {
    return a.some == b.some && (!a.some || u32_bool_min_max_sizes_pair_option_pair_equal(a.value, b.value));
}
int u32_bool_min_max_sizes_pair_option_pair_option_compare(struct u32_bool_min_max_sizes_pair_option_pair_option a, struct u32_bool_min_max_sizes_pair_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_bool_min_max_sizes_pair_option_pair_compare(a.value, b.value);
}
struct node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple_clone(const struct node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple *x) {
    struct node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple copy = *x;
    copy.fourth = copy.fourth ? BOX(*copy.fourth) : nullptr;
    return copy;
}
bool node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple_equal(const struct node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple *a, const struct node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple *b) {
    return node_key_equal(a->first, b->first) && fragment_id_equal(a->second, b->second) && a->third == b->third && (a->fourth == b->fourth || (a->fourth && b->fourth && scroll_content_baselines_pair_equal(a->fourth, b->fourth)));
}
int node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple_compare(const struct node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple *a, const struct node_key_fragment_id_u64_scroll_content_baselines_pair_box_tuple *b) {
    int order = node_key_compare(a->first, b->first);
    if (!order) order = fragment_id_compare(a->second, b->second);
    if (!order) order = (a->third > b->third) - (a->third < b->third);
    return order ? order : (!a->fourth || !b->fourth ? !!a->fourth - !!b->fourth : scroll_content_baselines_pair_compare(a->fourth, b->fourth));
}
struct scroll_content_baselines_pair scroll_content_baselines_pair_clone(const struct scroll_content_baselines_pair *x) {
    return *x;
}
bool scroll_content_baselines_pair_equal(const struct scroll_content_baselines_pair *a, const struct scroll_content_baselines_pair *b) {
    return scroll_content_equal(a->first, b->first) && baselines_equal(a->second, b->second);
}
int scroll_content_baselines_pair_compare(const struct scroll_content_baselines_pair *a, const struct scroll_content_baselines_pair *b) {
    int order = scroll_content_compare(a->first, b->first);
    return order ? order : baselines_compare(a->second, b->second);
}
struct node_key_fragment_id_pair node_key_fragment_id_pair_clone(struct node_key_fragment_id_pair x) {
    return x;
}
bool node_key_fragment_id_pair_equal(struct node_key_fragment_id_pair a, struct node_key_fragment_id_pair b) {
    return node_key_equal(a.first, b.first) && fragment_id_equal(a.second, b.second);
}
int node_key_fragment_id_pair_compare(struct node_key_fragment_id_pair a, struct node_key_fragment_id_pair b) {
    int order = node_key_compare(a.first, b.first);
    return order ? order : fragment_id_compare(a.second, b.second);
}
struct fragment_id_u64_pair fragment_id_u64_pair_clone(struct fragment_id_u64_pair x) {
    return x;
}
bool fragment_id_u64_pair_equal(struct fragment_id_u64_pair a, struct fragment_id_u64_pair b) {
    return fragment_id_equal(a.first, b.first) && a.second == b.second;
}
int fragment_id_u64_pair_compare(struct fragment_id_u64_pair a, struct fragment_id_u64_pair b) {
    int order = fragment_id_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct node_key_shape_input_pair node_key_shape_input_pair_clone(const struct node_key_shape_input_pair *x) {
    struct node_key_shape_input_pair copy = *x;
    copy.second = shape_input_clone(&copy.second);
    return copy;
}
bool node_key_shape_input_pair_equal(const struct node_key_shape_input_pair *a, const struct node_key_shape_input_pair *b) {
    return node_key_equal(a->first, b->first) && shape_input_equal(&a->second, &b->second);
}
int node_key_shape_input_pair_compare(const struct node_key_shape_input_pair *a, const struct node_key_shape_input_pair *b) {
    int order = node_key_compare(a->first, b->first);
    return order ? order : shape_input_compare(&a->second, &b->second);
}
struct shape_ticket_shape_input_pair shape_ticket_shape_input_pair_clone(const struct shape_ticket_shape_input_pair *x) {
    struct shape_ticket_shape_input_pair copy = *x;
    copy.second = shape_input_clone(&copy.second);
    return copy;
}
bool shape_ticket_shape_input_pair_equal(const struct shape_ticket_shape_input_pair *a, const struct shape_ticket_shape_input_pair *b) {
    return shape_ticket_equal(&a->first, &b->first) && shape_input_equal(&a->second, &b->second);
}
int shape_ticket_shape_input_pair_compare(const struct shape_ticket_shape_input_pair *a, const struct shape_ticket_shape_input_pair *b) {
    int order = shape_ticket_compare(&a->first, &b->first);
    return order ? order : shape_input_compare(&a->second, &b->second);
}
struct size_shape_input_pair size_shape_input_pair_clone(const struct size_shape_input_pair *x) {
    struct size_shape_input_pair copy = *x;
    copy.second = shape_input_clone(&copy.second);
    return copy;
}
bool size_shape_input_pair_equal(const struct size_shape_input_pair *a, const struct size_shape_input_pair *b) {
    return a->first == b->first && shape_input_equal(&a->second, &b->second);
}
int size_shape_input_pair_compare(const struct size_shape_input_pair *a, const struct size_shape_input_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : shape_input_compare(&a->second, &b->second);
}
struct shape_paragraph_u32_pair shape_paragraph_u32_pair_clone(const struct shape_paragraph_u32_pair *x) {
    struct shape_paragraph_u32_pair copy = *x;
    copy.first = shape_paragraph_clone(&copy.first);
    return copy;
}
bool shape_paragraph_u32_pair_equal(const struct shape_paragraph_u32_pair *a, const struct shape_paragraph_u32_pair *b) {
    return shape_paragraph_equal(&a->first, &b->first) && a->second == b->second;
}
int shape_paragraph_u32_pair_compare(const struct shape_paragraph_u32_pair *a, const struct shape_paragraph_u32_pair *b) {
    int order = shape_paragraph_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct shaped_run_option shaped_run_option_clone(struct shaped_run_option x) {
    struct shaped_run_option copy = x;
    if (copy.some) copy.value = shaped_run_clone(&copy.value);
    return copy;
}
bool shaped_run_option_equal(struct shaped_run_option a, struct shaped_run_option b) {
    return a.some == b.some && (!a.some || shaped_run_equal(&a.value, &b.value));
}
int shaped_run_option_compare(struct shaped_run_option a, struct shaped_run_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return shaped_run_compare(&a.value, &b.value);
}
struct shape_paragraph_option_option shape_paragraph_option_option_clone(struct shape_paragraph_option_option x) {
    struct shape_paragraph_option_option copy = x;
    if (copy.some) copy.value = shape_paragraph_option_clone(copy.value);
    return copy;
}
bool shape_paragraph_option_option_equal(struct shape_paragraph_option_option a, struct shape_paragraph_option_option b) {
    return a.some == b.some && (!a.some || shape_paragraph_option_equal(a.value, b.value));
}
int shape_paragraph_option_option_compare(struct shape_paragraph_option_option a, struct shape_paragraph_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return shape_paragraph_option_compare(a.value, b.value);
}
struct size_range_font_instance_pair_list size_range_font_instance_pair_list_clone(struct size_range_font_instance_pair_list x) {
    struct size_range_font_instance_pair_list copy = COPY(x);
    return copy;
}
bool size_range_font_instance_pair_list_equal(struct size_range_font_instance_pair_list a, struct size_range_font_instance_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_range_font_instance_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_range_font_instance_pair_list_compare(struct size_range_font_instance_pair_list a, struct size_range_font_instance_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_range_font_instance_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_range_font_instance_pair size_range_font_instance_pair_clone(struct size_range_font_instance_pair x) {
    return x;
}
bool size_range_font_instance_pair_equal(struct size_range_font_instance_pair a, struct size_range_font_instance_pair b) {
    return size_range_equal(a.first, b.first) && font_instance_equal(a.second, b.second);
}
int size_range_font_instance_pair_compare(struct size_range_font_instance_pair a, struct size_range_font_instance_pair b) {
    int order = size_range_compare(a.first, b.first);
    return order ? order : font_instance_compare(a.second, b.second);
}
struct segmentation_option segmentation_option_clone(struct segmentation_option x) {
    struct segmentation_option copy = x;
    if (copy.some) copy.value = segmentation_clone(&copy.value);
    return copy;
}
bool segmentation_option_equal(struct segmentation_option a, struct segmentation_option b) {
    return a.some == b.some && (!a.some || segmentation_equal(&a.value, &b.value));
}
int segmentation_option_compare(struct segmentation_option a, struct segmentation_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return segmentation_compare(&a.value, &b.value);
}
struct frame_answer_option frame_answer_option_clone(struct frame_answer_option x) {
    return x;
}
bool frame_answer_option_equal(struct frame_answer_option a, struct frame_answer_option b) {
    return a.some == b.some && (!a.some || frame_answer_equal(a.value, b.value));
}
int frame_answer_option_compare(struct frame_answer_option a, struct frame_answer_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return frame_answer_compare(a.value, b.value);
}
struct solver_frame_mut_layout_refusal_result solver_frame_mut_layout_refusal_result_clone(const struct solver_frame_mut_layout_refusal_result *x) {
    return *x;
}
bool solver_frame_mut_layout_refusal_result_equal(const struct solver_frame_mut_layout_refusal_result *a, const struct solver_frame_mut_layout_refusal_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? a->value == b->value : layout_refusal_equal(a->error, b->error);
}
int solver_frame_mut_layout_refusal_result_compare(const struct solver_frame_mut_layout_refusal_result *a, const struct solver_frame_mut_layout_refusal_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? 0 : layout_refusal_compare(a->error, b->error);
}
struct solver_frame_mut_layout_refusal_result_option solver_frame_mut_layout_refusal_result_option_clone(struct solver_frame_mut_layout_refusal_result_option x) {
    return x;
}
bool solver_frame_mut_layout_refusal_result_option_equal(struct solver_frame_mut_layout_refusal_result_option a, struct solver_frame_mut_layout_refusal_result_option b) {
    return a.some == b.some && (!a.some || solver_frame_mut_layout_refusal_result_equal(&a.value, &b.value));
}
int solver_frame_mut_layout_refusal_result_option_compare(struct solver_frame_mut_layout_refusal_result_option a, struct solver_frame_mut_layout_refusal_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return solver_frame_mut_layout_refusal_result_compare(&a.value, &b.value);
}
struct simple_tree_write simple_tree_write_clone(struct simple_tree_write x) {
    return x;
}
bool simple_tree_write_equal(struct simple_tree_write a, struct simple_tree_write b) {
    return a.call == b.call;
}
int simple_tree_write_compare(struct simple_tree_write a, struct simple_tree_write b) {
    return 0;
}
struct node_key_bool_solver_pair_map node_key_bool_solver_pair_map_clone(struct node_key_bool_solver_pair_map x) {
    struct node_key_bool_solver_pair_map copy = COPY(x);
    return copy;
}
bool node_key_bool_solver_pair_map_equal(struct node_key_bool_solver_pair_map a, struct node_key_bool_solver_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_key_equal(a.at[i].key, b.at[i].key) && bool_solver_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int node_key_bool_solver_pair_map_compare(struct node_key_bool_solver_pair_map a, struct node_key_bool_solver_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_key_compare(a.at[i].key, b.at[i].key);
        if (!order) order = bool_solver_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bool_solver_pair bool_solver_pair_clone(struct bool_solver_pair x) {
    return x;
}
bool bool_solver_pair_equal(struct bool_solver_pair a, struct bool_solver_pair b) {
    return a.first == b.first && a.second == b.second;
}
int bool_solver_pair_compare(struct bool_solver_pair a, struct bool_solver_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct node_key_constraint_space_solver_triple_list node_key_constraint_space_solver_triple_list_clone(struct node_key_constraint_space_solver_triple_list x) {
    struct node_key_constraint_space_solver_triple_list copy = COPY(x);
    return copy;
}
bool node_key_constraint_space_solver_triple_list_equal(struct node_key_constraint_space_solver_triple_list a, struct node_key_constraint_space_solver_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_key_constraint_space_solver_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int node_key_constraint_space_solver_triple_list_compare(struct node_key_constraint_space_solver_triple_list a, struct node_key_constraint_space_solver_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_key_constraint_space_solver_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct node_key_constraint_space_solver_triple node_key_constraint_space_solver_triple_clone(const struct node_key_constraint_space_solver_triple *x) {
    return *x;
}
bool node_key_constraint_space_solver_triple_equal(const struct node_key_constraint_space_solver_triple *a, const struct node_key_constraint_space_solver_triple *b) {
    return node_key_equal(a->first, b->first) && constraint_space_equal(&a->second, &b->second) && a->third == b->third;
}
int node_key_constraint_space_solver_triple_compare(const struct node_key_constraint_space_solver_triple *a, const struct node_key_constraint_space_solver_triple *b) {
    int order = node_key_compare(a->first, b->first);
    if (!order) order = constraint_space_compare(&a->second, &b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct bool_solver_pair_option bool_solver_pair_option_clone(struct bool_solver_pair_option x) {
    return x;
}
bool bool_solver_pair_option_equal(struct bool_solver_pair_option a, struct bool_solver_pair_option b) {
    return a.some == b.some && (!a.some || bool_solver_pair_equal(a.value, b.value));
}
int bool_solver_pair_option_compare(struct bool_solver_pair_option a, struct bool_solver_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bool_solver_pair_compare(a.value, b.value);
}
struct length_value_option length_value_option_clone(struct length_value_option x) {
    return x;
}
bool length_value_option_equal(struct length_value_option a, struct length_value_option b) {
    return a.some == b.some && (!a.some || length_value_equal(a.value, b.value));
}
int length_value_option_compare(struct length_value_option a, struct length_value_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return length_value_compare(a.value, b.value);
}
struct node_key_layout_point_map node_key_layout_point_map_clone(struct node_key_layout_point_map x) {
    struct node_key_layout_point_map copy = COPY(x);
    return copy;
}
bool node_key_layout_point_map_equal(struct node_key_layout_point_map a, struct node_key_layout_point_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_key_equal(a.at[i].key, b.at[i].key) && layout_point_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int node_key_layout_point_map_compare(struct node_key_layout_point_map a, struct node_key_layout_point_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_key_compare(a.at[i].key, b.at[i].key);
        if (!order) order = layout_point_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct grid_track_size_list_grid_auto_repeat_option_pair grid_track_size_list_grid_auto_repeat_option_pair_clone(const struct grid_track_size_list_grid_auto_repeat_option_pair *x) {
    struct grid_track_size_list_grid_auto_repeat_option_pair copy = *x;
    copy.first = grid_track_size_list_clone(copy.first);
    copy.second = grid_auto_repeat_option_clone(copy.second);
    return copy;
}
bool grid_track_size_list_grid_auto_repeat_option_pair_equal(const struct grid_track_size_list_grid_auto_repeat_option_pair *a, const struct grid_track_size_list_grid_auto_repeat_option_pair *b) {
    return grid_track_size_list_equal(a->first, b->first) && grid_auto_repeat_option_equal(a->second, b->second);
}
int grid_track_size_list_grid_auto_repeat_option_pair_compare(const struct grid_track_size_list_grid_auto_repeat_option_pair *a, const struct grid_track_size_list_grid_auto_repeat_option_pair *b) {
    int order = grid_track_size_list_compare(a->first, b->first);
    return order ? order : grid_auto_repeat_option_compare(a->second, b->second);
}
struct grid_track_size_list_grid_auto_repeat_option_pair_option grid_track_size_list_grid_auto_repeat_option_pair_option_clone(struct grid_track_size_list_grid_auto_repeat_option_pair_option x) {
    struct grid_track_size_list_grid_auto_repeat_option_pair_option copy = x;
    if (copy.some) copy.value = grid_track_size_list_grid_auto_repeat_option_pair_clone(&copy.value);
    return copy;
}
bool grid_track_size_list_grid_auto_repeat_option_pair_option_equal(struct grid_track_size_list_grid_auto_repeat_option_pair_option a, struct grid_track_size_list_grid_auto_repeat_option_pair_option b) {
    return a.some == b.some && (!a.some || grid_track_size_list_grid_auto_repeat_option_pair_equal(&a.value, &b.value));
}
int grid_track_size_list_grid_auto_repeat_option_pair_option_compare(struct grid_track_size_list_grid_auto_repeat_option_pair_option a, struct grid_track_size_list_grid_auto_repeat_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return grid_track_size_list_grid_auto_repeat_option_pair_compare(&a.value, &b.value);
}
struct shaper_mut_option shaper_mut_option_clone(struct shaper_mut_option x) {
    return x;
}
bool shaper_mut_option_equal(struct shaper_mut_option a, struct shaper_mut_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int shaper_mut_option_compare(struct shaper_mut_option a, struct shaper_mut_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return 0;
}
struct cache_entry_option_list cache_entry_option_list_clone(struct cache_entry_option_list x) {
    struct cache_entry_option_list copy = COPY(x);
    return copy;
}
bool cache_entry_option_list_equal(struct cache_entry_option_list a, struct cache_entry_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(cache_entry_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int cache_entry_option_list_compare(struct cache_entry_option_list a, struct cache_entry_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = cache_entry_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct compact_intrinsic_entry_option_list compact_intrinsic_entry_option_list_clone(struct compact_intrinsic_entry_option_list x) {
    struct compact_intrinsic_entry_option_list copy = COPY(x);
    EACH (item, copy) *item = compact_intrinsic_entry_option_clone((*item));
    return copy;
}
bool compact_intrinsic_entry_option_list_equal(struct compact_intrinsic_entry_option_list a, struct compact_intrinsic_entry_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(compact_intrinsic_entry_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int compact_intrinsic_entry_option_list_compare(struct compact_intrinsic_entry_option_list a, struct compact_intrinsic_entry_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = compact_intrinsic_entry_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct shape_input_list shape_input_list_clone(struct shape_input_list x) {
    struct shape_input_list copy = COPY(x);
    EACH (item, copy) *item = shape_input_clone(item);
    return copy;
}
bool shape_input_list_equal(struct shape_input_list a, struct shape_input_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(shape_input_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int shape_input_list_compare(struct shape_input_list a, struct shape_input_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = shape_input_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct shape_input_shaped_run_shared_shape_failure_result_option_pair_list shape_input_shaped_run_shared_shape_failure_result_option_pair_list_clone(struct shape_input_shaped_run_shared_shape_failure_result_option_pair_list x) {
    struct shape_input_shaped_run_shared_shape_failure_result_option_pair_list copy = COPY(x);
    EACH (item, copy) *item = shape_input_shaped_run_shared_shape_failure_result_option_pair_clone(item);
    return copy;
}
bool shape_input_shaped_run_shared_shape_failure_result_option_pair_list_equal(struct shape_input_shaped_run_shared_shape_failure_result_option_pair_list a, struct shape_input_shaped_run_shared_shape_failure_result_option_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(shape_input_shaped_run_shared_shape_failure_result_option_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int shape_input_shaped_run_shared_shape_failure_result_option_pair_list_compare(struct shape_input_shaped_run_shared_shape_failure_result_option_pair_list a, struct shape_input_shaped_run_shared_shape_failure_result_option_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = shape_input_shaped_run_shared_shape_failure_result_option_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct shaped_run_shared_shape_failure_result_option shaped_run_shared_shape_failure_result_option_clone(struct shaped_run_shared_shape_failure_result_option x) {
    struct shaped_run_shared_shape_failure_result_option copy = x;
    if (copy.some) copy.value = shaped_run_shared_shape_failure_result_clone(&copy.value);
    return copy;
}
bool shaped_run_shared_shape_failure_result_option_equal(struct shaped_run_shared_shape_failure_result_option a, struct shaped_run_shared_shape_failure_result_option b) {
    return a.some == b.some && (!a.some || shaped_run_shared_shape_failure_result_equal(&a.value, &b.value));
}
int shaped_run_shared_shape_failure_result_option_compare(struct shaped_run_shared_shape_failure_result_option a, struct shaped_run_shared_shape_failure_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return shaped_run_shared_shape_failure_result_compare(&a.value, &b.value);
}
struct shape_input_shaped_run_shared_shape_failure_result_option_pair shape_input_shaped_run_shared_shape_failure_result_option_pair_clone(const struct shape_input_shaped_run_shared_shape_failure_result_option_pair *x) {
    struct shape_input_shaped_run_shared_shape_failure_result_option_pair copy = *x;
    copy.first = shape_input_clone(&copy.first);
    copy.second = shaped_run_shared_shape_failure_result_option_clone(copy.second);
    return copy;
}
bool shape_input_shaped_run_shared_shape_failure_result_option_pair_equal(const struct shape_input_shaped_run_shared_shape_failure_result_option_pair *a, const struct shape_input_shaped_run_shared_shape_failure_result_option_pair *b) {
    return shape_input_equal(&a->first, &b->first) && shaped_run_shared_shape_failure_result_option_equal(a->second, b->second);
}
int shape_input_shaped_run_shared_shape_failure_result_option_pair_compare(const struct shape_input_shaped_run_shared_shape_failure_result_option_pair *a, const struct shape_input_shaped_run_shared_shape_failure_result_option_pair *b) {
    int order = shape_input_compare(&a->first, &b->first);
    return order ? order : shaped_run_shared_shape_failure_result_option_compare(a->second, b->second);
}
struct node_key_u32_pair_size_pair_list node_key_u32_pair_size_pair_list_clone(struct node_key_u32_pair_size_pair_list x) {
    struct node_key_u32_pair_size_pair_list copy = COPY(x);
    return copy;
}
bool node_key_u32_pair_size_pair_list_equal(struct node_key_u32_pair_size_pair_list a, struct node_key_u32_pair_size_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_key_u32_pair_size_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int node_key_u32_pair_size_pair_list_compare(struct node_key_u32_pair_size_pair_list a, struct node_key_u32_pair_size_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_key_u32_pair_size_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct node_key_u32_pair_size_pair node_key_u32_pair_size_pair_clone(struct node_key_u32_pair_size_pair x) {
    return x;
}
bool node_key_u32_pair_size_pair_equal(struct node_key_u32_pair_size_pair a, struct node_key_u32_pair_size_pair b) {
    return node_key_u32_pair_equal(a.first, b.first) && a.second == b.second;
}
int node_key_u32_pair_size_pair_compare(struct node_key_u32_pair_size_pair a, struct node_key_u32_pair_size_pair b) {
    int order = node_key_u32_pair_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct u64_u64_authored_percentage_triple u64_u64_authored_percentage_triple_clone(struct u64_u64_authored_percentage_triple x) {
    return x;
}
bool u64_u64_authored_percentage_triple_equal(struct u64_u64_authored_percentage_triple a, struct u64_u64_authored_percentage_triple b) {
    return a.first == b.first && a.second == b.second && authored_percentage_equal(a.third, b.third);
}
int u64_u64_authored_percentage_triple_compare(struct u64_u64_authored_percentage_triple a, struct u64_u64_authored_percentage_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : authored_percentage_compare(a.third, b.third);
}
struct leaf_metrics_option leaf_metrics_option_clone(struct leaf_metrics_option x) {
    return x;
}
bool leaf_metrics_option_equal(struct leaf_metrics_option a, struct leaf_metrics_option b) {
    return a.some == b.some && (!a.some || leaf_metrics_equal(&a.value, &b.value));
}
int leaf_metrics_option_compare(struct leaf_metrics_option a, struct leaf_metrics_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return leaf_metrics_compare(&a.value, &b.value);
}
struct layout_unit_x2_layout_unit_option_height_proof_triple layout_unit_x2_layout_unit_option_height_proof_triple_clone(const struct layout_unit_x2_layout_unit_option_height_proof_triple *x) {
    return *x;
}
bool layout_unit_x2_layout_unit_option_height_proof_triple_equal(const struct layout_unit_x2_layout_unit_option_height_proof_triple *a, const struct layout_unit_x2_layout_unit_option_height_proof_triple *b) {
    return layout_unit_x2_equal(&a->first, &b->first) && layout_unit_option_equal(a->second, b->second) && a->third == b->third;
}
int layout_unit_x2_layout_unit_option_height_proof_triple_compare(const struct layout_unit_x2_layout_unit_option_height_proof_triple *a, const struct layout_unit_x2_layout_unit_option_height_proof_triple *b) {
    int order = layout_unit_x2_compare(&a->first, &b->first);
    if (!order) order = layout_unit_option_compare(a->second, b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct layout_unit_x2_layout_unit_option_height_proof_triple_option layout_unit_x2_layout_unit_option_height_proof_triple_option_clone(struct layout_unit_x2_layout_unit_option_height_proof_triple_option x) {
    return x;
}
bool layout_unit_x2_layout_unit_option_height_proof_triple_option_equal(struct layout_unit_x2_layout_unit_option_height_proof_triple_option a, struct layout_unit_x2_layout_unit_option_height_proof_triple_option b) {
    return a.some == b.some && (!a.some || layout_unit_x2_layout_unit_option_height_proof_triple_equal(&a.value, &b.value));
}
int layout_unit_x2_layout_unit_option_height_proof_triple_option_compare(struct layout_unit_x2_layout_unit_option_height_proof_triple_option a, struct layout_unit_x2_layout_unit_option_height_proof_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_unit_x2_layout_unit_option_height_proof_triple_compare(&a.value, &b.value);
}
struct fragment_id_fragment_ref_pair fragment_id_fragment_ref_pair_clone(struct fragment_id_fragment_ref_pair x) {
    return x;
}
bool fragment_id_fragment_ref_pair_equal(struct fragment_id_fragment_ref_pair a, struct fragment_id_fragment_ref_pair b) {
    return fragment_id_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && fragment_equal(a.second, b.second)));
}
int fragment_id_fragment_ref_pair_compare(struct fragment_id_fragment_ref_pair a, struct fragment_id_fragment_ref_pair b) {
    int order = fragment_id_compare(a.first, b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : fragment_compare(a.second, b.second));
}
struct diff_overrides_option diff_overrides_option_clone(struct diff_overrides_option x) {
    return x;
}
bool diff_overrides_option_equal(struct diff_overrides_option a, struct diff_overrides_option b) {
    return a.some == b.some && (!a.some || diff_overrides_equal(&a.value, &b.value));
}
int diff_overrides_option_compare(struct diff_overrides_option a, struct diff_overrides_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return diff_overrides_compare(&a.value, &b.value);
}
struct layout_receipt_option layout_receipt_option_clone(struct layout_receipt_option x) {
    struct layout_receipt_option copy = x;
    if (copy.some) copy.value = layout_receipt_clone(&copy.value);
    return copy;
}
bool layout_receipt_option_equal(struct layout_receipt_option a, struct layout_receipt_option b) {
    return a.some == b.some && (!a.some || layout_receipt_equal(&a.value, &b.value));
}
int layout_receipt_option_compare(struct layout_receipt_option a, struct layout_receipt_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_receipt_compare(&a.value, &b.value);
}
struct node_key_u32_pair_receipt_visit_pair node_key_u32_pair_receipt_visit_pair_clone(const struct node_key_u32_pair_receipt_visit_pair *x) {
    return *x;
}
bool node_key_u32_pair_receipt_visit_pair_equal(const struct node_key_u32_pair_receipt_visit_pair *a, const struct node_key_u32_pair_receipt_visit_pair *b) {
    return node_key_u32_pair_equal(a->first, b->first) && receipt_visit_equal(&a->second, &b->second);
}
int node_key_u32_pair_receipt_visit_pair_compare(const struct node_key_u32_pair_receipt_visit_pair *a, const struct node_key_u32_pair_receipt_visit_pair *b) {
    int order = node_key_u32_pair_compare(a->first, b->first);
    return order ? order : receipt_visit_compare(&a->second, &b->second);
}
struct fragment_arena_ref_placed_child_pair_list fragment_arena_ref_placed_child_pair_list_clone(struct fragment_arena_ref_placed_child_pair_list x) {
    struct fragment_arena_ref_placed_child_pair_list copy = COPY(x);
    return copy;
}
bool fragment_arena_ref_placed_child_pair_list_equal(struct fragment_arena_ref_placed_child_pair_list a, struct fragment_arena_ref_placed_child_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(fragment_arena_ref_placed_child_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int fragment_arena_ref_placed_child_pair_list_compare(struct fragment_arena_ref_placed_child_pair_list a, struct fragment_arena_ref_placed_child_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = fragment_arena_ref_placed_child_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct fragment_arena_ref_placed_child_pair fragment_arena_ref_placed_child_pair_clone(struct fragment_arena_ref_placed_child_pair x) {
    return x;
}
bool fragment_arena_ref_placed_child_pair_equal(struct fragment_arena_ref_placed_child_pair a, struct fragment_arena_ref_placed_child_pair b) {
    return (a.first == b.first || (a.first && b.first && fragment_arena_equal(a.first, b.first))) && placed_child_equal(a.second, b.second);
}
int fragment_arena_ref_placed_child_pair_compare(struct fragment_arena_ref_placed_child_pair a, struct fragment_arena_ref_placed_child_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : fragment_arena_compare(a.first, b.first));
    return order ? order : placed_child_compare(a.second, b.second);
}
struct receipt_visit_option receipt_visit_option_clone(struct receipt_visit_option x) {
    return x;
}
bool receipt_visit_option_equal(struct receipt_visit_option a, struct receipt_visit_option b) {
    return a.some == b.some && (!a.some || receipt_visit_equal(&a.value, &b.value));
}
int receipt_visit_option_compare(struct receipt_visit_option a, struct receipt_visit_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return receipt_visit_compare(&a.value, &b.value);
}
struct receipt_visit_option_x2 receipt_visit_option_x2_clone(const struct receipt_visit_option_x2 *x) {
    return *x;
}
bool receipt_visit_option_x2_equal(const struct receipt_visit_option_x2 *a, const struct receipt_visit_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(receipt_visit_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int receipt_visit_option_x2_compare(const struct receipt_visit_option_x2 *a, const struct receipt_visit_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = receipt_visit_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct receipt_visit_option_x2_option receipt_visit_option_x2_option_clone(struct receipt_visit_option_x2_option x) {
    return x;
}
bool receipt_visit_option_x2_option_equal(struct receipt_visit_option_x2_option a, struct receipt_visit_option_x2_option b) {
    return a.some == b.some && (!a.some || receipt_visit_option_x2_equal(&a.value, &b.value));
}
int receipt_visit_option_x2_option_compare(struct receipt_visit_option_x2_option a, struct receipt_visit_option_x2_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return receipt_visit_option_x2_compare(&a.value, &b.value);
}
struct calc_id_list calc_id_list_clone(struct calc_id_list x) {
    struct calc_id_list copy = COPY(x);
    return copy;
}
bool calc_id_list_equal(struct calc_id_list a, struct calc_id_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(calc_id_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int calc_id_list_compare(struct calc_id_list a, struct calc_id_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = calc_id_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct use_option use_option_clone(struct use_option x) {
    return x;
}
bool use_option_equal(struct use_option a, struct use_option b) {
    return a.some == b.some && (!a.some || use_equal(a.value, b.value));
}
int use_option_compare(struct use_option a, struct use_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return use_compare(a.value, b.value);
}
struct calc_id_use_option_pair calc_id_use_option_pair_clone(struct calc_id_use_option_pair x) {
    return x;
}
bool calc_id_use_option_pair_equal(struct calc_id_use_option_pair a, struct calc_id_use_option_pair b) {
    return calc_id_equal(a.first, b.first) && use_option_equal(a.second, b.second);
}
int calc_id_use_option_pair_compare(struct calc_id_use_option_pair a, struct calc_id_use_option_pair b) {
    int order = calc_id_compare(a.first, b.first);
    return order ? order : use_option_compare(a.second, b.second);
}
struct layout_calculations_record_option layout_calculations_record_option_clone(struct layout_calculations_record_option x) {
    return x;
}
bool layout_calculations_record_option_equal(struct layout_calculations_record_option a, struct layout_calculations_record_option b) {
    return a.some == b.some && (!a.some || layout_calculations_record_equal(&a.value, &b.value));
}
int layout_calculations_record_option_compare(struct layout_calculations_record_option a, struct layout_calculations_record_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_calculations_record_compare(&a.value, &b.value);
}
struct lane_item_record_option lane_item_record_option_clone(struct lane_item_record_option x) {
    return x;
}
bool lane_item_record_option_equal(struct lane_item_record_option a, struct lane_item_record_option b) {
    return a.some == b.some && (!a.some || lane_item_record_equal(a.value, b.value));
}
int lane_item_record_option_compare(struct lane_item_record_option a, struct lane_item_record_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return lane_item_record_compare(a.value, b.value);
}
struct positioned_axis_x2 positioned_axis_x2_clone(const struct positioned_axis_x2 *x) {
    return *x;
}
bool positioned_axis_x2_equal(const struct positioned_axis_x2 *a, const struct positioned_axis_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(positioned_axis_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int positioned_axis_x2_compare(const struct positioned_axis_x2 *a, const struct positioned_axis_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = positioned_axis_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct block_fit_option block_fit_option_clone(struct block_fit_option x) {
    return x;
}
bool block_fit_option_equal(struct block_fit_option a, struct block_fit_option b) {
    return a.some == b.some && (!a.some || block_fit_equal(&a.value, &b.value));
}
int block_fit_option_compare(struct block_fit_option a, struct block_fit_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return block_fit_compare(&a.value, &b.value);
}
struct fragment_id_cache_kind_pair fragment_id_cache_kind_pair_clone(struct fragment_id_cache_kind_pair x) {
    return x;
}
bool fragment_id_cache_kind_pair_equal(struct fragment_id_cache_kind_pair a, struct fragment_id_cache_kind_pair b) {
    return fragment_id_equal(a.first, b.first) && a.second == b.second;
}
int fragment_id_cache_kind_pair_compare(struct fragment_id_cache_kind_pair a, struct fragment_id_cache_kind_pair b) {
    int order = fragment_id_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct fragment_id_fragment_id_pair fragment_id_fragment_id_pair_clone(struct fragment_id_fragment_id_pair x) {
    return x;
}
bool fragment_id_fragment_id_pair_equal(struct fragment_id_fragment_id_pair a, struct fragment_id_fragment_id_pair b) {
    return fragment_id_equal(a.first, b.first) && fragment_id_equal(a.second, b.second);
}
int fragment_id_fragment_id_pair_compare(struct fragment_id_fragment_id_pair a, struct fragment_id_fragment_id_pair b) {
    int order = fragment_id_compare(a.first, b.first);
    return order ? order : fragment_id_compare(a.second, b.second);
}
struct node_key_bool_layout_receipt_triple node_key_bool_layout_receipt_triple_clone(const struct node_key_bool_layout_receipt_triple *x) {
    struct node_key_bool_layout_receipt_triple copy = *x;
    copy.third = layout_receipt_clone(&copy.third);
    return copy;
}
bool node_key_bool_layout_receipt_triple_equal(const struct node_key_bool_layout_receipt_triple *a, const struct node_key_bool_layout_receipt_triple *b) {
    return node_key_equal(a->first, b->first) && a->second == b->second && layout_receipt_equal(&a->third, &b->third);
}
int node_key_bool_layout_receipt_triple_compare(const struct node_key_bool_layout_receipt_triple *a, const struct node_key_bool_layout_receipt_triple *b) {
    int order = node_key_compare(a->first, b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : layout_receipt_compare(&a->third, &b->third);
}
struct u64_lines_id_pair u64_lines_id_pair_clone(struct u64_lines_id_pair x) {
    return x;
}
bool u64_lines_id_pair_equal(struct u64_lines_id_pair a, struct u64_lines_id_pair b) {
    return a.first == b.first && lines_id_equal(a.second, b.second);
}
int u64_lines_id_pair_compare(struct u64_lines_id_pair a, struct u64_lines_id_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : lines_id_compare(a.second, b.second);
}
struct lines_entry_option lines_entry_option_clone(struct lines_entry_option x) {
    struct lines_entry_option copy = x;
    if (copy.some) copy.value = lines_entry_clone(&copy.value);
    return copy;
}
bool lines_entry_option_equal(struct lines_entry_option a, struct lines_entry_option b) {
    return a.some == b.some && (!a.some || lines_entry_equal(&a.value, &b.value));
}
int lines_entry_option_compare(struct lines_entry_option a, struct lines_entry_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return lines_entry_compare(&a.value, &b.value);
}
struct space_name_option space_name_option_clone(struct space_name_option x) {
    return x;
}
bool space_name_option_equal(struct space_name_option a, struct space_name_option b) {
    return a.some == b.some && (!a.some || space_name_equal(a.value, b.value));
}
int space_name_option_compare(struct space_name_option a, struct space_name_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return space_name_compare(a.value, b.value);
}
struct space_id_option space_id_option_clone(struct space_id_option x) {
    return x;
}
bool space_id_option_equal(struct space_id_option a, struct space_id_option b) {
    return a.some == b.some && (!a.some || space_id_equal(a.value, b.value));
}
int space_id_option_compare(struct space_id_option a, struct space_id_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return space_id_compare(a.value, b.value);
}
struct txn_undo_option txn_undo_option_clone(struct txn_undo_option x) {
    struct txn_undo_option copy = x;
    if (copy.some) copy.value = txn_undo_clone(&copy.value);
    return copy;
}
bool txn_undo_option_equal(struct txn_undo_option a, struct txn_undo_option b) {
    return a.some == b.some && (!a.some || txn_undo_equal(&a.value, &b.value));
}
int txn_undo_option_compare(struct txn_undo_option a, struct txn_undo_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return txn_undo_compare(&a.value, &b.value);
}
struct node_key_u32_pair_receipt_visit_pair_option node_key_u32_pair_receipt_visit_pair_option_clone(struct node_key_u32_pair_receipt_visit_pair_option x) {
    return x;
}
bool node_key_u32_pair_receipt_visit_pair_option_equal(struct node_key_u32_pair_receipt_visit_pair_option a, struct node_key_u32_pair_receipt_visit_pair_option b) {
    return a.some == b.some && (!a.some || node_key_u32_pair_receipt_visit_pair_equal(&a.value, &b.value));
}
int node_key_u32_pair_receipt_visit_pair_option_compare(struct node_key_u32_pair_receipt_visit_pair_option a, struct node_key_u32_pair_receipt_visit_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return node_key_u32_pair_receipt_visit_pair_compare(&a.value, &b.value);
}
struct node_key_u32_pair_receipt_visit_pair_option_x2 node_key_u32_pair_receipt_visit_pair_option_x2_clone(const struct node_key_u32_pair_receipt_visit_pair_option_x2 *x) {
    return *x;
}
bool node_key_u32_pair_receipt_visit_pair_option_x2_equal(const struct node_key_u32_pair_receipt_visit_pair_option_x2 *a, const struct node_key_u32_pair_receipt_visit_pair_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(node_key_u32_pair_receipt_visit_pair_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int node_key_u32_pair_receipt_visit_pair_option_x2_compare(const struct node_key_u32_pair_receipt_visit_pair_option_x2 *a, const struct node_key_u32_pair_receipt_visit_pair_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = node_key_u32_pair_receipt_visit_pair_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct placed_child_list_x2 placed_child_list_x2_clone(const struct placed_child_list_x2 *x) {
    struct placed_child_list_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = placed_child_list_clone(copy.at[i]);
    return copy;
}
bool placed_child_list_x2_equal(const struct placed_child_list_x2 *a, const struct placed_child_list_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(placed_child_list_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int placed_child_list_x2_compare(const struct placed_child_list_x2 *a, const struct placed_child_list_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = placed_child_list_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct node_key_u32_pair_bool_pair node_key_u32_pair_bool_pair_clone(struct node_key_u32_pair_bool_pair x) {
    return x;
}
bool node_key_u32_pair_bool_pair_equal(struct node_key_u32_pair_bool_pair a, struct node_key_u32_pair_bool_pair b) {
    return node_key_u32_pair_equal(a.first, b.first) && a.second == b.second;
}
int node_key_u32_pair_bool_pair_compare(struct node_key_u32_pair_bool_pair a, struct node_key_u32_pair_bool_pair b) {
    int order = node_key_u32_pair_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct node_key_solver_u64_triple node_key_solver_u64_triple_clone(struct node_key_solver_u64_triple x) {
    return x;
}
bool node_key_solver_u64_triple_equal(struct node_key_solver_u64_triple a, struct node_key_solver_u64_triple b) {
    return node_key_equal(a.first, b.first) && a.second == b.second && a.third == b.third;
}
int node_key_solver_u64_triple_compare(struct node_key_solver_u64_triple a, struct node_key_solver_u64_triple b) {
    int order = node_key_compare(a.first, b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct receipt_op_list_option receipt_op_list_option_clone(struct receipt_op_list_option x) {
    struct receipt_op_list_option copy = x;
    if (copy.some) copy.value = receipt_op_list_clone(copy.value);
    return copy;
}
bool receipt_op_list_option_equal(struct receipt_op_list_option a, struct receipt_op_list_option b) {
    return a.some == b.some && (!a.some || receipt_op_list_equal(a.value, b.value));
}
int receipt_op_list_option_compare(struct receipt_op_list_option a, struct receipt_op_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return receipt_op_list_compare(a.value, b.value);
}
struct node_key_option_x2 node_key_option_x2_clone(const struct node_key_option_x2 *x) {
    return *x;
}
bool node_key_option_x2_equal(const struct node_key_option_x2 *a, const struct node_key_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(node_key_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int node_key_option_x2_compare(const struct node_key_option_x2 *a, const struct node_key_option_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = node_key_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct text_class_option text_class_option_clone(struct text_class_option x) {
    return x;
}
bool text_class_option_equal(struct text_class_option a, struct text_class_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int text_class_option_compare(struct text_class_option a, struct text_class_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct fragment_id_u64_pair_option fragment_id_u64_pair_option_clone(struct fragment_id_u64_pair_option x) {
    return x;
}
bool fragment_id_u64_pair_option_equal(struct fragment_id_u64_pair_option a, struct fragment_id_u64_pair_option b) {
    return a.some == b.some && (!a.some || fragment_id_u64_pair_equal(a.value, b.value));
}
int fragment_id_u64_pair_option_compare(struct fragment_id_u64_pair_option a, struct fragment_id_u64_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fragment_id_u64_pair_compare(a.value, b.value);
}
struct node_key_node_info_ref_pair node_key_node_info_ref_pair_clone(struct node_key_node_info_ref_pair x) {
    return x;
}
bool node_key_node_info_ref_pair_equal(struct node_key_node_info_ref_pair a, struct node_key_node_info_ref_pair b) {
    return node_key_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && node_info_equal(a.second, b.second)));
}
int node_key_node_info_ref_pair_compare(struct node_key_node_info_ref_pair a, struct node_key_node_info_ref_pair b) {
    int order = node_key_compare(a.first, b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : node_info_compare(a.second, b.second));
}
struct fragment_id_list fragment_id_list_clone(struct fragment_id_list x) {
    struct fragment_id_list copy = COPY(x);
    return copy;
}
bool fragment_id_list_equal(struct fragment_id_list a, struct fragment_id_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(fragment_id_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int fragment_id_list_compare(struct fragment_id_list a, struct fragment_id_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = fragment_id_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct node_key_style_box_style_ref_pair node_key_style_box_style_ref_pair_clone(struct node_key_style_box_style_ref_pair x) {
    return x;
}
bool node_key_style_box_style_ref_pair_equal(struct node_key_style_box_style_ref_pair a, struct node_key_style_box_style_ref_pair b) {
    return node_key_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && style_box_style_equal(a.second, b.second)));
}
int node_key_style_box_style_ref_pair_compare(struct node_key_style_box_style_ref_pair a, struct node_key_style_box_style_ref_pair b) {
    int order = node_key_compare(a.first, b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : style_box_style_compare(a.second, b.second));
}
struct solver_u64_bool_pair_pair solver_u64_bool_pair_pair_clone(struct solver_u64_bool_pair_pair x) {
    return x;
}
bool solver_u64_bool_pair_pair_equal(struct solver_u64_bool_pair_pair a, struct solver_u64_bool_pair_pair b) {
    return a.first == b.first && u64_bool_pair_equal(a.second, b.second);
}
int solver_u64_bool_pair_pair_compare(struct solver_u64_bool_pair_pair a, struct solver_u64_bool_pair_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : u64_bool_pair_compare(a.second, b.second);
}
struct absolute_box_option absolute_box_option_clone(struct absolute_box_option x) {
    return x;
}
bool absolute_box_option_equal(struct absolute_box_option a, struct absolute_box_option b) {
    return a.some == b.some && (!a.some || absolute_box_equal(&a.value, &b.value));
}
int absolute_box_option_compare(struct absolute_box_option a, struct absolute_box_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return absolute_box_compare(&a.value, &b.value);
}
struct constraint_space_option constraint_space_option_clone(struct constraint_space_option x) {
    return x;
}
bool constraint_space_option_equal(struct constraint_space_option a, struct constraint_space_option b) {
    return a.some == b.some && (!a.some || constraint_space_equal(&a.value, &b.value));
}
int constraint_space_option_compare(struct constraint_space_option a, struct constraint_space_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return constraint_space_compare(&a.value, &b.value);
}
struct fragment_id_epoch_pair fragment_id_epoch_pair_clone(struct fragment_id_epoch_pair x) {
    return x;
}
bool fragment_id_epoch_pair_equal(struct fragment_id_epoch_pair a, struct fragment_id_epoch_pair b) {
    return fragment_id_equal(a.first, b.first) && epoch_equal(a.second, b.second);
}
int fragment_id_epoch_pair_compare(struct fragment_id_epoch_pair a, struct fragment_id_epoch_pair b) {
    int order = fragment_id_compare(a.first, b.first);
    return order ? order : epoch_compare(a.second, b.second);
}
struct fragment_id_epoch_pair_option fragment_id_epoch_pair_option_clone(struct fragment_id_epoch_pair_option x) {
    return x;
}
bool fragment_id_epoch_pair_option_equal(struct fragment_id_epoch_pair_option a, struct fragment_id_epoch_pair_option b) {
    return a.some == b.some && (!a.some || fragment_id_epoch_pair_equal(a.value, b.value));
}
int fragment_id_epoch_pair_option_compare(struct fragment_id_epoch_pair_option a, struct fragment_id_epoch_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fragment_id_epoch_pair_compare(a.value, b.value);
}
struct glyph_list_list glyph_list_list_clone(struct glyph_list_list x) {
    struct glyph_list_list copy = COPY(x);
    EACH (item, copy) *item = glyph_list_clone((*item));
    return copy;
}
bool glyph_list_list_equal(struct glyph_list_list a, struct glyph_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(glyph_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int glyph_list_list_compare(struct glyph_list_list a, struct glyph_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = glyph_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct height_proof_estimate_revision_option_pair height_proof_estimate_revision_option_pair_clone(struct height_proof_estimate_revision_option_pair x) {
    return x;
}
bool height_proof_estimate_revision_option_pair_equal(struct height_proof_estimate_revision_option_pair a, struct height_proof_estimate_revision_option_pair b) {
    return a.first == b.first && estimate_revision_option_equal(a.second, b.second);
}
int height_proof_estimate_revision_option_pair_compare(struct height_proof_estimate_revision_option_pair a, struct height_proof_estimate_revision_option_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : estimate_revision_option_compare(a.second, b.second);
}
struct fragment_id_height_proof_pair fragment_id_height_proof_pair_clone(struct fragment_id_height_proof_pair x) {
    return x;
}
bool fragment_id_height_proof_pair_equal(struct fragment_id_height_proof_pair a, struct fragment_id_height_proof_pair b) {
    return fragment_id_equal(a.first, b.first) && a.second == b.second;
}
int fragment_id_height_proof_pair_compare(struct fragment_id_height_proof_pair a, struct fragment_id_height_proof_pair b) {
    int order = fragment_id_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct fragment_id_height_proof_pair_option fragment_id_height_proof_pair_option_clone(struct fragment_id_height_proof_pair_option x) {
    return x;
}
bool fragment_id_height_proof_pair_option_equal(struct fragment_id_height_proof_pair_option a, struct fragment_id_height_proof_pair_option b) {
    return a.some == b.some && (!a.some || fragment_id_height_proof_pair_equal(a.value, b.value));
}
int fragment_id_height_proof_pair_option_compare(struct fragment_id_height_proof_pair_option a, struct fragment_id_height_proof_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fragment_id_height_proof_pair_compare(a.value, b.value);
}
struct min_max_sizes_bool_pair min_max_sizes_bool_pair_clone(struct min_max_sizes_bool_pair x) {
    return x;
}
bool min_max_sizes_bool_pair_equal(struct min_max_sizes_bool_pair a, struct min_max_sizes_bool_pair b) {
    return min_max_sizes_equal(a.first, b.first) && a.second == b.second;
}
int min_max_sizes_bool_pair_compare(struct min_max_sizes_bool_pair a, struct min_max_sizes_bool_pair b) {
    int order = min_max_sizes_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct min_max_sizes_bool_pair_option min_max_sizes_bool_pair_option_clone(struct min_max_sizes_bool_pair_option x) {
    return x;
}
bool min_max_sizes_bool_pair_option_equal(struct min_max_sizes_bool_pair_option a, struct min_max_sizes_bool_pair_option b) {
    return a.some == b.some && (!a.some || min_max_sizes_bool_pair_equal(a.value, b.value));
}
int min_max_sizes_bool_pair_option_compare(struct min_max_sizes_bool_pair_option a, struct min_max_sizes_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return min_max_sizes_bool_pair_compare(a.value, b.value);
}
struct fragment_id_size_pair fragment_id_size_pair_clone(struct fragment_id_size_pair x) {
    return x;
}
bool fragment_id_size_pair_equal(struct fragment_id_size_pair a, struct fragment_id_size_pair b) {
    return fragment_id_equal(a.first, b.first) && a.second == b.second;
}
int fragment_id_size_pair_compare(struct fragment_id_size_pair a, struct fragment_id_size_pair b) {
    int order = fragment_id_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct fragment_id_size_pair_option fragment_id_size_pair_option_clone(struct fragment_id_size_pair_option x) {
    return x;
}
bool fragment_id_size_pair_option_equal(struct fragment_id_size_pair_option a, struct fragment_id_size_pair_option b) {
    return a.some == b.some && (!a.some || fragment_id_size_pair_equal(a.value, b.value));
}
int fragment_id_size_pair_option_compare(struct fragment_id_size_pair_option a, struct fragment_id_size_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fragment_id_size_pair_compare(a.value, b.value);
}
struct fragment_id_bool_pair fragment_id_bool_pair_clone(struct fragment_id_bool_pair x) {
    return x;
}
bool fragment_id_bool_pair_equal(struct fragment_id_bool_pair a, struct fragment_id_bool_pair b) {
    return fragment_id_equal(a.first, b.first) && a.second == b.second;
}
int fragment_id_bool_pair_compare(struct fragment_id_bool_pair a, struct fragment_id_bool_pair b) {
    int order = fragment_id_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct fragment_id_u64_bool_triple fragment_id_u64_bool_triple_clone(struct fragment_id_u64_bool_triple x) {
    return x;
}
bool fragment_id_u64_bool_triple_equal(struct fragment_id_u64_bool_triple a, struct fragment_id_u64_bool_triple b) {
    return fragment_id_equal(a.first, b.first) && a.second == b.second && a.third == b.third;
}
int fragment_id_u64_bool_triple_compare(struct fragment_id_u64_bool_triple a, struct fragment_id_u64_bool_triple b) {
    int order = fragment_id_compare(a.first, b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct fragment_id_u64_bool_triple_option fragment_id_u64_bool_triple_option_clone(struct fragment_id_u64_bool_triple_option x) {
    return x;
}
bool fragment_id_u64_bool_triple_option_equal(struct fragment_id_u64_bool_triple_option a, struct fragment_id_u64_bool_triple_option b) {
    return a.some == b.some && (!a.some || fragment_id_u64_bool_triple_equal(a.value, b.value));
}
int fragment_id_u64_bool_triple_option_compare(struct fragment_id_u64_bool_triple_option a, struct fragment_id_u64_bool_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fragment_id_u64_bool_triple_compare(a.value, b.value);
}
struct scroll_geometry_shared_layout_rect_pair scroll_geometry_shared_layout_rect_pair_clone(struct scroll_geometry_shared_layout_rect_pair x) {
    struct scroll_geometry_shared_layout_rect_pair copy = x;
    copy.first = SHARE(copy.first);
    return copy;
}
bool scroll_geometry_shared_layout_rect_pair_equal(struct scroll_geometry_shared_layout_rect_pair a, struct scroll_geometry_shared_layout_rect_pair b) {
    return (a.first == b.first || (a.first && b.first && scroll_geometry_equal((*a.first), (*b.first)))) && layout_rect_equal(a.second, b.second);
}
int scroll_geometry_shared_layout_rect_pair_compare(struct scroll_geometry_shared_layout_rect_pair a, struct scroll_geometry_shared_layout_rect_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : scroll_geometry_compare((*a.first), (*b.first)));
    return order ? order : layout_rect_compare(a.second, b.second);
}
struct calc_expression_option calc_expression_option_clone(struct calc_expression_option x) {
    return x;
}
bool calc_expression_option_equal(struct calc_expression_option a, struct calc_expression_option b) {
    return a.some == b.some && (!a.some || calc_expression_equal(a.value, b.value));
}
int calc_expression_option_compare(struct calc_expression_option a, struct calc_expression_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return calc_expression_compare(a.value, b.value);
}
struct size_keyword_option size_keyword_option_clone(struct size_keyword_option x) {
    return x;
}
bool size_keyword_option_equal(struct size_keyword_option a, struct size_keyword_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int size_keyword_option_compare(struct size_keyword_option a, struct size_keyword_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct exclusion_space_id_option_break_token_id_option_lines_id_option_triple exclusion_space_id_option_break_token_id_option_lines_id_option_triple_clone(const struct exclusion_space_id_option_break_token_id_option_lines_id_option_triple *x) {
    return *x;
}
bool exclusion_space_id_option_break_token_id_option_lines_id_option_triple_equal(const struct exclusion_space_id_option_break_token_id_option_lines_id_option_triple *a, const struct exclusion_space_id_option_break_token_id_option_lines_id_option_triple *b) {
    return exclusion_space_id_option_equal(a->first, b->first) && break_token_id_option_equal(a->second, b->second) && lines_id_option_equal(a->third, b->third);
}
int exclusion_space_id_option_break_token_id_option_lines_id_option_triple_compare(const struct exclusion_space_id_option_break_token_id_option_lines_id_option_triple *a, const struct exclusion_space_id_option_break_token_id_option_lines_id_option_triple *b) {
    int order = exclusion_space_id_option_compare(a->first, b->first);
    if (!order) order = break_token_id_option_compare(a->second, b->second);
    return order ? order : lines_id_option_compare(a->third, b->third);
}
struct exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_clone(struct exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option x) {
    return x;
}
bool exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_equal(struct exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option a, struct exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option b) {
    return a.some == b.some && (!a.some || exclusion_space_id_option_break_token_id_option_lines_id_option_triple_equal(&a.value, &b.value));
}
int exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_compare(struct exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option a, struct exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return exclusion_space_id_option_break_token_id_option_lines_id_option_triple_compare(&a.value, &b.value);
}
struct released_size_result released_size_result_clone(const struct released_size_result *x) {
    struct released_size_result copy = *x;
    if (copy.ok) copy.value = released_clone(&copy.value);
    return copy;
}
bool released_size_result_equal(const struct released_size_result *a, const struct released_size_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? released_equal(&a->value, &b->value) : a->error == b->error;
}
int released_size_result_compare(const struct released_size_result *a, const struct released_size_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? released_compare(&a->value, &b->value) : (a->error > b->error) - (a->error < b->error);
}
struct space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple_clone(const struct space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple *x) {
    struct space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple copy = *x;
    copy.third = released_size_result_clone(&copy.third);
    return copy;
}
bool space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple_equal(const struct space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple *a, const struct space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple *b) {
    return space_id_equal(a->first, b->first) && exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_equal(a->second, b->second) && released_size_result_equal(&a->third, &b->third);
}
int space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple_compare(const struct space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple *a, const struct space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple *b) {
    int order = space_id_compare(a->first, b->first);
    if (!order) order = exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_compare(a->second, b->second);
    return order ? order : released_size_result_compare(&a->third, &b->third);
}
struct space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple_option space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple_option_clone(struct space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple_option x) {
    struct space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple_option copy = x;
    if (copy.some) copy.value = space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple_clone(&copy.value);
    return copy;
}
bool space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple_option_equal(struct space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple_option a, struct space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple_option b) {
    return a.some == b.some && (!a.some || space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple_equal(&a.value, &b.value));
}
int space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple_option_compare(struct space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple_option a, struct space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple_compare(&a.value, &b.value);
}
struct u128_node_cache_ref_pair_list u128_node_cache_ref_pair_list_clone(struct u128_node_cache_ref_pair_list x) {
    struct u128_node_cache_ref_pair_list copy = COPY(x);
    return copy;
}
bool u128_node_cache_ref_pair_list_equal(struct u128_node_cache_ref_pair_list a, struct u128_node_cache_ref_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u128_node_cache_ref_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u128_node_cache_ref_pair_list_compare(struct u128_node_cache_ref_pair_list a, struct u128_node_cache_ref_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u128_node_cache_ref_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u128_node_cache_ref_pair u128_node_cache_ref_pair_clone(struct u128_node_cache_ref_pair x) {
    return x;
}
bool u128_node_cache_ref_pair_equal(struct u128_node_cache_ref_pair a, struct u128_node_cache_ref_pair b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && node_cache_equal(a.second, b.second)));
}
int u128_node_cache_ref_pair_compare(struct u128_node_cache_ref_pair a, struct u128_node_cache_ref_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : node_cache_compare(a.second, b.second));
}
struct node_key_node_cache_ref_pair_list node_key_node_cache_ref_pair_list_clone(struct node_key_node_cache_ref_pair_list x) {
    struct node_key_node_cache_ref_pair_list copy = COPY(x);
    return copy;
}
bool node_key_node_cache_ref_pair_list_equal(struct node_key_node_cache_ref_pair_list a, struct node_key_node_cache_ref_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_key_node_cache_ref_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int node_key_node_cache_ref_pair_list_compare(struct node_key_node_cache_ref_pair_list a, struct node_key_node_cache_ref_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_key_node_cache_ref_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct node_key_node_cache_ref_pair node_key_node_cache_ref_pair_clone(struct node_key_node_cache_ref_pair x) {
    return x;
}
bool node_key_node_cache_ref_pair_equal(struct node_key_node_cache_ref_pair a, struct node_key_node_cache_ref_pair b) {
    return node_key_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && node_cache_equal(a.second, b.second)));
}
int node_key_node_cache_ref_pair_compare(struct node_key_node_cache_ref_pair a, struct node_key_node_cache_ref_pair b) {
    int order = node_key_compare(a.first, b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : node_cache_compare(a.second, b.second));
}
struct node_key_observed_node_ref_bool_triple node_key_observed_node_ref_bool_triple_clone(struct node_key_observed_node_ref_bool_triple x) {
    return x;
}
bool node_key_observed_node_ref_bool_triple_equal(struct node_key_observed_node_ref_bool_triple a, struct node_key_observed_node_ref_bool_triple b) {
    return node_key_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && observed_node_equal(a.second, b.second))) && a.third == b.third;
}
int node_key_observed_node_ref_bool_triple_compare(struct node_key_observed_node_ref_bool_triple a, struct node_key_observed_node_ref_bool_triple b) {
    int order = node_key_compare(a.first, b.first);
    if (!order) order = (!a.second || !b.second ? !!a.second - !!b.second : observed_node_compare(a.second, b.second));
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct placed_child_list_option placed_child_list_option_clone(struct placed_child_list_option x) {
    struct placed_child_list_option copy = x;
    if (copy.some) copy.value = placed_child_list_clone(copy.value);
    return copy;
}
bool placed_child_list_option_equal(struct placed_child_list_option a, struct placed_child_list_option b) {
    return a.some == b.some && (!a.some || placed_child_list_equal(a.value, b.value));
}
int placed_child_list_option_compare(struct placed_child_list_option a, struct placed_child_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return placed_child_list_compare(a.value, b.value);
}
struct placed_child_option placed_child_option_clone(struct placed_child_option x) {
    return x;
}
bool placed_child_option_equal(struct placed_child_option a, struct placed_child_option b) {
    return a.some == b.some && (!a.some || placed_child_equal(a.value, b.value));
}
int placed_child_option_compare(struct placed_child_option a, struct placed_child_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return placed_child_compare(a.value, b.value);
}
struct layout_receipt_receipt_diff_job_box_result layout_receipt_receipt_diff_job_box_result_clone(const struct layout_receipt_receipt_diff_job_box_result *x) {
    struct layout_receipt_receipt_diff_job_box_result copy = *x;
    if (copy.ok) copy.value = layout_receipt_clone(&copy.value);
    if (!copy.ok) copy.error = copy.error ? BOX(receipt_diff_job_clone(copy.error)) : nullptr;
    return copy;
}
bool layout_receipt_receipt_diff_job_box_result_equal(const struct layout_receipt_receipt_diff_job_box_result *a, const struct layout_receipt_receipt_diff_job_box_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? layout_receipt_equal(&a->value, &b->value) : (a->error == b->error || (a->error && b->error && receipt_diff_job_equal(a->error, b->error)));
}
int layout_receipt_receipt_diff_job_box_result_compare(const struct layout_receipt_receipt_diff_job_box_result *a, const struct layout_receipt_receipt_diff_job_box_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? layout_receipt_compare(&a->value, &b->value) : (!a->error || !b->error ? !!a->error - !!b->error : receipt_diff_job_compare(a->error, b->error));
}
struct layout_receipt_receipt_diff_job_box_result_option layout_receipt_receipt_diff_job_box_result_option_clone(struct layout_receipt_receipt_diff_job_box_result_option x) {
    struct layout_receipt_receipt_diff_job_box_result_option copy = x;
    if (copy.some) copy.value = layout_receipt_receipt_diff_job_box_result_clone(&copy.value);
    return copy;
}
bool layout_receipt_receipt_diff_job_box_result_option_equal(struct layout_receipt_receipt_diff_job_box_result_option a, struct layout_receipt_receipt_diff_job_box_result_option b) {
    return a.some == b.some && (!a.some || layout_receipt_receipt_diff_job_box_result_equal(&a.value, &b.value));
}
int layout_receipt_receipt_diff_job_box_result_option_compare(struct layout_receipt_receipt_diff_job_box_result_option a, struct layout_receipt_receipt_diff_job_box_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_receipt_receipt_diff_job_box_result_compare(&a.value, &b.value);
}
struct cold_obs_ref_list cold_obs_ref_list_clone(struct cold_obs_ref_list x) {
    struct cold_obs_ref_list copy = COPY(x);
    return copy;
}
bool cold_obs_ref_list_equal(struct cold_obs_ref_list a, struct cold_obs_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && cold_obs_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int cold_obs_ref_list_compare(struct cold_obs_ref_list a, struct cold_obs_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : cold_obs_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct min_max_sizes_layout_unit_pair min_max_sizes_layout_unit_pair_clone(struct min_max_sizes_layout_unit_pair x) {
    return x;
}
bool min_max_sizes_layout_unit_pair_equal(struct min_max_sizes_layout_unit_pair a, struct min_max_sizes_layout_unit_pair b) {
    return min_max_sizes_equal(a.first, b.first) && layout_unit_equal(a.second, b.second);
}
int min_max_sizes_layout_unit_pair_compare(struct min_max_sizes_layout_unit_pair a, struct min_max_sizes_layout_unit_pair b) {
    int order = min_max_sizes_compare(a.first, b.first);
    return order ? order : layout_unit_compare(a.second, b.second);
}
struct inline_transfer_option inline_transfer_option_clone(struct inline_transfer_option x) {
    return x;
}
bool inline_transfer_option_equal(struct inline_transfer_option a, struct inline_transfer_option b) {
    return a.some == b.some && (!a.some || inline_transfer_equal(&a.value, &b.value));
}
int inline_transfer_option_compare(struct inline_transfer_option a, struct inline_transfer_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return inline_transfer_compare(&a.value, &b.value);
}
struct node_key_lanes_record_shared_map node_key_lanes_record_shared_map_clone(struct node_key_lanes_record_shared_map x) {
    struct node_key_lanes_record_shared_map copy = COPY(x);
    EACH (item, copy) {
        item->value = SHARE(item->value);
    }
    return copy;
}
bool node_key_lanes_record_shared_map_equal(struct node_key_lanes_record_shared_map a, struct node_key_lanes_record_shared_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_key_equal(a.at[i].key, b.at[i].key) && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && lanes_record_equal(a.at[i].value, b.at[i].value))))) return false;
    return true;
}
int node_key_lanes_record_shared_map_compare(struct node_key_lanes_record_shared_map a, struct node_key_lanes_record_shared_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_key_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : lanes_record_compare(a.at[i].value, b.at[i].value));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct style_align_items_bool_pair style_align_items_bool_pair_clone(struct style_align_items_bool_pair x) {
    return x;
}
bool style_align_items_bool_pair_equal(struct style_align_items_bool_pair a, struct style_align_items_bool_pair b) {
    return a.first == b.first && a.second == b.second;
}
int style_align_items_bool_pair_compare(struct style_align_items_bool_pair a, struct style_align_items_bool_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct child_summary_option child_summary_option_clone(struct child_summary_option x) {
    return x;
}
bool child_summary_option_equal(struct child_summary_option a, struct child_summary_option b) {
    return a.some == b.some && (!a.some || child_summary_equal(&a.value, &b.value));
}
int child_summary_option_compare(struct child_summary_option a, struct child_summary_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return child_summary_compare(&a.value, &b.value);
}
struct subtree_deps_subtree_hints_layout_refusal_option_triple subtree_deps_subtree_hints_layout_refusal_option_triple_clone(const struct subtree_deps_subtree_hints_layout_refusal_option_triple *x) {
    return *x;
}
bool subtree_deps_subtree_hints_layout_refusal_option_triple_equal(const struct subtree_deps_subtree_hints_layout_refusal_option_triple *a, const struct subtree_deps_subtree_hints_layout_refusal_option_triple *b) {
    return subtree_deps_equal(a->first, b->first) && subtree_hints_equal(a->second, b->second) && layout_refusal_option_equal(a->third, b->third);
}
int subtree_deps_subtree_hints_layout_refusal_option_triple_compare(const struct subtree_deps_subtree_hints_layout_refusal_option_triple *a, const struct subtree_deps_subtree_hints_layout_refusal_option_triple *b) {
    int order = subtree_deps_compare(a->first, b->first);
    if (!order) order = subtree_hints_compare(a->second, b->second);
    return order ? order : layout_refusal_option_compare(a->third, b->third);
}
struct node_key_size_pair_option node_key_size_pair_option_clone(struct node_key_size_pair_option x) {
    return x;
}
bool node_key_size_pair_option_equal(struct node_key_size_pair_option a, struct node_key_size_pair_option b) {
    return a.some == b.some && (!a.some || node_key_size_pair_equal(a.value, b.value));
}
int node_key_size_pair_option_compare(struct node_key_size_pair_option a, struct node_key_size_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return node_key_size_pair_compare(a.value, b.value);
}
struct subtree_deps_option subtree_deps_option_clone(struct subtree_deps_option x) {
    return x;
}
bool subtree_deps_option_equal(struct subtree_deps_option a, struct subtree_deps_option b) {
    return a.some == b.some && (!a.some || subtree_deps_equal(a.value, b.value));
}
int subtree_deps_option_compare(struct subtree_deps_option a, struct subtree_deps_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return subtree_deps_compare(a.value, b.value);
}
struct child_list_chunk_shared_list_option child_list_chunk_shared_list_option_clone(struct child_list_chunk_shared_list_option x) {
    struct child_list_chunk_shared_list_option copy = x;
    if (copy.some) copy.value = child_list_chunk_shared_list_clone(copy.value);
    return copy;
}
bool child_list_chunk_shared_list_option_equal(struct child_list_chunk_shared_list_option a, struct child_list_chunk_shared_list_option b) {
    return a.some == b.some && (!a.some || child_list_chunk_shared_list_equal(a.value, b.value));
}
int child_list_chunk_shared_list_option_compare(struct child_list_chunk_shared_list_option a, struct child_list_chunk_shared_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return child_list_chunk_shared_list_compare(a.value, b.value);
}
struct u64_list_fragment_id_fragment_id_pair_set_pair u64_list_fragment_id_fragment_id_pair_set_pair_clone(const struct u64_list_fragment_id_fragment_id_pair_set_pair *x) {
    struct u64_list_fragment_id_fragment_id_pair_set_pair copy = *x;
    copy.first = u64_list_clone(copy.first);
    copy.second = fragment_id_fragment_id_pair_set_clone(copy.second);
    return copy;
}
bool u64_list_fragment_id_fragment_id_pair_set_pair_equal(const struct u64_list_fragment_id_fragment_id_pair_set_pair *a, const struct u64_list_fragment_id_fragment_id_pair_set_pair *b) {
    return u64_list_equal(a->first, b->first) && fragment_id_fragment_id_pair_set_equal(a->second, b->second);
}
int u64_list_fragment_id_fragment_id_pair_set_pair_compare(const struct u64_list_fragment_id_fragment_id_pair_set_pair *a, const struct u64_list_fragment_id_fragment_id_pair_set_pair *b) {
    int order = u64_list_compare(a->first, b->first);
    return order ? order : fragment_id_fragment_id_pair_set_compare(a->second, b->second);
}
struct layout_receipt_node_key_list_pair layout_receipt_node_key_list_pair_clone(const struct layout_receipt_node_key_list_pair *x) {
    struct layout_receipt_node_key_list_pair copy = *x;
    copy.first = layout_receipt_clone(&copy.first);
    copy.second = node_key_list_clone(copy.second);
    return copy;
}
bool layout_receipt_node_key_list_pair_equal(const struct layout_receipt_node_key_list_pair *a, const struct layout_receipt_node_key_list_pair *b) {
    return layout_receipt_equal(&a->first, &b->first) && node_key_list_equal(a->second, b->second);
}
int layout_receipt_node_key_list_pair_compare(const struct layout_receipt_node_key_list_pair *a, const struct layout_receipt_node_key_list_pair *b) {
    int order = layout_receipt_compare(&a->first, &b->first);
    return order ? order : node_key_list_compare(a->second, b->second);
}
struct size_receipt_children_pair size_receipt_children_pair_clone(const struct size_receipt_children_pair *x) {
    return *x;
}
bool size_receipt_children_pair_equal(const struct size_receipt_children_pair *a, const struct size_receipt_children_pair *b) {
    return a->first == b->first && receipt_children_equal(&a->second, &b->second);
}
int size_receipt_children_pair_compare(const struct size_receipt_children_pair *a, const struct size_receipt_children_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : receipt_children_compare(&a->second, &b->second);
}
struct child_list_baselines_scroll_content_triple child_list_baselines_scroll_content_triple_clone(const struct child_list_baselines_scroll_content_triple *x) {
    struct child_list_baselines_scroll_content_triple copy = *x;
    copy.first = child_list_clone(&copy.first);
    return copy;
}
bool child_list_baselines_scroll_content_triple_equal(const struct child_list_baselines_scroll_content_triple *a, const struct child_list_baselines_scroll_content_triple *b) {
    return child_list_equal(&a->first, &b->first) && baselines_equal(a->second, b->second) && scroll_content_equal(a->third, b->third);
}
int child_list_baselines_scroll_content_triple_compare(const struct child_list_baselines_scroll_content_triple *a, const struct child_list_baselines_scroll_content_triple *b) {
    int order = child_list_compare(&a->first, &b->first);
    if (!order) order = baselines_compare(a->second, b->second);
    return order ? order : scroll_content_compare(a->third, b->third);
}
struct child_list_baselines_scroll_content_triple_option child_list_baselines_scroll_content_triple_option_clone(struct child_list_baselines_scroll_content_triple_option x) {
    struct child_list_baselines_scroll_content_triple_option copy = x;
    if (copy.some) copy.value = child_list_baselines_scroll_content_triple_clone(&copy.value);
    return copy;
}
bool child_list_baselines_scroll_content_triple_option_equal(struct child_list_baselines_scroll_content_triple_option a, struct child_list_baselines_scroll_content_triple_option b) {
    return a.some == b.some && (!a.some || child_list_baselines_scroll_content_triple_equal(&a.value, &b.value));
}
int child_list_baselines_scroll_content_triple_option_compare(struct child_list_baselines_scroll_content_triple_option a, struct child_list_baselines_scroll_content_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return child_list_baselines_scroll_content_triple_compare(&a.value, &b.value);
}
struct child_resume_option child_resume_option_clone(struct child_resume_option x) {
    struct child_resume_option copy = x;
    if (copy.some) copy.value = child_resume_clone(&copy.value);
    return copy;
}
bool child_resume_option_equal(struct child_resume_option a, struct child_resume_option b) {
    return a.some == b.some && (!a.some || child_resume_equal(&a.value, &b.value));
}
int child_resume_option_compare(struct child_resume_option a, struct child_resume_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return child_resume_compare(&a.value, &b.value);
}
struct height_proof_estimate_revision_option_frame_answer_triple height_proof_estimate_revision_option_frame_answer_triple_clone(const struct height_proof_estimate_revision_option_frame_answer_triple *x) {
    return *x;
}
bool height_proof_estimate_revision_option_frame_answer_triple_equal(const struct height_proof_estimate_revision_option_frame_answer_triple *a, const struct height_proof_estimate_revision_option_frame_answer_triple *b) {
    return a->first == b->first && estimate_revision_option_equal(a->second, b->second) && frame_answer_equal(a->third, b->third);
}
int height_proof_estimate_revision_option_frame_answer_triple_compare(const struct height_proof_estimate_revision_option_frame_answer_triple *a, const struct height_proof_estimate_revision_option_frame_answer_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = estimate_revision_option_compare(a->second, b->second);
    return order ? order : frame_answer_compare(a->third, b->third);
}
struct node_key_option_option node_key_option_option_clone(struct node_key_option_option x) {
    return x;
}
bool node_key_option_option_equal(struct node_key_option_option a, struct node_key_option_option b) {
    return a.some == b.some && (!a.some || node_key_option_equal(a.value, b.value));
}
int node_key_option_option_compare(struct node_key_option_option a, struct node_key_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return node_key_option_compare(a.value, b.value);
}
struct calc_id_f64_f64_triple calc_id_f64_f64_triple_clone(struct calc_id_f64_f64_triple x) {
    return x;
}
bool calc_id_f64_f64_triple_equal(struct calc_id_f64_f64_triple a, struct calc_id_f64_f64_triple b) {
    return calc_id_equal(a.first, b.first) && a.second == b.second && a.third == b.third;
}
int calc_id_f64_f64_triple_compare(struct calc_id_f64_f64_triple a, struct calc_id_f64_f64_triple b) {
    int order = calc_id_compare(a.first, b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct intrinsic_size_keyword_option intrinsic_size_keyword_option_clone(struct intrinsic_size_keyword_option x) {
    return x;
}
bool intrinsic_size_keyword_option_equal(struct intrinsic_size_keyword_option a, struct intrinsic_size_keyword_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int intrinsic_size_keyword_option_compare(struct intrinsic_size_keyword_option a, struct intrinsic_size_keyword_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct fragment_release_option fragment_release_option_clone(struct fragment_release_option x) {
    struct fragment_release_option copy = x;
    if (copy.some) copy.value = fragment_release_clone(&copy.value);
    return copy;
}
bool fragment_release_option_equal(struct fragment_release_option a, struct fragment_release_option b) {
    return a.some == b.some && (!a.some || fragment_release_equal(&a.value, &b.value));
}
int fragment_release_option_compare(struct fragment_release_option a, struct fragment_release_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fragment_release_compare(&a.value, &b.value);
}
struct fragment_id_u64_child_summary_triple fragment_id_u64_child_summary_triple_clone(const struct fragment_id_u64_child_summary_triple *x) {
    return *x;
}
bool fragment_id_u64_child_summary_triple_equal(const struct fragment_id_u64_child_summary_triple *a, const struct fragment_id_u64_child_summary_triple *b) {
    return fragment_id_equal(a->first, b->first) && a->second == b->second && child_summary_equal(&a->third, &b->third);
}
int fragment_id_u64_child_summary_triple_compare(const struct fragment_id_u64_child_summary_triple *a, const struct fragment_id_u64_child_summary_triple *b) {
    int order = fragment_id_compare(a->first, b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : child_summary_compare(&a->third, &b->third);
}
struct fragment_id_u64_child_summary_triple_option fragment_id_u64_child_summary_triple_option_clone(struct fragment_id_u64_child_summary_triple_option x) {
    return x;
}
bool fragment_id_u64_child_summary_triple_option_equal(struct fragment_id_u64_child_summary_triple_option a, struct fragment_id_u64_child_summary_triple_option b) {
    return a.some == b.some && (!a.some || fragment_id_u64_child_summary_triple_equal(&a.value, &b.value));
}
int fragment_id_u64_child_summary_triple_option_compare(struct fragment_id_u64_child_summary_triple_option a, struct fragment_id_u64_child_summary_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fragment_id_u64_child_summary_triple_compare(&a.value, &b.value);
}
struct node_key_solver_pair node_key_solver_pair_clone(struct node_key_solver_pair x) {
    return x;
}
bool node_key_solver_pair_equal(struct node_key_solver_pair a, struct node_key_solver_pair b) {
    return node_key_equal(a.first, b.first) && a.second == b.second;
}
int node_key_solver_pair_compare(struct node_key_solver_pair a, struct node_key_solver_pair b) {
    int order = node_key_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct line_selection_extension_layout_unit_pair line_selection_extension_layout_unit_pair_clone(const struct line_selection_extension_layout_unit_pair *x) {
    return *x;
}
bool line_selection_extension_layout_unit_pair_equal(const struct line_selection_extension_layout_unit_pair *a, const struct line_selection_extension_layout_unit_pair *b) {
    return line_selection_extension_equal(&a->first, &b->first) && layout_unit_equal(a->second, b->second);
}
int line_selection_extension_layout_unit_pair_compare(const struct line_selection_extension_layout_unit_pair *a, const struct line_selection_extension_layout_unit_pair *b) {
    int order = line_selection_extension_compare(&a->first, &b->first);
    return order ? order : layout_unit_compare(a->second, b->second);
}
struct line_selection_extension_layout_unit_pair_option line_selection_extension_layout_unit_pair_option_clone(struct line_selection_extension_layout_unit_pair_option x) {
    return x;
}
bool line_selection_extension_layout_unit_pair_option_equal(struct line_selection_extension_layout_unit_pair_option a, struct line_selection_extension_layout_unit_pair_option b) {
    return a.some == b.some && (!a.some || line_selection_extension_layout_unit_pair_equal(&a.value, &b.value));
}
int line_selection_extension_layout_unit_pair_option_compare(struct line_selection_extension_layout_unit_pair_option a, struct line_selection_extension_layout_unit_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return line_selection_extension_layout_unit_pair_compare(&a.value, &b.value);
}
struct font_instance_option font_instance_option_clone(struct font_instance_option x) {
    return x;
}
bool font_instance_option_equal(struct font_instance_option a, struct font_instance_option b) {
    return a.some == b.some && (!a.some || font_instance_equal(a.value, b.value));
}
int font_instance_option_compare(struct font_instance_option a, struct font_instance_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return font_instance_compare(a.value, b.value);
}
struct font_instance_option_option font_instance_option_option_clone(struct font_instance_option_option x) {
    return x;
}
bool font_instance_option_option_equal(struct font_instance_option_option a, struct font_instance_option_option b) {
    return a.some == b.some && (!a.some || font_instance_option_equal(a.value, b.value));
}
int font_instance_option_option_compare(struct font_instance_option_option a, struct font_instance_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return font_instance_option_compare(a.value, b.value);
}
struct node_key_bool_pair_list node_key_bool_pair_list_clone(struct node_key_bool_pair_list x) {
    struct node_key_bool_pair_list copy = COPY(x);
    return copy;
}
bool node_key_bool_pair_list_equal(struct node_key_bool_pair_list a, struct node_key_bool_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_key_bool_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int node_key_bool_pair_list_compare(struct node_key_bool_pair_list a, struct node_key_bool_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_key_bool_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct shape_input_shaped_run_shared_shape_failure_result_option_map shape_input_shaped_run_shared_shape_failure_result_option_map_clone(struct shape_input_shaped_run_shared_shape_failure_result_option_map x) {
    struct shape_input_shaped_run_shared_shape_failure_result_option_map copy = COPY(x);
    EACH (item, copy) {
        item->key = shape_input_clone(&item->key);
        item->value = shaped_run_shared_shape_failure_result_option_clone(item->value);
    }
    return copy;
}
bool shape_input_shaped_run_shared_shape_failure_result_option_map_equal(struct shape_input_shaped_run_shared_shape_failure_result_option_map a, struct shape_input_shaped_run_shared_shape_failure_result_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(shape_input_equal(&a.at[i].key, &b.at[i].key) && shaped_run_shared_shape_failure_result_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int shape_input_shaped_run_shared_shape_failure_result_option_map_compare(struct shape_input_shaped_run_shared_shape_failure_result_option_map a, struct shape_input_shaped_run_shared_shape_failure_result_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = shape_input_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = shaped_run_shared_shape_failure_result_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct text_orientation_option text_orientation_option_clone(struct text_orientation_option x) {
    return x;
}
bool text_orientation_option_equal(struct text_orientation_option a, struct text_orientation_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int text_orientation_option_compare(struct text_orientation_option a, struct text_orientation_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct font_instance_f32_pair font_instance_f32_pair_clone(struct font_instance_f32_pair x) {
    return x;
}
bool font_instance_f32_pair_equal(struct font_instance_f32_pair a, struct font_instance_f32_pair b) {
    return font_instance_equal(a.first, b.first) && a.second == b.second;
}
int font_instance_f32_pair_compare(struct font_instance_f32_pair a, struct font_instance_f32_pair b) {
    int order = font_instance_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct font_instance_f32_pair_option font_instance_f32_pair_option_clone(struct font_instance_f32_pair_option x) {
    return x;
}
bool font_instance_f32_pair_option_equal(struct font_instance_f32_pair_option a, struct font_instance_f32_pair_option b) {
    return a.some == b.some && (!a.some || font_instance_f32_pair_equal(a.value, b.value));
}
int font_instance_f32_pair_option_compare(struct font_instance_f32_pair_option a, struct font_instance_f32_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return font_instance_f32_pair_compare(a.value, b.value);
}
struct font_instance_f32_map font_instance_f32_map_clone(struct font_instance_f32_map x) {
    struct font_instance_f32_map copy = COPY(x);
    return copy;
}
bool font_instance_f32_map_equal(struct font_instance_f32_map a, struct font_instance_f32_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(font_instance_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int font_instance_f32_map_compare(struct font_instance_f32_map a, struct font_instance_f32_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = font_instance_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct font_instance_font_metrics_pair font_instance_font_metrics_pair_clone(const struct font_instance_font_metrics_pair *x) {
    return *x;
}
bool font_instance_font_metrics_pair_equal(const struct font_instance_font_metrics_pair *a, const struct font_instance_font_metrics_pair *b) {
    return font_instance_equal(a->first, b->first) && font_metrics_equal(a->second, b->second);
}
int font_instance_font_metrics_pair_compare(const struct font_instance_font_metrics_pair *a, const struct font_instance_font_metrics_pair *b) {
    int order = font_instance_compare(a->first, b->first);
    return order ? order : font_metrics_compare(a->second, b->second);
}
struct font_instance_font_metrics_pair_option font_instance_font_metrics_pair_option_clone(struct font_instance_font_metrics_pair_option x) {
    return x;
}
bool font_instance_font_metrics_pair_option_equal(struct font_instance_font_metrics_pair_option a, struct font_instance_font_metrics_pair_option b) {
    return a.some == b.some && (!a.some || font_instance_font_metrics_pair_equal(&a.value, &b.value));
}
int font_instance_font_metrics_pair_option_compare(struct font_instance_font_metrics_pair_option a, struct font_instance_font_metrics_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return font_instance_font_metrics_pair_compare(&a.value, &b.value);
}
struct font_instance_font_metrics_map font_instance_font_metrics_map_clone(struct font_instance_font_metrics_map x) {
    struct font_instance_font_metrics_map copy = COPY(x);
    return copy;
}
bool font_instance_font_metrics_map_equal(struct font_instance_font_metrics_map a, struct font_instance_font_metrics_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(font_instance_equal(a.at[i].key, b.at[i].key) && font_metrics_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int font_instance_font_metrics_map_compare(struct font_instance_font_metrics_map a, struct font_instance_font_metrics_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = font_instance_compare(a.at[i].key, b.at[i].key);
        if (!order) order = font_metrics_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct font_instance_glyph_list_pair font_instance_glyph_list_pair_clone(const struct font_instance_glyph_list_pair *x) {
    struct font_instance_glyph_list_pair copy = *x;
    copy.second = glyph_list_clone(copy.second);
    return copy;
}
bool font_instance_glyph_list_pair_equal(const struct font_instance_glyph_list_pair *a, const struct font_instance_glyph_list_pair *b) {
    return font_instance_equal(a->first, b->first) && glyph_list_equal(a->second, b->second);
}
int font_instance_glyph_list_pair_compare(const struct font_instance_glyph_list_pair *a, const struct font_instance_glyph_list_pair *b) {
    int order = font_instance_compare(a->first, b->first);
    return order ? order : glyph_list_compare(a->second, b->second);
}
struct shaped_run_shape_failure_result shaped_run_shape_failure_result_clone(const struct shaped_run_shape_failure_result *x) {
    struct shaped_run_shape_failure_result copy = *x;
    if (copy.ok) copy.value = shaped_run_clone(&copy.value);
    return copy;
}
bool shaped_run_shape_failure_result_equal(const struct shaped_run_shape_failure_result *a, const struct shaped_run_shape_failure_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? shaped_run_equal(&a->value, &b->value) : a->error == b->error;
}
int shaped_run_shape_failure_result_compare(const struct shaped_run_shape_failure_result *a, const struct shaped_run_shape_failure_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? shaped_run_compare(&a->value, &b->value) : (a->error > b->error) - (a->error < b->error);
}
struct shaped_run_shape_failure_result_option shaped_run_shape_failure_result_option_clone(struct shaped_run_shape_failure_result_option x) {
    struct shaped_run_shape_failure_result_option copy = x;
    if (copy.some) copy.value = shaped_run_shape_failure_result_clone(&copy.value);
    return copy;
}
bool shaped_run_shape_failure_result_option_equal(struct shaped_run_shape_failure_result_option a, struct shaped_run_shape_failure_result_option b) {
    return a.some == b.some && (!a.some || shaped_run_shape_failure_result_equal(&a.value, &b.value));
}
int shaped_run_shape_failure_result_option_compare(struct shaped_run_shape_failure_result_option a, struct shaped_run_shape_failure_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return shaped_run_shape_failure_result_compare(&a.value, &b.value);
}
struct shaped_run_shape_failure_result_option_bool_pair shaped_run_shape_failure_result_option_bool_pair_clone(const struct shaped_run_shape_failure_result_option_bool_pair *x) {
    struct shaped_run_shape_failure_result_option_bool_pair copy = *x;
    copy.first = shaped_run_shape_failure_result_option_clone(copy.first);
    return copy;
}
bool shaped_run_shape_failure_result_option_bool_pair_equal(const struct shaped_run_shape_failure_result_option_bool_pair *a, const struct shaped_run_shape_failure_result_option_bool_pair *b) {
    return shaped_run_shape_failure_result_option_equal(a->first, b->first) && a->second == b->second;
}
int shaped_run_shape_failure_result_option_bool_pair_compare(const struct shaped_run_shape_failure_result_option_bool_pair *a, const struct shaped_run_shape_failure_result_option_bool_pair *b) {
    int order = shaped_run_shape_failure_result_option_compare(a->first, b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct style_display_option style_display_option_clone(struct style_display_option x) {
    return x;
}
bool style_display_option_equal(struct style_display_option a, struct style_display_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int style_display_option_compare(struct style_display_option a, struct style_display_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct size_node_key_pair_option size_node_key_pair_option_clone(struct size_node_key_pair_option x) {
    return x;
}
bool size_node_key_pair_option_equal(struct size_node_key_pair_option a, struct size_node_key_pair_option b) {
    return a.some == b.some && (!a.some || size_node_key_pair_equal(a.value, b.value));
}
int size_node_key_pair_option_compare(struct size_node_key_pair_option a, struct size_node_key_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_node_key_pair_compare(a.value, b.value);
}
struct size_node_key_layout_unit_triple_list size_node_key_layout_unit_triple_list_clone(struct size_node_key_layout_unit_triple_list x) {
    struct size_node_key_layout_unit_triple_list copy = COPY(x);
    return copy;
}
bool size_node_key_layout_unit_triple_list_equal(struct size_node_key_layout_unit_triple_list a, struct size_node_key_layout_unit_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_node_key_layout_unit_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_node_key_layout_unit_triple_list_compare(struct size_node_key_layout_unit_triple_list a, struct size_node_key_layout_unit_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_node_key_layout_unit_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_node_key_layout_unit_triple size_node_key_layout_unit_triple_clone(struct size_node_key_layout_unit_triple x) {
    return x;
}
bool size_node_key_layout_unit_triple_equal(struct size_node_key_layout_unit_triple a, struct size_node_key_layout_unit_triple b) {
    return a.first == b.first && node_key_equal(a.second, b.second) && layout_unit_equal(a.third, b.third);
}
int size_node_key_layout_unit_triple_compare(struct size_node_key_layout_unit_triple a, struct size_node_key_layout_unit_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = node_key_compare(a.second, b.second);
    return order ? order : layout_unit_compare(a.third, b.third);
}
struct node_key_size_size_triple node_key_size_size_triple_clone(struct node_key_size_size_triple x) {
    return x;
}
bool node_key_size_size_triple_equal(struct node_key_size_size_triple a, struct node_key_size_size_triple b) {
    return node_key_equal(a.first, b.first) && a.second == b.second && a.third == b.third;
}
int node_key_size_size_triple_compare(struct node_key_size_size_triple a, struct node_key_size_size_triple b) {
    int order = node_key_compare(a.first, b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct node_key_size_size_triple_option node_key_size_size_triple_option_clone(struct node_key_size_size_triple_option x) {
    return x;
}
bool node_key_size_size_triple_option_equal(struct node_key_size_size_triple_option a, struct node_key_size_size_triple_option b) {
    return a.some == b.some && (!a.some || node_key_size_size_triple_equal(a.value, b.value));
}
int node_key_size_size_triple_option_compare(struct node_key_size_size_triple_option a, struct node_key_size_size_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return node_key_size_size_triple_compare(a.value, b.value);
}
struct node_key_fragment_id_map node_key_fragment_id_map_clone(struct node_key_fragment_id_map x) {
    struct node_key_fragment_id_map copy = COPY(x);
    return copy;
}
bool node_key_fragment_id_map_equal(struct node_key_fragment_id_map a, struct node_key_fragment_id_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_key_equal(a.at[i].key, b.at[i].key) && fragment_id_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int node_key_fragment_id_map_compare(struct node_key_fragment_id_map a, struct node_key_fragment_id_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_key_compare(a.at[i].key, b.at[i].key);
        if (!order) order = fragment_id_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct node_key_u32_map node_key_u32_map_clone(struct node_key_u32_map x) {
    struct node_key_u32_map copy = COPY(x);
    return copy;
}
bool node_key_u32_map_equal(struct node_key_u32_map a, struct node_key_u32_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_key_equal(a.at[i].key, b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int node_key_u32_map_compare(struct node_key_u32_map a, struct node_key_u32_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_key_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct scroll_content_option scroll_content_option_clone(struct scroll_content_option x) {
    return x;
}
bool scroll_content_option_equal(struct scroll_content_option a, struct scroll_content_option b) {
    return a.some == b.some && (!a.some || scroll_content_equal(a.value, b.value));
}
int scroll_content_option_compare(struct scroll_content_option a, struct scroll_content_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scroll_content_compare(a.value, b.value);
}
struct layout_rect_scroll_geometry_shared_pair layout_rect_scroll_geometry_shared_pair_clone(struct layout_rect_scroll_geometry_shared_pair x) {
    struct layout_rect_scroll_geometry_shared_pair copy = x;
    copy.second = SHARE(copy.second);
    return copy;
}
bool layout_rect_scroll_geometry_shared_pair_equal(struct layout_rect_scroll_geometry_shared_pair a, struct layout_rect_scroll_geometry_shared_pair b) {
    return layout_rect_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && scroll_geometry_equal((*a.second), (*b.second))));
}
int layout_rect_scroll_geometry_shared_pair_compare(struct layout_rect_scroll_geometry_shared_pair a, struct layout_rect_scroll_geometry_shared_pair b) {
    int order = layout_rect_compare(a.first, b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : scroll_geometry_compare((*a.second), (*b.second)));
}
struct baselines_option baselines_option_clone(struct baselines_option x) {
    return x;
}
bool baselines_option_equal(struct baselines_option a, struct baselines_option b) {
    return a.some == b.some && (!a.some || baselines_equal(a.value, b.value));
}
int baselines_option_compare(struct baselines_option a, struct baselines_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return baselines_compare(a.value, b.value);
}
struct layout_sum_margin_strut_pair layout_sum_margin_strut_pair_clone(struct layout_sum_margin_strut_pair x) {
    return x;
}
bool layout_sum_margin_strut_pair_equal(struct layout_sum_margin_strut_pair a, struct layout_sum_margin_strut_pair b) {
    return layout_sum_equal(a.first, b.first) && margin_strut_equal(a.second, b.second);
}
int layout_sum_margin_strut_pair_compare(struct layout_sum_margin_strut_pair a, struct layout_sum_margin_strut_pair b) {
    int order = layout_sum_compare(a.first, b.first);
    return order ? order : margin_strut_compare(a.second, b.second);
}
struct layout_sum_margin_strut_pair_option layout_sum_margin_strut_pair_option_clone(struct layout_sum_margin_strut_pair_option x) {
    return x;
}
bool layout_sum_margin_strut_pair_option_equal(struct layout_sum_margin_strut_pair_option a, struct layout_sum_margin_strut_pair_option b) {
    return a.some == b.some && (!a.some || layout_sum_margin_strut_pair_equal(a.value, b.value));
}
int layout_sum_margin_strut_pair_option_compare(struct layout_sum_margin_strut_pair_option a, struct layout_sum_margin_strut_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_sum_margin_strut_pair_compare(a.value, b.value);
}
struct node_key_constraint_space_ref_style_box_style_ref_triple node_key_constraint_space_ref_style_box_style_ref_triple_clone(struct node_key_constraint_space_ref_style_box_style_ref_triple x) {
    return x;
}
bool node_key_constraint_space_ref_style_box_style_ref_triple_equal(struct node_key_constraint_space_ref_style_box_style_ref_triple a, struct node_key_constraint_space_ref_style_box_style_ref_triple b) {
    return node_key_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && constraint_space_equal(a.second, b.second))) && (a.third == b.third || (a.third && b.third && style_box_style_equal(a.third, b.third)));
}
int node_key_constraint_space_ref_style_box_style_ref_triple_compare(struct node_key_constraint_space_ref_style_box_style_ref_triple a, struct node_key_constraint_space_ref_style_box_style_ref_triple b) {
    int order = node_key_compare(a.first, b.first);
    if (!order) order = (!a.second || !b.second ? !!a.second - !!b.second : constraint_space_compare(a.second, b.second));
    return order ? order : (!a.third || !b.third ? !!a.third - !!b.third : style_box_style_compare(a.third, b.third));
}
struct node_key_node_info_ref_measure_leaf_mut_triple node_key_node_info_ref_measure_leaf_mut_triple_clone(struct node_key_node_info_ref_measure_leaf_mut_triple x) {
    return x;
}
bool node_key_node_info_ref_measure_leaf_mut_triple_equal(struct node_key_node_info_ref_measure_leaf_mut_triple a, struct node_key_node_info_ref_measure_leaf_mut_triple b) {
    return node_key_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && node_info_equal(a.second, b.second))) && a.third == b.third;
}
int node_key_node_info_ref_measure_leaf_mut_triple_compare(struct node_key_node_info_ref_measure_leaf_mut_triple a, struct node_key_node_info_ref_measure_leaf_mut_triple b) {
    int order = node_key_compare(a.first, b.first);
    if (!order) order = (!a.second || !b.second ? !!a.second - !!b.second : node_info_compare(a.second, b.second));
    return order ? order : 0;
}
struct positioning_container_layout_sides_pair positioning_container_layout_sides_pair_clone(const struct positioning_container_layout_sides_pair *x) {
    return *x;
}
bool positioning_container_layout_sides_pair_equal(const struct positioning_container_layout_sides_pair *a, const struct positioning_container_layout_sides_pair *b) {
    return positioning_container_equal(&a->first, &b->first) && layout_sides_equal(a->second, b->second);
}
int positioning_container_layout_sides_pair_compare(const struct positioning_container_layout_sides_pair *a, const struct positioning_container_layout_sides_pair *b) {
    int order = positioning_container_compare(&a->first, &b->first);
    return order ? order : layout_sides_compare(a->second, b->second);
}
struct layout_point_writing_pair layout_point_writing_pair_clone(struct layout_point_writing_pair x) {
    return x;
}
bool layout_point_writing_pair_equal(struct layout_point_writing_pair a, struct layout_point_writing_pair b) {
    return layout_point_equal(a.first, b.first) && writing_equal(a.second, b.second);
}
int layout_point_writing_pair_compare(struct layout_point_writing_pair a, struct layout_point_writing_pair b) {
    int order = layout_point_compare(a.first, b.first);
    return order ? order : writing_compare(a.second, b.second);
}
struct line_record_list_list line_record_list_list_clone(struct line_record_list_list x) {
    struct line_record_list_list copy = COPY(x);
    EACH (item, copy) *item = line_record_list_clone((*item));
    return copy;
}
bool line_record_list_list_equal(struct line_record_list_list a, struct line_record_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(line_record_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int line_record_list_list_compare(struct line_record_list_list a, struct line_record_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = line_record_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct line_intern_option line_intern_option_clone(struct line_intern_option x) {
    struct line_intern_option copy = x;
    if (copy.some) copy.value = line_intern_clone(&copy.value);
    return copy;
}
bool line_intern_option_equal(struct line_intern_option a, struct line_intern_option b) {
    return a.some == b.some && (!a.some || line_intern_equal(&a.value, &b.value));
}
int line_intern_option_compare(struct line_intern_option a, struct line_intern_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return line_intern_compare(&a.value, &b.value);
}
struct frame_step_option frame_step_option_clone(struct frame_step_option x) {
    struct frame_step_option copy = x;
    if (copy.some) copy.value = frame_step_clone(&copy.value);
    return copy;
}
bool frame_step_option_equal(struct frame_step_option a, struct frame_step_option b) {
    return a.some == b.some && (!a.some || frame_step_equal(&a.value, &b.value));
}
int frame_step_option_compare(struct frame_step_option a, struct frame_step_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return frame_step_compare(&a.value, &b.value);
}
struct margin_strut_option margin_strut_option_clone(struct margin_strut_option x) {
    return x;
}
bool margin_strut_option_equal(struct margin_strut_option a, struct margin_strut_option b) {
    return a.some == b.some && (!a.some || margin_strut_equal(a.value, b.value));
}
int margin_strut_option_compare(struct margin_strut_option a, struct margin_strut_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return margin_strut_compare(a.value, b.value);
}
struct env_revision_layout_unit_option_pair env_revision_layout_unit_option_pair_clone(struct env_revision_layout_unit_option_pair x) {
    return x;
}
bool env_revision_layout_unit_option_pair_equal(struct env_revision_layout_unit_option_pair a, struct env_revision_layout_unit_option_pair b) {
    return env_revision_equal(a.first, b.first) && layout_unit_option_equal(a.second, b.second);
}
int env_revision_layout_unit_option_pair_compare(struct env_revision_layout_unit_option_pair a, struct env_revision_layout_unit_option_pair b) {
    int order = env_revision_compare(a.first, b.first);
    return order ? order : layout_unit_option_compare(a.second, b.second);
}
struct fragment_id_option_x16 fragment_id_option_x16_clone(const struct fragment_id_option_x16 *x) {
    return *x;
}
bool fragment_id_option_x16_equal(const struct fragment_id_option_x16 *a, const struct fragment_id_option_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(fragment_id_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int fragment_id_option_x16_compare(const struct fragment_id_option_x16 *a, const struct fragment_id_option_x16 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = fragment_id_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct fragment_id_option_x32 fragment_id_option_x32_clone(const struct fragment_id_option_x32 *x) {
    return *x;
}
bool fragment_id_option_x32_equal(const struct fragment_id_option_x32 *a, const struct fragment_id_option_x32 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(fragment_id_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int fragment_id_option_x32_compare(const struct fragment_id_option_x32 *a, const struct fragment_id_option_x32 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = fragment_id_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct fragment_id_option_x4 fragment_id_option_x4_clone(const struct fragment_id_option_x4 *x) {
    return *x;
}
bool fragment_id_option_x4_equal(const struct fragment_id_option_x4 *a, const struct fragment_id_option_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(fragment_id_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int fragment_id_option_x4_compare(const struct fragment_id_option_x4 *a, const struct fragment_id_option_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = fragment_id_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct fragment_id_option_x8 fragment_id_option_x8_clone(const struct fragment_id_option_x8 *x) {
    return *x;
}
bool fragment_id_option_x8_equal(const struct fragment_id_option_x8 *a, const struct fragment_id_option_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(fragment_id_option_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int fragment_id_option_x8_compare(const struct fragment_id_option_x8 *a, const struct fragment_id_option_x8 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = fragment_id_option_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct fragment_id_option_list fragment_id_option_list_clone(struct fragment_id_option_list x) {
    struct fragment_id_option_list copy = COPY(x);
    return copy;
}
bool fragment_id_option_list_equal(struct fragment_id_option_list a, struct fragment_id_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(fragment_id_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int fragment_id_option_list_compare(struct fragment_id_option_list a, struct fragment_id_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = fragment_id_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct definite_option definite_option_clone(struct definite_option x) {
    return x;
}
bool definite_option_equal(struct definite_option a, struct definite_option b) {
    return a.some == b.some && (!a.some || definite_equal(a.value, b.value));
}
int definite_option_compare(struct definite_option a, struct definite_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return definite_compare(a.value, b.value);
}
struct layout_unit_x2_layout_rect_baselines_height_proof_bool_tuple layout_unit_x2_layout_rect_baselines_height_proof_bool_tuple_clone(const struct layout_unit_x2_layout_rect_baselines_height_proof_bool_tuple *x) {
    return *x;
}
bool layout_unit_x2_layout_rect_baselines_height_proof_bool_tuple_equal(const struct layout_unit_x2_layout_rect_baselines_height_proof_bool_tuple *a, const struct layout_unit_x2_layout_rect_baselines_height_proof_bool_tuple *b) {
    return layout_unit_x2_equal(&a->first, &b->first) && layout_rect_equal(a->second, b->second) && baselines_equal(a->third, b->third) && a->fourth == b->fourth && a->fifth == b->fifth;
}
int layout_unit_x2_layout_rect_baselines_height_proof_bool_tuple_compare(const struct layout_unit_x2_layout_rect_baselines_height_proof_bool_tuple *a, const struct layout_unit_x2_layout_rect_baselines_height_proof_bool_tuple *b) {
    int order = layout_unit_x2_compare(&a->first, &b->first);
    if (!order) order = layout_rect_compare(a->second, b->second);
    if (!order) order = baselines_compare(a->third, b->third);
    if (!order) order = (a->fourth > b->fourth) - (a->fourth < b->fourth);
    return order ? order : (a->fifth > b->fifth) - (a->fifth < b->fifth);
}
struct node_key_option_size_size_bool_bool_bool_tuple node_key_option_size_size_bool_bool_bool_tuple_clone(const struct node_key_option_size_size_bool_bool_bool_tuple *x) {
    return *x;
}
bool node_key_option_size_size_bool_bool_bool_tuple_equal(const struct node_key_option_size_size_bool_bool_bool_tuple *a, const struct node_key_option_size_size_bool_bool_bool_tuple *b) {
    return node_key_option_equal(a->first, b->first) && a->second == b->second && a->third == b->third && a->fourth == b->fourth && a->fifth == b->fifth && a->sixth == b->sixth;
}
int node_key_option_size_size_bool_bool_bool_tuple_compare(const struct node_key_option_size_size_bool_bool_bool_tuple *a, const struct node_key_option_size_size_bool_bool_bool_tuple *b) {
    int order = node_key_option_compare(a->first, b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    if (!order) order = (a->third > b->third) - (a->third < b->third);
    if (!order) order = (a->fourth > b->fourth) - (a->fourth < b->fourth);
    if (!order) order = (a->fifth > b->fifth) - (a->fifth < b->fifth);
    return order ? order : (a->sixth > b->sixth) - (a->sixth < b->sixth);
}
struct node_key_option_size_size_bool_bool_bool_tuple_option node_key_option_size_size_bool_bool_bool_tuple_option_clone(struct node_key_option_size_size_bool_bool_bool_tuple_option x) {
    return x;
}
bool node_key_option_size_size_bool_bool_bool_tuple_option_equal(struct node_key_option_size_size_bool_bool_bool_tuple_option a, struct node_key_option_size_size_bool_bool_bool_tuple_option b) {
    return a.some == b.some && (!a.some || node_key_option_size_size_bool_bool_bool_tuple_equal(&a.value, &b.value));
}
int node_key_option_size_size_bool_bool_bool_tuple_option_compare(struct node_key_option_size_size_bool_bool_bool_tuple_option a, struct node_key_option_size_size_bool_bool_bool_tuple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return node_key_option_size_size_bool_bool_bool_tuple_compare(&a.value, &b.value);
}
struct node_key_x4 node_key_x4_clone(const struct node_key_x4 *x) {
    return *x;
}
bool node_key_x4_equal(const struct node_key_x4 *a, const struct node_key_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(node_key_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int node_key_x4_compare(const struct node_key_x4 *a, const struct node_key_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = node_key_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct placed_child_option_list placed_child_option_list_clone(struct placed_child_option_list x) {
    struct placed_child_option_list copy = COPY(x);
    return copy;
}
bool placed_child_option_list_equal(struct placed_child_option_list a, struct placed_child_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(placed_child_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int placed_child_option_list_compare(struct placed_child_option_list a, struct placed_child_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = placed_child_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct child_list_layout_unit_baselines_triple child_list_layout_unit_baselines_triple_clone(const struct child_list_layout_unit_baselines_triple *x) {
    struct child_list_layout_unit_baselines_triple copy = *x;
    copy.first = child_list_clone(&copy.first);
    return copy;
}
bool child_list_layout_unit_baselines_triple_equal(const struct child_list_layout_unit_baselines_triple *a, const struct child_list_layout_unit_baselines_triple *b) {
    return child_list_equal(&a->first, &b->first) && layout_unit_equal(a->second, b->second) && baselines_equal(a->third, b->third);
}
int child_list_layout_unit_baselines_triple_compare(const struct child_list_layout_unit_baselines_triple *a, const struct child_list_layout_unit_baselines_triple *b) {
    int order = child_list_compare(&a->first, &b->first);
    if (!order) order = layout_unit_compare(a->second, b->second);
    return order ? order : baselines_compare(a->third, b->third);
}
struct child_list_layout_unit_baselines_triple_option child_list_layout_unit_baselines_triple_option_clone(struct child_list_layout_unit_baselines_triple_option x) {
    struct child_list_layout_unit_baselines_triple_option copy = x;
    if (copy.some) copy.value = child_list_layout_unit_baselines_triple_clone(&copy.value);
    return copy;
}
bool child_list_layout_unit_baselines_triple_option_equal(struct child_list_layout_unit_baselines_triple_option a, struct child_list_layout_unit_baselines_triple_option b) {
    return a.some == b.some && (!a.some || child_list_layout_unit_baselines_triple_equal(&a.value, &b.value));
}
int child_list_layout_unit_baselines_triple_option_compare(struct child_list_layout_unit_baselines_triple_option a, struct child_list_layout_unit_baselines_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return child_list_layout_unit_baselines_triple_compare(&a.value, &b.value);
}
struct i32_size_pair_node_key_map i32_size_pair_node_key_map_clone(struct i32_size_pair_node_key_map x) {
    struct i32_size_pair_node_key_map copy = COPY(x);
    return copy;
}
bool i32_size_pair_node_key_map_equal(struct i32_size_pair_node_key_map a, struct i32_size_pair_node_key_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(i32_size_pair_equal(a.at[i].key, b.at[i].key) && node_key_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int i32_size_pair_node_key_map_compare(struct i32_size_pair_node_key_map a, struct i32_size_pair_node_key_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = i32_size_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = node_key_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct layout_unit_job_question_bool_triple layout_unit_job_question_bool_triple_clone(const struct layout_unit_job_question_bool_triple *x) {
    return *x;
}
bool layout_unit_job_question_bool_triple_equal(const struct layout_unit_job_question_bool_triple *a, const struct layout_unit_job_question_bool_triple *b) {
    return layout_unit_equal(a->first, b->first) && job_question_equal(&a->second, &b->second) && a->third == b->third;
}
int layout_unit_job_question_bool_triple_compare(const struct layout_unit_job_question_bool_triple *a, const struct layout_unit_job_question_bool_triple *b) {
    int order = layout_unit_compare(a->first, b->first);
    if (!order) order = job_question_compare(&a->second, &b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct layout_unit_job_question_bool_triple_option layout_unit_job_question_bool_triple_option_clone(struct layout_unit_job_question_bool_triple_option x) {
    return x;
}
bool layout_unit_job_question_bool_triple_option_equal(struct layout_unit_job_question_bool_triple_option a, struct layout_unit_job_question_bool_triple_option b) {
    return a.some == b.some && (!a.some || layout_unit_job_question_bool_triple_equal(&a.value, &b.value));
}
int layout_unit_job_question_bool_triple_option_compare(struct layout_unit_job_question_bool_triple_option a, struct layout_unit_job_question_bool_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_unit_job_question_bool_triple_compare(&a.value, &b.value);
}
struct length_value_x2_x2 length_value_x2_x2_clone(const struct length_value_x2_x2 *x) {
    return *x;
}
bool length_value_x2_x2_equal(const struct length_value_x2_x2 *a, const struct length_value_x2_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(length_value_x2_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int length_value_x2_x2_compare(const struct length_value_x2_x2 *a, const struct length_value_x2_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = length_value_x2_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct style_align_self_bool_pair style_align_self_bool_pair_clone(struct style_align_self_bool_pair x) {
    return x;
}
bool style_align_self_bool_pair_equal(struct style_align_self_bool_pair a, struct style_align_self_bool_pair b) {
    return a.first == b.first && a.second == b.second;
}
int style_align_self_bool_pair_compare(struct style_align_self_bool_pair a, struct style_align_self_bool_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct style_align_self_bool_pair_x2 style_align_self_bool_pair_x2_clone(const struct style_align_self_bool_pair_x2 *x) {
    return *x;
}
bool style_align_self_bool_pair_x2_equal(const struct style_align_self_bool_pair_x2 *a, const struct style_align_self_bool_pair_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(style_align_self_bool_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int style_align_self_bool_pair_x2_compare(const struct style_align_self_bool_pair_x2 *a, const struct style_align_self_bool_pair_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = style_align_self_bool_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct style_align_self_x2 style_align_self_x2_clone(const struct style_align_self_x2 *x) {
    return *x;
}
bool style_align_self_x2_equal(const struct style_align_self_x2 *a, const struct style_align_self_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int style_align_self_x2_compare(const struct style_align_self_x2 *a, const struct style_align_self_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct style_box_style_ref_bool_pair style_box_style_ref_bool_pair_clone(struct style_box_style_ref_bool_pair x) {
    return x;
}
bool style_box_style_ref_bool_pair_equal(struct style_box_style_ref_bool_pair a, struct style_box_style_ref_bool_pair b) {
    return (a.first == b.first || (a.first && b.first && style_box_style_equal(a.first, b.first))) && a.second == b.second;
}
int style_box_style_ref_bool_pair_compare(struct style_box_style_ref_bool_pair a, struct style_box_style_ref_bool_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : style_box_style_compare(a.first, b.first));
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct out_of_flow_option out_of_flow_option_clone(struct out_of_flow_option x) {
    return x;
}
bool out_of_flow_option_equal(struct out_of_flow_option a, struct out_of_flow_option b) {
    return a.some == b.some && (!a.some || out_of_flow_equal(&a.value, &b.value));
}
int out_of_flow_option_compare(struct out_of_flow_option a, struct out_of_flow_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return out_of_flow_compare(&a.value, &b.value);
}
struct types_writing_mode_option types_writing_mode_option_clone(struct types_writing_mode_option x) {
    return x;
}
bool types_writing_mode_option_equal(struct types_writing_mode_option a, struct types_writing_mode_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int types_writing_mode_option_compare(struct types_writing_mode_option a, struct types_writing_mode_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct node_key_layout_unit_map node_key_layout_unit_map_clone(struct node_key_layout_unit_map x) {
    struct node_key_layout_unit_map copy = COPY(x);
    return copy;
}
bool node_key_layout_unit_map_equal(struct node_key_layout_unit_map a, struct node_key_layout_unit_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(node_key_equal(a.at[i].key, b.at[i].key) && layout_unit_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int node_key_layout_unit_map_compare(struct node_key_layout_unit_map a, struct node_key_layout_unit_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = node_key_compare(a.at[i].key, b.at[i].key);
        if (!order) order = layout_unit_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct min_max_sizes_option_option min_max_sizes_option_option_clone(struct min_max_sizes_option_option x) {
    return x;
}
bool min_max_sizes_option_option_equal(struct min_max_sizes_option_option a, struct min_max_sizes_option_option b) {
    return a.some == b.some && (!a.some || min_max_sizes_option_equal(a.value, b.value));
}
int min_max_sizes_option_option_compare(struct min_max_sizes_option_option a, struct min_max_sizes_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return min_max_sizes_option_compare(a.value, b.value);
}
struct min_max_sizes_option_bool_pair min_max_sizes_option_bool_pair_clone(struct min_max_sizes_option_bool_pair x) {
    return x;
}
bool min_max_sizes_option_bool_pair_equal(struct min_max_sizes_option_bool_pair a, struct min_max_sizes_option_bool_pair b) {
    return min_max_sizes_option_equal(a.first, b.first) && a.second == b.second;
}
int min_max_sizes_option_bool_pair_compare(struct min_max_sizes_option_bool_pair a, struct min_max_sizes_option_bool_pair b) {
    int order = min_max_sizes_option_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct min_max_sizes_option_bool_pair_option min_max_sizes_option_bool_pair_option_clone(struct min_max_sizes_option_bool_pair_option x) {
    return x;
}
bool min_max_sizes_option_bool_pair_option_equal(struct min_max_sizes_option_bool_pair_option a, struct min_max_sizes_option_bool_pair_option b) {
    return a.some == b.some && (!a.some || min_max_sizes_option_bool_pair_equal(a.value, b.value));
}
int min_max_sizes_option_bool_pair_option_compare(struct min_max_sizes_option_bool_pair_option a, struct min_max_sizes_option_bool_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return min_max_sizes_option_bool_pair_compare(a.value, b.value);
}
struct min_max_sizes_layout_unit_pair_option min_max_sizes_layout_unit_pair_option_clone(struct min_max_sizes_layout_unit_pair_option x) {
    return x;
}
bool min_max_sizes_layout_unit_pair_option_equal(struct min_max_sizes_layout_unit_pair_option a, struct min_max_sizes_layout_unit_pair_option b) {
    return a.some == b.some && (!a.some || min_max_sizes_layout_unit_pair_equal(a.value, b.value));
}
int min_max_sizes_layout_unit_pair_option_compare(struct min_max_sizes_layout_unit_pair_option a, struct min_max_sizes_layout_unit_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return min_max_sizes_layout_unit_pair_compare(a.value, b.value);
}
struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_clone(const struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple *x) {
    return *x;
}
bool layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_equal(const struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple *a, const struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple *b) {
    return layout_unit_equal(a->first, b->first) && layout_unit_equal(a->second, b->second) && layout_sides_equal(a->third, b->third) && layout_unit_option_equal(a->fourth, b->fourth) && a->fifth == b->fifth;
}
int layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_compare(const struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple *a, const struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple *b) {
    int order = layout_unit_compare(a->first, b->first);
    if (!order) order = layout_unit_compare(a->second, b->second);
    if (!order) order = layout_sides_compare(a->third, b->third);
    if (!order) order = layout_unit_option_compare(a->fourth, b->fourth);
    return order ? order : (a->fifth > b->fifth) - (a->fifth < b->fifth);
}
struct child_summary_layout_sides_pair child_summary_layout_sides_pair_clone(const struct child_summary_layout_sides_pair *x) {
    return *x;
}
bool child_summary_layout_sides_pair_equal(const struct child_summary_layout_sides_pair *a, const struct child_summary_layout_sides_pair *b) {
    return child_summary_equal(&a->first, &b->first) && layout_sides_equal(a->second, b->second);
}
int child_summary_layout_sides_pair_compare(const struct child_summary_layout_sides_pair *a, const struct child_summary_layout_sides_pair *b) {
    int order = child_summary_compare(&a->first, &b->first);
    return order ? order : layout_sides_compare(a->second, b->second);
}
struct fragment_id_u64_bool_child_summary_tuple fragment_id_u64_bool_child_summary_tuple_clone(const struct fragment_id_u64_bool_child_summary_tuple *x) {
    return *x;
}
bool fragment_id_u64_bool_child_summary_tuple_equal(const struct fragment_id_u64_bool_child_summary_tuple *a, const struct fragment_id_u64_bool_child_summary_tuple *b) {
    return fragment_id_equal(a->first, b->first) && a->second == b->second && a->third == b->third && child_summary_equal(&a->fourth, &b->fourth);
}
int fragment_id_u64_bool_child_summary_tuple_compare(const struct fragment_id_u64_bool_child_summary_tuple *a, const struct fragment_id_u64_bool_child_summary_tuple *b) {
    int order = fragment_id_compare(a->first, b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    if (!order) order = (a->third > b->third) - (a->third < b->third);
    return order ? order : child_summary_compare(&a->fourth, &b->fourth);
}
struct layout_unit_definite_pair_option_option layout_unit_definite_pair_option_option_clone(struct layout_unit_definite_pair_option_option x) {
    return x;
}
bool layout_unit_definite_pair_option_option_equal(struct layout_unit_definite_pair_option_option a, struct layout_unit_definite_pair_option_option b) {
    return a.some == b.some && (!a.some || layout_unit_definite_pair_option_equal(a.value, b.value));
}
int layout_unit_definite_pair_option_option_compare(struct layout_unit_definite_pair_option_option a, struct layout_unit_definite_pair_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_unit_definite_pair_option_compare(a.value, b.value);
}
struct layout_tree_mut_fragment_arena_ref_pair layout_tree_mut_fragment_arena_ref_pair_clone(struct layout_tree_mut_fragment_arena_ref_pair x) {
    return x;
}
bool layout_tree_mut_fragment_arena_ref_pair_equal(struct layout_tree_mut_fragment_arena_ref_pair a, struct layout_tree_mut_fragment_arena_ref_pair b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && fragment_arena_equal(a.second, b.second)));
}
int layout_tree_mut_fragment_arena_ref_pair_compare(struct layout_tree_mut_fragment_arena_ref_pair a, struct layout_tree_mut_fragment_arena_ref_pair b) {
    int order = 0;
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : fragment_arena_compare(a.second, b.second));
}
struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option_clone(struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option x) {
    return x;
}
bool layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option_equal(struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option a, struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option b) {
    return a.some == b.some && (!a.some || layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_equal(&a.value, &b.value));
}
int layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option_compare(struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option a, struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_compare(&a.value, &b.value);
}
struct fragment_id_layout_unit_definite_pair_option_u64_triple fragment_id_layout_unit_definite_pair_option_u64_triple_clone(struct fragment_id_layout_unit_definite_pair_option_u64_triple x) {
    return x;
}
bool fragment_id_layout_unit_definite_pair_option_u64_triple_equal(struct fragment_id_layout_unit_definite_pair_option_u64_triple a, struct fragment_id_layout_unit_definite_pair_option_u64_triple b) {
    return fragment_id_equal(a.first, b.first) && layout_unit_definite_pair_option_equal(a.second, b.second) && a.third == b.third;
}
int fragment_id_layout_unit_definite_pair_option_u64_triple_compare(struct fragment_id_layout_unit_definite_pair_option_u64_triple a, struct fragment_id_layout_unit_definite_pair_option_u64_triple b) {
    int order = fragment_id_compare(a.first, b.first);
    if (!order) order = layout_unit_definite_pair_option_compare(a.second, b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct fragment_id_layout_unit_definite_pair_option_u64_triple_option fragment_id_layout_unit_definite_pair_option_u64_triple_option_clone(struct fragment_id_layout_unit_definite_pair_option_u64_triple_option x) {
    return x;
}
bool fragment_id_layout_unit_definite_pair_option_u64_triple_option_equal(struct fragment_id_layout_unit_definite_pair_option_u64_triple_option a, struct fragment_id_layout_unit_definite_pair_option_u64_triple_option b) {
    return a.some == b.some && (!a.some || fragment_id_layout_unit_definite_pair_option_u64_triple_equal(a.value, b.value));
}
int fragment_id_layout_unit_definite_pair_option_u64_triple_option_compare(struct fragment_id_layout_unit_definite_pair_option_u64_triple_option a, struct fragment_id_layout_unit_definite_pair_option_u64_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fragment_id_layout_unit_definite_pair_option_u64_triple_compare(a.value, b.value);
}
struct layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair_clone(const struct layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair *x) {
    return *x;
}
bool layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair_equal(const struct layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair *a, const struct layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair *b) {
    return layout_unit_equal(a->first, b->first) && fragment_id_layout_unit_definite_pair_option_u64_triple_option_equal(a->second, b->second);
}
int layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair_compare(const struct layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair *a, const struct layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair *b) {
    int order = layout_unit_compare(a->first, b->first);
    return order ? order : fragment_id_layout_unit_definite_pair_option_u64_triple_option_compare(a->second, b->second);
}
struct layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair_option layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair_option_clone(struct layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair_option x) {
    return x;
}
bool layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair_option_equal(struct layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair_option a, struct layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair_option b) {
    return a.some == b.some && (!a.some || layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair_equal(&a.value, &b.value));
}
int layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair_option_compare(struct layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair_option a, struct layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair_compare(&a.value, &b.value);
}
struct bool_bool_pair_style_align_self_bool_pair_x2_pair bool_bool_pair_style_align_self_bool_pair_x2_pair_clone(const struct bool_bool_pair_style_align_self_bool_pair_x2_pair *x) {
    return *x;
}
bool bool_bool_pair_style_align_self_bool_pair_x2_pair_equal(const struct bool_bool_pair_style_align_self_bool_pair_x2_pair *a, const struct bool_bool_pair_style_align_self_bool_pair_x2_pair *b) {
    return bool_bool_pair_equal(a->first, b->first) && style_align_self_bool_pair_x2_equal(&a->second, &b->second);
}
int bool_bool_pair_style_align_self_bool_pair_x2_pair_compare(const struct bool_bool_pair_style_align_self_bool_pair_x2_pair *a, const struct bool_bool_pair_style_align_self_bool_pair_x2_pair *b) {
    int order = bool_bool_pair_compare(a->first, b->first);
    return order ? order : style_align_self_bool_pair_x2_compare(&a->second, &b->second);
}
struct bool_bool_pair_style_align_self_bool_pair_x2_pair_option bool_bool_pair_style_align_self_bool_pair_x2_pair_option_clone(struct bool_bool_pair_style_align_self_bool_pair_x2_pair_option x) {
    return x;
}
bool bool_bool_pair_style_align_self_bool_pair_x2_pair_option_equal(struct bool_bool_pair_style_align_self_bool_pair_x2_pair_option a, struct bool_bool_pair_style_align_self_bool_pair_x2_pair_option b) {
    return a.some == b.some && (!a.some || bool_bool_pair_style_align_self_bool_pair_x2_pair_equal(&a.value, &b.value));
}
int bool_bool_pair_style_align_self_bool_pair_x2_pair_option_compare(struct bool_bool_pair_style_align_self_bool_pair_x2_pair_option a, struct bool_bool_pair_style_align_self_bool_pair_x2_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bool_bool_pair_style_align_self_bool_pair_x2_pair_compare(&a.value, &b.value);
}
struct size_grid_track_size_ref_pair size_grid_track_size_ref_pair_clone(struct size_grid_track_size_ref_pair x) {
    return x;
}
bool size_grid_track_size_ref_pair_equal(struct size_grid_track_size_ref_pair a, struct size_grid_track_size_ref_pair b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && grid_track_size_equal(a.second, b.second)));
}
int size_grid_track_size_ref_pair_compare(struct size_grid_track_size_ref_pair a, struct size_grid_track_size_ref_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : grid_track_size_compare(a.second, b.second));
}
struct intrinsic_input_option intrinsic_input_option_clone(struct intrinsic_input_option x) {
    return x;
}
bool intrinsic_input_option_equal(struct intrinsic_input_option a, struct intrinsic_input_option b) {
    return a.some == b.some && (!a.some || intrinsic_input_equal(&a.value, &b.value));
}
int intrinsic_input_option_compare(struct intrinsic_input_option a, struct intrinsic_input_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return intrinsic_input_compare(&a.value, &b.value);
}
struct style_align_self_list style_align_self_list_clone(struct style_align_self_list x) {
    struct style_align_self_list copy = COPY(x);
    return copy;
}
bool style_align_self_list_equal(struct style_align_self_list a, struct style_align_self_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int style_align_self_list_compare(struct style_align_self_list a, struct style_align_self_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct style_flex_wrap_list style_flex_wrap_list_clone(struct style_flex_wrap_list x) {
    struct style_flex_wrap_list copy = COPY(x);
    return copy;
}
bool style_flex_wrap_list_equal(struct style_flex_wrap_list a, struct style_flex_wrap_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int style_flex_wrap_list_compare(struct style_flex_wrap_list a, struct style_flex_wrap_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct overflow_list overflow_list_clone(struct overflow_list x) {
    struct overflow_list copy = COPY(x);
    return copy;
}
bool overflow_list_equal(struct overflow_list a, struct overflow_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int overflow_list_compare(struct overflow_list a, struct overflow_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct style_position_list style_position_list_clone(struct style_position_list x) {
    struct style_position_list copy = COPY(x);
    return copy;
}
bool style_position_list_equal(struct style_position_list a, struct style_position_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int style_position_list_compare(struct style_position_list a, struct style_position_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct style_justify_content_style_align_content_pair_list style_justify_content_style_align_content_pair_list_clone(struct style_justify_content_style_align_content_pair_list x) {
    struct style_justify_content_style_align_content_pair_list copy = COPY(x);
    return copy;
}
bool style_justify_content_style_align_content_pair_list_equal(struct style_justify_content_style_align_content_pair_list a, struct style_justify_content_style_align_content_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(style_justify_content_style_align_content_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int style_justify_content_style_align_content_pair_list_compare(struct style_justify_content_style_align_content_pair_list a, struct style_justify_content_style_align_content_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = style_justify_content_style_align_content_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct style_justify_content_style_align_content_pair style_justify_content_style_align_content_pair_clone(struct style_justify_content_style_align_content_pair x) {
    return x;
}
bool style_justify_content_style_align_content_pair_equal(struct style_justify_content_style_align_content_pair a, struct style_justify_content_style_align_content_pair b) {
    return a.first == b.first && a.second == b.second;
}
int style_justify_content_style_align_content_pair_compare(struct style_justify_content_style_align_content_pair a, struct style_justify_content_style_align_content_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct size_keyword_intrinsic_size_keyword_pair_list size_keyword_intrinsic_size_keyword_pair_list_clone(struct size_keyword_intrinsic_size_keyword_pair_list x) {
    struct size_keyword_intrinsic_size_keyword_pair_list copy = COPY(x);
    return copy;
}
bool size_keyword_intrinsic_size_keyword_pair_list_equal(struct size_keyword_intrinsic_size_keyword_pair_list a, struct size_keyword_intrinsic_size_keyword_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_keyword_intrinsic_size_keyword_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_keyword_intrinsic_size_keyword_pair_list_compare(struct size_keyword_intrinsic_size_keyword_pair_list a, struct size_keyword_intrinsic_size_keyword_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_keyword_intrinsic_size_keyword_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_keyword_intrinsic_size_keyword_pair size_keyword_intrinsic_size_keyword_pair_clone(struct size_keyword_intrinsic_size_keyword_pair x) {
    return x;
}
bool size_keyword_intrinsic_size_keyword_pair_equal(struct size_keyword_intrinsic_size_keyword_pair a, struct size_keyword_intrinsic_size_keyword_pair b) {
    return a.first == b.first && a.second == b.second;
}
int size_keyword_intrinsic_size_keyword_pair_compare(struct size_keyword_intrinsic_size_keyword_pair a, struct size_keyword_intrinsic_size_keyword_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct overflow_x5 overflow_x5_clone(const struct overflow_x5 *x) {
    return *x;
}
bool overflow_x5_equal(const struct overflow_x5 *a, const struct overflow_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int overflow_x5_compare(const struct overflow_x5 *a, const struct overflow_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct style_position_x5 style_position_x5_clone(const struct style_position_x5 *x) {
    return *x;
}
bool style_position_x5_equal(const struct style_position_x5 *a, const struct style_position_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int style_position_x5_compare(const struct style_position_x5 *a, const struct style_position_x5 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct style_flex_wrap_x3 style_flex_wrap_x3_clone(const struct style_flex_wrap_x3 *x) {
    return *x;
}
bool style_flex_wrap_x3_equal(const struct style_flex_wrap_x3 *a, const struct style_flex_wrap_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int style_flex_wrap_x3_compare(const struct style_flex_wrap_x3 *a, const struct style_flex_wrap_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct size_keyword_intrinsic_size_keyword_pair_x3 size_keyword_intrinsic_size_keyword_pair_x3_clone(const struct size_keyword_intrinsic_size_keyword_pair_x3 *x) {
    return *x;
}
bool size_keyword_intrinsic_size_keyword_pair_x3_equal(const struct size_keyword_intrinsic_size_keyword_pair_x3 *a, const struct size_keyword_intrinsic_size_keyword_pair_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(size_keyword_intrinsic_size_keyword_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int size_keyword_intrinsic_size_keyword_pair_x3_compare(const struct size_keyword_intrinsic_size_keyword_pair_x3 *a, const struct size_keyword_intrinsic_size_keyword_pair_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = size_keyword_intrinsic_size_keyword_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct style_align_self_x9 style_align_self_x9_clone(const struct style_align_self_x9 *x) {
    return *x;
}
bool style_align_self_x9_equal(const struct style_align_self_x9 *a, const struct style_align_self_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int style_align_self_x9_compare(const struct style_align_self_x9 *a, const struct style_align_self_x9 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct style_justify_content_style_align_content_pair_x10 style_justify_content_style_align_content_pair_x10_clone(const struct style_justify_content_style_align_content_pair_x10 *x) {
    return *x;
}
bool style_justify_content_style_align_content_pair_x10_equal(const struct style_justify_content_style_align_content_pair_x10 *a, const struct style_justify_content_style_align_content_pair_x10 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(style_justify_content_style_align_content_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int style_justify_content_style_align_content_pair_x10_compare(const struct style_justify_content_style_align_content_pair_x10 *a, const struct style_justify_content_style_align_content_pair_x10 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = style_justify_content_style_align_content_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct calc_value_option calc_value_option_clone(struct calc_value_option x) {
    struct calc_value_option copy = x;
    if (copy.some) copy.value = calc_value_clone(&copy.value);
    return copy;
}
bool calc_value_option_equal(struct calc_value_option a, struct calc_value_option b) {
    return a.some == b.some && (!a.some || calc_value_equal(&a.value, &b.value));
}
int calc_value_option_compare(struct calc_value_option a, struct calc_value_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return calc_value_compare(&a.value, &b.value);
}
struct scroll_geometry_option scroll_geometry_option_clone(struct scroll_geometry_option x) {
    return x;
}
bool scroll_geometry_option_equal(struct scroll_geometry_option a, struct scroll_geometry_option b) {
    return a.some == b.some && (!a.some || scroll_geometry_equal(a.value, b.value));
}
int scroll_geometry_option_compare(struct scroll_geometry_option a, struct scroll_geometry_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scroll_geometry_compare(a.value, b.value);
}
struct solver_factory solver_factory_clone(struct solver_factory x) {
    return x;
}
bool solver_factory_equal(struct solver_factory a, struct solver_factory b) {
    return a.call == b.call;
}
int solver_factory_compare(struct solver_factory a, struct solver_factory b) {
    return 0;
}
struct layout_releases_option layout_releases_option_clone(struct layout_releases_option x) {
    struct layout_releases_option copy = x;
    if (copy.some) copy.value = layout_releases_clone(&copy.value);
    return copy;
}
bool layout_releases_option_equal(struct layout_releases_option a, struct layout_releases_option b) {
    return a.some == b.some && (!a.some || layout_releases_equal(&a.value, &b.value));
}
int layout_releases_option_compare(struct layout_releases_option a, struct layout_releases_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return layout_releases_compare(&a.value, &b.value);
}
struct style_box_style_option style_box_style_option_clone(struct style_box_style_option x) {
    struct style_box_style_option copy = x;
    if (copy.some) copy.value = style_box_style_clone(&copy.value);
    return copy;
}
bool style_box_style_option_equal(struct style_box_style_option a, struct style_box_style_option b) {
    return a.some == b.some && (!a.some || style_box_style_equal(&a.value, &b.value));
}
int style_box_style_option_compare(struct style_box_style_option a, struct style_box_style_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return style_box_style_compare(&a.value, &b.value);
}
struct node_key_option_layout_point_pair node_key_option_layout_point_pair_clone(struct node_key_option_layout_point_pair x) {
    return x;
}
bool node_key_option_layout_point_pair_equal(struct node_key_option_layout_point_pair a, struct node_key_option_layout_point_pair b) {
    return node_key_option_equal(a.first, b.first) && layout_point_equal(a.second, b.second);
}
int node_key_option_layout_point_pair_compare(struct node_key_option_layout_point_pair a, struct node_key_option_layout_point_pair b) {
    int order = node_key_option_compare(a.first, b.first);
    return order ? order : layout_point_compare(a.second, b.second);
}
struct length_value_i32_option_pair length_value_i32_option_pair_clone(struct length_value_i32_option_pair x) {
    return x;
}
bool length_value_i32_option_pair_equal(struct length_value_i32_option_pair a, struct length_value_i32_option_pair b) {
    return length_value_equal(a.first, b.first) && i32_option_equal(a.second, b.second);
}
int length_value_i32_option_pair_compare(struct length_value_i32_option_pair a, struct length_value_i32_option_pair b) {
    int order = length_value_compare(a.first, b.first);
    return order ? order : i32_option_compare(a.second, b.second);
}
int node_key_u32_pair_order(const void *a, const void *b) {
    return node_key_u32_pair_compare((*(const struct node_key_u32_pair *)a), (*(const struct node_key_u32_pair *)b));
}
int node_key_order(const void *a, const void *b) {
    return node_key_compare((*(const struct node_key *)a), (*(const struct node_key *)b));
}
int shape_ticket_order(const void *a, const void *b) {
    return shape_ticket_compare(&(*(const struct shape_ticket *)a), &(*(const struct shape_ticket *)b));
}
int shape_input_shared_order(const void *a, const void *b) {
    return (!(*(struct shape_input * const *)a) || !(*(struct shape_input * const *)b) ? !!(*(struct shape_input * const *)a) - !!(*(struct shape_input * const *)b) : shape_input_compare(&(*(*(struct shape_input * const *)a)), &(*(*(struct shape_input * const *)b))));
}
int calc_id_order(const void *a, const void *b) {
    return calc_id_compare((*(const struct calc_id *)a), (*(const struct calc_id *)b));
}
int fragment_id_fragment_id_pair_order(const void *a, const void *b) {
    return fragment_id_fragment_id_pair_compare((*(const struct fragment_id_fragment_id_pair *)a), (*(const struct fragment_id_fragment_id_pair *)b));
}
int u64_lines_id_pair_order(const void *a, const void *b) {
    return u64_lines_id_pair_compare((*(const struct u64_lines_id_pair *)a), (*(const struct u64_lines_id_pair *)b));
}
int shape_input_order(const void *a, const void *b) {
    return shape_input_compare(&(*(const struct shape_input *)a), &(*(const struct shape_input *)b));
}
int font_instance_order(const void *a, const void *b) {
    return font_instance_compare((*(const struct font_instance *)a), (*(const struct font_instance *)b));
}
static struct calc_id calculations_owners_as_calculations_sharing__intern(void *self, struct calc_table *calc, struct txn_state *txn, struct calc_id added);
static void calculations_owners_as_calculations_sharing__change(void *self, struct incremental_chunked_txn_undo *undo, struct use change, struct calculations_lengths lengths);
static void calculations_owners_as_calculations_sharing__end(void *self, struct calc_table *calc, struct calc_id id, struct use change, bool commit);
static void calculations_owners_as_calculations_sharing__restart(void *self, size_t kept);
static bool calculations_owners_as_calculations_sharing__is_named_by(void *self, const struct style_box_style *style);
static void calculations_owners_as_calculations_sharing__state_text(void *self, struct builder *out_);

static struct calc_id calculations_owners_as_calculations_sharing__intern(void *self, struct calc_table *calc, struct txn_state *txn, struct calc_id added) {
    return calculations_owners_intern(self, calc, txn, added);
}

static void calculations_owners_as_calculations_sharing__change(void *self, struct incremental_chunked_txn_undo *undo, struct use change, struct calculations_lengths lengths) {
    calculations_owners_change(self, undo, change, lengths);
}

static void calculations_owners_as_calculations_sharing__end(void *self, struct calc_table *calc, struct calc_id id, struct use change, bool commit) {
    calculations_owners_end(self, calc, id, change, commit);
}

static void calculations_owners_as_calculations_sharing__restart(void *self, size_t kept) {
    calculations_owners_restart(self, kept);
}

static bool calculations_owners_as_calculations_sharing__is_named_by(void *self, const struct style_box_style *style) {
    return calculations_owners_is_named_by(self, style);
}

static void calculations_owners_as_calculations_sharing__state_text(void *self, struct builder *out_) {
    calculations_owners_state_text(self, out_);
}

struct calculations_sharing calculations_owners_as_calculations_sharing(const struct calculations_owners *self) {
    return (struct calculations_sharing){
        .self = (void *)self,
        .intern = calculations_owners_as_calculations_sharing__intern,
        .change = calculations_owners_as_calculations_sharing__change,
        .end = calculations_owners_as_calculations_sharing__end,
        .restart = calculations_owners_as_calculations_sharing__restart,
        .is_named_by = calculations_owners_as_calculations_sharing__is_named_by,
        .state_text = calculations_owners_as_calculations_sharing__state_text,
    };
}

static const struct bookmark *layout_pages_pages_bookmark_box_as_children_marks__get(void *self, struct node_key node);
static struct bookmark *layout_pages_pages_bookmark_box_as_children_marks__get_mut(void *self, struct node_key node);
static struct bookmark_option layout_pages_pages_bookmark_box_as_children_marks__insert(void *self, struct node_key node, struct bookmark mark);
static void layout_pages_pages_bookmark_box_as_children_marks__overlay(void *self, struct node_key node, size_t child);
static struct bookmark_option layout_pages_pages_bookmark_box_as_children_marks__remove(void *self, struct node_key node);
static void layout_pages_pages_bookmark_box_as_children_marks__retire(void *self, const struct fragment_arena *arena);
static bool layout_pages_pages_bookmark_box_as_children_marks__is_empty(void *self);

static const struct bookmark *layout_pages_pages_bookmark_box_as_children_marks__get(void *self, struct node_key node) {
    return layout_pages_pages_bookmark_box_marks_get(self, node);
}

static struct bookmark *layout_pages_pages_bookmark_box_as_children_marks__get_mut(void *self, struct node_key node) {
    return layout_pages_pages_bookmark_box_marks_get_mut(self, node);
}

static struct bookmark_option layout_pages_pages_bookmark_box_as_children_marks__insert(void *self, struct node_key node, struct bookmark mark) {
    return layout_pages_pages_bookmark_box_marks_insert(self, node, mark);
}

static void layout_pages_pages_bookmark_box_as_children_marks__overlay(void *self, struct node_key node, size_t child) {
    layout_pages_pages_bookmark_box_overlay(self, node, child);
}

static struct bookmark_option layout_pages_pages_bookmark_box_as_children_marks__remove(void *self, struct node_key node) {
    return layout_pages_pages_bookmark_box_marks_remove(self, node);
}

static void layout_pages_pages_bookmark_box_as_children_marks__retire(void *self, const struct fragment_arena *arena) {
    layout_pages_pages_bookmark_box_retire(self, arena);
}

static bool layout_pages_pages_bookmark_box_as_children_marks__is_empty(void *self) {
    return layout_pages_pages_bookmark_box_marks_is_empty(self);
}

struct children_marks layout_pages_pages_bookmark_box_as_children_marks(const struct layout_pages_pages_bookmark_box *self) {
    return (struct children_marks){
        .self = (void *)self,
        .get = layout_pages_pages_bookmark_box_as_children_marks__get,
        .get_mut = layout_pages_pages_bookmark_box_as_children_marks__get_mut,
        .insert = layout_pages_pages_bookmark_box_as_children_marks__insert,
        .overlay = layout_pages_pages_bookmark_box_as_children_marks__overlay,
        .remove = layout_pages_pages_bookmark_box_as_children_marks__remove,
        .retire = layout_pages_pages_bookmark_box_as_children_marks__retire,
        .is_empty = layout_pages_pages_bookmark_box_as_children_marks__is_empty,
    };
}

static void leaf_frame_as_solver_frame__finished_children(void *self, struct completed_children arg1);
static bool leaf_frame_as_solver_frame__resume(void *self, const struct saved_children *arg1);
static bool leaf_frame_as_solver_frame__prepare_for_pool(void *self);
static bool leaf_frame_as_solver_frame__recycle(void *self, struct node_key node, const struct question_kind *kind);
static struct frame_answer_layout_refusal_result_option leaf_frame_as_solver_frame__try_answer_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct job_budget *budget);
static bool leaf_frame_as_solver_frame__allows_cold_inline_dispatch(void *self);
static struct frame_answer_layout_refusal_result_option leaf_frame_as_solver_frame__try_answer_cold_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget);
static struct frame_step leaf_frame_as_solver_frame__step(void *self, struct step_context *ctx, struct job_budget *budget);

static void leaf_frame_as_solver_frame__finished_children(void *self, struct completed_children arg1) {
    (void)self;
    (void)arg1;
}

static bool leaf_frame_as_solver_frame__resume(void *self, const struct saved_children *arg1) {
    (void)self;
    (void)arg1;
    return false;
}

static bool leaf_frame_as_solver_frame__prepare_for_pool(void *self) {
    (void)self;
    return false;
}

static bool leaf_frame_as_solver_frame__recycle(void *self, struct node_key node, const struct question_kind *kind) {
    (void)self;
    (void)node;
    (void)kind;
    return false;
}

static struct frame_answer_layout_refusal_result_option leaf_frame_as_solver_frame__try_answer_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct job_budget *budget) {
    (void)self;
    (void)kind;
    (void)ctx;
    (void)budget;
    return (struct frame_answer_layout_refusal_result_option){};
}

static bool leaf_frame_as_solver_frame__allows_cold_inline_dispatch(void *self) {
    (void)self;
    return false;
}

static struct frame_answer_layout_refusal_result_option leaf_frame_as_solver_frame__try_answer_cold_inline(void *self, const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget) {
    (void)self;
    (void)kind;
    (void)ctx;
    (void)cold;
    (void)budget;
    return (struct frame_answer_layout_refusal_result_option){};
}

static struct frame_step leaf_frame_as_solver_frame__step(void *self, struct step_context *ctx, struct job_budget *budget) {
    return leaf_frame_step(self, ctx, budget);
}

struct solver_frame leaf_frame_as_solver_frame(const struct leaf_frame *self) {
    return (struct solver_frame){
        .self = (void *)self,
        .finished_children = leaf_frame_as_solver_frame__finished_children,
        .resume = leaf_frame_as_solver_frame__resume,
        .prepare_for_pool = leaf_frame_as_solver_frame__prepare_for_pool,
        .recycle = leaf_frame_as_solver_frame__recycle,
        .try_answer_inline = leaf_frame_as_solver_frame__try_answer_inline,
        .allows_cold_inline_dispatch = leaf_frame_as_solver_frame__allows_cold_inline_dispatch,
        .try_answer_cold_inline = leaf_frame_as_solver_frame__try_answer_cold_inline,
        .step = leaf_frame_as_solver_frame__step,
    };
}

static struct node_key_list *simple_tree_as_tree_mutations__removed_nodes(void *self);
static struct epoch simple_tree_as_tree_mutations__begin_turn(void *self);
static struct epoch simple_tree_as_tree_mutations__turn(void *self);
static void simple_tree_as_tree_mutations__touch_local(void *self, struct node_key node);

static struct node_key_list *simple_tree_as_tree_mutations__removed_nodes(void *self) {
    return simple_tree_removed_nodes(self);
}

static struct epoch simple_tree_as_tree_mutations__begin_turn(void *self) {
    return simple_tree_tree_mutations_begin_turn(self);
}

static struct epoch simple_tree_as_tree_mutations__turn(void *self) {
    return simple_tree_tree_mutations_turn(self);
}

static void simple_tree_as_tree_mutations__touch_local(void *self, struct node_key node) {
    simple_tree_tree_mutations_touch_local(self, node);
}

struct tree_mutations simple_tree_as_tree_mutations(const struct simple_tree *self) {
    return (struct tree_mutations){
        .self = (void *)self,
        .removed_nodes = simple_tree_as_tree_mutations__removed_nodes,
        .begin_turn = simple_tree_as_tree_mutations__begin_turn,
        .turn = simple_tree_as_tree_mutations__turn,
        .touch_local = simple_tree_as_tree_mutations__touch_local,
    };
}

static struct lanes_record *node_key_lanes_record_shared_map_as_lanes_table__get(void *self, struct node_key node);
static void node_key_lanes_record_shared_map_as_lanes_table__put(void *self, struct node_key node, struct lanes_record *record);
static struct node_key_list node_key_lanes_record_shared_map_as_lanes_table__containers(void *self);
static bool node_key_lanes_record_shared_map_as_lanes_table__pop_one(void *self);

static struct lanes_record *node_key_lanes_record_shared_map_as_lanes_table__get(void *self, struct node_key node) {
    return node_key_lanes_record_shared_map_lanes_table_get(*(const struct node_key_lanes_record_shared_map *)self, node);
}

static void node_key_lanes_record_shared_map_as_lanes_table__put(void *self, struct node_key node, struct lanes_record *record) {
    node_key_lanes_record_shared_map_lanes_table_put(self, node, record);
}

static struct node_key_list node_key_lanes_record_shared_map_as_lanes_table__containers(void *self) {
    return node_key_lanes_record_shared_map_containers(*(const struct node_key_lanes_record_shared_map *)self);
}

static bool node_key_lanes_record_shared_map_as_lanes_table__pop_one(void *self) {
    return node_key_lanes_record_shared_map_pop_one(self);
}

struct lanes_table node_key_lanes_record_shared_map_as_lanes_table(const struct node_key_lanes_record_shared_map *self) {
    return (struct lanes_table){
        .self = (void *)self,
        .get = node_key_lanes_record_shared_map_as_lanes_table__get,
        .put = node_key_lanes_record_shared_map_as_lanes_table__put,
        .containers = node_key_lanes_record_shared_map_as_lanes_table__containers,
        .pop_one = node_key_lanes_record_shared_map_as_lanes_table__pop_one,
    };
}

static struct measure_leaf_mut_option measured_leaves_as_leaf_table__get(void *self, struct node_key node);
static void measured_leaves_as_leaf_table__set(void *self, struct node_key node, struct measure_leaf_mut_option entry);
static bool measured_leaves_as_leaf_table__save(void *self, struct node_key node);
static struct measure_leaf *measured_leaves_as_leaf_table__saved(void *self, size_t i);
static void measured_leaves_as_leaf_table__restore(void *self, struct node_key node, bool was_present);
static void measured_leaves_as_leaf_table__clear_saved(void *self, size_t keep);
static bool measured_leaves_as_leaf_table__retire_saved(void *self);

static struct measure_leaf_mut_option measured_leaves_as_leaf_table__get(void *self, struct node_key node) {
    return measured_leaves_get(self, node);
}

static void measured_leaves_as_leaf_table__set(void *self, struct node_key node, struct measure_leaf_mut_option entry) {
    measured_leaves_set(self, node, entry);
}

static bool measured_leaves_as_leaf_table__save(void *self, struct node_key node) {
    return measured_leaves_save(self, node);
}

static struct measure_leaf *measured_leaves_as_leaf_table__saved(void *self, size_t i) {
    return measured_leaves_saved(self, i);
}

static void measured_leaves_as_leaf_table__restore(void *self, struct node_key node, bool was_present) {
    measured_leaves_restore(self, node, was_present);
}

static void measured_leaves_as_leaf_table__clear_saved(void *self, size_t keep) {
    measured_leaves_clear_saved(self, keep);
}

static bool measured_leaves_as_leaf_table__retire_saved(void *self) {
    return measured_leaves_retire_saved(self);
}

struct leaf_table measured_leaves_as_leaf_table(const struct measured_leaves *self) {
    return (struct leaf_table){
        .self = (void *)self,
        .get = measured_leaves_as_leaf_table__get,
        .set = measured_leaves_as_leaf_table__set,
        .save = measured_leaves_as_leaf_table__save,
        .saved = measured_leaves_as_leaf_table__saved,
        .restore = measured_leaves_as_leaf_table__restore,
        .clear_saved = measured_leaves_as_leaf_table__clear_saved,
        .retire_saved = measured_leaves_as_leaf_table__retire_saved,
    };
}

static struct lines_id_option interned_lines_as_line_table__poll(void *self, struct line_intern *lookup, struct job_budget *budget);
static struct line_record_list *interned_lines_as_line_table__records(void *self, uint32_t id);
static void interned_lines_as_line_table__retain(void *self, uint32_t id);
static struct fragment_steps *interned_lines_as_line_table__release(void *self, uint32_t id);

static struct lines_id_option interned_lines_as_line_table__poll(void *self, struct line_intern *lookup, struct job_budget *budget) {
    return interned_lines_poll(self, lookup, budget);
}

static struct line_record_list *interned_lines_as_line_table__records(void *self, uint32_t id) {
    return interned_lines_records(self, id);
}

static void interned_lines_as_line_table__retain(void *self, uint32_t id) {
    interned_lines_retain(self, id);
}

static struct fragment_steps *interned_lines_as_line_table__release(void *self, uint32_t id) {
    return interned_lines_release(self, id);
}

struct line_table interned_lines_as_line_table(const struct interned_lines *self) {
    return (struct line_table){
        .self = (void *)self,
        .poll = interned_lines_as_line_table__poll,
        .records = interned_lines_as_line_table__records,
        .retain = interned_lines_as_line_table__retain,
        .release = interned_lines_as_line_table__release,
    };
}

static bool simple_tree_as_layout_tree__retire_slot(void *self);
static bool simple_tree_as_layout_tree__has_unread_keywords(void *self, struct node_key root);
static bool simple_tree_as_layout_tree__contains(void *self, struct node_key node);
static bool simple_tree_as_layout_tree__check_subtree(void *self, struct node_key root, struct layout_refusal *error);
static bool simple_tree_as_layout_tree__has_leaf_storage(void *self);
static struct measure_leaf_mut_option simple_tree_as_layout_tree__leaf_source(void *self, struct node_key node);
static struct tree_mutations *simple_tree_as_layout_tree__mutations(void *self);
static struct node_key_list simple_tree_as_layout_tree__children(void *self, struct node_key node);
static struct node_key_option simple_tree_as_layout_tree__parent(void *self, struct node_key node);
static const struct style_box_style *simple_tree_as_layout_tree__style(void *self, struct node_key node);
static bool simple_tree_as_layout_tree__has_measured_leaf(void *self, struct node_key node);
static const struct style_text_style *simple_tree_as_layout_tree__text_style(void *self, struct node_key node);
static struct slice simple_tree_as_layout_tree__text(void *self, struct node_key node);
static struct slice_text_version_option_text_source_id_ref_triple simple_tree_as_layout_tree__text_source(void *self, struct node_key node);
static struct u32_option simple_tree_as_layout_tree__paragraph_limit(void *self, struct node_key node);
static struct epoch simple_tree_as_layout_tree__epoch(void *self, struct node_key node);
static struct epoch simple_tree_as_layout_tree__style_epoch(void *self, struct node_key node);
static struct u64_option simple_tree_as_layout_tree__natural_gen(void *self);
static struct subtree_deps simple_tree_as_layout_tree__deps(void *self, struct node_key node);
static struct subtree_hints simple_tree_as_layout_tree__hints(void *self, struct node_key node);
static const struct calc_table *simple_tree_as_layout_tree__calc_table(void *self);
static struct node_info simple_tree_as_layout_tree__node_info(void *self, struct node_key node);

static bool simple_tree_as_layout_tree__retire_slot(void *self) {
    return simple_tree_layout_tree_retire_slot(self);
}

static bool simple_tree_as_layout_tree__has_unread_keywords(void *self, struct node_key root) {
    return simple_tree_has_unread_keywords(self, root);
}

static bool simple_tree_as_layout_tree__contains(void *self, struct node_key node) {
    return simple_tree_layout_tree_contains(self, node);
}

static bool simple_tree_as_layout_tree__check_subtree(void *self, struct node_key root, struct layout_refusal *error) {
    return simple_tree_check_subtree(self, root, error);
}

static bool simple_tree_as_layout_tree__has_leaf_storage(void *self) {
    return simple_tree_has_leaf_storage(self);
}

static struct measure_leaf_mut_option simple_tree_as_layout_tree__leaf_source(void *self, struct node_key node) {
    return simple_tree_leaf_source(self, node);
}

static struct tree_mutations *simple_tree_as_layout_tree__mutations(void *self) {
    return simple_tree_mutations(self);
}

static struct node_key_list simple_tree_as_layout_tree__children(void *self, struct node_key node) {
    return simple_tree_children(self, node);
}

static struct node_key_option simple_tree_as_layout_tree__parent(void *self, struct node_key node) {
    return simple_tree_parent(self, node);
}

static const struct style_box_style *simple_tree_as_layout_tree__style(void *self, struct node_key node) {
    return simple_tree_style(self, node);
}

static bool simple_tree_as_layout_tree__has_measured_leaf(void *self, struct node_key node) {
    return simple_tree_has_measured_leaf(self, node);
}

static const struct style_text_style *simple_tree_as_layout_tree__text_style(void *self, struct node_key node) {
    return simple_tree_text_style(self, node);
}

static struct slice simple_tree_as_layout_tree__text(void *self, struct node_key node) {
    return simple_tree_text(self, node);
}

static struct slice_text_version_option_text_source_id_ref_triple simple_tree_as_layout_tree__text_source(void *self, struct node_key node) {
    return simple_tree_text_source(self, node);
}

static struct u32_option simple_tree_as_layout_tree__paragraph_limit(void *self, struct node_key node) {
    return simple_tree_paragraph_limit(self, node);
}

static struct epoch simple_tree_as_layout_tree__epoch(void *self, struct node_key node) {
    return simple_tree_epoch(self, node);
}

static struct epoch simple_tree_as_layout_tree__style_epoch(void *self, struct node_key node) {
    return simple_tree_style_epoch(self, node);
}

static struct u64_option simple_tree_as_layout_tree__natural_gen(void *self) {
    return simple_tree_natural_gen(self);
}

static struct subtree_deps simple_tree_as_layout_tree__deps(void *self, struct node_key node) {
    return simple_tree_deps(self, node);
}

static struct subtree_hints simple_tree_as_layout_tree__hints(void *self, struct node_key node) {
    return simple_tree_hints(self, node);
}

static const struct calc_table *simple_tree_as_layout_tree__calc_table(void *self) {
    return simple_tree_calc_table(self);
}

static struct node_info simple_tree_as_layout_tree__node_info(void *self, struct node_key node) {
    return simple_tree_node_info(self, node);
}

struct layout_tree simple_tree_as_layout_tree(const struct simple_tree *self) {
    return (struct layout_tree){
        .self = (void *)self,
        .retire_slot = simple_tree_as_layout_tree__retire_slot,
        .has_unread_keywords = simple_tree_as_layout_tree__has_unread_keywords,
        .contains = simple_tree_as_layout_tree__contains,
        .check_subtree = simple_tree_as_layout_tree__check_subtree,
        .has_leaf_storage = simple_tree_as_layout_tree__has_leaf_storage,
        .leaf_source = simple_tree_as_layout_tree__leaf_source,
        .mutations = simple_tree_as_layout_tree__mutations,
        .children = simple_tree_as_layout_tree__children,
        .parent = simple_tree_as_layout_tree__parent,
        .style = simple_tree_as_layout_tree__style,
        .has_measured_leaf = simple_tree_as_layout_tree__has_measured_leaf,
        .text_style = simple_tree_as_layout_tree__text_style,
        .text = simple_tree_as_layout_tree__text,
        .text_source = simple_tree_as_layout_tree__text_source,
        .paragraph_limit = simple_tree_as_layout_tree__paragraph_limit,
        .epoch = simple_tree_as_layout_tree__epoch,
        .style_epoch = simple_tree_as_layout_tree__style_epoch,
        .natural_gen = simple_tree_as_layout_tree__natural_gen,
        .deps = simple_tree_as_layout_tree__deps,
        .hints = simple_tree_as_layout_tree__hints,
        .calc_table = simple_tree_as_layout_tree__calc_table,
        .node_info = simple_tree_as_layout_tree__node_info,
    };
}
