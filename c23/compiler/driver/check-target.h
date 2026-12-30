#ifndef EXACT_DRIVER_CHECK_TARGET_H
#define EXACT_DRIVER_CHECK_TARGET_H
#include "driver.h"

bool compile_session_check_target_files(struct compile_session *self, struct slice path,
                                        struct slice_slice_map *files, struct port_compiled *out,
                                        struct compile_error_list *errors);

#endif
