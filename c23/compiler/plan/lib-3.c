// plan/src/lib.rs
#include "plan.h"

// lib.rs:318-320
struct str_id icon_path_id_raw_for_icon(struct icon_path_id self) {
    return (struct str_id){.value = self.value};
}

// lib.rs:999-1001
struct slice_option plan_view_event_name(const struct plan *self, const struct handlers_row *handler) {
    struct slice_args_range_pair_option view = plan_view_event(self, handler);
    if (!view.some)
        return (struct slice_option){};
    return (struct slice_option){true, view.value.first};
}

// lib.rs:1004-1021
struct slice_args_range_pair_option plan_view_event(const struct plan *self,
                                                    const struct handlers_row *handler) {
    if (handler->event != EVENT_KIND_MESSAGE)
        return (struct slice_args_range_pair_option){};
    struct args_range bound = handler->args;
    if (bound.len == 0)
        return (struct slice_args_range_pair_option){};
    bound.len--;
    struct plan_code body = plan_arg(self, bound.start + bound.len)->expr;
    struct bytecode_instruction_bytecode_decode_error_result_list code =
        bytecode_instructions_of(plan_code_at(self, body));
    // A message handler's body is one string load and a return, and nothing else.
    if (code.count < 1 || !code.at[0].ok || code.at[0].value.op != OPCODE_STR)
        return (struct slice_args_range_pair_option){};
    if (code.count < 2 || !code.at[1].ok || code.at[1].value.op != OPCODE_RETURN || code.count > 2)
        return (struct slice_args_range_pair_option){};
    struct str_id marker_id = {.value = (uint32_t)code.at[0].value.args.at[0]};
    struct slice rest;
    if (!slice_strip_prefix(plan_str(self, marker_id), EVENT_MARKER, &rest))
        return (struct slice_args_range_pair_option){};
    return (struct slice_args_range_pair_option){true, {rest, bound}};
}
