// engine/stdlib/src/locale.rs
#include "stdlib.h"

// A subtag of one to eight ASCII letters or digits.
static bool locale_subtag(struct slice part) {
    if (part.length < 1 || part.length > 8)
        return false;
    for (uint32_t i = 0; i < part.length; i++)
        if (!is_ascii_alphanumeric(part.at[i]))
            return false;
    return true;
}

static bool locale_single(void *context, struct slice part) {
    (void)context;
    return part.length == 1;
}

static bool locale_pair(void *context, struct slice part) {
    (void)context;
    return part.length == 2;
}

// A key of `t`'s fields: a letter, then a digit.
static bool locale_is_field_key(struct slice part) {
    return part.length == 2 && is_ascii_letter(part.at[0]) && is_ascii_digit(part.at[1]);
}

static bool locale_field_starts(void *context, struct slice part) {
    (void)context;
    return locale_is_field_key(part);
}

// Orders runs by their first part.
static int locale_run_order(const void *a, const void *b) {
    const struct slice_list *x = a, *y = b;
    return slice_order(&x->at[0], &y->at[0]);
}

// The part at `*at` when it `fits`, which moves `*at` past it.
static struct size_option locale_take(struct slice_list parts, uint32_t *at,
                                      bool (*fits)(struct slice part)) {
    if (*at >= parts.count || !fits(parts.at[*at]))
        return (struct size_option){};
    struct size_option found = {true, *at};
    (*at)++;
    return found;
}

static bool locale_script_fits(struct slice part) {
    return part.length == 4 && locale_letters(part);
}

static bool locale_digits(struct slice part) {
    for (uint32_t i = 0; i < part.length; i++)
        if (!is_ascii_digit(part.at[i]))
            return false;
    return true;
}

static bool locale_region_fits(struct slice part) {
    if (part.length == 2)
        return locale_letters(part);
    return part.length == 3 && locale_digits(part);
}

static bool locale_variant_fits(struct slice part) {
    return part.length > 4 || (part.length == 4 && is_ascii_digit(part.at[0]));
}

// locale.rs:7-59
struct slice_option locale_canonical(struct slice tag) {
    struct slice lower = slice_ascii_lower(tag);
    struct slice_list parts = slice_split(lower, TEXT("-"));
    EACH (part, parts)
        if (!locale_subtag(*part))
            return (struct slice_option){};
    // What follows `x` is the writer's own. It stays last and as it is.
    uint32_t own = 0;
    while (own < parts.count && !slice_is(parts.at[own], "x"))
        own++;
    struct slice_list head = SUBLIST(parts, 0, own);
    struct slice_list private = SUBLIST(parts, own, parts.count);
    if (private.count == 1)
        return (struct slice_option){};
    uint32_t end = 0;
    while (end < head.count && head.at[end].length != 1)
        end++;
    struct slice_list_size_option_size_option_triple_option language = locale_language(SUBLIST(head, 0, end));
    if (!language.some)
        return (struct slice_option){};
    struct slice_list name = language.value.first;
    struct size_option script = language.value.second;
    struct size_option region = language.value.third;
    struct slice_list_list extensions = locale_runs(SUBLIST(head, end, head.count), locale_single, nullptr);
    SORT(&extensions, locale_run_order);
    for (uint32_t i = 1; i < extensions.count; i++)
        if (slice_equal(extensions.at[i - 1].at[0], extensions.at[i].at[0]))
            return (struct slice_option){};

    struct builder b = {};
    for (uint32_t i = 0; i < name.count; i++) {
        if (i > 0)
            put_byte(&b, '-');
        struct slice part = name.at[i];
        if (region.some && region.value == i) {
            put(&b, slice_ascii_upper(part));
        } else if (script.some && script.value == i) {
            put(&b, slice_ascii_upper(slice_to(part, 1)));
            put(&b, slice_from(part, 1));
        } else {
            put(&b, part);
        }
    }
    EACH (run, extensions) {
        struct slice kind = run->at[0];
        if (run->count == 1)
            return (struct slice_option){};
        struct slice_list body = SUBLIST(*run, 1, run->count);
        struct slice_list values = body;
        if (slice_is(kind, "u")) {
            struct slice_list_option unicode_body = locale_unicode(body);
            if (!unicode_body.some)
                return (struct slice_option){};
            values = unicode_body.value;
        } else if (slice_is(kind, "t")) {
            struct slice_list_option transformed_body = locale_transformed(body);
            if (!transformed_body.some)
                return (struct slice_option){};
            values = transformed_body.value;
        }
        locale_append(&b, LIST_OF(struct slice_list, kind));
        locale_append(&b, values);
    }
    locale_append(&b, private);
    return (struct slice_option){true, built(&b)};
}

