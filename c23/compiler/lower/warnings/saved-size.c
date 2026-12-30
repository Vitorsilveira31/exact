// contract/lower/src/warnings/saved_size.rs
#include "../lower.h"

#define SAVED_SIZE_TEXT 32.0
const double SAVED_SIZE_LIMIT = (256.0 * 1024.0);

static const struct persist *saved_size_persist(const struct ast_component *root, struct slice name) {
    for (uint32_t i = 0; i < root->persist.count; i++)
        if (slice_equal(root->persist.at[i].name, name))
            return &root->persist.at[i];
    return nullptr;
}

// saved_size.rs:19-43
void saved_size_check(const struct types_checked *checked, struct lower_error_list *out) {
    const struct ast_component *root = &checked->expanded.root;
    const struct types_ty_list *slots =
        checked->types.components.count ? &checked->types.components.at[0].slots : nullptr;
    uint32_t count = 0;
    if (slots)
        count = root->states.count < slots->count ? root->states.count : slots->count;
    for (uint32_t i = 0; i < count; i++) {
        const struct ast_binding *state = &root->states.at[i];
        const struct persist *persist = saved_size_persist(root, state->name);
        if (!persist)
            continue;
        struct f64_option full = saved_size_size(&slots->at[i], &checked->types.shapes);
        struct slice cause = {};
        if (!full.some)
            cause = format("nothing limits how many records `{}` holds", state->name);
        else if (full.value > SAVED_SIZE_LIMIT)
            cause = format("with {} characters in each text, `{}` takes {:.0} KiB when it is full",
                           SAVED_SIZE_TEXT, state->name, full.value / 1024.);
        else
            continue;
        PUSH(
            out,
            {TEXT("lower-saved-size"),
             format(
                 "{}. A device saves at most 256 KiB of a `persist` state, counted as JSON, and a browser "
                 "65,536 characters. A longer value is not saved, the app is not told, and the next launch "
                 "reads the last value that fitted. Give the list a maximum that fits, as in `Row[200]`, and "
                 "add to it only while it has room. Keep more than that in a `collection`",
                 cause),
             persist->span});
    }
}

// saved_size.rs:46-61
struct f64_option saved_size_size(const struct types_ty *ty, const struct types_shapes *shapes) {
    switch (ty->kind) {
    case TYPES_TY_STRING:
    case TYPES_TY_ID:
        return (struct f64_option){true, SAVED_SIZE_TEXT + 2.};
    case TYPES_TY_OPTION:
        return saved_size_size(ty->option, shapes);
    case TYPES_TY_LIST:
        if (ty->list->kind == TYPES_TY_RECORD)
            return (struct f64_option){};
        return (struct f64_option){true, 1.};
    case TYPES_TY_BOUNDED_LIST: {
        struct f64_option item = saved_size_size(ty->bounded_list.item, shapes);
        if (!item.some)
            return item;
        return (struct f64_option){true, (item.value + 1.) * (double)ty->bounded_list.maximum};
    }
    case TYPES_TY_RECORD: {
        const struct slice_types_ty_pair_list *fields =
            slice_slice_types_ty_pair_list_map_get(shapes->map, ty->record);
        if (!fields)
            return (struct f64_option){};
        double sum = 0;
        for (uint32_t i = 0; i < fields->count; i++) {
            struct f64_option field = saved_size_size(&fields->at[i].second, shapes);
            if (!field.some)
                return (struct f64_option){};
            sum += field.value + 1.;
        }
        return (struct f64_option){true, sum + 1.};
    }
    default:
        return (struct f64_option){true, 1.};
    }
}
