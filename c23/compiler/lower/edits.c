// contract/lower/src/edits.rs
#include "lower.h"

#define LISTED TEXT("the roles: `contract vocab color`")

static struct slice_option edits_font_size_edit(struct slice text);
static struct slice_option edits_display_edit(struct slice text);
static struct slice_option edits_mix_edit(struct slice name, struct slice text);

// The bare Exact role (not a CSS system colour) whose name is `word`, in any ASCII case.
static const struct color_role *edits_bare_role(struct slice word) {
    EACH (role, GENERATED_COLOR_ROLES)
        if (!roles_is_css_system(role) && slice_equal_ignore_case(role->name, word))
            return role;
    return nullptr;
}

// The role whose name is `name`, in any ASCII case.
static const struct color_role *edits_role_named(struct slice name) {
    EACH (role, GENERATED_COLOR_ROLES)
        if (slice_equal_ignore_case(role->name, name))
            return role;
    return nullptr;
}

// The role one spelling edit away from `word`, when there is one.
static const struct color_role *edits_near_role(struct slice word) {
    struct slice_list names = {};
    EACH (role, GENERATED_COLOR_ROLES)
        PUSH(&names, role->name);
    struct slice_option near = spelling_suggestion(word, names);
    return near.some ? edits_role_named(near.value) : nullptr;
}

// Whether `s` is a non-empty run of ASCII digits.
static bool edits_digits(struct slice s) {
    if (!s.length)
        return false;
    for (uint32_t i = 0; i < s.length; i++) {
        if (!is_ascii_digit(s.at[i]))
            return false;
    }
    return true;
}

// `text` with the edit's word replaced by `with`.
static struct slice edits_replaced(const struct role_edit *self, struct slice text, struct slice with) {
    return format("{}{}{}", slice_to(text, (uint32_t)self->at.start), with,
                  slice_from(text, (uint32_t)self->at.end));
}

// `write `attr="…"`` for the text with the edit's word replaced by `with`.
static struct slice edits_write(const struct role_edit *self, struct slice attr, struct slice text,
                                struct slice with) {
    return format("write `{}=\"{}\"`", attr, edits_replaced(self, text, with));
}

// edits.rs:44-67
struct role_edit_option edits_role_hint(struct slice text, bool colour) {
    bool started = false;
    uint32_t start = 0;
    // The last step visits the end of the text as a space, so the word before it is judged too.
    for (uint32_t i = 0;;) {
        bool done = i == text.length;
        uint32_t at = i;
        uint32_t c = done ? ' ' : next_code_point(text, &i);
        if (is_whitespace(c) || c == ',' || c == '(' || c == ')') {
            if (started) {
                started = false;
                struct slice word = slice_range(text, start, at);
                if (c != '(') {
                    struct edits_fix_option fix = edits_fix(word, colour);
                    if (fix.some)
                        return (struct role_edit_option){true, {word, {start, at}, fix.value}};
                }
            }
        } else if (!started) {
            started = true;
            start = at;
        }
        if (done)
            break;
    }
    return (struct role_edit_option){};
}

// edits.rs:70-76
struct slice edits_spelled(const struct color_role *role) {
    if (roles_is_css_system(role))
        return role->name;
    return format("-exact-{}", role->name);
}

// edits.rs:78-110
struct edits_fix_option edits_fix(struct slice word, bool colour) {
    const struct color_role *bare = edits_bare_role(word);
    if (bare)
        return (struct edits_fix_option){true, {.kind = EDITS_FIX_BARE, .bare = edits_spelled(bare)}};
    if (!colour || roles_role(word).some)
        return (struct edits_fix_option){};
    struct slice lower = slice_ascii_lower(word);
    struct slice name;
    if (!slice_strip_prefix(lower, TEXT("-exact-"), &name)
        && !slice_strip_prefix(lower, TEXT("-apple-system-"), &name))
        return (struct edits_fix_option){};
    // UIKit's `system` is in the names Exact's roles keep it in (`system-red`)
    // and out of the rest (`systemGroupedBackground` is `grouped-background`).
    struct slice rest;
    struct slice bare_name = name;
    if (slice_strip_prefix(name, TEXT("system-"), &rest))
        bare_name = rest;
    if (slice_in(bare_name, "tint", "accent", "tint-color", "accent-color"))
        return (struct edits_fix_option){true, {.kind = EDITS_FIX_ACCENT}};
    if (slice_in(bare_name, "tint-background", "accent-background"))
        return (struct edits_fix_option){true, {.kind = EDITS_FIX_WASH}};
    const struct color_role *found = edits_role_named(bare_name);
    if (!found)
        found = edits_near_role(name);
    if (!found)
        found = edits_near_role(bare_name);
    if (!found)
        return (struct edits_fix_option){true, {.kind = EDITS_FIX_UNKNOWN}};
    return (struct edits_fix_option){true, {.kind = EDITS_FIX_SPELLING, .spelling = edits_spelled(found)}};
}

