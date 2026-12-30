// apple/src/clock_place.rs
#include "apple.h"

// The CoreFoundation functions this file calls. They are declared here, as the Rust bindings
// declare them: the system header clashes with the engine's own names.
const void *CFTimeZoneCopyDefault(void);
const void *CFTimeZoneGetName(const void *zone);
const void *CFLocaleCopyCurrent(void);
const void *CFLocaleGetIdentifier(const void *locale);
const void *CFLocaleCopyPreferredLanguages(void);
const void *CFCalendarCopyCurrent(void);
long CFCalendarGetFirstWeekday(const void *calendar);
long CFStringGetLength(const void *text);
unsigned char CFStringGetCString(const void *text, char *buffer, long size, uint32_t encoding);
long CFArrayGetCount(const void *array);
const void *CFArrayGetValueAtIndex(const void *array, long index);
void CFRelease(const void *reference);

#if (EXACT_WALL_CLOCK || EXACT_LOCALIZED)                                                                    \
    && !((EXACT_WALL_CLOCK && EXACT_APPLE) || (EXACT_MACOS && !EXACT_CORE_PRODUCT))
struct slice_slice_pair_option clock_place_locales(struct slice identifier, ptrdiff_t weekday);
uint8_t clock_place_chosen_day(ptrdiff_t weekday, struct slice device);
#endif
#if EXACT_WALL_CLOCK || EXACT_LOCALIZED
static struct slice_slice_pair_option clock_place_regional(struct slice identifier);
static bool clock_place_valid_tag(struct slice tag);
#endif

#if EXACT_WALL_CLOCK
// clock_place.rs:6-29
void clock_place_apply(struct host_facts *facts, struct slice_slice_offset_triple arg1) {
    struct slice zone = arg1.first;
    if (zone.length && zone.length <= 64) {
        bool plain = true;
        for (uint32_t i = 0; i < zone.length && plain; i++) {
            char b = zone.at[i];
            plain = is_ascii_alphanumeric((uint8_t)b) || b == '/' || b == '_' || b == '+' || b == '-';
        }
        if (plain)
            facts->time_zone = zone;
    }
    struct slice_slice_pair_option locale_pair = clock_place_locales(arg1.second, arg1.third);
    if (locale_pair.some) {
        facts->format_locale = locale_pair.value.second;
        facts->resolved_locale = locale_pair.value.first;
        facts->locale = locale_pair.value.first;
    }
#if EXACT_LOCALIZED && EXACT_APPLE
    facts->preferred_languages = cf_languages();
#endif
}
#endif

#if EXACT_WALL_CLOCK || EXACT_LOCALIZED
// clock_place.rs:34-42
struct slice_slice_pair_option clock_place_locales(struct slice identifier, ptrdiff_t weekday) {
    struct slice_slice_pair_option regional_pair = clock_place_regional(identifier);
    if (!regional_pair.some)
        return (struct slice_slice_pair_option){};
    struct slice locale = regional_pair.value.first;
    struct slice format = regional_pair.value.second;
#if CORE_PLAN_FIRST_DAY
    uint8_t day = clock_place_chosen_day(weekday, identifier);
    format = strings_with_first_day(format, day);
#endif
    return (struct slice_slice_pair_option){true, {locale, format}};
}

// clock_place.rs:47-59
uint8_t clock_place_chosen_day(ptrdiff_t weekday, struct slice device) {
    uint8_t day;
    if (weekday == 1)
        day = 7;
    else if (weekday >= 2 && weekday <= 7)
        day = (uint8_t)(weekday - 1);
    else
        return 0;
    struct slice region = device;
    struct slice before;
    if (slice_split_once(device, TEXT("@"), &before, nullptr))
        region = before;
    region = slice_replace(region, TEXT("_"), TEXT("-"));
    if (strings_first_day_of_week(region) == day)
        return 0;
    return day;
}
#endif

#if (EXACT_APPLE && (EXACT_WALL_CLOCK || (EXACT_MACOS && !EXACT_CORE_PRODUCT))) \
    || (EXACT_HOST_APPKIT && EXACT_LOCALIZED)
// The text of a buffer of `size` bytes up to its first zero byte, copied out of the buffer. None
// without such a zero byte or when the text is not UTF-8.
static struct slice_option clock_place_c_text(const uint8_t *bytes, size_t size) {
    size_t n = 0;
    while (n < size && bytes[n])
        n++;
    if (n == size)
        return (struct slice_option){};
    struct slice text = {(const char *)bytes, (uint32_t)n};
    if (!text_is_utf8(text))
        return (struct slice_option){};
    return (struct slice_option){true, slice_copy(text)};
}
#endif

