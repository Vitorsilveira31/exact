// apple/src/settings.rs
#include "apple.h"
#include "../base/host.h"

// The CoreFoundation, Foundation and host functions this file calls, declared as the Rust
// bindings declare them (see clock-place.c).
const void *CFBundleGetMainBundle(void);
const void *CFBundleGetIdentifier(const void *bundle);
const void *CFPreferencesCopyAppValue(const void *key, const void *application);
void CFPreferencesSetAppValue(const void *key, const void *value, const void *application);
extern const void *kCFPreferencesCurrentApplication;
const void *CFStringCreateWithBytes(const void *allocator, const uint8_t *bytes, long length,
                                    uint32_t encoding, unsigned char external);
long CFStringGetLength(const void *text);
struct settings_cf_range {
    long location, length;
};
long CFStringGetBytes(const void *text, struct settings_cf_range range, uint32_t encoding, uint8_t loss,
                      unsigned char external, uint8_t *buffer, long capacity, long *used);
unsigned long CFGetTypeID(const void *reference);
unsigned long CFStringGetTypeID(void);
void CFRelease(const void *reference);
void NSLog(const void *format, ...);
void exact_watch_state_saved(void);

#if EXACT_APPLE && (!EXACT_CORE_PRODUCT || EXACT_ROOT_SETTINGS || EXACT_CORE_DYNAMIC)
// Settings can be linked without the clock's CoreFoundation bindings.
enum : uint32_t { SETTINGS_UTF8 = 0x08000100 };

// The CFString of a text, in UTF-8. The caller releases it.
static const void *settings_cf_string(struct slice text) {
    return CFStringCreateWithBytes(nullptr, (const uint8_t *)text.at, text.length, SETTINGS_UTF8, 0);
}

// The text of a CFString in UTF-8. A UTF-16 unit makes at most three bytes. The length comes from
// the conversion, not from a terminator, so a text that holds a zero character keeps it.
static struct slice settings_cf_text(const void *text) {
    long length = CFStringGetLength(text);
    size_t capacity = 3 * (size_t)length + 1;
    char *bytes = allocate(capacity);
    long used = 0;
    CFStringGetBytes(text, (struct settings_cf_range){0, length}, SETTINGS_UTF8, '?', 0, (uint8_t *)bytes,
                     (long)capacity, &used);
    return (struct slice){bytes, (uint32_t)used};
}

#if EXACT_HOST_APPKIT && EXACT_ROOT_SETTINGS
void exact_mac_probe_failure(const void *reason);
struct slice_option probe_chosen_language(struct slice app);

void probe_refuse(struct slice reason) {
    const void *message = settings_cf_string(reason);
    exact_mac_probe_failure(message);
    CFRelease(message);
}

// The menu bar opens before the session. Swift owns the returned CFString.
const void *exact_mac_copy_chosen_language(const void *app) {
    HOST_CALL;
    if (!app)
        return nullptr;
    struct slice_option tag = probe_chosen_language(settings_cf_text(app));
    return tag.some ? settings_cf_string(tag.value) : nullptr;
}
#endif

static void settings_log_thunk(void *context, struct slice message) {
    (void)context;
    settings_log(message);
}

static struct plan_value_option settings_store_load(void *self, const struct plan *plan, uint32_t id) {
    return settings_preferences_load(self, plan, id);
}

static void settings_store_save(void *self, const struct plan *plan, uint32_t id,
                                const struct plan_value *value) {
    settings_preferences_save(self, plan, id, value);
}

// settings.rs:18-22
void settings_install(struct core_engine_core_engine *engine) {
    struct root_settings *store = settings_store();
    if (store)
        core_engine_core_engine_set_root_settings(engine, store);
}

