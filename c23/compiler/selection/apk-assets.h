// android/tool/src/hybrid_verify.rs
#ifndef COMPILER_SELECTION_APK_ASSETS_H
#define COMPILER_SELECTION_APK_ASSETS_H
#include "apk.h"
#include "apk-verify.h"

bool apk_host_asset(struct slice name);
bool apk_listed_assets(const struct apk_options *options, const struct manifest *manifest,
                       struct slice_set *listed, struct slice *error);
bool apk_check_media(const struct apk_entry *entry, uint64_t totals[3], struct slice *error);
bool apk_sounds_required(const struct plan *plan);
bool apk_check_assets(const struct apk_options *options, const struct apk_archive *apk,
                      const struct plan *plan, struct slice *error);
#endif
