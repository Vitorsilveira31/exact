// engine/core-plan/src/catalog.rs
#include "core-plan.h"

// A schema row and its enum value form one admission key.
// catalog.rs:7-12
struct slice catalog_qualified(struct slice prefix, struct slice value) {
    struct builder out = {};
    put(&out, prefix);
    put(&out, value);
    return built(&out);
}

// catalog.rs:14-18
struct slice_option catalog_name(struct u16_slice_pair_list rows, uint16_t id) {
    uint32_t lo = 0, hi = rows.count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (rows.at[mid].first == id)
            return (struct slice_option){true, rows.at[mid].second};
        if (rows.at[mid].first < id)
            lo = mid + 1;
        else
            hi = mid;
    }
    return (struct slice_option){};
}

// Whether this host checks the call as a separate text export overload of `saveFile`.
// catalog.rs:35-42
bool admission_host_is_text_export(enum admission_host self, const struct plan *plan, struct slice name,
                                   uint64_t arity) {
    bool selected = self == ADMISSION_HOST_APP_KIT && (MAC_TEXT_EXPORT || EXACT_MAC_EXPORT_CHECK);
#if CORE_PLAN_TEXT_EXPORT
    selected = selected || self == ADMISSION_HOST_PORTABLE;
#endif
    return selected && code_text_export(name, arity) && !plan_module_named(plan, name);
}

// AppKit can omit the panel when only unreachable actions mention it.
// catalog.rs:45-47
bool admission_host_counts_text_export(enum admission_host self, const struct plan *plan,
                                       struct bool_option *required) {
    if (self != ADMISSION_HOST_APP_KIT)
        return true;
    if (!required->some)
        *required = (struct bool_option){true, code_text_export_required(plan)};
    return required->value;
}

// catalog.rs:49-54
bool admission_host_supports_clipboard(enum admission_host self) {
    return self == ADMISSION_HOST_UI_KIT || self == ADMISSION_HOST_APP_KIT
           || self == ADMISSION_HOST_ANDROID_CANVAS || self == ADMISSION_HOST_GTK;
}

// Whether this host shows a press on the element itself and on the children it names.
// catalog.rs:57-59
bool admission_host_plays_press(enum admission_host self) {
    enum admission_host presenter = admission_host_presenter(self);
    return presenter == ADMISSION_HOST_UI_KIT || presenter == ADMISSION_HOST_ANDROID_CANVAS;
}

// UIKit shares web metrics. A portable host can request iOS layout in a test.
// catalog.rs:62-64
bool admission_host_uikit_viewport(enum admission_host self, struct metrics_column_option column) {
    return self == ADMISSION_HOST_UI_KIT
           || (self == ADMISSION_HOST_PORTABLE && column.some && column.value == METRICS_COLUMN_IOS);
}

// catalog.rs:66-72
enum admission_host admission_host_presenter(enum admission_host self) {
#if !EXACT_CORE_PRODUCT || EXACT_ANDROID_PLACEMENT
    return self == ADMISSION_HOST_ANDROID_HYBRID ? ADMISSION_HOST_ANDROID_CANVAS : self;
#else
    return self;
#endif
}

// catalog.rs:79-87
// The Android host is the hybrid list where the Android platform has placement.
const enum admission_host ADMISSION_HOST_CURRENT = EXACT_HOST_APPKIT ? ADMISSION_HOST_APP_KIT
#if EXACT_NATIVE && EXACT_ANDROID_PLACEMENT
                                                   : EXACT_ANDROID_CANVAS ? ADMISSION_HOST_ANDROID_HYBRID
#else
                                                   : EXACT_ANDROID_CANVAS ? ADMISSION_HOST_ANDROID_CANVAS
#endif
                                                   : EXACT_IOS ? ADMISSION_HOST_UI_KIT
                                                               : ADMISSION_HOST_PORTABLE;
