// apple/src/core_product.rs
#include "session-product.h"
#include "../core-engine/app-shared.h"
#include "../base/thread.h"
#include "../core-plan/admit.h"

#if EXACT_APPLE && (EXACT_CORE_DYNAMIC || EXACT_BUNDLE_VERSION)
// CoreFoundation calls of the bundle's info dictionary, declared as the Rust bindings declare them.
enum : uint32_t { BUNDLE_UTF8 = 0x08000100 };
const void *CFBundleGetMainBundle(void);
const void *CFBundleGetInfoDictionary(const void *bundle);
const void *CFDictionaryGetValue(const void *dictionary, const void *key);
const void *CFStringCreateWithBytes(const void *allocator, const uint8_t *bytes, long length,
                                    uint32_t encoding, unsigned char external);
void CFRelease(const void *reference);
unsigned long CFGetTypeID(const void *reference);
unsigned long CFStringGetTypeID(void);
long CFStringGetLength(const void *text);
struct core_product_cf_range {
    long location, length;
};
long CFStringGetBytes(const void *text, struct core_product_cf_range range, uint32_t encoding, uint8_t loss,
                      unsigned char external, uint8_t *buffer, long capacity, long *used);

// The text under `key` in the bundle's info dictionary, or empty when it is absent or not a string.
static struct slice core_product_bundle_text(const void *info, struct slice key) {
    if (!info)
        return (struct slice){};
    const void *cf_key = CFStringCreateWithBytes(nullptr, (const uint8_t *)key.at, key.length, BUNDLE_UTF8, 0);
    if (!cf_key)
        return (struct slice){};
    const void *value = CFDictionaryGetValue(info, cf_key);
    CFRelease(cf_key);
    if (!value || CFGetTypeID(value) != CFStringGetTypeID())
        return (struct slice){};
    long length = CFStringGetLength(value);
    if (length < 0 || length > (UINT32_MAX - 1) / 3)
        return (struct slice){};
    size_t capacity = 3 * (size_t)length + 1;
    char *bytes = allocate(capacity);
    long used = 0;
    CFStringGetBytes(value, (struct core_product_cf_range){0, length}, BUNDLE_UTF8, '?', 0, (uint8_t *)bytes,
                     (long)capacity, &used);
    return (struct slice){bytes, (uint32_t)used};
}
#endif

#if EXACT_CORE_PRODUCT
// core_product.rs:127-132 and engine/core-engine/src/app.rs:75-88
struct window_product window_product_new(struct plan_input input) {
    struct session_app *app = session_app_new(input);
    return (struct window_product){.app = &app->app};
}

// core_product.rs:136-157
bool window_product_admitted(struct window_product *self, struct i32_option inset,
                             bool (*inspect)(void *context, struct boot_admitted *out, struct slice *error),
                             void *context, struct boot_admitted *out, struct slice *error) {
    struct session_app *app = (struct session_app *)self->app;
    struct i32_option_boot_admitted_slice_result_pair_option *cached = &self->admission;
    struct boot_admitted_slice_result result = {};
    mutex_lock(app->admission_lock);
    if (cached->some) {
        if (!i32_option_equal(cached->value.first, inset)) {
            mutex_unlock(app->admission_lock);
            return inspect(context, out, error);
        }
        result = boot_admitted_slice_result_clone(&cached->value.second);
    } else {
        struct boot_admitted admitted = {};
        struct slice refusal = {};
        result.ok = inspect(context, &admitted, &refusal);
        if (result.ok)
            result.value = admitted;
        else
            result.error = refusal;
        *cached = (struct i32_option_boot_admitted_slice_result_pair_option){
            true, {inset, boot_admitted_slice_result_clone(&result)}};
    }
    mutex_unlock(app->admission_lock);
    if (!result.ok) {
        *error = result.error;
        return false;
    }
    *out = result.value;
    return true;
}

struct window_check {
    struct plan_input input;
    struct core_plan_links links;
};

