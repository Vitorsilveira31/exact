// engine/core-fetch/src/listed.rs
#include "core-fetch.h"

// listed.rs:9-11
struct fetch_link listed_listing(struct fetch_link link,
                                 struct plan_value_option (*reply)(const struct plan *,
                                                                   const struct fetches_row *, uint32_t,
                                                                   struct u8_list,
                                                                   const struct plan_value *)) {
    link.reply = reply;
    return link;
}

static struct plan_value_option_bool_pair listed_select(void *context,
                                                        const struct select_selection *selection) {
    return select_listed(*(const struct u8_list *)context, selection);
}

static struct plan_value listed_number(size_t n) {
    return (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = (double)n};
}

// A run of the held list's elements that the reply has together: where it stands in the held
// list, where in the reply, and its length.
struct listed_run {
    size_t old, new, length;
};
LIST(listed_runs, struct listed_run);

// listed.rs:43-108: the places of `items` whose element `kept` does not have, and, where the
// elements that both have did not stay in place, the runs of them.
static bool listed_moves(struct plan_value_list items, struct plan_value_list kept,
                         struct plan_value_list *places, struct plan_value *remap) {
    struct listed_runs runs = {};
    struct plan_value_list run_places = {};
    // A matching first row after the new prefix lets the same walk check the rest.
    size_t added = items.count > kept.count ? items.count - kept.count : 0;
    bool prepend = added > 1 && kept.count && select_identical(&items.at[added], &kept.at[0]);
    size_t skipped[16] = {}, skipped_length = 0, old = 0;
    for (size_t new = 0; new < items.count; new++) {
        const struct plan_value *item = &items.at[new];
        if (prepend && new < added) {
            PUSH(&run_places, listed_number(new));
            continue;
        }
        size_t source = 0;
        if (old < kept.count && select_identical(item, &kept.at[old])) {
            source = old++;
        } else if (old + 1 < kept.count && select_identical(item, &kept.at[old + 1])) {
            if (skipped_length < 16)
                skipped[skipped_length++] = old;
            old += 2;
            source = old - 1;
        } else {
            size_t at = 0;
            while (at < skipped_length
                   && !(skipped[at] < kept.count && select_identical(item, &kept.at[skipped[at]])))
                at++;
            if (at == skipped_length) {
                PUSH(&run_places, listed_number(new));
                if (old < kept.count
                    && (new + 1 == items.count || !select_identical(&items.at[new + 1], &kept.at[old]))) {
                    if (skipped_length < 16)
                        skipped[skipped_length++] = old;
                    old++;
                }
                continue;
            }
            source = skipped[at];
            skipped[at] = skipped[--skipped_length];
        }
        struct listed_run *last = runs.count ? &runs.at[runs.count - 1] : nullptr;
        if (last && last->old + last->length == source && last->new + last->length == new)
            last->length++;
        else
            PUSH(&runs, ((struct listed_run){source, new, 1}));
    }
    bool in_place = items.count == kept.count;
    EACH (run, runs)
        in_place = in_place && run->old == run->new;
    if (in_place)
        return false;
    struct plan_value_list flat = {};
    EACH (run, runs) {
        PUSH(&flat, listed_number(run->old));
        PUSH(&flat, listed_number(run->new));
        PUSH(&flat, listed_number(run->length));
    }
    *places = run_places;
    *remap = (struct plan_value){.kind = PLAN_VALUE_LIST, .list = flat};
    return true;
}

// listed.rs:20-122
struct plan_value_option listed(const struct plan *plan, const struct fetches_row *row, uint32_t ty,
                                struct u8_list body, const struct plan_value *held,
                                bool (*asks)(const struct plan *, uint32_t)) {
    bool waits = false;
    double resource = 0;
    if (held && held->kind == PLAN_VALUE_RECORD && plan_type(plan, ty)->kind == TYPE_KIND_LIST) {
        struct plan_value_list ask = held->record;
        held = ask.count ? &ask.at[0] : nullptr;
        if (ask.count > 1 && ask.at[1].kind == PLAN_VALUE_NUMBER) {
            waits = true;
            resource = ask.at[1].number;
        }
    }
    struct plan_value_option_bool_pair selected =
        core_fetch_with_selection_plan_value_bool(plan, row, ty, held, listed_select, &body);
    if (!selected.first.some)
        return (struct plan_value_option){};
    struct plan_value value = selected.first.value;
    bool shifted = selected.second;
    bool both_lists = value.kind == PLAN_VALUE_LIST && held && held->kind == PLAN_VALUE_LIST;
    // Rust's conversion to an integer takes the nearest one of the type.
    uint32_t asked_resource = resource >= UINT32_MAX ? UINT32_MAX : resource > 0 ? (uint32_t)resource : 0;
    bool asked = waits && asks(plan, asked_resource);
    bool need_places = asked && !(both_lists && value.list.count != held->list.count);
    struct plan_value_list places = {};
    struct bool_option shared = listed_conforming(plan, ty, &value, held, need_places ? &places : nullptr);
    if (!shared.some)
        return (struct plan_value_option){};
    if (!waits)
        return (struct plan_value_option){true, value};
    if (!held)
        return (struct plan_value_option){};
    bool remapped = false;
    struct plan_value remap = {};
    if (asked && !shared.value && both_lists && (shifted || value.list.count != held->list.count))
        remapped = listed_moves(value.list, held->list, &places, &remap);
    struct plan_value_list landing = {};
    PUSH(&landing, value);
    PUSH(&landing, asked && !shared.value ? (struct plan_value){.kind = PLAN_VALUE_LIST, .list = places}
                                          : (struct plan_value){.kind = PLAN_VALUE_UNIT});
    PUSH(&landing, *held);
    PUSH(&landing, ((struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = resource}));
    if (remapped)
        PUSH(&landing, remap);
    return (struct plan_value_option){true, {.kind = PLAN_VALUE_RECORD, .record = landing}};
}

// listed.rs:129-172
struct bool_option listed_conforming(const struct plan *plan, uint32_t ty, const struct plan_value *v,
                                     const struct plan_value *held, struct plan_value_list *places) {
    if (held && select_identical(v, held))
        return (struct bool_option){true, true};
    const struct types_row *row = plan_type(plan, ty);
    if (row->kind == TYPE_KIND_LIST && v->kind == PLAN_VALUE_LIST && held && held->kind == PLAN_VALUE_LIST) {
        const struct plan_value_list *items = &v->list;
        const struct plan_value_list *kept = &held->list;
        if (!row->elem.some)
            return (struct bool_option){};
        uint32_t elem = row->elem.value;
        if (plan_list_length_violation(plan, ty, items->count).some)
            return (struct bool_option){};
        int64_t shift = 0;
        if (!places && kept->count && items->count) {
            int64_t d = (int64_t)items->count - (int64_t)kept->count;
            if ((d > 0 && select_identical(&items->at[d], &kept->at[0]))
                || (d < 0 && select_identical(&items->at[0], &kept->at[-d])))
                shift = d;
        }
        for (uint32_t i = 0; i < items->count; i++) {
            int64_t j = (int64_t)i - shift;
            const struct plan_value *kept_item = j >= 0 && j < kept->count ? &kept->at[j] : nullptr;
            struct bool_option shared = listed_conforming(plan, elem, &items->at[i], kept_item, nullptr);
            if (!shared.some)
                return (struct bool_option){};
            if (!shared.value && places)
                PUSH(places, ((struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = (double)i}));
        }
        return (struct bool_option){true, false};
    }
    if (plan_value_conforms(v, plan, ty))
        return (struct bool_option){true, false};
    return (struct bool_option){};
}