#if EXACT_HOST_APPKIT && EXACT_LOCALIZED
// The language and format the Mac settings give, as tags with `-` between parts.
struct slice_slice_pair_option clock_place_locale_pair(struct slice language, struct slice format) {
    if (!clock_place_valid_tag(language) || !clock_place_valid_tag(format))
        return (struct slice_slice_pair_option){};
    return (struct slice_slice_pair_option){
        true, {slice_replace(language, TEXT("_"), TEXT("-")), slice_replace(format, TEXT("_"), TEXT("-"))}};
}

// clock_place.rs:311-330 mac_locale
static struct slice_slice_pair_option clock_place_mac_locale(void) {
    bool exact_mac_locale(char *language, char *format, size_t size);
    uint8_t language[65] = {};
    uint8_t format[65] = {};
    // The generated function fills two equal buffers for this call. A failed or overlong sample
    // leaves the Core Foundation settings in place.
    if (!exact_mac_locale((char *)language, (char *)format, sizeof language))
        return (struct slice_slice_pair_option){};
    struct slice_option tag_language = clock_place_c_text(language, sizeof language);
    struct slice_option tag_format = clock_place_c_text(format, sizeof format);
    if (!tag_language.some || !tag_format.some)
        return (struct slice_slice_pair_option){};
    return clock_place_locale_pair(tag_language.value, tag_format.value);
}
#endif

#if EXACT_LOCALIZED && EXACT_IOS
// The 24-Hour Time setting, where it gives a region other hours than its own (hours module).
const void *CFLocaleCreate(const void *allocator, const void *identifier);
const void *CFStringCreateWithBytes(const void *allocator, const uint8_t *bytes, long length,
                                    uint32_t encoding, unsigned char external);
const void *CFDateFormatterCreateDateFormatFromTemplate(const void *allocator, const void *template,
                                                        unsigned long options, const void *locale);

// clock_place.rs:246-253
void hours_owned_drop(struct hours_owned *self) {
    if (self->value)
        CFRelease(self->value);
}

// clock_place.rs:256-259
struct hours_owned hours_current(void) {
    return (struct hours_owned){CFLocaleCopyCurrent()};
}

// clock_place.rs:261-266
struct hours_owned hours_text(struct slice s) {
    return (struct hours_owned){CFStringCreateWithBytes(nullptr, (const uint8_t *)s.at, s.length, UTF8, 0)};
}

// clock_place.rs:268-272
struct hours_owned hours_locale(struct slice tag) {
    struct hours_owned identifier = hours_text(tag);
    struct hours_owned locale = {CFLocaleCreate(nullptr, identifier.value)};
    hours_owned_drop(&identifier);
    return locale;
}

// clock_place.rs:275-292
// The `j` template asks for the hours that a locale prefers.
static struct bool_option hours_whole_day(const struct hours_owned *locale) {
    if (!locale->value)
        return (struct bool_option){};
    struct hours_owned template = hours_text(TEXT("j"));
    struct hours_owned format = {
        CFDateFormatterCreateDateFormatFromTemplate(nullptr, template.value, 0, locale->value)};
    struct slice_option hours = cf_string(format.value);
    hours_owned_drop(&format);
    hours_owned_drop(&template);
    if (!hours.some)
        return (struct bool_option){};
    return (struct bool_option){true, slice_contains(hours.value, TEXT("H"))
                                          || slice_contains(hours.value, TEXT("k"))};
}

// clock_place.rs:295-299
// The format tag of `region` with the hours of `device`, unless they are the region's own.
struct slice_option hours_forced(struct hours_owned device, struct slice region) {
    struct slice_option result = {};
    struct bool_option chosen = hours_whole_day(&device);
    if (chosen.some) {
        struct hours_owned locale = hours_locale(region);
        struct bool_option regional = hours_whole_day(&locale);
        hours_owned_drop(&locale);
        if (regional.some && regional.value != chosen.value)
            result = (struct slice_option){true, format("{}-u-hc-{}", region, chosen.value ? "h23" : "h12")};
    }
    hours_owned_drop(&device);
    return result;
}
#endif

#if EXACT_WALL_CLOCK || EXACT_LOCALIZED
// clock_place.rs:62-78
static struct slice_slice_pair_option clock_place_regional(struct slice identifier) {
#if EXACT_HOST_APPKIT && EXACT_LOCALIZED
    struct slice_slice_pair_option mac = clock_place_mac_locale();
    if (mac.some)
        return mac;
#endif
    struct slice tag = identifier;
    struct slice before;
    if (slice_split_once(identifier, TEXT("@"), &before, nullptr))
        tag = before;
    if (!clock_place_valid_tag(tag))
        return (struct slice_slice_pair_option){};
    struct slice locale = slice_replace(tag, TEXT("_"), TEXT("-"));
#if EXACT_LOCALIZED && EXACT_IOS
    if (CORE_PLAN_FORMAT_HOURS) {
        struct slice_option forced = hours_forced(hours_current(), locale);
        if (forced.some)
            return (struct slice_slice_pair_option){true, {locale, forced.value}};
    }
#endif
    return (struct slice_slice_pair_option){true, {locale, locale}};
}

