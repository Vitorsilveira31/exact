// plan/src/page.rs
#include "plan.h"

#if EXACT_APPLE
#include <TargetConditionals.h>
#endif

static const struct slice PLATFORMS_1[] = {
    TEXT("ios"), TEXT("tvos"), TEXT("macos"), TEXT("web"), TEXT("linux"), TEXT("windows"), TEXT("android"),
};
const struct slice_list PLATFORMS = {(void *)PLATFORMS_1, 7, 0};
static const struct slice PAGE_FIELDS_1[] = {
    TEXT("platform"),         TEXT("visibilityState"), TEXT("frozen"),
    TEXT("onLine"),           TEXT("canShare"),        TEXT("canShareFiles"),
    TEXT("canSharePictures"), TEXT("canOpenFiles"),    TEXT("pictureInPictureEnabled"),
    TEXT("hasFocus"),         TEXT("navigationType"),  TEXT("persisted"),
    TEXT("restores"),         TEXT("iframePartition"), TEXT("name"),
};
const struct slice_list PAGE_FIELDS = {(void *)PAGE_FIELDS_1, 15, 0};
static const struct slice NAVIGATION_TYPES_1[] = {TEXT(""), TEXT("navigate"), TEXT("reload"),
                                                  TEXT("back_forward")};
const struct slice_list NAVIGATION_TYPES = {(void *)NAVIGATION_TYPES_1, 4, 0};

static struct u32_list plan_page_platform_types(const struct plan *self);
static bool plan_accepts_page_target(const struct plan *self, struct slice target);
static struct slice page_page_navigation_type(struct page_page self);

// page.rs:22-26
#if EXACT_WASM
const struct slice HOST_PLATFORM = TEXT("web");
#elif EXACT_IOS
#if TARGET_OS_TV
const struct slice HOST_PLATFORM = TEXT("tvos");
#else
const struct slice HOST_PLATFORM = TEXT("ios");
#endif
#elif EXACT_MACOS
const struct slice HOST_PLATFORM = TEXT("macos");
#elif EXACT_ANDROID
const struct slice HOST_PLATFORM = TEXT("android");
#elif EXACT_LINUX
const struct slice HOST_PLATFORM = TEXT("linux");
#elif EXACT_WINDOWS
const struct slice HOST_PLATFORM = TEXT("windows");
#else
#error "no EXACT_PLAN_OS platform name for this target"
#endif

// page.rs:30-35
struct slice_option plan_page_platform(const struct plan *self) {
    if (!self->page_targets.count)
        return (struct slice_option){};
    return (struct slice_option){true, plan_str(self, self->page_targets.at[0].platform)};
}

// page.rs:38-43
bool plan_check_page_target(const struct plan *self, struct slice target, struct slice *error) {
    struct slice_option known = plan_page_platform(self);
    if (known.some && !slice_equal(known.value, target)) {
        *error = TEXT("Rebuild the plan for this target to read exactPage().platform");
        return false;
    }
    return true;
}

// page.rs:45-53
static struct u32_list plan_page_platform_types(const struct plan *self) {
    struct u32_list types = {};
    for (uint32_t i = 0; i < self->resources.count; i++) {
        const struct resources_row *row = &self->resources.at[i];
        if (!slice_equal(plan_str(self, row->source), PAGE_SOURCE))
            continue;
        const struct types_row *ty = plan_type(self, row->ty);
        for (uint32_t k = ty->fields.start; k < ty->fields.start + ty->fields.len; k++) {
            const struct fields_row *field = plan_field(self, k);
            if (slice_is(plan_str(self, field->name), "platform"))
                PUSH(&types, field->ty);
        }
    }
    return types;
}

// page.rs:55-57
bool plan_needs_page_target(const struct plan *self) {
    return !plan_page_platform(self).some && plan_page_platform_types(self).count > 0;
}

// page.rs:60-65
static bool plan_accepts_page_target(const struct plan *self, struct slice target) {
    if (!slice_list_has(PLATFORMS, target))
        return false;
    struct u32_list types = plan_page_platform_types(self);
    if (!types.count)
        return false;
    struct plan_value value = plan_value_str(target);
    for (uint32_t i = 0; i < types.count; i++)
        if (!plan_value_conforms(&value, self, types.at[i]))
            return false;
    return true;
}