static bool inspect_window(void *context, struct boot_admitted *out, struct slice *error) {
    struct window_check *check = context;
    return boot_admitted_new(nullptr, check->input, check->links, out, error);
}

static bool admit_window(void *context, struct plan_input input, struct core_plan_links links,
                         struct boot_admitted *out, struct slice *error) {
    struct window_check check = {input, links};
    return window_product_admitted(context, links.uikit_row_inset, inspect_window, &check, out, error);
}

// core_product.rs:159-172
bool window_product_window(struct window_product *self, uint64_t id, struct measurer *measure,
                           struct api_viewport viewport, struct core_engine_core_engine *out,
                           struct slice *error) {
    return core_product_product(exact_app_plan_input(self->app), id, measure, viewport, admit_window,
                                self, out, error);
}
#endif

#if EXACT_MAC_TABLE
// core_product.rs:329-339: the test ID of a node is the text of its first binding for TestId
static bool node_has_test_id(const struct plan *plan, const struct nodes_row *node, struct slice name) {
    struct bindings_row_list bindings = sites_node_bindings(plan, node);
    EACH (binding, bindings) {
        if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_TEST_ID))
            continue;
        struct slice_option text = bindings_row_direct_text(*binding, plan);
        return text.some && slice_equal(text.value, name);
    }
    return false;
}

// core_product.rs:321-348
bool exact_mac_table_matches(const uint8_t *bytes, size_t len, const uint8_t *identifiers, size_t count,
                             bool activation, bool type_select) {
    HOST_CALL;
    if (len > UINT32_MAX || count > UINT32_MAX)
        return false;
    struct u8_list plan_bytes = {(uint8_t *)bytes, (uint32_t)len, (uint32_t)len};
    struct plan_input input = {};
    struct slice error = {};
    if (!core_product_decode(session_inspection_tables(), plan_bytes, false, &input, &error))
        return false;
    const struct plan *plan = plan_input_plan(&input);
    struct slice_list ids =
        slice_split((struct slice){(const char *)identifiers, (uint32_t)count}, TEXT("\0"));
    struct slice name = ids.at[0];
    // Exactly one node may carry the name; a second one refuses.
    bool found = false;
    uint32_t table = 0;
    for (uint32_t i = 0; i < plan->nodes.count; i++) {
        if (!node_has_test_id(plan, &plan->nodes.at[i], name))
            continue;
        if (found)
            return false;
        found = true;
        table = i;
    }
    if (!found)
        return false;
    struct workspace_table workspace = {};
    struct u32_slice_pair table_error = {};
    if (!workspace_table(plan, table, &workspace, &table_error))
        return false;
    if (workspace_table_unsupported_double_click(&workspace, plan, activation).some
        || workspace_table_unsupported_type_select(&workspace, plan, type_select).some)
        return false;
    // The columns are the identifiers after the name, in order.
    if (workspace.columns.count != ids.count - 1)
        return false;
    for (uint32_t i = 0; i < workspace.columns.count; i++) {
        if (!slice_equal(workspace.columns.at[i], ids.at[i + 1]))
            return false;
    }
    return true;
}
#endif

#if EXACT_APPLE && (EXACT_CORE_DYNAMIC || EXACT_BUNDLE_VERSION)
// core_product.rs:453-458
struct delivery_facts core_product_bundle_delivery(void) {
    struct delivery_facts delivery = delivery_facts_default();
    const void *bundle = CFBundleGetMainBundle();
    const void *info = bundle ? CFBundleGetInfoDictionary(bundle) : nullptr;
    core_product_set_bundle_version(&delivery, info);
    return delivery;
}
#endif

#if EXACT_APPLE && (EXACT_CORE_DYNAMIC || EXACT_BUNDLE_VERSION)
// core_product.rs:465-481
void core_product_set_bundle_version(struct delivery_facts *delivery, const void *info) {
    delivery->version = core_product_bundle_text(info, TEXT("CFBundleShortVersionString"));
    delivery->build_number = core_product_bundle_text(info, TEXT("CFBundleVersion"));
}
#endif
