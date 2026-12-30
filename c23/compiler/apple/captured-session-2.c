// apple/src/captured_session.rs
#include "apple.h"

#if EXACT_NATIVE
// captured_session.rs:12-22
bool captured_session_deliver_dialog_commands(struct dialog_command_list commands, void *context,
                                              void (*receive)(void *, uint32_t, uint32_t, uint32_t, uint32_t,
                                                              uint32_t),
                                              struct slice *error) {
    EACH (c, commands) {
        struct u32_u32_u32_u32_tuple arguments = dialog_command_native_arguments(*c);
        receive(context, c->target, arguments.first, arguments.second, arguments.third, arguments.fourth);
    }
    (void)error;
    return true;
}
#endif