// settings.rs:25-32
struct root_settings *settings_store(void) {
    struct settings_preferences_option preferences = settings_preferences();
    if (!preferences.some)
        return nullptr;
#if EXACT_HOST_APPKIT && EXACT_ROOT_SETTINGS
    struct slice_option directory = probe_directory();
    if (directory.some) {
        struct probe probe_value = {preferences.value, directory.value};
        struct root_settings *probed = NEW(struct root_settings);
        *probed = probe_as_root_settings(BOX(probe_value));
        return probed;
    }
#endif
    struct root_settings *store = NEW(struct root_settings);
    *store = (struct root_settings){BOX(preferences.value), settings_store_load, settings_store_save};
    return store;
}

// settings.rs:34-48
struct settings_preferences_option settings_preferences(void) {
    const void *bundle = CFBundleGetMainBundle();
    if (!bundle)
        return (struct settings_preferences_option){};
    const void *identifier = CFBundleGetIdentifier(bundle);
    if (!identifier)
        return (struct settings_preferences_option){};
    return (struct settings_preferences_option){true, {settings_cf_text(identifier)}};
}

// settings.rs:55-57
const void *settings_preferences_key(const struct settings_preferences *self, const struct plan *plan,
                                     uint32_t id) {
    return settings_preferences_named_key(self, plan->app_id, plan_str(plan, plan_slot(plan, id)->name));
}

// settings.rs:61-70
const void *settings_preferences_named_key(const struct settings_preferences *self, struct slice app,
                                           struct slice name) {
    if (!app.length)
        return nullptr;
    struct slice key = slice_equal(app, self->bundle) ? format("exact.state.{}", name)
                                                      : format("exact.app.{}.state.{}", app, name);
    return BOX(key);
}

// settings.rs:72-92
struct slice_option settings_preferences_read(const void *key) {
    const struct slice *name = key;
    const void *cf_key = settings_cf_string(*name);
    const void *raw = CFPreferencesCopyAppValue(cf_key, kCFPreferencesCurrentApplication);
    CFRelease(cf_key);
    if (!raw)
        return (struct slice_option){};
    // No state takes an empty text, so another type and a longer value read as one.
    struct slice text = {};
    if (CFGetTypeID(raw) == CFStringGetTypeID() && (size_t)CFStringGetLength(raw) <= PERSIST_LIMIT)
        text = settings_cf_text(raw);
    CFRelease(raw);
    return (struct slice_option){true, text};
}

// settings.rs:96-99
struct plan_value_option settings_preferences_load(const struct settings_preferences *self,
                                                   const struct plan *plan, uint32_t id) {
    const void *key = settings_preferences_key(self, plan, id);
    if (!key)
        return (struct plan_value_option){};
    struct slice_option text = settings_preferences_read(key);
    if (!text.some)
        return (struct plan_value_option){};
    return observe_restore_state(plan, id, bytes_of_text(text.value), settings_log_thunk, nullptr);
}

// settings.rs:101-123
void settings_preferences_save(const struct settings_preferences *self, const struct plan *plan, uint32_t id,
                               const struct plan_value *value) {
    const void *key = settings_preferences_key(self, plan, id);
    if (!key)
        return;
    struct slice_option text = observe_save(plan, plan_slot(plan, id)->ty, value);
    if (!text.some) {
        settings_log(observe_not_saved(plan_str(plan, plan_slot(plan, id)->name)));
        return;
    }
    const void *cf_key = settings_cf_string(*(const struct slice *)key);
    const void *cf_value = settings_cf_string(text.value);
    // Preferences schedules the disk write so a UI turn never forces a synchronous flush.
    CFPreferencesSetAppValue(cf_key, cf_value, kCFPreferencesCurrentApplication);
    // Preferences reports no save under a key that contains dots.
#if EXACT_WATCH_STATE
    exact_watch_state_saved();
#endif
    CFRelease(cf_value);
    CFRelease(cf_key);
}

// settings.rs:126-130
void settings_log(struct slice message) {
    // NSLog reads its format: a percent sign is written twice, as in the Rust.
    struct builder b = {};
    for (uint32_t i = 0; i < message.length; i++) {
        if (message.at[i] == '%')
            put(&b, TEXT("%%"));
        else
            put_byte(&b, message.at[i]);
    }
    const void *text = settings_cf_string(built(&b));
    NSLog(text);
    CFRelease(text);
}
#endif
