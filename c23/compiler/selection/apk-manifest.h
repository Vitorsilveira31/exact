#ifndef COMPILER_APK_MANIFEST_H
#define COMPILER_APK_MANIFEST_H
#include "apk-verify.h"

struct slice apk_component_tree(struct slice tree, struct slice_option *digest);
struct slice_option apk_quoted(struct slice value);
// The pinned aapt2 includes indentation in the element and a resource ID in the attribute name.
struct slice_list_option apk_attribute(struct slice tree, struct slice element, struct slice name);
bool apk_manifest(const struct apk_options *options, struct apk_expected *expected, const struct plan *plan,
                  struct slice badging, struct slice tree, struct slice *error);
#endif
