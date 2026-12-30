#ifndef COMPILER_SELECTION_APK_SYMBOLS_H
#define COMPILER_SELECTION_APK_SYMBOLS_H
#include "apk-verify.h"

#define APK_HYBRID_LIB TEXT("lib/arm64-v8a/libexact_android.so")
#define APK_SURFACE_LIB TEXT("lib/arm64-v8a/libexact_surface.so")

bool apk_check_unstripped(const struct apk_options *options, const struct apk_expected *expected,
                          struct slice android_symbols, struct slice surface_symbols, struct slice *error);
bool apk_check_library(struct slice name, struct slice bytes, struct slice needed, struct slice *error);
struct slice_list apk_needed(struct slice dynamic);
bool apk_check_needed(struct slice name, struct slice dynamic, struct slice_list provided,
                      struct slice *error);

// Default nm output has an address, a type letter and a name.
bool apk_nm_symbol(struct slice line, char *kind, struct slice *name);
bool apk_check_exports(const struct apk_options *options, struct slice symbols, struct slice *error);

// POSIX nm output (-P) gives the name first.
struct slice_list apk_export_names(struct slice symbols);
bool apk_check_surface_exports(struct slice symbols, struct slice *error);
bool apk_check_host_exports(struct slice name, struct slice class_name, struct slice_list methods,
                            struct slice symbols, struct slice *error);

#endif
