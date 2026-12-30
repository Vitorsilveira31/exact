// engine/core-data/src/members/shared.rs
#include "../core-data.h"

// The state of a search for an answer: the rows that the search reads and the value of a resource.
struct take_search {
    const struct resource_rows *rows;
    const struct plan *plan;
    size_t index;
    struct plan_value_option (*value)(void *context, size_t);
    void *context;
};

// The first answer to `args` that a peer of the resource holds: the value of a resource that is not a
// family, or of the first live member of a family whose member answers.
static struct shared_taken_option take_search_find(const struct take_search *search,
                                                   struct plan_value_list args) {
    struct size_list peers = plan_answer_peers(search->plan, search->index);
    EACH (peer, peers) {
        struct resource *row = &search->rows->rows.at[*peer];
        if (row->sample.kind != SAMPLE_KIND_NONE)
            continue;
        struct family *family = resource_family(row);
        if (!family) {
            if (!core_data_asked_answers(&row->held, args, search->rows->since))
                continue;
            struct plan_value_option value = search->value(search->context, *peer);
            if (!value.some)
                continue;
            return (struct shared_taken_option){true, {value.value, row->held.by}};
        }
        EACH (slot, family->live.by_id) {
            const struct member *member = *slot;
            if (!member || member->failure.some
                || !core_data_asked_answers(&member->asked, args, search->rows->since))
                continue;
            return (struct shared_taken_option){true, {plan_value_clone(&member->value), member->asked.by}};
        }
    }
    return (struct shared_taken_option){};
}

// shared.rs:13-15
bool core_data_asked_answers(const struct core_data_asked *self, struct plan_value_list args,
                             uint64_t since) {
    return !self->closed && self->by >= since && self->answered.some
           && plan_value_list_equal(self->answered.value, args);
}

// shared.rs:17-20
void core_data_asked_take(struct core_data_asked *self, uint64_t by) {
    self->answered = plan_value_list_option_clone(self->asked);
    self->by = by;
}

// shared.rs:26-81
void resource_rows_take_answers(const struct resource_rows *self, const struct plan *plan, size_t index,
                                struct core_data_question *question,
                                struct plan_value_option (*value)(void *context, size_t), void *context) {
    struct resource *row = &self->rows.at[index];
    struct take_search search = {self, plan, index, value, context};
    if (question->kind == CORE_DATA_QUESTION_ASK) {
        if (!core_data_asked_is_current(&row->held, question->ask.args, row->context))
            question->ask.taken = take_search_find(&search, question->ask.args);
    } else if (question->kind == CORE_DATA_QUESTION_FAMILY) {
        struct members_edit *edit = list_change_get_members_edit(&question->family);
        if (!edit)
            return;
        EACH (pending, edit->issue) {
            struct member **slot = &edit->live.by_id.at[pending->first];
            if (!*slot)
                UNREACHABLE("asked member");
            if (core_data_asked_is_current_asked(&(*slot)->asked, row->context))
                continue;
            if (!(*slot)->asked.asked.some)
                continue;
            struct shared_taken_option taken = take_search_find(&search, (*slot)->asked.asked.value);
            if (!taken.some)
                continue;
            OWN(slot, member_clone(*slot));
            (*slot)->value = taken.value.value;
            core_data_asked_take(&(*slot)->asked, taken.value.by);
            edit->live.stale -= 1;
            TAKE(&edit->live.aggregate);
            question->family.changed = true;
        }
        question->family.current = edit->live.stale == 0;
    }
}
