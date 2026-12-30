// contract/cli/src/scrolling.rs
#include "driver.h"

// scrolling.rs:8-34
// The engine and presenter selected by a named target check.
struct core_plan_links_admission_host_pair scrolling_target_links(struct slice host,
                                                                  const struct plan *plan) {
    struct core_plan_links links;
    if (slice_is(host, "ios"))
        links = links_ios_target();
    else if (slice_is(host, "android"))
        links = native_android_target();
    else
        links = links_dynamic_images(METRICS_COLUMN_WEB);
    links = core_plan_links_with_wakelock(links, slice_in(host, "ios", "macos", "android"));
    links = core_plan_links_with_orientationlock(links, slice_in(host, "ios", "android"));
    links = core_plan_links_with_clipboard_writer(links, code_clipboard_writer_required(plan));
    if (slice_is(host, "macos"))
        return (struct core_plan_links_admission_host_pair){development_split_readers(links, false),
                                                            ADMISSION_HOST_APP_KIT};
    if (slice_is(host, "ios"))
        return (struct core_plan_links_admission_host_pair){development_split_readers(links, false),
                                                            ADMISSION_HOST_UI_KIT};
    if (slice_is(host, "android"))
        return (struct core_plan_links_admission_host_pair){links_android_accounts(links, plan),
                                                            ADMISSION_HOST_ANDROID_HYBRID};
    return (struct core_plan_links_admission_host_pair){links, ADMISSION_HOST_CURRENT};
}
