// Copies, equality and order of the types of origin-state.h.
#include "origin-state.h"

struct diff_key diff_key_clone(struct diff_key x) {
    return x;
}
bool diff_key_equal(struct diff_key a, struct diff_key b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case DIFF_KEY_TEXT:
        return slice_equal(a.text, b.text);
    case DIFF_KEY_NUMBER:
        return a.number == b.number;
    default:
        return true;
    }
}
int diff_key_compare(struct diff_key a, struct diff_key b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case DIFF_KEY_TEXT: {
        return slice_compare(a.text, b.text);
    }
    case DIFF_KEY_NUMBER: {
        return (a.number > b.number) - (a.number < b.number);
    }
    default:
        return 0;
    }
}
struct fold_made fold_made_clone(const struct fold_made *x) {
    struct fold_made copy = *x;
    copy.value = plan_value_plan_value_pair_option_clone(copy.value);
    return copy;
}
bool fold_made_equal(const struct fold_made *a, const struct fold_made *b) {
    return plan_value_plan_value_pair_option_equal(a->value, b->value);
}
int fold_made_compare(const struct fold_made *a, const struct fold_made *b) {
    return plan_value_plan_value_pair_option_compare(a->value, b->value);
}
struct fold_step fold_step_clone(const struct fold_step *x) {
    struct fold_step copy = *x;
    switch (copy.kind) {
    case FOLD_STEP_ADD:
        copy.add = plan_value_clone(&copy.add);
        break;
    case FOLD_STEP_PUT:
        copy.put = plan_value_clone(&copy.put);
        break;
    case FOLD_STEP_SET:
        copy.set.second = u32_plan_value_pair_list_clone(copy.set.second);
        copy.set.third = fold_made_clone(&copy.set.third);
        break;
    default:
        break;
    }
    return copy;
}
bool fold_step_equal(const struct fold_step *a, const struct fold_step *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case FOLD_STEP_ADD:
        return plan_value_equal(&a->add, &b->add);
    case FOLD_STEP_PUT:
        return plan_value_equal(&a->put, &b->put);
    case FOLD_STEP_SET:
        return slice_equal(a->set.first, b->set.first) && u32_plan_value_pair_list_equal(a->set.second, b->set.second) && fold_made_equal(&a->set.third, &b->set.third);
    case FOLD_STEP_REMOVE:
        return slice_equal(a->remove, b->remove);
    default:
        return true;
    }
}
int fold_step_compare(const struct fold_step *a, const struct fold_step *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FOLD_STEP_ADD: {
        return plan_value_compare(&a->add, &b->add);
    }
    case FOLD_STEP_PUT: {
        return plan_value_compare(&a->put, &b->put);
    }
    case FOLD_STEP_SET: {
        int order = slice_compare(a->set.first, b->set.first);
        if (!order) order = u32_plan_value_pair_list_compare(a->set.second, b->set.second);
        return order ? order : fold_made_compare(&a->set.third, &b->set.third);
    }
    case FOLD_STEP_REMOVE: {
        return slice_compare(a->remove, b->remove);
    }
    default:
        return 0;
    }
}
struct frontier frontier_clone(const struct frontier *x) {
    struct frontier copy = *x;
    switch (copy.kind) {
    case FRONTIER_PROJECTED:
        copy.projected.cutoff = plan_value_list_option_clone(copy.projected.cutoff);
        break;
    default:
        break;
    }
    return copy;
}
bool frontier_equal(const struct frontier *a, const struct frontier *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case FRONTIER_KEY:
        return slice_equal(a->key, b->key);
    case FRONTIER_PROJECTED:
        return plan_value_list_option_equal(a->projected.cutoff, b->projected.cutoff) && a->projected.known == b->projected.known;
    default:
        return true;
    }
}
int frontier_compare(const struct frontier *a, const struct frontier *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FRONTIER_KEY: {
        return slice_compare(a->key, b->key);
    }
    case FRONTIER_PROJECTED: {
        int order = plan_value_list_option_compare(a->projected.cutoff, b->projected.cutoff);
        return order ? order : (a->projected.known > b->projected.known) - (a->projected.known < b->projected.known);
    }
    default:
        return 0;
    }
}
struct fold_run fold_run_clone(const struct fold_run *x) {
    struct fold_run copy = *x;
    copy.rows = plan_value_list_clone(copy.rows);
    copy.frontier = frontier_clone(&copy.frontier);
    return copy;
}
bool fold_run_equal(const struct fold_run *a, const struct fold_run *b) {
    return plan_value_list_equal(a->rows, b->rows) && frontier_equal(&a->frontier, &b->frontier);
}
int fold_run_compare(const struct fold_run *a, const struct fold_run *b) {
    int order = plan_value_list_compare(a->rows, b->rows);
    return order ? order : frontier_compare(&a->frontier, &b->frontier);
}
struct fold_moved fold_moved_clone(const struct fold_moved *x) {
    return *x;
}
bool fold_moved_equal(const struct fold_moved *a, const struct fold_moved *b) {
    return a->probes == b->probes && a->copied == b->copied && a->shifts == b->shifts && a->entering == b->entering && a->changed == b->changed && a->leaving == b->leaving;
}
int fold_moved_compare(const struct fold_moved *a, const struct fold_moved *b) {
    int order = (a->probes > b->probes) - (a->probes < b->probes);
    if (!order) order = (a->copied > b->copied) - (a->copied < b->copied);
    if (!order) order = (a->shifts > b->shifts) - (a->shifts < b->shifts);
    if (!order) order = (a->entering > b->entering) - (a->entering < b->entering);
    if (!order) order = (a->changed > b->changed) - (a->changed < b->changed);
    return order ? order : (a->leaving > b->leaving) - (a->leaving < b->leaving);
}
struct fold_order fold_order_clone(struct fold_order x) {
    return x;
}
bool fold_order_equal(struct fold_order a, struct fold_order b) {
    return a.index == b.index && a.descending == b.descending;
}
int fold_order_compare(struct fold_order a, struct fold_order b) {
    int order = (a.index > b.index) - (a.index < b.index);
    return order ? order : (a.descending > b.descending) - (a.descending < b.descending);
}
struct fold_order_projected_order_links_ref_pair fold_order_projected_order_links_ref_pair_clone(struct fold_order_projected_order_links_ref_pair x) {
    return x;
}
bool fold_order_projected_order_links_ref_pair_equal(struct fold_order_projected_order_links_ref_pair a, struct fold_order_projected_order_links_ref_pair b) {
    return fold_order_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && projected_order_links_equal(a.second, b.second)));
}
int fold_order_projected_order_links_ref_pair_compare(struct fold_order_projected_order_links_ref_pair a, struct fold_order_projected_order_links_ref_pair b) {
    int order = fold_order_compare(a.first, b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : projected_order_links_compare(a.second, b.second));
}
struct fold_order_projected_order_links_ref_pair_option fold_order_projected_order_links_ref_pair_option_clone(struct fold_order_projected_order_links_ref_pair_option x) {
    return x;
}
bool fold_order_projected_order_links_ref_pair_option_equal(struct fold_order_projected_order_links_ref_pair_option a, struct fold_order_projected_order_links_ref_pair_option b) {
    return a.some == b.some && (!a.some || fold_order_projected_order_links_ref_pair_equal(a.value, b.value));
}
int fold_order_projected_order_links_ref_pair_option_compare(struct fold_order_projected_order_links_ref_pair_option a, struct fold_order_projected_order_links_ref_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fold_order_projected_order_links_ref_pair_compare(a.value, b.value);
}
struct fold_shape fold_shape_clone(const struct fold_shape *x) {
    return *x;
}
bool fold_shape_equal(const struct fold_shape *a, const struct fold_shape *b) {
    return a->key == b->key && a->limit == b->limit && fold_order_projected_order_links_ref_pair_option_equal(a->projected, b->projected);
}
int fold_shape_compare(const struct fold_shape *a, const struct fold_shape *b) {
    int order = (a->key > b->key) - (a->key < b->key);
    if (!order) order = (a->limit > b->limit) - (a->limit < b->limit);
    return order ? order : fold_order_projected_order_links_ref_pair_option_compare(a->projected, b->projected);
}
struct origin_state_op origin_state_op_clone(struct origin_state_op x) {
    return x;
}
bool origin_state_op_equal(struct origin_state_op a, struct origin_state_op b) {
    return a.epoch == b.epoch && a.counter == b.counter;
}
int origin_state_op_compare(struct origin_state_op a, struct origin_state_op b) {
    int order = (a.epoch > b.epoch) - (a.epoch < b.epoch);
    return order ? order : (a.counter > b.counter) - (a.counter < b.counter);
}
struct origin_state_op_option origin_state_op_option_clone(struct origin_state_op_option x) {
    return x;
}
bool origin_state_op_option_equal(struct origin_state_op_option a, struct origin_state_op_option b) {
    return a.some == b.some && (!a.some || origin_state_op_equal(a.value, b.value));
}
int origin_state_op_option_compare(struct origin_state_op_option a, struct origin_state_op_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return origin_state_op_compare(a.value, b.value);
}
struct origin_state_head origin_state_head_clone(struct origin_state_head x) {
    return x;
}
bool origin_state_head_equal(struct origin_state_head a, struct origin_state_head b) {
    return a.seq == b.seq && origin_state_op_option_equal(a.last_op, b.last_op);
}
int origin_state_head_compare(struct origin_state_head a, struct origin_state_head b) {
    int order = (a.seq > b.seq) - (a.seq < b.seq);
    return order ? order : origin_state_op_option_compare(a.last_op, b.last_op);
}
struct origin_state_field origin_state_field_clone(const struct origin_state_field *x) {
    return *x;
}
bool origin_state_field_equal(const struct origin_state_field *a, const struct origin_state_field *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ORIGIN_STATE_FIELD_TEXT:
        return slice_equal(a->text, b->text);
    case ORIGIN_STATE_FIELD_NUMBER:
        return a->number == b->number;
    case ORIGIN_STATE_FIELD_BOOL:
        return a->bool_ == b->bool_;
    default:
        return true;
    }
}
int origin_state_field_compare(const struct origin_state_field *a, const struct origin_state_field *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ORIGIN_STATE_FIELD_TEXT: {
        return slice_compare(a->text, b->text);
    }
    case ORIGIN_STATE_FIELD_NUMBER: {
        return (a->number > b->number) - (a->number < b->number);
    }
    case ORIGIN_STATE_FIELD_BOOL: {
        return (a->bool_ > b->bool_) - (a->bool_ < b->bool_);
    }
    default:
        return 0;
    }
}
struct origin_state_field_list origin_state_field_list_clone(struct origin_state_field_list x) {
    struct origin_state_field_list copy = COPY(x);
    return copy;
}
bool origin_state_field_list_equal(struct origin_state_field_list a, struct origin_state_field_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(origin_state_field_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int origin_state_field_list_compare(struct origin_state_field_list a, struct origin_state_field_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = origin_state_field_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_origin_state_field_pair_list u32_origin_state_field_pair_list_clone(struct u32_origin_state_field_pair_list x) {
    struct u32_origin_state_field_pair_list copy = COPY(x);
    return copy;
}
bool u32_origin_state_field_pair_list_equal(struct u32_origin_state_field_pair_list a, struct u32_origin_state_field_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_origin_state_field_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_origin_state_field_pair_list_compare(struct u32_origin_state_field_pair_list a, struct u32_origin_state_field_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_origin_state_field_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct point point_clone(const struct point *x) {
    struct point copy = *x;
    switch (copy.kind) {
    case POINT_ADD:
        copy.add = origin_state_field_list_clone(copy.add);
        break;
    case POINT_PUT:
        copy.put = origin_state_field_list_clone(copy.put);
        break;
    case POINT_SET:
        copy.set.fields = u32_origin_state_field_pair_list_clone(copy.set.fields);
        break;
    default:
        break;
    }
    return copy;
}
bool point_equal(const struct point *a, const struct point *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case POINT_ADD:
        return origin_state_field_list_equal(a->add, b->add);
    case POINT_PUT:
        return origin_state_field_list_equal(a->put, b->put);
    case POINT_SET:
        return slice_equal(a->set.key, b->set.key) && u32_origin_state_field_pair_list_equal(a->set.fields, b->set.fields);
    case POINT_REMOVE:
        return slice_equal(a->remove, b->remove);
    default:
        return true;
    }
}
int point_compare(const struct point *a, const struct point *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case POINT_ADD: {
        return origin_state_field_list_compare(a->add, b->add);
    }
    case POINT_PUT: {
        return origin_state_field_list_compare(a->put, b->put);
    }
    case POINT_SET: {
        int order = slice_compare(a->set.key, b->set.key);
        return order ? order : u32_origin_state_field_pair_list_compare(a->set.fields, b->set.fields);
    }
    case POINT_REMOVE: {
        return slice_compare(a->remove, b->remove);
    }
    default:
        return 0;
    }
}
struct point_list point_list_clone(struct point_list x) {
    struct point_list copy = COPY(x);
    EACH (item, copy) *item = point_clone(item);
    return copy;
}
bool point_list_equal(struct point_list a, struct point_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(point_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int point_list_compare(struct point_list a, struct point_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = point_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct origin_work origin_work_clone(const struct origin_work *x) {
    struct origin_work copy = *x;
    switch (copy.kind) {
    case ORIGIN_WORK_EDIT:
        copy.edit.points = point_list_clone(copy.edit.points);
        break;
    default:
        break;
    }
    return copy;
}
bool origin_work_equal(const struct origin_work *a, const struct origin_work *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ORIGIN_WORK_EDIT:
        return origin_state_op_equal(a->edit.op, b->edit.op) && origin_state_head_equal(a->edit.expected, b->edit.expected) && point_list_equal(a->edit.points, b->edit.points);
    case ORIGIN_WORK_READ:
        return a->read.read == b->read.read && a->read.limit == b->read.limit;
    default:
        return true;
    }
}
int origin_work_compare(const struct origin_work *a, const struct origin_work *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ORIGIN_WORK_EDIT: {
        int order = origin_state_op_compare(a->edit.op, b->edit.op);
        if (!order) order = origin_state_head_compare(a->edit.expected, b->edit.expected);
        return order ? order : point_list_compare(a->edit.points, b->edit.points);
    }
    case ORIGIN_WORK_READ: {
        int order = (a->read.read > b->read.read) - (a->read.read < b->read.read);
        return order ? order : (a->read.limit > b->read.limit) - (a->read.limit < b->read.limit);
    }
    default:
        return 0;
    }
}
struct recorded_draw_list recorded_draw_list_clone(struct recorded_draw_list x) {
    struct recorded_draw_list copy = COPY(x);
    EACH (item, copy) *item = recorded_draw_clone(item);
    return copy;
}
bool recorded_draw_list_equal(struct recorded_draw_list a, struct recorded_draw_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(recorded_draw_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int recorded_draw_list_compare(struct recorded_draw_list a, struct recorded_draw_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = recorded_draw_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct draws draws_clone(const struct draws *x) {
    struct draws copy = *x;
    switch (copy.kind) {
    case DRAWS_REPLAY:
        copy.replay = recorded_draw_list_clone(copy.replay);
        break;
    default:
        break;
    }
    return copy;
}
bool draws_equal(const struct draws *a, const struct draws *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case DRAWS_LIVE:
        return a->live == b->live;
    case DRAWS_REPLAY:
        return recorded_draw_list_equal(a->replay, b->replay);
    default:
        return true;
    }
}
int draws_compare(const struct draws *a, const struct draws *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case DRAWS_LIVE: {
        return 0;
    }
    case DRAWS_REPLAY: {
        return recorded_draw_list_compare(a->replay, b->replay);
    }
    default:
        return 0;
    }
}
struct recorded_draw recorded_draw_clone(const struct recorded_draw *x) {
    struct recorded_draw copy = *x;
    copy.bytes = u8_list_clone(copy.bytes);
    return copy;
}
bool recorded_draw_equal(const struct recorded_draw *a, const struct recorded_draw *b) {
    return a->turn == b->turn && a->site == b->site && u8_list_equal(a->bytes, b->bytes);
}
int recorded_draw_compare(const struct recorded_draw *a, const struct recorded_draw *b) {
    int order = (a->turn > b->turn) - (a->turn < b->turn);
    if (!order) order = (a->site > b->site) - (a->site < b->site);
    return order ? order : u8_list_compare(a->bytes, b->bytes);
}
struct draw_refusal draw_refusal_clone(struct draw_refusal x) {
    return x;
}
bool draw_refusal_equal(struct draw_refusal a, struct draw_refusal b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case DRAW_REFUSAL_MISSING:
        return a.missing.turn == b.missing.turn && a.missing.site == b.missing.site;
    case DRAW_REFUSAL_EXTRA:
        return a.extra.turn == b.extra.turn && a.extra.site == b.extra.site;
    case DRAW_REFUSAL_TRUNCATED:
        return a.truncated.turn == b.truncated.turn && a.truncated.site == b.truncated.site && a.truncated.len == b.truncated.len;
    case DRAW_REFUSAL_ORDER:
        return a.order.turn == b.order.turn && a.order.site == b.order.site && a.order.recorded == b.order.recorded;
    default:
        return true;
    }
}
int draw_refusal_compare(struct draw_refusal a, struct draw_refusal b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case DRAW_REFUSAL_MISSING: {
        int order = (a.missing.turn > b.missing.turn) - (a.missing.turn < b.missing.turn);
        return order ? order : (a.missing.site > b.missing.site) - (a.missing.site < b.missing.site);
    }
    case DRAW_REFUSAL_EXTRA: {
        int order = (a.extra.turn > b.extra.turn) - (a.extra.turn < b.extra.turn);
        return order ? order : (a.extra.site > b.extra.site) - (a.extra.site < b.extra.site);
    }
    case DRAW_REFUSAL_TRUNCATED: {
        int order = (a.truncated.turn > b.truncated.turn) - (a.truncated.turn < b.truncated.turn);
        if (!order) order = (a.truncated.site > b.truncated.site) - (a.truncated.site < b.truncated.site);
        return order ? order : (a.truncated.len > b.truncated.len) - (a.truncated.len < b.truncated.len);
    }
    case DRAW_REFUSAL_ORDER: {
        int order = (a.order.turn > b.order.turn) - (a.order.turn < b.order.turn);
        if (!order) order = (a.order.site > b.order.site) - (a.order.site < b.order.site);
        return order ? order : (a.order.recorded > b.order.recorded) - (a.order.recorded < b.order.recorded);
    }
    default:
        return 0;
    }
}
struct origin_counts origin_counts_clone(const struct origin_counts *x) {
    return *x;
}
bool origin_counts_equal(const struct origin_counts *a, const struct origin_counts *b) {
    return a->edits == b->edits && a->head_uses == b->head_uses && a->reads == b->reads && a->read_rows == b->read_rows && a->entering == b->entering && a->changed == b->changed && a->leaving == b->leaving && a->captures == b->captures && a->probes == b->probes && a->shifts == b->shifts && a->diffed == b->diffed && a->copied == b->copied && a->validated == b->validated && a->updates == b->updates && a->publications == b->publications;
}
int origin_counts_compare(const struct origin_counts *a, const struct origin_counts *b) {
    int order = (a->edits > b->edits) - (a->edits < b->edits);
    if (!order) order = (a->head_uses > b->head_uses) - (a->head_uses < b->head_uses);
    if (!order) order = (a->reads > b->reads) - (a->reads < b->reads);
    if (!order) order = (a->read_rows > b->read_rows) - (a->read_rows < b->read_rows);
    if (!order) order = (a->entering > b->entering) - (a->entering < b->entering);
    if (!order) order = (a->changed > b->changed) - (a->changed < b->changed);
    if (!order) order = (a->leaving > b->leaving) - (a->leaving < b->leaving);
    if (!order) order = (a->captures > b->captures) - (a->captures < b->captures);
    if (!order) order = (a->probes > b->probes) - (a->probes < b->probes);
    if (!order) order = (a->shifts > b->shifts) - (a->shifts < b->shifts);
    if (!order) order = (a->diffed > b->diffed) - (a->diffed < b->diffed);
    if (!order) order = (a->copied > b->copied) - (a->copied < b->copied);
    if (!order) order = (a->validated > b->validated) - (a->validated < b->validated);
    if (!order) order = (a->updates > b->updates) - (a->updates < b->updates);
    return order ? order : (a->publications > b->publications) - (a->publications < b->publications);
}
struct origin_state_named origin_state_named_clone(const struct origin_state_named *x) {
    struct origin_state_named copy = *x;
    copy.before = plan_value_plan_value_pair_clone(&copy.before);
    return copy;
}
bool origin_state_named_equal(const struct origin_state_named *a, const struct origin_state_named *b) {
    return a->pending == b->pending && a->result == b->result && plan_value_plan_value_pair_equal(&a->before, &b->before);
}
int origin_state_named_compare(const struct origin_state_named *a, const struct origin_state_named *b) {
    int order = (a->pending > b->pending) - (a->pending < b->pending);
    if (!order) order = (a->result > b->result) - (a->result < b->result);
    return order ? order : plan_value_plan_value_pair_compare(&a->before, &b->before);
}
struct admission_journal admission_journal_clone(const struct admission_journal *x) {
    struct admission_journal copy = *x;
    switch (copy.kind) {
    case ADMISSION_JOURNAL_UNNAMED:
        copy.unnamed = copy.unnamed ? BOX(unnamed_clone(copy.unnamed)) : nullptr;
        break;
    default:
        break;
    }
    return copy;
}
bool admission_journal_equal(const struct admission_journal *a, const struct admission_journal *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ADMISSION_JOURNAL_LINE:
        return slice_equal(a->line, b->line);
    case ADMISSION_JOURNAL_UNNAMED:
        return (a->unnamed == b->unnamed || (a->unnamed && b->unnamed && unnamed_equal(a->unnamed, b->unnamed)));
    default:
        return true;
    }
}
int admission_journal_compare(const struct admission_journal *a, const struct admission_journal *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ADMISSION_JOURNAL_LINE: {
        return slice_compare(a->line, b->line);
    }
    case ADMISSION_JOURNAL_UNNAMED: {
        return (!a->unnamed || !b->unnamed ? !!a->unnamed - !!b->unnamed : unnamed_compare(a->unnamed, b->unnamed));
    }
    default:
        return 0;
    }
}
struct unnamed unnamed_clone(const struct unnamed *x) {
    struct unnamed copy = *x;
    copy.sites = u32_u32_pair_list_clone(copy.sites);
    return copy;
}
bool unnamed_equal(const struct unnamed *a, const struct unnamed *b) {
    return u32_u32_pair_list_equal(a->sites, b->sites) && slice_slice_pair_option_equal(a->refusal, b->refusal);
}
int unnamed_compare(const struct unnamed *a, const struct unnamed *b) {
    int order = u32_u32_pair_list_compare(a->sites, b->sites);
    return order ? order : slice_slice_pair_option_compare(a->refusal, b->refusal);
}
struct origin_state_named_list origin_state_named_list_clone(struct origin_state_named_list x) {
    struct origin_state_named_list copy = COPY(x);
    EACH (item, copy) *item = origin_state_named_clone(item);
    return copy;
}
bool origin_state_named_list_equal(struct origin_state_named_list a, struct origin_state_named_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(origin_state_named_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int origin_state_named_list_compare(struct origin_state_named_list a, struct origin_state_named_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = origin_state_named_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct fold_step_list fold_step_list_clone(struct fold_step_list x) {
    struct fold_step_list copy = COPY(x);
    EACH (item, copy) *item = fold_step_clone(item);
    return copy;
}
bool fold_step_list_equal(struct fold_step_list a, struct fold_step_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(fold_step_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int fold_step_list_compare(struct fold_step_list a, struct fold_step_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = fold_step_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct fold_run_option fold_run_option_clone(struct fold_run_option x) {
    struct fold_run_option copy = x;
    if (copy.some) copy.value = fold_run_clone(&copy.value);
    return copy;
}
bool fold_run_option_equal(struct fold_run_option a, struct fold_run_option b) {
    return a.some == b.some && (!a.some || fold_run_equal(&a.value, &b.value));
}
int fold_run_option_compare(struct fold_run_option a, struct fold_run_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fold_run_compare(&a.value, &b.value);
}
struct origin_state_staged origin_state_staged_clone(const struct origin_state_staged *x) {
    struct origin_state_staged copy = *x;
    copy.points = point_list_clone(copy.points);
    copy.named = origin_state_named_list_clone(copy.named);
    copy.journal = admission_journal_clone(&copy.journal);
    copy.steps = fold_step_list_clone(copy.steps);
    copy.run = fold_run_option_clone(copy.run);
    return copy;
}
bool origin_state_staged_equal(const struct origin_state_staged *a, const struct origin_state_staged *b) {
    return point_list_equal(a->points, b->points) && origin_state_named_list_equal(a->named, b->named) && a->admit == b->admit && admission_journal_equal(&a->journal, &b->journal) && fold_step_list_equal(a->steps, b->steps) && fold_run_option_equal(a->run, b->run);
}
int origin_state_staged_compare(const struct origin_state_staged *a, const struct origin_state_staged *b) {
    int order = point_list_compare(a->points, b->points);
    if (!order) order = origin_state_named_list_compare(a->named, b->named);
    if (!order) order = (a->admit > b->admit) - (a->admit < b->admit);
    if (!order) order = admission_journal_compare(&a->journal, &b->journal);
    if (!order) order = fold_step_list_compare(a->steps, b->steps);
    return order ? order : fold_run_option_compare(a->run, b->run);
}
struct origin_state_head_option origin_state_head_option_clone(struct origin_state_head_option x) {
    return x;
}
bool origin_state_head_option_equal(struct origin_state_head_option a, struct origin_state_head_option b) {
    return a.some == b.some && (!a.some || origin_state_head_equal(a.value, b.value));
}
int origin_state_head_option_compare(struct origin_state_head_option a, struct origin_state_head_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return origin_state_head_compare(a.value, b.value);
}
struct origin_state_admitted origin_state_admitted_clone(const struct origin_state_admitted *x) {
    struct origin_state_admitted copy = *x;
    copy.points = point_list_clone(copy.points);
    copy.steps = fold_step_list_clone(copy.steps);
    copy.named = u32_u32_u64_triple_list_clone(copy.named);
    return copy;
}
bool origin_state_admitted_equal(const struct origin_state_admitted *a, const struct origin_state_admitted *b) {
    return origin_state_op_equal(a->op, b->op) && point_list_equal(a->points, b->points) && fold_step_list_equal(a->steps, b->steps) && u32_u32_u64_triple_list_equal(a->named, b->named) && origin_state_head_option_equal(a->posted, b->posted) && a->committed == b->committed && a->covered == b->covered;
}
int origin_state_admitted_compare(const struct origin_state_admitted *a, const struct origin_state_admitted *b) {
    int order = origin_state_op_compare(a->op, b->op);
    if (!order) order = point_list_compare(a->points, b->points);
    if (!order) order = fold_step_list_compare(a->steps, b->steps);
    if (!order) order = u32_u32_u64_triple_list_compare(a->named, b->named);
    if (!order) order = origin_state_head_option_compare(a->posted, b->posted);
    if (!order) order = (a->committed > b->committed) - (a->committed < b->committed);
    return order ? order : (a->covered > b->covered) - (a->covered < b->covered);
}
struct draw_refusal_option draw_refusal_option_clone(struct draw_refusal_option x) {
    return x;
}
bool draw_refusal_option_equal(struct draw_refusal_option a, struct draw_refusal_option b) {
    return a.some == b.some && (!a.some || draw_refusal_equal(a.value, b.value));
}
int draw_refusal_option_compare(struct draw_refusal_option a, struct draw_refusal_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return draw_refusal_compare(a.value, b.value);
}
struct capture capture_clone(const struct capture *x) {
    struct capture copy = *x;
    copy.staged = origin_state_staged_clone(&copy.staged);
    copy.kept = origin_state_staged_clone(&copy.kept);
    copy.draws = draws_clone(&copy.draws);
    copy.record = recorded_draw_list_clone(copy.record);
    return copy;
}
bool capture_equal(const struct capture *a, const struct capture *b) {
    return a->evaluations == b->evaluations && origin_state_staged_equal(&a->staged, &b->staged) && origin_state_staged_equal(&a->kept, &b->kept) && draws_equal(&a->draws, &b->draws) && recorded_draw_list_equal(a->record, b->record) && draw_refusal_option_equal(a->refusal, b->refusal);
}
int capture_compare(const struct capture *a, const struct capture *b) {
    int order = (a->evaluations > b->evaluations) - (a->evaluations < b->evaluations);
    if (!order) order = origin_state_staged_compare(&a->staged, &b->staged);
    if (!order) order = origin_state_staged_compare(&a->kept, &b->kept);
    if (!order) order = draws_compare(&a->draws, &b->draws);
    if (!order) order = recorded_draw_list_compare(a->record, b->record);
    return order ? order : draw_refusal_option_compare(a->refusal, b->refusal);
}
struct ask ask_clone(struct ask x) {
    return x;
}
bool ask_equal(struct ask a, struct ask b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case ASK_LANDED:
        return a.landed == b.landed;
    default:
        return true;
    }
}
int ask_compare(struct ask a, struct ask b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case ASK_LANDED: {
        return (a.landed > b.landed) - (a.landed < b.landed);
    }
    default:
        return 0;
    }
}
struct retake retake_clone(struct retake x) {
    return x;
}
bool retake_equal(struct retake a, struct retake b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case RETAKE_TAKEN:
        return a.taken == b.taken;
    default:
        return true;
    }
}
int retake_compare(struct retake a, struct retake b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case RETAKE_TAKEN: {
        return (a.taken > b.taken) - (a.taken < b.taken);
    }
    default:
        return 0;
    }
}
struct window_links window_links_clone(const struct window_links *x) {
    return *x;
}
bool window_links_equal(const struct window_links *a, const struct window_links *b) {
    return a->validate == b->validate && a->base == b->base;
}
int window_links_compare(const struct window_links *a, const struct window_links *b) {
    int order = 0;
    return order ? order : 0;
}
struct projected_order_links projected_order_links_clone(const struct projected_order_links *x) {
    return *x;
}
bool projected_order_links_equal(const struct projected_order_links *a, const struct projected_order_links *b) {
    return a->fold == b->fold && a->validate == b->validate && a->repair == b->repair;
}
int projected_order_links_compare(const struct projected_order_links *a, const struct projected_order_links *b) {
    int order = 0;
    if (!order) order = 0;
    return order ? order : 0;
}
struct origin_state_admitted_list origin_state_admitted_list_clone(struct origin_state_admitted_list x) {
    struct origin_state_admitted_list copy = COPY(x);
    EACH (item, copy) *item = origin_state_admitted_clone(item);
    return copy;
}
bool origin_state_admitted_list_equal(struct origin_state_admitted_list a, struct origin_state_admitted_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(origin_state_admitted_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int origin_state_admitted_list_compare(struct origin_state_admitted_list a, struct origin_state_admitted_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = origin_state_admitted_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct origin_work_list origin_work_list_clone(struct origin_work_list x) {
    struct origin_work_list copy = COPY(x);
    EACH (item, copy) *item = origin_work_clone(item);
    return copy;
}
bool origin_work_list_equal(struct origin_work_list a, struct origin_work_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(origin_work_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int origin_work_list_compare(struct origin_work_list a, struct origin_work_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = origin_work_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct origin_state_origin_state origin_state_origin_state_clone(const struct origin_state_origin_state *x) {
    struct origin_state_origin_state copy = *x;
    copy.declaration = collection_declaration_clone(&copy.declaration);
    copy.markers = u32_u32_list_size_list_pair_map_clone(copy.markers);
    copy.sets = size_u32_list_map_clone(copy.sets);
    copy.admitted = origin_state_admitted_list_clone(copy.admitted);
    copy.base = fold_run_clone(&copy.base);
    copy.presented = fold_run_clone(&copy.presented);
    copy.work = origin_work_list_clone(copy.work);
    copy.capture = capture_clone(&copy.capture);
    copy.owed = u32_plan_value_pair_list_clone(copy.owed);
    copy.attempts = u32_u64_map_clone(copy.attempts);
    return copy;
}
bool origin_state_origin_state_equal(const struct origin_state_origin_state *a, const struct origin_state_origin_state *b) {
    return collection_declaration_equal(&a->declaration, &b->declaration) && a->window == b->window && u32_u32_list_size_list_pair_map_equal(a->markers, b->markers) && size_u32_list_map_equal(a->sets, b->sets) && a->key_index == b->key_index && fold_order_projected_order_links_ref_pair_option_equal(a->projected, b->projected) && (a->window_links == b->window_links || (a->window_links && b->window_links && window_links_equal(a->window_links, b->window_links))) && (a->page_links == b->page_links || (a->page_links && b->page_links && page_links_equal(a->page_links, b->page_links))) && any_equal(a->paged, b->paged) && a->limit == b->limit && a->phase == b->phase && origin_state_head_option_equal(a->head, b->head) && a->epoch == b->epoch && a->counter == b->counter && origin_state_admitted_list_equal(a->admitted, b->admitted) && fold_run_equal(&a->base, &b->base) && fold_run_equal(&a->presented, &b->presented) && origin_work_list_equal(a->work, b->work) && capture_equal(&a->capture, &b->capture) && a->first_window == b->first_window && origin_counts_equal(&a->counts, &b->counts) && u32_plan_value_pair_list_equal(a->owed, b->owed) && a->owed_opens == b->owed_opens && u32_u64_map_equal(a->attempts, b->attempts) && u64_size_pair_option_equal(a->reading, b->reading) && a->reads == b->reads && a->fence == b->fence && a->refused_publication == b->refused_publication && any_equal(a->projection_reads, b->projection_reads) && any_equal(a->reply_status, b->reply_status) && a->rollbacks_owed == b->rollbacks_owed && ask_equal(a->ask, b->ask) && a->settled == b->settled && retake_equal(a->retake, b->retake) && a->read_failed == b->read_failed && a->unshown_refusal == b->unshown_refusal;
}
int origin_state_origin_state_compare(const struct origin_state_origin_state *a, const struct origin_state_origin_state *b) {
    int order = collection_declaration_compare(&a->declaration, &b->declaration);
    if (!order) order = (a->window > b->window) - (a->window < b->window);
    if (!order) order = u32_u32_list_size_list_pair_map_compare(a->markers, b->markers);
    if (!order) order = size_u32_list_map_compare(a->sets, b->sets);
    if (!order) order = (a->key_index > b->key_index) - (a->key_index < b->key_index);
    if (!order) order = fold_order_projected_order_links_ref_pair_option_compare(a->projected, b->projected);
    if (!order) order = (!a->window_links || !b->window_links ? !!a->window_links - !!b->window_links : window_links_compare(a->window_links, b->window_links));
    if (!order) order = (!a->page_links || !b->page_links ? !!a->page_links - !!b->page_links : page_links_compare(a->page_links, b->page_links));
    if (!order) order = any_compare(a->paged, b->paged);
    if (!order) order = (a->limit > b->limit) - (a->limit < b->limit);
    if (!order) order = (a->phase > b->phase) - (a->phase < b->phase);
    if (!order) order = origin_state_head_option_compare(a->head, b->head);
    if (!order) order = (a->epoch > b->epoch) - (a->epoch < b->epoch);
    if (!order) order = (a->counter > b->counter) - (a->counter < b->counter);
    if (!order) order = origin_state_admitted_list_compare(a->admitted, b->admitted);
    if (!order) order = fold_run_compare(&a->base, &b->base);
    if (!order) order = fold_run_compare(&a->presented, &b->presented);
    if (!order) order = origin_work_list_compare(a->work, b->work);
    if (!order) order = capture_compare(&a->capture, &b->capture);
    if (!order) order = (a->first_window > b->first_window) - (a->first_window < b->first_window);
    if (!order) order = origin_counts_compare(&a->counts, &b->counts);
    if (!order) order = u32_plan_value_pair_list_compare(a->owed, b->owed);
    if (!order) order = (a->owed_opens > b->owed_opens) - (a->owed_opens < b->owed_opens);
    if (!order) order = u32_u64_map_compare(a->attempts, b->attempts);
    if (!order) order = u64_size_pair_option_compare(a->reading, b->reading);
    if (!order) order = (a->reads > b->reads) - (a->reads < b->reads);
    if (!order) order = (a->fence > b->fence) - (a->fence < b->fence);
    if (!order) order = (a->refused_publication > b->refused_publication) - (a->refused_publication < b->refused_publication);
    if (!order) order = any_compare(a->projection_reads, b->projection_reads);
    if (!order) order = any_compare(a->reply_status, b->reply_status);
    if (!order) order = (a->rollbacks_owed > b->rollbacks_owed) - (a->rollbacks_owed < b->rollbacks_owed);
    if (!order) order = ask_compare(a->ask, b->ask);
    if (!order) order = (a->settled > b->settled) - (a->settled < b->settled);
    if (!order) order = retake_compare(a->retake, b->retake);
    if (!order) order = (a->read_failed > b->read_failed) - (a->read_failed < b->read_failed);
    return order ? order : (a->unshown_refusal > b->unshown_refusal) - (a->unshown_refusal < b->unshown_refusal);
}
struct page_links page_links_clone(const struct page_links *x) {
    return *x;
}
bool page_links_equal(const struct page_links *a, const struct page_links *b) {
    return a->fits == b->fits && a->answer == b->answer && a->index == b->index && a->exact == b->exact;
}
int page_links_compare(const struct page_links *a, const struct page_links *b) {
    int order = 0;
    if (!order) order = 0;
    if (!order) order = 0;
    return order ? order : 0;
}
struct paged_paged paged_paged_clone(const struct paged_paged *x) {
    struct paged_paged copy = *x;
    copy.buckets = u32_list_clone(copy.buckets);
    return copy;
}
bool paged_paged_equal(const struct paged_paged *a, const struct paged_paged *b) {
    return u64_size_pair_option_equal(a->exact, b->exact) && u32_list_equal(a->buckets, b->buckets);
}
int paged_paged_compare(const struct paged_paged *a, const struct paged_paged *b) {
    int order = u64_size_pair_option_compare(a->exact, b->exact);
    return order ? order : u32_list_compare(a->buckets, b->buckets);
}
struct wall_time wall_time_clone(struct wall_time x) {
    return x;
}
bool wall_time_equal(struct wall_time a, struct wall_time b) {
    return a.epoch_at_zero == b.epoch_at_zero && a.utc_offset == b.utc_offset;
}
int wall_time_compare(struct wall_time a, struct wall_time b) {
    int order = (a.epoch_at_zero > b.epoch_at_zero) - (a.epoch_at_zero < b.epoch_at_zero);
    return order ? order : (a.utc_offset > b.utc_offset) - (a.utc_offset < b.utc_offset);
}
struct wall_time_option wall_time_option_clone(struct wall_time_option x) {
    return x;
}
bool wall_time_option_equal(struct wall_time_option a, struct wall_time_option b) {
    return a.some == b.some && (!a.some || wall_time_equal(a.value, b.value));
}
int wall_time_option_compare(struct wall_time_option a, struct wall_time_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return wall_time_compare(a.value, b.value);
}
struct origin_state_time_place origin_state_time_place_clone(const struct origin_state_time_place *x) {
    struct origin_state_time_place copy = *x;
    copy.preferred_languages = slice_list_clone(copy.preferred_languages);
    return copy;
}
bool origin_state_time_place_equal(const struct origin_state_time_place *a, const struct origin_state_time_place *b) {
    return slice_equal(a->locale, b->locale) && slice_list_equal(a->preferred_languages, b->preferred_languages) && slice_equal(a->time_zone, b->time_zone) && a->seed == b->seed && slice_equal(a->format_locale, b->format_locale);
}
int origin_state_time_place_compare(const struct origin_state_time_place *a, const struct origin_state_time_place *b) {
    int order = slice_compare(a->locale, b->locale);
    if (!order) order = slice_list_compare(a->preferred_languages, b->preferred_languages);
    if (!order) order = slice_compare(a->time_zone, b->time_zone);
    if (!order) order = (a->seed > b->seed) - (a->seed < b->seed);
    return order ? order : slice_compare(a->format_locale, b->format_locale);
}
struct origin_state_time_place_option origin_state_time_place_option_clone(struct origin_state_time_place_option x) {
    struct origin_state_time_place_option copy = x;
    if (copy.some) copy.value = origin_state_time_place_clone(&copy.value);
    return copy;
}
bool origin_state_time_place_option_equal(struct origin_state_time_place_option a, struct origin_state_time_place_option b) {
    return a.some == b.some && (!a.some || origin_state_time_place_equal(&a.value, &b.value));
}
int origin_state_time_place_option_compare(struct origin_state_time_place_option a, struct origin_state_time_place_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return origin_state_time_place_compare(&a.value, &b.value);
}
struct launch launch_clone(const struct launch *x) {
    struct launch copy = *x;
    copy.place = origin_state_time_place_option_clone(copy.place);
    return copy;
}
bool launch_equal(const struct launch *a, const struct launch *b) {
    return wall_time_option_equal(a->time, b->time) && origin_state_time_place_option_equal(a->place, b->place) && f64_option_equal(a->clock, b->clock) && slice_option_equal(a->window_name, b->window_name) && a->rooted == b->rooted;
}
int launch_compare(const struct launch *a, const struct launch *b) {
    int order = wall_time_option_compare(a->time, b->time);
    if (!order) order = origin_state_time_place_option_compare(a->place, b->place);
    if (!order) order = f64_option_compare(a->clock, b->clock);
    if (!order) order = slice_option_compare(a->window_name, b->window_name);
    return order ? order : (a->rooted > b->rooted) - (a->rooted < b->rooted);
}
struct diff_key_plan_value_map diff_key_plan_value_map_clone(struct diff_key_plan_value_map x) {
    struct diff_key_plan_value_map copy = COPY(x);
    EACH (item, copy) {
        item->value = plan_value_clone(&item->value);
    }
    return copy;
}
bool diff_key_plan_value_map_equal(struct diff_key_plan_value_map a, struct diff_key_plan_value_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(diff_key_equal(a.at[i].key, b.at[i].key) && plan_value_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int diff_key_plan_value_map_compare(struct diff_key_plan_value_map a, struct diff_key_plan_value_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = diff_key_compare(a.at[i].key, b.at[i].key);
        if (!order) order = plan_value_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_origin_state_field_pair u32_origin_state_field_pair_clone(const struct u32_origin_state_field_pair *x) {
    return *x;
}
bool u32_origin_state_field_pair_equal(const struct u32_origin_state_field_pair *a, const struct u32_origin_state_field_pair *b) {
    return a->first == b->first && origin_state_field_equal(&a->second, &b->second);
}
int u32_origin_state_field_pair_compare(const struct u32_origin_state_field_pair *a, const struct u32_origin_state_field_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : origin_state_field_compare(&a->second, &b->second);
}
int diff_key_order(const void *a, const void *b) {
    return diff_key_compare((*(const struct diff_key *)a), (*(const struct diff_key *)b));
}
