// contract/types/src/decorations.rs
#include "types.h"

// decorations.rs:8-62
void decorations_declare(struct types_shapes *shapes) {
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("TextDecorationSpan"),
        LIST_OF(struct slice_types_ty_pair_list, {TEXT("name"), {.kind = TYPES_TY_STRING}},
                {TEXT("start"), {.kind = TYPES_TY_NUMBER}}, {TEXT("end"), {.kind = TYPES_TY_NUMBER}}));
    // A field is never defaulted (LLP 1035.005.000 D3): an empty `color` or
    // `backgroundColor` is the kind's paint, as an empty label is the default,
    // an empty `direction` follows the atom's line, and an empty `ariaLabel`
    // leaves the label as the accessible name.
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("AtomFace"),
        LIST_OF(
            struct slice_types_ty_pair_list, {TEXT("source"), {.kind = TYPES_TY_STRING}},
            {TEXT("label"), {.kind = TYPES_TY_STRING}}, {TEXT("icon"), {.kind = TYPES_TY_STRING}},
            {TEXT("title"), {.kind = TYPES_TY_STRING}}, {TEXT("color"), {.kind = TYPES_TY_STRING}},
            {TEXT("backgroundColor"), {.kind = TYPES_TY_STRING}},
            {TEXT("direction"), {.kind = TYPES_TY_ENUM, .enum_ = TEXTS(TEXT("ltr"), TEXT("rtl"), TEXT(""))}},
            {TEXT("ariaLabel"), {.kind = TYPES_TY_STRING}}));
    // In the order `exact_runner::AtomEvent` writes it.
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("AtomEvent"),
        LIST_OF(struct slice_types_ty_pair_list, {TEXT("kind"), {.kind = TYPES_TY_STRING}},
                {TEXT("source"), {.kind = TYPES_TY_STRING}}, {TEXT("href"), {.kind = TYPES_TY_STRING}},
                {TEXT("start"), {.kind = TYPES_TY_NUMBER}}, {TEXT("end"), {.kind = TYPES_TY_NUMBER}},
                {TEXT("shiftKey"), {.kind = TYPES_TY_BOOL}}, {TEXT("ctrlKey"), {.kind = TYPES_TY_BOOL}},
                {TEXT("altKey"), {.kind = TYPES_TY_BOOL}}, {TEXT("metaKey"), {.kind = TYPES_TY_BOOL}}));
    struct types_ty span = {.kind = TYPES_TY_RECORD, .record = TEXT("TextDecorationSpan")};
    slice_slice_types_ty_pair_list_map_put(
        &shapes->map, TEXT("TextDecorations"),
        LIST_OF(struct slice_types_ty_pair_list, {TEXT("value"), {.kind = TYPES_TY_STRING}},
                {TEXT("spans"), {.kind = TYPES_TY_LIST, .list = BOX(span)}}));
}
