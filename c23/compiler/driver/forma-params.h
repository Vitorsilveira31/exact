#ifndef COMPILER_DRIVER_FORMA_PARAMS_H
#define COMPILER_DRIVER_FORMA_PARAMS_H
#include "driver.h"

typedef bool (*design_publish)(void *context, struct plan plan, struct source_map map, struct slice *error);
bool lowered_compile_mapped_in(struct compile_cx *cx, struct slice entry, struct slice source, bool verification,
                               struct port_compiled *out, struct compile_error_list *error);
bool compile_session_edit_design_token_for_target(
    struct compile_session *session, struct slice entry, struct slice name, struct slice value,
    struct slice_option target, bool verification, design_publish publish, void *context,
    struct slice_list *changed_lines, struct slice *error);
#endif