// edits.rs:114-117
struct role_edit role_edit_shifted(struct role_edit self, size_t offset) {
    self.at.start += offset;
    self.at.end += offset;
    return self;
}

// edits.rs:120-144
struct slice role_edit_lead(const struct role_edit *self, struct slice attr, struct slice text) {
    struct slice listed = LISTED;
    struct slice word = self->word;
    switch (self->fix.kind) {
    case EDITS_FIX_BARE:
        return format("{}: a role is spelled `-exact-<role>` ({})",
                      edits_write(self, attr, text, self->fix.bare), listed);
    case EDITS_FIX_SPELLING:
        return format("{}: `{}` is not a role ({})", edits_write(self, attr, text, self->fix.spelling), word,
                      listed);
    case EDITS_FIX_ACCENT:
        return format("{}, the accent: `{}` is not a role ({})",
                      edits_write(self, attr, text, TEXT("AccentColor")), word, listed);
    case EDITS_FIX_WASH:
        return format("{} for the full accent, or `\"{}\"` for a tinted wash: `{}` is not a role ({})",
                      edits_write(self, attr, text, TEXT("AccentColor")),
                      edits_replaced(self, text, TEXT("Highlight")), word, listed);
    case EDITS_FIX_UNKNOWN:
        return format("choose a role ({}): `{}` is not one", listed, word);
    }
    UNREACHABLE("an edit of an unknown kind");
}

// edits.rs:147-160
struct slice role_edit_clause(const struct role_edit *self) {
    struct slice listed = LISTED;
    struct slice word = self->word;
    switch (self->fix.kind) {
    case EDITS_FIX_BARE:
        return format("write `{}` for `{}`", self->fix.bare, word);
    case EDITS_FIX_SPELLING:
        return format("write `{}` for `{}`, which is not a role ({})", self->fix.spelling, word, listed);
    case EDITS_FIX_ACCENT:
        return format("write `AccentColor` for `{}`, which is not a role", word);
    case EDITS_FIX_WASH:
        return format("write `AccentColor` (the full accent) or `Highlight` (a tinted wash) for `{}`, "
                      "which is not a role",
                      word);
    case EDITS_FIX_UNKNOWN:
        return format("`{}` is not a role ({})", word, listed);
    }
    UNREACHABLE("an edit of an unknown kind");
}

// edits.rs:167-226
struct slice_option edits_value_edit(struct slice name, const struct expr *value,
                                     struct generated_style_id_list rows,
                                     const struct style_value_error *error) {
    if (value->kind != EXPR_STR)
        return (struct slice_option){};
    struct slice text = value->str.text;
    struct slice_option mix = edits_mix_edit(name, text);
    if (mix.some)
        return mix;
    if (slice_is(name, "display")) {
        struct slice_option display = edits_display_edit(text);
        if (display.some)
            return display;
    }
    if (slice_is(name, "font-size")) {
        struct slice_option size = edits_font_size_edit(text);
        if (size.some)
            return size;
    }
    if (error->kind == STYLE_VALUE_ERROR_BAD_COLOR) {
        struct role_edit_option hint = edits_role_hint(text, true);
        if (!hint.some)
            return (struct slice_option){};
        return (struct slice_option){true, role_edit_lead(&hint.value, name, text)};
    }
    if (error->kind != STYLE_VALUE_ERROR_WRONG_KIND)
        return (struct slice_option){};

    struct slice number = slice_trim(text);
    // CSS's two weight keywords, which writes too.
    int weight = 0;
    if (slice_is(number, "bold"))
        weight = 700;
    else if (slice_is(number, "normal"))
        weight = 400;
    if (weight && slice_is(name, "font-weight"))
        return (struct slice_option){true, format("write `font-weight={}`: a weight is its number here "
                                                  "(`bold` is 700, `normal` 400)",
                                                  weight)};

    struct slice unsigned_number = number;
    struct slice without_sign;
    if (slice_strip_prefix(number, TEXT("-"), &without_sign))
        unsigned_number = without_sign;
    struct slice whole = unsigned_number;
    struct slice fraction = TEXT("0");
    uint32_t dot = slice_find(unsigned_number, TEXT("."), 0);
    if (dot != NONE) {
        whole = slice_to(unsigned_number, dot);
        fraction = slice_from(unsigned_number, dot + 1);
    }
    // The edit is offered only if the row takes the number.
    if (!edits_digits(whole) || !edits_digits(fraction))
        return (struct slice_option){};
    double n;
    if (!slice_f64(number, &n))
        return (struct slice_option){};
    // Unquoted, a line-height this large is that many times the font size: the points
    // it means take a unit (`lower-line-height-multiplier`).
    if (slice_is(name, "line-height") && n >= IMPLAUSIBLE)
        return (struct slice_option){true, format("write `line-height=\"{}px\"` for {} points: a bare "
                                                  "`line-height={}` is {} times the font size, as in CSS",
                                                  number, number, number, number)};
    bool fits = true;
    EACH (row, rows) {
        struct style_props props = {};
        struct style_value number_value = {.kind = STYLE_VALUE_NUMBER, .number = n};
        struct style_value_error refusal = {};
        if (!style_props_set_dynamic(&props, *row, &number_value, &refusal)) {
            fits = false;
            break;
        }
    }
    if (!fits)
        return (struct slice_option){};
    return (struct slice_option){true,
                                 format("write `{}={}`: a number is written without quotes", name, number)};
}