// page.rs:68-86
bool plan_bind_page_target(struct plan *self, struct slice target, struct slice *error) {
    if (!plan_check_page_target(self, target, error))
        return false;
    if (plan_needs_page_target(self)) {
        if (!slice_list_has(PLATFORMS, target)) {
            *error = TEXT("Choose a supported target to read exactPage().platform");
            return false;
        }
        if (!plan_accepts_page_target(self, target)) {
            *error =
                TEXT("Include this target in the exactPage().platform enum or declare the field as string");
            return false;
        }
        struct str_id platform = plan_intern(self, target);
        PUSH(&self->page_targets, {platform});
    }
    return true;
}

// page.rs:96-108
bool plan_validate_page_target(const struct plan *self, struct plan_error *error) {
    struct slice_option target = plan_page_platform(self);
    if (target.some && (self->page_targets.count != 1 || !plan_accepts_page_target(self, target.value))) {
        *error = (struct plan_error){.kind = PLAN_ERROR_BAD_REFERENCE,
                                     .bad_reference = {TEXT("page_targets"), 0, TEXT("platform")}};
        return false;
    }
    return true;
}

// page.rs:111-128
// Keep a stale bake's other fields and an authored stand-in's entire value.
struct plan_value plan_page_default(const struct plan *self, const struct resources_row *row,
                                    struct plan_value value, bool baked) {
    struct slice_option target = plan_page_platform(self);
    if (!target.some)
        return value;
    if (slice_equal(plan_str(self, row->source), PAGE_SOURCE)
        && (baked || (!row->placeholder.some && row->placeholder_value.len == 0))) {
        struct size_option i = plan_field_index(self, row->ty, TEXT("platform"));
        if (i.some && value.kind == PLAN_VALUE_RECORD && i.value < value.record.count) {
            struct slice_option text = plan_value_as_str(&value.record.at[i.value]);
            if (!(text.some && slice_equal(text.value, target.value))) {
                struct plan_value_list values = plan_value_list_clone(value.record);
                values.at[i.value] = plan_value_str(target.value);
                return plan_value_record(values);
            }
        }
    }
    return value;
}

// page.rs:224-241
struct page_page page_page_default(void) {
    return (struct page_page){.on_line = true, .has_focus = true};
}

// page.rs:306-308
// How the browser loaded the page, the web's word, or `""` in a native app.
static struct slice page_page_navigation_type(struct page_page self) {
    return NAVIGATION_TYPES.at[self.navigation & 3];
}

// page.rs:311-317
struct slice page_page_visibility_state(struct page_page self) {
    return self.hidden ? TEXT("hidden") : TEXT("visible");
}

static struct plan_value page_value_bool(bool value) {
    return (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = value};
}

// page.rs:320-341
struct plan_value_option page_page_field(struct page_page self, struct slice name) {
    struct plan_value value;
    if (slice_is(name, "platform"))
        value = plan_value_str(TEXT("web"));
    else if (slice_equal(name, KEYBOARD))
        value = plan_value_str(TEXT(""));
    else if (slice_is(name, "visibilityState"))
        value = plan_value_str(page_page_visibility_state(self));
    else if (slice_is(name, "frozen"))
        value = page_value_bool(self.frozen);
    else if (slice_is(name, "onLine"))
        value = page_value_bool(self.on_line);
    else if (slice_is(name, "canShare"))
        value = page_value_bool(self.can_share);
    else if (slice_is(name, "canShareFiles"))
        value = page_value_bool(self.can_share_files);
    else if (slice_is(name, "canSharePictures"))
        value = page_value_bool(self.can_share_pictures);
    else if (slice_is(name, "canOpenFiles"))
        value = page_value_bool(self.can_open_files);
    else if (slice_is(name, "pictureInPictureEnabled"))
        value = page_value_bool(false);
    else if (slice_is(name, "hasFocus"))
        value = page_value_bool(self.has_focus);
    else if (slice_is(name, "navigationType"))
        value = plan_value_str(page_page_navigation_type(self));
    else if (slice_is(name, "persisted"))
        value = page_value_bool(self.persisted);
    else if (slice_is(name, "restores"))
        value = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = self.restores};
    else if (slice_is(name, "iframePartition"))
        value = page_value_bool(self.iframe_partition);
    else
        return (struct plan_value_option){};
    return (struct plan_value_option){true, value};
}
