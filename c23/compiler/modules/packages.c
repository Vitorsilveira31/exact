// What the module schema takes from modules/packages.
#include "modules.h"

// modules/packages/barcode-scanner/src/schema.rs
static const struct slice FORMATS_1[] = {
    TEXT("aztec"), TEXT("codabar"), TEXT("code_39"), TEXT("code_93"), TEXT("code_128"), TEXT("data_matrix"),
    TEXT("ean_8"), TEXT("ean_13"), TEXT("itf"), TEXT("pdf417"), TEXT("qr_code"), TEXT("upc_a"), TEXT("upc_e"),
};
const struct slice_list FORMATS = {(void *)FORMATS_1, 13, 0};

// modules/packages/device/src/identity.rs
static const struct slice DEVICE_CALLS_1[] = {TEXT("getInfo"), TEXT("getNetwork"), TEXT("networkChanges")};
const struct slice_list DEVICE_CALLS = {(void *)DEVICE_CALLS_1, 3, 0};

// modules/packages/dictionary/src/schema.rs
static const struct slice DICTIONARY_CALLS_1[] = {TEXT("hasDefinition"), TEXT("lookUp")};
const struct slice_list DICTIONARY_CALLS = {(void *)DICTIONARY_CALLS_1, 2, 0};

// modules/packages/local-auth/src/identity.rs
static const struct slice LOCAL_AUTH_CALLS_1[] = {TEXT("canAuthenticate"), TEXT("authenticate")};
const struct slice_list LOCAL_AUTH_CALLS = {(void *)LOCAL_AUTH_CALLS_1, 2, 0};

// modules/packages/maps/src/schema.rs
const struct type_ref MAPS_TEXT = {.kind = TYPE_REF_STRING, .string = {.max_bytes = {}}};

// modules/packages/media/src/identity.rs
static const struct slice VIDEO_OPTIONS_1[] = {TEXT("facingMode"), TEXT("frameRate"), TEXT("height"), TEXT("maxDuration"), TEXT("width")};
const struct slice_list VIDEO_OPTIONS = {(void *)VIDEO_OPTIONS_1, 5, 0};

// modules/packages/passkeys/src/identity.rs
static const struct slice PASSKEYS_CALLS_1[] = {TEXT("create"), TEXT("get"), TEXT("isSupported")};
const struct slice_list PASSKEYS_CALLS = {(void *)PASSKEYS_CALLS_1, 3, 0};

// modules/packages/translation/src/schema.rs
static const struct slice TRANSLATION_CALLS_1[] = {TEXT("translationStatus")};
static const struct slice TRANSLATION_CALLS_2[] = {TEXT("prepareTranslation")};
static const struct slice TRANSLATION_CALLS_3[] = {TEXT("translate")};
static const struct slice_slice_list_pair TRANSLATION_CALLS_4[] = {
    {TEXT("status"), {(void *)TRANSLATION_CALLS_1, 1, 0}},
    {TEXT("prepare"), {(void *)TRANSLATION_CALLS_2, 1, 0}},
    {TEXT("translate"), {(void *)TRANSLATION_CALLS_3, 1, 0}},
};
const struct slice_slice_list_pair_list TRANSLATION_CALLS = {(void *)TRANSLATION_CALLS_4, 3, 0};

// maps/src/schema.rs:19-27
struct slice level_prefix(enum level self) {
    switch (self) {
    case LEVEL_CAMERA:
        return CAMERA;
    case LEVEL_LAYERS:
        return OVERLAYS;
    case LEVEL_POINTS:
        return POINTS;
    case LEVEL_USER:
        return TEXT("local/@exact/maps:user:");
    case LEVEL_POINTS_AND_USER:
        return TEXT("local/@exact/maps:points-user:");
    }
    UNREACHABLE("level");
}

// maps/src/schema.rs:33-35
bool level_has_user(enum level self) {
    return self == LEVEL_USER || self == LEVEL_POINTS_AND_USER;
}

// maps/src/schema.rs:43-48
enum level level_of(const struct plan *plan) {
    struct slice extension = {};
    EACH (v, plan->views) {
        if (slice_equal(plan_str(plan, v->package), MAPS_PROVIDER)) {
            extension = plan_str(plan, v->extension);
            break;
        }
    }
    return level_from_extension(extension);
}

// maps/src/schema.rs:50-55
enum level level_from_extension(struct slice extension) {
    static const enum level levels[] = {LEVEL_POINTS_AND_USER, LEVEL_USER, LEVEL_POINTS, LEVEL_LAYERS};
    for (size_t i = 0; i < sizeof levels / sizeof *levels; i++)
        if (slice_starts(extension, level_prefix(levels[i])))
            return levels[i];
    return LEVEL_CAMERA;
}
