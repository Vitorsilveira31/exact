// grants/src/presence.rs
#include "grants.h"

static const enum presence_policy PRESENCE_POLICY_ALL_1[] = {
    PRESENCE_POLICY_USER_PRESENCE,
    PRESENCE_POLICY_BIOMETRY_ANY,
    PRESENCE_POLICY_BIOMETRY_CURRENT_SET,
    PRESENCE_POLICY_DEVICE_CREDENTIAL,
};
const struct presence_policy_list PRESENCE_POLICY_ALL = {(void *)PRESENCE_POLICY_ALL_1, 4, 0};
static const struct slice PLATFORM_WORDS_1[] = {
    TEXT("apple.accessible=whenPasscodeSetThisDeviceOnly"),
    TEXT("apple.accessible=whenUnlockedThisDeviceOnly"),
    TEXT("apple.orWatch"),
    TEXT("apple.orCompanion"),
    TEXT("android.strongBox"),
};
const struct slice_list PLATFORM_WORDS = {(void *)PLATFORM_WORDS_1, 5, 0};

// The word of a presence line's key: the text before its first `=`, or the whole word.
static struct slice presence_key(struct slice word) {
    struct slice before = {};
    if (!slice_split_once(word, TEXT("="), &before, nullptr))
        return word;
    return before;
}

// presence.rs:40-47
struct slice presence_policy_word(enum presence_policy self) {
    switch (self) {
    case PRESENCE_POLICY_USER_PRESENCE:
        return TEXT("user-presence");
    case PRESENCE_POLICY_BIOMETRY_ANY:
        return TEXT("biometry-any");
    case PRESENCE_POLICY_BIOMETRY_CURRENT_SET:
        return TEXT("biometry-current-set");
    case PRESENCE_POLICY_DEVICE_CREDENTIAL:
        return TEXT("device-credential");
    }
    UNREACHABLE("presence policy");
}

// presence.rs:50-52
struct presence_policy_option presence_policy_from_word(struct slice word) {
    EACH (policy, PRESENCE_POLICY_ALL)
        if (slice_equal(presence_policy_word(*policy), word))
            return (struct presence_policy_option){true, *policy};
    return (struct presence_policy_option){};
}

// presence.rs:103-147
bool presence_words(struct slice_list words, struct presence_option *out, struct slice *error) {
    if (!words.count) {
        *out = (struct presence_option){};
        return true;
    }
    struct slice first = words.at[0];
    struct presence_policy_option policy = presence_policy_from_word(first);
    if (!policy.some) {
        struct slice why = {};
        if (slice_is(first, "optional"))
            why = TEXT("`optional` needs a presence policy before it");
        else if (slice_list_has(PLATFORM_WORDS, first))
            why = format("`{}`: a platform word needs a presence policy before it", first);
        else
            why = format("`{}` is not a presence policy", first);
        struct slice_list policies = {};
        EACH (p, PRESENCE_POLICY_ALL)
            PUSH(&policies, presence_policy_word(*p));
        *error = format("grant-policy-unknown: {}; write one of {} after the name, then `optional`, then "
                        "platform words",
                        why, slice_join(policies, TEXT(", ")));
        return false;
    }
    bool optional = false;
    struct slice_list platform = {};
    for (uint32_t i = 1; i < words.count; i++) {
        struct slice word = words.at[i];
        if (slice_is(word, "optional") && !optional && platform.count == 0) {
            optional = true;
        } else if (slice_list_has(PLATFORM_WORDS, word)) {
            struct slice key = presence_key(word);
            EACH (kept, platform)
                if (slice_equal(presence_key(*kept), key)) {
                    *error = format("grant-policy-unknown: `{}` is written twice", key);
                    return false;
                }
            PUSH(&platform, word);
        } else if (slice_is(word, "optional") || presence_policy_from_word(word).some) {
            *error = format("grant-policy-unknown: `{}` is out of order: one policy, then `optional`, then "
                            "platform words",
                            word);
            return false;
        } else {
            *error = format("grant-policy-unknown: `{}` is not a presence word ({})", word,
                            slice_join(PLATFORM_WORDS, TEXT(", ")));
            return false;
        }
    }
    *out = (struct presence_option){true, {policy.value, optional, platform}};
    return true;
}
