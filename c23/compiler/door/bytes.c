// modules/door/src/bytes.rs
#include "door.h"

// bytes.rs:42-69
bool bytes_validate_byte_args(const struct operation_decl *op, struct slice_json_map args,
                              struct slice_u8_list_pair_list bytes, struct door_error *error) {
    EACH (pair, bytes) {
        struct slice name = pair->first;
        const struct type_ref *ty = nullptr;
        EACH (field, op->args) {
            if (slice_equal(field->name, name)) {
                ty = &field->ty;
                break;
            }
        }
        if (!ty || ty->kind != TYPE_REF_BYTES) {
            *error = (struct door_error){
                DOOR_ERROR_INVALID_ARGUMENT,
                .invalid_argument = {name, TEXT("a byte buffer is passed only for a bytes argument")}};
            return false;
        }
        uint32_t passed = 0;
        EACH (other, bytes) {
            if (slice_equal(other->first, name))
                passed++;
        }
        if (slice_json_map_has(args, name) || passed > 1) {
            *error = (struct door_error){DOOR_ERROR_INVALID_ARGUMENT,
                                         .invalid_argument = {name, TEXT("passed more than once")}};
            return false;
        }
        struct u32_option limit = ty->bytes.max_bytes;
        if (limit.some && pair->second.count > limit.value) {
            *error =
                (struct door_error){DOOR_ERROR_INVALID_ARGUMENT,
                                    .invalid_argument = {name, format("byte length {} exceeds max_bytes {}",
                                                                      pair->second.count, limit.value)}};
            return false;
        }
    }
    return true;
}
