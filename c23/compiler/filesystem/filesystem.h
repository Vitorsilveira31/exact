// filesystem
#ifndef COMPILER_FILESYSTEM_H
#define COMPILER_FILESYSTEM_H
#include "../core-route/core-route.h"

struct directory {
    int32_t value;
};

#include "support.h"

// ---- filesystem/src/directory.rs ---------------------------------------------------------------

#if EXACT_UNIX
struct slice backend_refuse(struct slice message);
bool backend_checked(int32_t value, int32_t *out, struct file_error *error);
bool directory_root(struct slice path, bool create, struct directory *out, struct file_error *error);
bool directory_child(const struct directory *self, struct slice leaf, bool create, struct directory *out, struct file_error *error);
bool directory_read(const struct directory *self, struct slice leaf, struct u8_list *out, struct file_error *error);
// Reads a regular file via this directory handle, failing closed if it exceeds `max_bytes`
// without allocating more than `max_bytes + 1` bytes (`LLP 1234` D2, `LLP 1238.001` D3).
bool directory_read_bounded(const struct directory *self, struct slice leaf, size_t max_bytes, struct u8_list *out, struct file_error *error);
bool directory_names(const struct directory *self, struct slice_list *out, struct file_error *error);
// Enumerates up to `limit` direct child names via the retained directory handle, stopping
// `readdir` immediately once `limit` entries are collected (`LLP 1238.001` D3). Returns
// `(sorted_names, truncated)`.
bool directory_names_bounded(const struct directory *self, size_t limit, struct slice_list_bool_pair *out, struct file_error *error);
#endif
#endif
