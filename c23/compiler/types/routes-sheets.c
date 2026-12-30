// contract/types/src/routes_sheets.rs
#include "types.h"

static bool sheets_has_fallback(const struct route_decl *row) {
    EACH (f, row->fields)
        if (slice_is(f->name, "detents"))
            return true;
    return false;
}

static bool sheets_has_form_sizing(const struct route_decl *row) {
    EACH (f, row->fields)
        if (slice_is(f->name, "sizing") && f->value.kind == EXPR_STR && slice_is(f->value.str.text, "form"))
            return true;
    return false;
}

static bool sheets_modal(const struct route_decl *row) {
    return row->presentation.some && slice_in(row->presentation.value, "modal", "modal-on-compact");
}

// Whether each declared detent list has `stop` exactly once.
static bool sheets_stop_once(const struct route_decl *row, struct slice stop) {
    EACH (f, row->fields) {
        bool detents = slice_is(f->name, "detents") || slice_equal(f->name, ANDROID_DETENTS);
        if (!detents || f->value.kind != EXPR_STR)
            continue;
        uint32_t count = 0;
        struct slice_list words = sheets_stops(f->value.str.text);
        EACH (word, words)
            if (slice_equal(*word, stop))
                count++;
        if (count != 1)
            return false;
    }
    return true;
}

static bool sheets_valid_detent(struct slice w) {
    double h = 0, p = 0;
    if (slice_in(w, "large", "medium", "fit-content") || (slice_f64(w, &h) && isfinite(h) && h > 0.0))
        return true;
    struct slice number;
    if (!slice_strip_suffix(w, TEXT("%"), &number))
        return false;
    return slice_f64(number, &p) && isfinite(p) && p > 0.0 && p <= 100.0;
}

// routes_sheets.rs:3-144
bool sheets_check(const struct route_decl *row, struct type_error *error) {
    EACH (field, row->fields) {
        struct slice name = field->name;
        if (slice_is(name, "width") && !row->split) {
            if (!sheets_has_form_sizing(row))
                return sink_err(
                    TEXT("route-split-field"),
                    format("`width` needs a split or a modal with `sizing=\"form\"` (route `{}`)", row->name),
                    field->span, error);
            bool positive = field->value.kind == EXPR_NUMBER && isfinite(field->value.number.value)
                            && field->value.number.value > 0.0;
            if (!positive)
                return sink_err(TEXT("route-sizing"),
                                TEXT("Use a positive number literal for form `width` or omit it."),
                                field->span, error);
        }
        bool boolean = slice_in(name, "edgeAttached", "scrollExpands", "widthFollowsPreferredContentSize");
        if (boolean || slice_is(name, "undimmed")) {
            bool valid = false;
            if (field->value.kind == EXPR_BOOL)
                valid = boolean;
            else if (field->value.kind == EXPR_STR && !boolean && field->value.str.text.length)
                valid = sheets_has_fallback(row) && sheets_stop_once(row, field->value.str.text);
            if (!valid || row->notfound || row->split || !sheets_modal(row)) {
                const char *value =
                    boolean ? "a boolean" : "a stop that occurs exactly once in each declared detent list";
                return sink_err(TEXT("route-sheet-options"),
                                format("use {} for `{}` on a modal or modal-on-compact route (route `{}`)",
                                       value, name, row->name),
                                field->span, error);
            }
        }
        if (slice_is(name, "sizing")) {
            bool form_or_page =
                field->value.kind == EXPR_STR && slice_in(field->value.str.text, "form", "page");
            if (row->notfound || row->split || !sheets_modal(row) || !form_or_page)
                return sink_err(TEXT("route-sizing"),
                                format("use one `sizing=\"form\"` or `sizing=\"page\"` on a modal or "
                                       "modal-on-compact route (route `{}`)",
                                       row->name),
                                field->span, error);
        }
        bool detents = slice_is(name, "detents") || slice_equal(name, ANDROID_DETENTS);
        if (detents) {
            bool is_modal = row->presentation.some
                            && slice_in(row->presentation.value, "modal", "modal-on-compact", "inspector");
            if (row->notfound || row->split || !is_modal)
                return sink_err(TEXT("route-detents"),
                                format("`{}=` belongs only on a `modal` or `modal-on-compact` route or an "
                                       "adaptive inspector (route `{}`)",
                                       name, row->name),
                                field->span, error);
            if (slice_equal(name, ANDROID_DETENTS) && !sheets_has_fallback(row))
                return sink_err(
                    TEXT("route-detents"),
                    format("Add a `detents=` fallback beside `{}=` on route `{}`", name, row->name),
                    field->span, error);
            if (field->value.kind != EXPR_STR)
                return sink_err(TEXT("route-detents"),
                                format("`{}=` on route `{}` must be a string literal (e.g. \"medium,large\")",
                                       name, row->name),
                                field->span, error);
            struct slice raw = field->value.str.text;
            struct slice_list words = sheets_stops(raw);
            bool valid = words.count > 0;
            for (uint32_t i = 0; valid && i < words.count; i++)
                valid = sheets_valid_detent(words.at[i]);
            if (!valid)
                return sink_err(
                    TEXT("route-detents"),
                    format(
                        "Invalid `{}=\"{}\"` on route `{}`. Use `medium`, `large`, `fit-content`, a finite "
                        "positive height, or a percentage above 0% and at most 100%.",
                        name, raw, row->name),
                    field->span, error);
        }
    }
    return true;
}

// routes_sheets.rs:146-149
struct slice_list sheets_stops(struct slice raw) {
    struct slice_list out = {};
    uint32_t start = 0;
    for (uint32_t i = 0; i <= raw.length; i++) {
        bool split = i == raw.length || raw.at[i] == ',' || is_ascii_space(raw.at[i]);
        if (!split)
            continue;
        if (i > start)
            PUSH(&out, slice_range(raw, start, i));
        start = i + 1;
    }
    return out;
}
