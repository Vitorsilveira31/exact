// modules/schema/src/local/apple.rs
#include "../modules.h"

#define HEALTH_BACKGROUND TEXT("device.health-background")

struct background_rule {
    struct slice capability;
    struct slice_option base;
};

struct ios_only_grant {
    struct slice grant;
    struct slice instead;
};

static bool apple_requires(struct grant_spec_list grants, struct slice key) {
    EACH (grant, grants) {
        if (grant->kind == GRANT_SPEC_CAPABILITY && slice_equal(grant->capability.name, key))
            return true;
    }
    return false;
}

// Whether a capability of `grants` has the row `name`, which another row needs.
static bool apple_row_named(struct grant_spec_list grants, struct slice name) {
    EACH (grant, grants) {
        if (grant->kind != GRANT_SPEC_CAPABILITY)
            continue;
        const struct device_device *row = apple_row(grant->capability.name);
        if (row && slice_equal(row->name, name))
            return true;
    }
    return false;
}

// apple.rs:96-158
bool apple_check_background_requirements(struct grant_spec_list grants, enum modules_target target,
                                         struct slice *error) {
    static const struct background_rule RULES[] = {
        {RECORDING, {true, TEXT("geolocation")}},
        {APPLE_CALLS, {true, TEXT("media.microphone")}},
        {APPLE_LAUNCH, {}},
    };
    for (size_t i = 0; i < sizeof RULES / sizeof RULES[0]; i++) {
        const struct background_rule *rule = &RULES[i];
        if (!apple_requires(grants, rule->capability))
            continue;
        if (target != MODULES_TARGET_IOS) {
            *error = format("{} is iOS only. Select a provider without {} on {}.", rule->capability,
                            rule->capability, modules_target_as_str(target));
            return false;
        }
        if (rule->base.some && !apple_requires(grants, rule->base.value)) {
            *error = format("Declare requires {} alongside requires {} in module.contract.", rule->base.value,
                            rule->capability);
            return false;
        }
    }
    if (apple_requires(grants, ICLOUD_DOCUMENTS) && target != MODULES_TARGET_IOS
        && target != MODULES_TARGET_MACOS) {
        *error =
            format("{} requires iOS or macOS. On {}, select a module without it. That module can read a file "
                   "that the person picks.",
                   ICLOUD_DOCUMENTS, modules_target_as_str(target));
        return false;
    }
    static const struct ios_only_grant IOS_ONLY[] = {
        {CLOUDKIT, TEXT("reach the container through CloudKit Web Services")},
        {HEALTH_BACKGROUND, TEXT("read new samples when the app opens")},
    };
    for (size_t i = 0; i < sizeof IOS_ONLY / sizeof IOS_ONLY[0]; i++) {
        const struct ios_only_grant *only = &IOS_ONLY[i];
        if (apple_requires(grants, only->grant) && target != MODULES_TARGET_IOS) {
            *error = format("{} is iOS only. On {}, select a module without it. That module can {}.",
                            only->grant, modules_target_as_str(target), only->instead);
            return false;
        }
    }
    EACH (grant, grants) {
        if (grant->kind != GRANT_SPEC_CAPABILITY)
            continue;
        struct slice name = grant->capability.name;
        const struct device_device *row = apple_row(name);
        if (!row || !row->needs.some)
            continue;
        // The call transport names its microphone above. Push is not wired to a row.
        if (!slice_equal(name, APPLE_CALLS) && !slice_is(name, "device.push")
            && !apple_row_named(grants, row->needs.value)) {
            *error = format("Declare requires device.{} alongside requires {} in module.contract.",
                            row->needs.value, name);
            return false;
        }
    }
    return true;
}

// apple.rs:160-165
struct slice_list apple_capabilities(struct grant_spec_list grants) {
    struct slice_list names = {};
    EACH (grant, grants) {
        if (grant->kind == GRANT_SPEC_CAPABILITY)
            PUSH(&names, grant->capability.name);
    }
    return names;
}

// apple.rs:169-182
const struct device_device *apple_row(struct slice name) {
    if (slice_is(name, "media.camera"))
        name = TEXT("camera");
    else if (slice_is(name, "media.microphone"))
        name = TEXT("microphone");
    else if (slice_is(name, "contacts.read"))
        name = TEXT("contacts");
    else if (slice_is(name, "photos.library"))
        name = TEXT("photos");
    else if (slice_is(name, "speech.recognize"))
        name = TEXT("speech-recognition");
    else if (!slice_is(name, "local-auth")) {
        struct slice device;
        if (!slice_strip_prefix(name, TEXT("device."), &device) || slice_starts(device, TEXT("geolocation")))
            return nullptr;
        name = device;
    }
    EACH (row, DEVICE_DEVICES) {
        if (slice_equal(row->name, name))
            return row;
    }
    return nullptr;
}
