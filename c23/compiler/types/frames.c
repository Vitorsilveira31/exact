// contract/types/src/frames.rs
#include "types.h"

// frames.rs:13-19
void types_scope_push_each_of(struct types_scope *self, struct slice item, struct slice_option index,
                              struct types_ty list) {
    struct types_ty ty = {.kind = TYPES_TY_UNKNOWN};
    if (list.kind == TYPES_TY_LIST)
        ty = *list.list;
    else if (list.kind == TYPES_TY_BOUNDED_LIST)
        ty = *list.bounded_list.item;
    types_scope_push_each(self, item, index, ty);
}

// frames.rs:23-29
void types_scope_push_some_of(struct types_scope *self, struct slice name, struct types_ty subject) {
    struct types_ty ty = {.kind = TYPES_TY_UNKNOWN};
    if (subject.kind == TYPES_TY_OPTION)
        ty = *subject.option;
    struct ref bound = {.kind = REF_BOUND, .bound = 0};
    types_scope_push_region(self, (struct slice_ref_types_ty_triple_option){true, {name, bound, ty}});
}

// frames.rs:33-35
void types_scope_push_none(struct types_scope *self) {
    types_scope_push_region(self, (struct slice_ref_types_ty_triple_option){});
}

// frames.rs:38-40
void types_scope_push_let(struct types_scope *self, struct slice name, uint32_t index, struct types_ty ty) {
    struct ref local = {.kind = REF_LOCAL, .local = index};
    struct slice_ref_types_ty_triple_list names = {};
    PUSH(&names, {name, local, ty});
    types_scope_push(self, names);
}

// frames.rs:48-53
struct size_types_ty_ref_pair_option types_shapes_member(const struct types_shapes *self,
                                                         const struct types_ty *obj, struct slice name) {
    if (obj->kind != TYPES_TY_RECORD)
        return (struct size_types_ty_ref_pair_option){};
    return types_shapes_field(self, obj->record, name);
}
