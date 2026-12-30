// contract/lower/src/bundled/points.rs
#include "../lower.h"

// points.rs:13-46
struct lower_error_option points_refusal(struct slice what, struct slice root, struct slice value,
                                         struct syntax_span span) {
    if (slice_equal(what, COLOR)) {
        if (points_is_color(value))
            return (struct lower_error_option){};
        return (struct lower_error_option){
            .some = true,
            .value = {TEXT("contract-view-prop"),
                      format("{} `{}` is not one that every map draws. Write `AccentColor`, a color such as "
                             "`#d42e12`, or a `light-dark()` of two.",
                             COLOR, value),
                      span}};
    }
    struct slice rest;
    if (slice_strip_prefix(value, TEXT("https://"), &rest) && rest.length)
        return (struct lower_error_option){};
    bool bundled = slice_starts(value, TEXT("assets/")) && !bundled_is_outside(value);
    struct slice text = {};
    struct file_error failure;
    bool loaded = bundled && file_read_text(path_join(root, value), &text, &failure);
    struct slice message;
    if (loaded) {
        struct slice_set ids = {};
        struct slice why = {};
        if (points_read(text, &ids, &why))
            return (struct lower_error_option){};
        message = format("{} `{}`: {}.", POINTS_SOURCE, value, why);
    } else {
        message = format("{} `{}` is not a file of the app. Add a GeoJSON file under assets/ and write "
                         "\"assets/<name>\", or write an https:// address.",
                         POINTS_SOURCE, value);
    }
    return (struct lower_error_option){.some = true, .value = {TEXT("lower-asset-path"), message, span}};
}

// A hex colour: `#` and six or eight hex digits, after trimming the spaces around it.
static bool points_hex(struct slice text) {
    struct slice digits = {};
    if (!slice_strip_prefix(slice_trim(text), TEXT("#"), &digits))
        return false;
    if (digits.length != 6 && digits.length != 8)
        return false;
    for (uint32_t i = 0; i < digits.length; i++)
        if (!is_ascii_hex((unsigned char)digits.at[i]))
            return false;
    return true;
}

// points.rs:48-59
bool points_is_color(struct slice text) {
    struct slice lower = slice_ascii_lower(text);
    struct slice rest = {}, body = {}, light = {}, dark = {};
    bool pair = slice_strip_prefix(lower, TEXT("light-dark("), &rest)
                && slice_strip_suffix(rest, TEXT(")"), &body)
                && slice_split_once(body, TEXT(","), &light, &dark);
    bool single =
        slice_starts(lower, TEXT("#")) && points_hex(lower) && slice_equal(lower, slice_trim(lower));
    return slice_equal(lower, TEXT("accentcolor")) || single
           || (pair && points_hex(light) && points_hex(dark));
}

// The coordinate on `axis` is a number whose size is at most `limit`.
static bool points_within(const struct json *coordinates, size_t axis, double limit) {
    const struct json *degrees = json_at(coordinates, axis);
    double value = 0;
    return degrees && json_is_f64(degrees, &value) && fabs(value) <= limit;
}

// points.rs:63-100
bool points_read(struct slice text, struct slice_set *out, struct slice *error) {
    struct json file = {};
    struct slice parse_error = {};
    if (!json_parse(text, &file, &parse_error)) {
        *error = TEXT("This is no JSON file");
        return false;
    }
    struct json features_value = json_member(&file, TEXT("features"));
    struct json_list *features = json_is_array(&features_value);
    if (!features || !json_equal(json_member(&file, TEXT("type")), json_text(TEXT("FeatureCollection")))) {
        *error = TEXT("Use a GeoJSON FeatureCollection of points");
        return false;
    }
    struct slice_set ids = {};
    EACH (feature, *features) {
        uint32_t index = (uint32_t)(feature - features->at);
        struct slice at = format("Feature {}", index + 1);
        struct json geometry = json_member(feature, TEXT("geometry"));
        if (!json_equal(json_member(feature, TEXT("type")), json_text(TEXT("Feature")))
            || !json_equal(json_member(&geometry, TEXT("type")), json_text(TEXT("Point")))) {
            *error = format("{} is no point", at);
            return false;
        }
        struct json coordinates = json_member(&geometry, TEXT("coordinates"));
        if (!points_within(&coordinates, 0, 180.) || !points_within(&coordinates, 1, 90.)) {
            *error = format("{} needs coordinates in degrees, the longitude first", at);
            return false;
        }
        struct json id_value = json_member(feature, TEXT("id"));
        struct slice id = {};
        bool has_id = false;
        double number = 0;
        if (id_value.kind == JSON_STRING && slice_trim(id_value.string).length) {
            id = id_value.string;
            has_id = true;
        } else if (json_is_f64(&id_value, &number) && number == trunc(number)
                   && fabs(number) < 9007199254740992.) {
            id = format("{}", (int64_t)number);
            has_id = true;
        }
        if (!has_id || !slice_set_add(&ids, id)) {
            *error = format("{} needs an id of its own beside its geometry, a text or a whole number", at);
            return false;
        }
    }
    *out = ids;
    return true;
}