// locale.rs:61-66
void locale_append(struct builder *out, struct slice_list parts) {
    EACH (part, parts) {
        put_byte(out, '-');
        put(out, *part);
    }
}

// locale.rs:69-80
struct slice_list_list locale_runs(struct slice_list parts, bool (*starts)(void *context, struct slice),
                                   void *context) {
    struct slice_list_list out = {};
    EACH (part, parts) {
        if (starts(context, *part))
            PUSH(&out, {});
        if (out.count)
            PUSH(&out.at[out.count - 1], *part);
    }
    return out;
}

// locale.rs:82-84
bool locale_letters(struct slice part) {
    for (uint32_t i = 0; i < part.length; i++)
        if (!is_ascii_letter(part.at[i]))
            return false;
    return true;
}

// locale.rs:89-115
struct slice_list_size_option_size_option_triple_option locale_language(struct slice_list parts) {
    if (!parts.count)
        return (struct slice_list_size_option_size_option_triple_option){};
    struct slice first = parts.at[0];
    if (!locale_letters(first) || first.length == 1 || first.length == 4)
        return (struct slice_list_size_option_size_option_triple_option){};
    uint32_t at = 1;
    struct size_option script = locale_take(parts, &at, locale_script_fits);
    struct size_option region = locale_take(parts, &at, locale_region_fits);
    struct slice_list out = slice_list_clone(parts);
    struct slice_list variants = SUBLIST(out, at, out.count);
    SORT(&variants, slice_order);
    for (uint32_t i = 1; i < variants.count; i++)
        if (slice_equal(variants.at[i - 1], variants.at[i]))
            return (struct slice_list_size_option_size_option_triple_option){};
    for (uint32_t i = 0; i < variants.count; i++)
        if (!locale_variant_fits(variants.at[i]))
            return (struct slice_list_size_option_size_option_triple_option){};
    return (struct slice_list_size_option_size_option_triple_option){true, {out, script, region}};
}

// locale.rs:119-135
struct slice_list_option locale_unicode(struct slice_list body) {
    uint32_t end = 0;
    while (end < body.count && body.at[end].length != 2)
        end++;
    struct slice_list out = slice_list_clone(SUBLIST(body, 0, end));
    SORT(&out, slice_order);
    DEDUP(&out, slice_order);
    struct slice_list_list keywords = locale_runs(SUBLIST(body, end, body.count), locale_pair, nullptr);
    SORT(&keywords, locale_run_order);
    DEDUP(&keywords, locale_run_order);
    EACH (run, keywords) {
        if (!is_ascii_letter(run->at[0].at[1]))
            return (struct slice_list_option){};
        bool bare = run->count == 2 && slice_is(run->at[1], "true");
        struct slice_list values = bare ? SUBLIST(*run, 0, 1) : *run;
        EXTEND(&out, values);
    }
    return (struct slice_list_option){true, out};
}

// locale.rs:138-157
struct slice_list_option locale_transformed(struct slice_list body) {
    uint32_t end = 0;
    while (end < body.count && !locale_is_field_key(body.at[end]))
        end++;
    struct slice_list out = {};
    if (end) {
        struct slice_list_size_option_size_option_triple_option language =
            locale_language(SUBLIST(body, 0, end));
        if (!language.some)
            return (struct slice_list_option){};
        out = language.value.first;
    }
    struct slice_list_list fields = locale_runs(SUBLIST(body, end, body.count), locale_field_starts, nullptr);
    SORT(&fields, locale_run_order);
    EACH (run, fields) {
        if (run->count == 1)
            return (struct slice_list_option){};
        for (uint32_t i = 1; i < run->count; i++)
            if (run->at[i].length < 3)
                return (struct slice_list_option){};
        EXTEND(&out, *run);
    }
    return (struct slice_list_option){true, out};
}
