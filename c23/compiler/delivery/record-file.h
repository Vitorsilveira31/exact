#ifndef COMPILER_DELIVERY_RECORD_FILE_H
#define COMPILER_DELIVERY_RECORD_FILE_H
#include "record.h"

#define DELIVERY_LAUNCH_RECORD TEXT("delivery record has an invalid launch selection; restore a valid store")
bool delivery_read_bounded(struct slice path, uint32_t limit, bool exact, struct json *out,
                           bool *found, struct slice *error);
bool delivery_read_header(struct slice path, uint32_t limit, struct json *out, struct delivery_checkpoint *file,
                          bool *found, struct slice *error);
bool delivery_write_checkpoint(struct slice path, struct slice header, struct slice body, struct slice *error);
#endif
