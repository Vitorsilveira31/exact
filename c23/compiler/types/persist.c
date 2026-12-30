// contract/types/src/persist.rs
#include "types.h"

static struct types_ty_ref_slice_option_pair_option persist_unkept(const struct types_shapes *shapes,
                                                                   const struct types_ty *t,
                                                                   struct slice_option field);

// persist.rs:13-30
// The first type inside `t` that a launch cannot keep, with the field that holds it.
static struct types_ty_ref_slice_option_pair_option persist_unkept(const struct types_shapes *shapes,
                                                                   const struct types_ty *t,
                                                                   struct slice_option field) {
    switch (t->kind) {
    case TYPES_TY_NUMBER:
    case TYPES_TY_STRING:
    case TYPES_TY_ENUM:
    case TYPES_TY_ID:
    case TYPES_TY_BOOL:
    // `type-cannot-infer` already refuses a type nothing completes.
    case TYPES_TY_UNKNOWN:
        return (struct types_ty_ref_slice_option_pair_option){};
    case TYPES_TY_OPTION:
        return persist_unkept(shapes, t->option, field);
    case TYPES_TY_LIST:
        return persist_unkept(shapes, t->list, field);
    case TYPES_TY_BOUNDED_LIST:
        return persist_unkept(shapes, t->bounded_list.item, field);
    case TYPES_TY_RECORD: {
        struct slice_types_ty_pair_list *fields =
            slice_slice_types_ty_pair_list_map_get(shapes->map, t->record);
        if (!fields)
            return (struct types_ty_ref_slice_option_pair_option){};
        EACH (f, *fields) {
            struct slice_option at = {true, format("{}.{}", t->record, f->first)};
            struct types_ty_ref_slice_option_pair_option found = persist_unkept(shapes, &f->second, at);
            if (found.some)
                return found;
        }
        return (struct types_ty_ref_slice_option_pair_option){};
    }
    case TYPES_TY_UNIT:
    case TYPES_TY_ACTION:
    case TYPES_TY_TAGGED_ENUM:
        return (struct types_ty_ref_slice_option_pair_option){true, {t, field}};
    }
    UNREACHABLE("types_ty kind");
}

// persist.rs:33-51
struct slice_option persist_refusal(struct slice state, const struct types_ty *t,
                                    const struct types_shapes *shapes) {
    struct types_ty_ref_slice_option_pair_option unkept = persist_unkept(shapes, t, (struct slice_option){});
    if (!unkept.some)
        return (struct slice_option){};
    const struct types_ty *kept = unkept.value.first;
    struct slice_option field = unkept.value.second;
    struct slice at =
        field.some ? format("`{}` holds `{}`, which is", state, field.value) : format("`{}` holds", state);
    switch (kept->kind) {
    case TYPES_TY_ACTION:
        return (struct slice_option){true,
                                     format("{} an action, which is code, not a value a launch can keep: "
                                            "persist the setting that chooses it (a string or a number) and "
                                            "pick the action from that",
                                            at)};
    case TYPES_TY_UNIT:
        return (struct slice_option){true, format("{} `unit`: there is nothing to keep", at)};
    default:
        return (struct slice_option){true,
                                     format("{} the enum `{}`, and a launch could not tell a kept case that "
                                            "the app no longer declares: hold the case as a string with a "
                                            "fixed set of values, such as `enum<\"low\", \"high\">`",
                                            at, types_ty_text(kept))};
    }
}

// persist.rs:55-90
void persist_check(const struct ast_file *file, const struct types *types, const struct expanded *expanded,
                   struct sink_sink *sink) {
    struct slice root = file->components.at[0].name;
    for (uint32_t i = 1; i < file->components.count; i++) {
        const struct ast_component *child = &file->components.at[i];
        EACH (p, child->persist)
            sink_sink_push(sink, type_error_new(TEXT("type-persist-child"),
                                                format("only root state can use `persist`. Move `state {} = "
                                                       "… persist` to `{}` and pass it as a "
                                                       "prop. To share edits, pair a value prop and its "
                                                       "setter in `{}` with `bind shown = setShown` "
                                                       "and call `{}(bind={})`",
                                                       p->name, root, child->name, child->name, p->name),
                                                p->span));
    }
    if (!types->components.count)
        return;
    const struct component_types *ct = &types->components.at[0];
    EACH (p, expanded->root.persist) {
        const struct types_ty *t = nullptr;
        for (uint32_t i = 0; i < expanded->root.states.count && i < expanded->owners.count; i++) {
            if (slice_equal(expanded->root.states.at[i].name, p->name)
                && expanded->owners.at[i].kind == INLINE_OWNER_ROOT) {
                if (i < ct->slots.count)
                    t = &ct->slots.at[i];
                break;
            }
        }
        if (!t)
            continue;
        struct slice_option message = persist_refusal(p->name, t, &types->shapes);
        if (message.some)
            sink_sink_push(sink, type_error_new(TEXT("type-persist-type"), message.value, p->span));
    }
}
