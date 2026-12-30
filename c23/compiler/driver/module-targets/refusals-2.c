// contract/cli/src/module_targets/refusals.rs
#include "../driver.h"

static const struct slice APPLE_1[] = {TEXT("ios"), TEXT("macos")};
static const struct slice_list_slice_pair APPLE = {{(void *)APPLE_1, 2, 0}, TEXT("an iOS or macOS")};
static const struct slice APPLE_AND_WEB_1[] = {TEXT("ios"), TEXT("macos"), TEXT("web")};
static const struct slice_list_slice_pair APPLE_AND_WEB = {{(void *)APPLE_AND_WEB_1, 3, 0},
                                                           TEXT("an iOS, macOS or web")};
static const struct slice APPLE_AND_ANDROID_1[] = {TEXT("ios"), TEXT("macos"), TEXT("android")};
static const struct slice_list_slice_pair APPLE_AND_ANDROID = {{(void *)APPLE_AND_ANDROID_1, 3, 0},
                                                               TEXT("an iOS, macOS or Android")};

// refusals.rs:7
static const struct slice IOS_1[] = {TEXT("ios")};
static const struct slice_list_slice_pair IOS = {{(void *)IOS_1, 1, 0}, TEXT("an iOS")};

// refusals.rs:26
static struct syntax_span_option apple_site_button_role(const struct sites *sites) {
    return sites->button_role;
}

// refusals.rs:32
static struct syntax_span_option apple_site_button_spinner(const struct sites *sites) {
    return sites->button_spinner;
}

// refusals.rs:38
static struct syntax_span_option apple_site_default_focus(const struct sites *sites) {
    return sites->default_focus;
}

// refusals.rs:44
static struct syntax_span_option apple_site_input_labels(const struct sites *sites) {
    return sites->input_labels;
}

// refusals.rs:50
static struct syntax_span_option apple_site_button_value(const struct sites *sites) {
    return sites->button_value;
}

// refusals.rs:56
static struct syntax_span_option apple_site_neutral_value(const struct sites *sites) {
    return sites->neutral_value;
}

// refusals.rs:62
static struct syntax_span_option apple_site_stepper(const struct sites *sites) {
    return sites->stepper;
}

// refusals.rs:68
static struct syntax_span_option apple_site_activation_point(const struct sites *sites) {
    return sites->activation_point;
}

// refusals.rs:74
static struct syntax_span_option apple_site_severity(const struct sites *sites) {
    return sites->severity;
}

// refusals.rs:80
static struct syntax_span_option apple_site_alert_icon(const struct sites *sites) {
    return sites->alert_icon;
}

// refusals.rs:86
static struct syntax_span_option apple_site_speak_as(const struct sites *sites) {
    return sites->speak_as;
}

// refusals.rs:92
static struct syntax_span_option apple_site_app_region(const struct sites *sites) {
    return sites->app_region;
}

// refusals.rs:98
static struct syntax_span_option apple_site_access_details(const struct sites *sites) {
    return sites->access_details;
}

// refusals.rs:22-101
static const struct apple_only APPLE_ONLY_1[13] = {
    {.hosts = APPLE,
     .used = core_plan_button_role,
     .site = apple_site_button_role,
     .message = TEXT("has no system toolbar buttons. Name the words to show there, such as "
                     "`-exact-fallback-title=\"Done\"`")},
    {.hosts = APPLE,
     .used = core_plan_button_spinner,
     .site = apple_site_button_spinner,
     .message = TEXT("cannot show a `progress` in a native button. Put it beside the button")},
    {.hosts = APPLE,
     .used = core_plan_default_focus,
     .site = apple_site_default_focus,
     .message =
         TEXT("cannot suggest where a screen reader starts. Remove `-exact-accessibility-default-focus`")},
    {.hosts = APPLE,
     .used = core_plan_input_labels,
     .site = apple_site_input_labels,
     .message =
         TEXT("takes no other spoken names for a button. Remove `-exact-input-labels` and keep one concise "
              "`aria-label`")},
    {.hosts = APPLE_AND_ANDROID,
     .used = core_plan_button_value,
     .site = apple_site_button_value,
     .message = TEXT("has no value for a button. Remove `-exact-accessibility-value` and put the value into "
                     "`aria-label`")},
    {.hosts = APPLE,
     .used = core_plan_slider_neutral,
     .site = apple_site_neutral_value,
     .message = TEXT("fills a slider from `min`. Remove `-exact-neutral-value`")},
    {.hosts = APPLE,
     .used = sites_needs_stepper,
     .site = apple_site_stepper,
     .message = TEXT("has no native stepper. Remove `appearance=\"-exact-stepper\"` to show a slider")},
    {.hosts = IOS,
     .used = core_plan_activation_point,
     .site = apple_site_activation_point,
     .message = TEXT("has no touch of VoiceOver to place. Remove `-exact-accessibility-activation-point`")},
    {.hosts = APPLE,
     .used = core_plan_critical_alert,
     .site = apple_site_severity,
     .message = TEXT("has no caution symbol for an alert. Remove `-exact-severity`")},
    {.hosts = APPLE_AND_WEB,
     .used = sites_alert_icon,
     .site = apple_site_alert_icon,
     .message = TEXT("has no place for a picture in an alert. Remove the `image`")},
    {.hosts = APPLE_AND_WEB,
     .used = core_plan_speak_as,
     .site = apple_site_speak_as,
     .message = TEXT("cannot say how a screen reader reads a text. Remove `speak-as`")},
    {.hosts = APPLE_AND_WEB,
     .used = core_plan_app_region,
     .site = apple_site_app_region,
     .message = TEXT("moves a window by its title bar alone. Remove `app-region`")},
    {.hosts = APPLE_AND_WEB,
     .used = core_plan_access_details,
     .site = apple_site_access_details,
     .message =
         TEXT("cannot offer a list as the details of an element. Remove `aria-details`, and keep the list "
              "where a screen reader reaches it")},
};
