#ifndef EXACT_CLIPBOARD_WRITER_H
#define EXACT_CLIPBOARD_WRITER_H
#include "clipboard.h"

bool clipboard_writer_finish_with(struct clipboard_writer *self, uint64_t request,
                                  struct unit_slice_result result);
#endif
