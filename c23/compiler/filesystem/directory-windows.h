// Windows uses the same descriptor-backed directory as the Unix implementation.
#ifndef COMPILER_DIRECTORY_WINDOWS_H
#define COMPILER_DIRECTORY_WINDOWS_H
#include "filesystem.h"

struct slice backend_refuse(struct slice message);
bool directory_root(struct slice path, bool create, struct directory *out, struct file_error *error);
bool directory_child(const struct directory *self, struct slice leaf, bool create, struct directory *out,
                     struct file_error *error);
bool directory_read(const struct directory *self, struct slice leaf, struct u8_list *out,
                    struct file_error *error);
bool directory_read_bounded(const struct directory *self, struct slice leaf, size_t max_bytes,
                            struct u8_list *out, struct file_error *error);
bool directory_names(const struct directory *self, struct slice_list *out, struct file_error *error);
bool directory_names_bounded(const struct directory *self, size_t limit, struct slice_list_bool_pair *out,
                             struct file_error *error);
#endif
