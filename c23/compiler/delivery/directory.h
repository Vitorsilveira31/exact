// delivery/src/directory.rs. All successful opens transfer descriptor ownership to the caller.
#ifndef COMPILER_DELIVERY_DIRECTORY_H
#define COMPILER_DELIVERY_DIRECTORY_H
#include "delivery.h"
#include "../base/file.h"
#include <errno.h>
#include <unistd.h>

bool delivery_io(struct slice *error);
const char *delivery_path(struct slice path);
bool delivery_regular_file(int fd, int *out, struct slice *error);
bool delivery_is_leaf(int code);
bool delivery_dir_open(struct slice path, int *out, struct slice *error);
// Optional opens return -1 when the name does not exist.
bool delivery_dir_child(int dir, struct slice name, int *out, struct slice *error);
int delivery_dir_create(int dir, struct slice name);
bool delivery_dir_ensure(int dir, struct slice name, int *out, struct slice *error);
bool delivery_dir_names(int dir, struct slice_list *out, struct slice *error);
bool delivery_dir_open_file(int dir, struct slice name, bool write, int *out, struct slice *error);
bool delivery_dir_create_file(int dir, struct slice name, int *out, struct slice *error);
bool delivery_dir_rename(int dir, struct slice from, int to, struct slice name, struct slice *error);
bool delivery_dir_unlink_file(int dir, struct slice name, struct slice *error);
bool delivery_dir_sync(int dir, struct slice *error);
bool delivery_dir_clear(int dir, struct slice *error);
bool delivery_dir_remove_empty(int dir, struct slice name, struct slice *error);
#endif