// edits.rs:229-235
// Explain which operands a font calculation can resolve.
static struct slice_option edits_font_size_edit(struct slice text) {
    struct slice t = slice_ascii_lower(slice_trim(text));
    if (!slice_starts(t, TEXT("min(")) && !slice_starts(t, TEXT("max(")) && !slice_starts(t, TEXT("clamp("))
        && !slice_starts(t, TEXT("calc(")))
        return (struct slice_option){};
    return (struct slice_option){
        true, format("`font-size=\"{}\"` needs a length calculation. Use px, rem, viewport "
                     "lengths or percentages inside calc(), min(), max() and clamp(), or "
                     "cap a named text style with `min(-exact-title3, 24px)`.",
                     text)};
}

// edits.rs:239-250
// The edit for a CSS `display` that has no box here (CSS Display 3 §2): an inline box, which a
// flex item's sizing stands in for, and a list item, whose marker is not drawn.
static struct slice_option edits_display_edit(struct slice text) {
    text = slice_trim(text);
    struct slice why;
    if (slice_in(text, "inline", "inline-block"))
        why = TEXT(
            "a box here is a block, or a flex or grid item; an item of a `row` (`display=\"flex\"`) is as "
            "wide as its content, as an inline-block is, so leave `display` off there, and in block flow "
            "put the box in a `row`; a `text` inside a `text` is a run of its line");
    else if (slice_in(text, "inline-flex", "inline-grid"))
        why = TEXT(
            "write `display=\"flex\"` (or `grid`), and to size it to its content make it an item of a `row`");
    else if (slice_is(text, "list-item"))
        why = TEXT("a list here draws no marker; a bullet is a `text \"•\"` before the item's text in a row");
    else
        return (struct slice_option){};
    return (struct slice_option){
        true, format("`display=\"{}\"` is not a `display` here (block, flex, grid or none): {}", text, why)};
}

// edits.rs:256-284
// The edit for a refused value holding `color-mix()`, which no host parses: a mix of the design's
// tokens is folded by the build (a synthetic token, LLP 1121 D3), so one of colours alone is
// declared as a token, in a choice's arm or a shadow as anywhere. Only a mix that folds as that
// token is named: a mix over a token the fold refused has said why.
static struct slice_option edits_mix_edit(struct slice name, struct slice text) {
    uint32_t from = 0;
    for (;;) {
        uint32_t start = slice_find(text, TEXT("color-mix("), from);
        if (start == NONE)
            return (struct slice_option){};
        uint32_t end = NONE;
        int depth = 0;
        for (uint32_t i = start; i < text.length && end == NONE; i++) {
            if (text.at[i] == '(')
                depth++;
            else if (text.at[i] == ')' && --depth == 0)
                end = i + 1;
        }
        if (end == NONE)
            return (struct slice_option){};

        struct slice mix = slice_range(text, start, end);
        struct slice design_text = format("forma t\n\ntheme\n  mixed = {}\n", mix);
        struct design design = {};
        struct forma_diagnostic_list diagnostics = {};
        bool folds = false;
        if (syntax_parse(design_text, &design, &diagnostics)) {
            struct vocab vocab = theme_vocab();
            struct folding folding = {};
            folds = forma_check_design(design, &vocab, &folding, &diagnostics);
        }
        if (folds) {
            struct slice written = format("{}mixed{}", slice_to(text, start), slice_from(text, end));
            return (struct slice_option){
                true, format("declare the mix as a token in app.forma's `theme` (a new "
                             "app.forma's first line is `forma <name>`), `mixed = {}`, and "
                             "write `\"{}\"` for `\"{}\"` in `{}`: the build folds "
                             "`color-mix()` only over the design's tokens, as "
                             "`color-mix(in srgb, <token> 35%, transparent)`, and a mix of "
                             "colours alone is no colour a host reads",
                             mix, written, text, name)};
        }
        from = end;
    }
}
