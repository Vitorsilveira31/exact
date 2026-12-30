// Intrinsic dimensions and geometry-preserving styles for local images.
#ifndef COMPILER_WEB_IMG_DIMS_H
#define COMPILER_WEB_IMG_DIMS_H
#include "../base/common.h"

struct plan;
struct web_assets;
struct web_img_policy {
    uint32_t width, height;
    struct slice auto_css;
};

bool web_image_decode(struct slice bytes, struct u32_u32_pair *dims);
// The caller supplies a static ImageSource from lowering, or empty text for a dynamic binding.
bool web_image_policy(const struct plan *plan, uint32_t site, struct slice tag, struct slice literal_source,
                      const struct web_assets *assets, struct web_img_policy *out);
struct slice web_image_auto_css(const struct plan *plan, uint32_t site, struct slice tag,
                                bool window_row_root, const struct web_img_policy *policy);
#endif