// clock_place.rs:96-103
static bool clock_place_valid_tag(struct slice tag) {
    uint32_t end = 0;
    while (end < tag.length && tag.at[end] != '_' && tag.at[end] != '-')
        end++;
    struct slice language = slice_to(tag, end);
    if (tag.length > 64 || language.length < 2 || language.length > 8)
        return false;
    for (uint32_t i = 0; i < language.length; i++) {
        if (!is_ascii_letter((uint8_t)language.at[i]))
            return false;
    }
    for (uint32_t at = end; at < tag.length;) {
        uint32_t start = at + 1, stop = start;
        while (stop < tag.length && tag.at[stop] != '_' && tag.at[stop] != '-')
            stop++;
        struct slice part = slice_range(tag, start, stop);
        if (part.length < 1 || part.length > 8)
            return false;
        for (uint32_t i = 0; i < part.length; i++) {
            if (!is_ascii_alphanumeric((uint8_t)part.at[i]))
                return false;
        }
        at = stop;
    }
    return true;
}
#endif

#if ((EXACT_WALL_CLOCK && EXACT_APPLE) || (EXACT_MACOS && !EXACT_CORE_PRODUCT)) && EXACT_APPLE
// clock_place.rs:137-147
struct slice_option cf_read(const void *owner, const void *(*get)(const void *)) {
    if (!owner)
        return (struct slice_option){};
    // The accessor borrows from the owned reference until it is released.
    struct slice_option name = cf_string(get(owner));
    CFRelease(owner);
    return name;
}
#endif

#if ((EXACT_WALL_CLOCK && EXACT_APPLE) || (EXACT_MACOS && !EXACT_CORE_PRODUCT)) && EXACT_APPLE               \
    && (EXACT_WALL_CLOCK || EXACT_LOCALIZED)
// clock_place.rs:152-166
ptrdiff_t cf_first_weekday(void) {
    if (!CORE_PLAN_FIRST_DAY)
        return 0;
    const void *calendar = CFCalendarCopyCurrent();
    if (!calendar)
        return 0;
    ptrdiff_t day = CFCalendarGetFirstWeekday(calendar);
    CFRelease(calendar);
    return day;
}
#endif

#if ((EXACT_WALL_CLOCK && EXACT_APPLE) || (EXACT_MACOS && !EXACT_CORE_PRODUCT)) && EXACT_APPLE
// clock_place.rs:170-185
struct slice_option cf_string(const void *text) {
    uint8_t bytes[256] = {};
    if (!text || CFStringGetCString(text, (char *)bytes, sizeof bytes, UTF8) == 0)
        return (struct slice_option){};
    long length = CFStringGetLength(text);
    struct slice_option name = clock_place_c_text(bytes, sizeof bytes);
    if (!name.some || (long)utf16_length(name.value) != length)
        return (struct slice_option){};
    return name;
}
#endif

#if ((EXACT_WALL_CLOCK && EXACT_APPLE) || (EXACT_MACOS && !EXACT_CORE_PRODUCT)) && EXACT_APPLE               \
    && EXACT_LOCALIZED
// clock_place.rs:188-205
struct slice_list cf_languages(void) {
    struct slice_list tags = {};
    const void *list = CFLocaleCopyPreferredLanguages();
    if (list) {
        long count = CFArrayGetCount(list);
        for (long i = 0; i < count; i++) {
            struct slice_option tag = cf_string(CFArrayGetValueAtIndex(list, i));
            if (tag.some && clock_place_valid_tag(tag.value)) {
                struct slice locale = slice_replace(tag.value, TEXT("_"), TEXT("-"));
                PUSH(&tags, locale);
            }
        }
        CFRelease(list);
    }
    return tags;
}
#endif

#if ((EXACT_WALL_CLOCK && EXACT_APPLE) || (EXACT_MACOS && !EXACT_CORE_PRODUCT)) && EXACT_APPLE
// clock_place.rs:207-215
struct slice_slice_pair cf_device(void) {
    struct slice_option zone = cf_read(CFTimeZoneCopyDefault(), CFTimeZoneGetName);
    struct slice_option locale = cf_read(CFLocaleCopyCurrent(), CFLocaleGetIdentifier);
    return (struct slice_slice_pair){zone.some ? zone.value : (struct slice){},
                                     locale.some ? locale.value : (struct slice){}};
}
#endif
