// engine/core-plan/src/vocab.rs
#include "core-plan.h"

// vocab.rs:13-19
float vocab_safe_area_padding(enum metrics_column column) {
    // Apple presenters can use the web column for ordinary styles. Keep
    // their measured safeAreaPadding default in either case (LLP 1123 D11).
    bool apple_presenter =
        ADMISSION_HOST_CURRENT == ADMISSION_HOST_APP_KIT || ADMISSION_HOST_CURRENT == ADMISSION_HOST_UI_KIT;
    if (apple_presenter || column == METRICS_COLUMN_IOS || column == METRICS_COLUMN_MAC)
        return 16.0f;
    return 0.0f;
}

// vocab.rs:21-23
struct f32_option vocab_list_row_inset(enum metrics_column column) {
    return metrics_length_in(LIST_ROW_INSET, column, 0.0f, 0.0f);
}

// vocab.rs:31-33
bool vocab_f64_fract_is_zero(double n) {
    return isfinite(n) && trunc(n) == n;
}

// vocab.rs:36-38
double vocab_f64_round(double n) {
    return round(n);
}
