// modules/packages/clipboard/src/writer.rs
#include "writer.h"

// writer.rs:15-36
struct clipboard_writer_option clipboard_writer_open(uint64_t session, uint64_t generation,
                                                     enum modules_target target, bool granted) {
    struct session_grants grants = {};
    if (granted)
        session_grants_allow_capability(&grants, TEXT("clipboard.write"));
    struct module_door door = {};
    struct slice error = {};
    if (!module_door_new(session, generation, target, LIST_OF(struct module_schema_list, clipboard_schema()),
                         grants, false, &door, &error))
        return (struct clipboard_writer_option){};
    struct slice_set linked = {};
    slice_set_add(&linked, IDENTITY_CORE);
    struct door_error refusal = {};
    if (!module_door_bind_package(&door, IDENTITY_PACKAGE_ID, TEXT("default"), DOOR_BINDING_REAL, linked,
                                  true, PERMISSION_STATE_GRANTED, &refusal))
        return (struct clipboard_writer_option){};
    return (struct clipboard_writer_option){true, {.door = door, .owner = session}};
}

// writer.rs:38-63
struct u64_option clipboard_writer_begin(struct clipboard_writer *self, struct slice text, bool foreground) {
    if (text.length > MAX_CLIPBOARD_BYTES || module_door_pending_call_count(&self->door) != 0)
        return (struct u64_option){};
    struct slice_json_map args = {};
    slice_json_map_put(&args, TEXT("text"), json_text(text));
    struct call_context_lease_admission_pair admitted = {};
    struct door_error refusal = {};
    if (!module_door_admit_call(&self->door, &self->coordinators, IDENTITY_PACKAGE_ID, IDENTITY_WRITE_TEXT,
                                args, self->owner, DOOR_CALL_ORIGIN_APP, false, foreground, false,
                                (struct lease_id_option){}, (struct u64_option){}, &admitted, &refusal))
        return (struct u64_option){};
    if (admitted.second.kind != LEASE_ADMISSION_ACQUIRED)
        return (struct u64_option){};
    return (struct u64_option){true, admitted.first.request_id};
}

// writer.rs:65-70
bool clipboard_writer_finish(struct clipboard_writer *self, uint64_t request, bool succeeded) {
    struct unit_slice_result result = {};
    if (succeeded)
        result.ok = true;
    else
        result.error = TEXT("PASTEBOARD_WRITE_FAILED");
    return clipboard_writer_finish_with(self, request, result);
}

// writer.rs:72-77
bool clipboard_writer_finish_with(struct clipboard_writer *self, uint64_t request,
                                  struct unit_slice_result result) {
    struct json_slice_result reply = {};
    if (result.ok)
        reply = (struct json_slice_result){.ok = true, .value = json_null()};
    else
        reply = (struct json_slice_result){.error = result.error};
    struct u64_lease_id_pair_list woken = {};
    struct door_error refusal = {};
    return module_door_deliver_reply(&self->door, &self->coordinators, request, &reply, &woken, &refusal);
}

// writer.rs:81-83
void clipboard_writer_drop(struct clipboard_writer *self) {
    (void)module_door_destroy(&self->door, &self->coordinators);
}
