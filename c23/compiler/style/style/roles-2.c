// kernel/style/src/style/roles.rs
#include "../style.h"

enum : size_t { PLATFORM_CAP = 1024 };
static thread_local struct platform_color_shared_list PLATFORM = {};

// roles.rs:617-620
uint8_t roles_accent(void) {
    static thread_local struct u8_option id;
    static thread_local bool resolved;
    if (!resolved) {
        id = roles_role(TEXT("AccentColor"));
        resolved = true;
    }
    return id.some ? id.value : UINT8_MAX;
}

// roles.rs:624-634
struct color_value_option roles_overridden(uint8_t id) {
    struct roles *roles = session_bound();
    if (!roles || roles_is_empty(roles))
        return (struct color_value_option){};
    // One step: an override naming another overridden role reads that one's.
    struct color_value_option found = roles_find(roles, id);
    if (!found.some || found.value.kind != COLOR_VALUE_ROLE)
        return found;
    uint8_t next = found.value.role;
    struct color_value_option target = roles_find(roles, next);
    if (target.some)
        return target;
    return (struct color_value_option){true, (struct color_value){.kind = COLOR_VALUE_ROLE, .role = next}};
}

// roles.rs:643-645
struct platform_color *roles_platform(uint16_t id) {
    return id < PLATFORM.count ? PLATFORM.at[id] : nullptr;
}

// roles.rs:652-663
static bool is_asset_mark(uint32_t c) {
    return c == '_' || c == '-' || c == '.' || c == '/' || c == ' ';
}

bool roles_native_name_ok(struct slice name) {
    struct slice asset;
    if (slice_strip_prefix(name, TEXT("named:"), &asset)) {
        if (!asset.length)
            return false;
        for (uint32_t i = 0; i < asset.length;) {
            uint32_t c = next_code_point(asset, &i);
            if (!is_ascii_alphanumeric(c) && !is_asset_mark(c))
                return false;
        }
        return true;
    }
    if (name.length <= 5 || !slice_ends(name, TEXT("Color")) || name.at[0] < 'a' || name.at[0] > 'z')
        return false;
    for (uint32_t i = 0; i < name.length;) {
        if (!is_ascii_alphanumeric(next_code_point(name, &i)))
            return false;
    }
    return true;
}

// The text before the first whitespace character, and the text after it (`split_once`).
static bool split_at_whitespace(struct slice text, struct slice *before, struct slice *after) {
    for (uint32_t i = 0; i < text.length;) {
        uint32_t at = i;
        if (is_whitespace(next_code_point(text, &i))) {
            *before = slice_range(text, 0, at);
            *after = slice_from(text, i);
            return true;
        }
    }
    return false;
}

// Whether a web colour has a character that would end its declaration or block.
static bool has_web_break(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++) {
        if (text.at[i] == '{' || text.at[i] == '}' || text.at[i] == ';')
            return true;
    }
    return false;
}

// roles.rs:697-764
struct color_value_option roles_parse_platform(struct slice text) {
    struct slice body = {}, inner = {};
    if (!slice_strip_prefix(slice_trim(text), TEXT("-exact-platform-color("), &body)
        || !slice_strip_suffix(body, TEXT(")"), &inner))
        return (struct color_value_option){};
    struct slice parts[3] = {};
    uint32_t nparts = 0;
    int32_t depth = 0;
    uint32_t start = 0;
    for (uint32_t i = 0; i < inner.length;) {
        uint32_t at = i, c = next_code_point(inner, &i);
        if (c == '(') {
            depth++;
        } else if (c == ')') {
            depth--;
        } else if (c == ',' && depth == 0) {
            if (nparts == 3)
                return (struct color_value_option){};
            parts[nparts++] = slice_trim(slice_range(inner, start, at));
            start = i;
        }
    }
    struct slice fallback_text = slice_trim(slice_from(inner, start));
    struct color_value_option fallback = color_value_parse_pair(fallback_text);
    if (!fallback.some) {
        struct style_color_option color = style_color_parse(fallback_text);
        if (!color.some)
            return (struct color_value_option){};
        fallback = (struct color_value_option){true, {.kind = COLOR_VALUE_FIXED, .fixed = color.value}};
    }
    struct slice_option ios = {}, macos = {}, web = {};
    for (uint32_t p = 0; p < nparts; p++) {
        struct slice platform = {}, name = {};
        if (!split_at_whitespace(parts[p], &platform, &name))
            return (struct color_value_option){};
        name = slice_trim(name);
        struct slice_option *slot;
        if (slice_is(platform, "ios") && roles_native_name_ok(name))
            slot = &ios;
        else if (slice_is(platform, "macos") && roles_native_name_ok(name))
            slot = &macos;
        else if (slice_is(platform, "web") && name.length && !has_web_break(name))
            slot = &web;
        else
            return (struct color_value_option){};
        if (slot->some)
            return (struct color_value_option){};
        *slot = (struct slice_option){true, name};
    }
    struct builder canonical = {};
    const struct slice platforms[] = {TEXT("ios"), TEXT("macos"), TEXT("web")};
    struct slice_option names[] = {ios, macos, web};
    put(&canonical, TEXT("-exact-platform-color("));
    for (uint32_t p = 0; p < 3; p++) {
        if (names[p].some) {
            put(&canonical, platforms[p]);
            put_byte(&canonical, ' ');
            put(&canonical, names[p].value);
            put(&canonical, TEXT(", "));
        }
    }
    gradient_color_css(&canonical, fallback.value);
    put_byte(&canonical, ')');
    struct slice written = built(&canonical);
    for (uint32_t i = 0; i < PLATFORM.count; i++) {
        if (slice_equal(PLATFORM.at[i]->text, written))
            return (struct color_value_option){true, {.kind = COLOR_VALUE_PLATFORM, .platform = (uint16_t)i}};
    }
    if (PLATFORM.count >= PLATFORM_CAP)
        return (struct color_value_option){true, fallback.value};
    if (!PLATFORM.at)
        clear_at_end(&PLATFORM, sizeof PLATFORM);
    struct platform_color entry = {
        .ios = ios,
        .macos = macos,
        .web = web,
        .fallback = fallback.value,
        .text = written,
    };
    PUSH(&PLATFORM, BOX(entry));
    return (struct color_value_option){
        true,
        {.kind = COLOR_VALUE_PLATFORM, .platform = (uint16_t)(PLATFORM.count - 1)},
    };
}

// roles.rs:782-858
static void reference_role_css(struct builder *out, uint8_t id, enum color_text mode) {
    const struct color_role *r = roles_role_of(id);
    if (!r) {
        put(out, TEXT("transparent"));
        return;
    }
    // @ref LLP 1095 D4 — a role the theme replaces crosses as what replaces it, on the wire and in CSS.
    // The browser's accent roles read `--exact-accent` first, so a
    // page's own still wins; the theme's colour is what they fall
    // back to.
    bool accent = mode == COLOR_TEXT_CSS && roles_web_accent(r);
    struct color_value_option over = roles_overridden(id);
    // The page's `--exact-accent` is the theme's (theme_css), so
    // an accent role keeps reading it, an authored one first.
    if (accent || roles_tint(id)) {
        // Read in place below.
    } else if (over.some && over.value.kind == COLOR_VALUE_ROLE && over.value.role != id) {
        reference_role_css(out, over.value.role, mode);
        return;
    } else if (over.some && over.value.kind != COLOR_VALUE_ROLE && mode == COLOR_TEXT_CSS
               && LIVE_PROPERTIES) {
        put(out, TEXT("var("));
        roles_write_theme_property(out, r);
        put(out, TEXT(", "));
        gradient_color_text(out, over.value, mode);
        put_byte(out, ')');
        return;
    } else if (over.some && over.value.kind != COLOR_VALUE_ROLE) {
        gradient_color_text(out, over.value, mode);
        return;
    }
    if (accent) {
        bool named = !slice_is(r->name, "AccentColor");
        if (named) {
            // An Exact role's name is lower case already.
            put(out, TEXT("var(--exact-"));
            put(out, slice_ascii_lower(r->name));
            put(out, TEXT(", "));
        }
        put(out, TEXT("var(--exact-accent, "));
        if (slice_in(r->name, "LinkText", "link"))
            gradient_color_css(out, roles_role_pair(id, ROLES_COLUMN_NEUTRAL));
        else
            put(out, TEXT("AccentColor"));
        put_byte(out, ')');
        if (named)
            put_byte(out, ')');
    } else if (mode == COLOR_TEXT_CSS && slice_is(r->name, "AccentColorText")) {
        // The ink on the accent is the web's filled button's: black or
        // white by the accent's lightness (`neutral.css`), where the
        // browser's keyword is white on any accent.
        put(out, TEXT("var(--exact-accent-text, AccentColorText)"));
    } else if (roles_is_css_system(r)) {
        put(out, r->name);
    } else {
        put(out, TEXT("var(--exact-"));
        put(out, r->name);
        put(out, TEXT(", "));
        gradient_color_css(out, roles_role_fallback(id));
        put_byte(out, ')');
    }
}

void roles_reference_css(struct builder *out, struct color_value c, enum color_text mode) {
    switch (c.kind) {
    case COLOR_VALUE_ROLE:
        reference_role_css(out, c.role, mode);
        return;
    case COLOR_VALUE_PLATFORM: {
        struct platform_color *p = roles_platform(c.platform);
        if (!p)
            put(out, TEXT("transparent"));
        else if (mode == COLOR_TEXT_WIRE)
            put(out, p->text);
        else if (p->web.some)
            put(out, p->web.value);
        else
            gradient_color_css(out, p->fallback);
        return;
    }
    default:
        gradient_color_css(out, c);
        return;
    }
}

// roles.rs:864-886
struct color_value color_value_fallback(struct color_value self) {
    const struct color_value transparent = {.kind = COLOR_VALUE_FIXED, .fixed = STYLE_COLOR_TRANSPARENT};
    switch (self.kind) {
    case COLOR_VALUE_ROLE: {
        struct color_value_option over = roles_overridden(self.role);
        if (!over.some)
            return roles_role_fallback(self.role);
        if (over.value.kind == COLOR_VALUE_ROLE)
            return roles_role_fallback(over.value.role);
        return color_value_fallback(over.value);
    }
    case COLOR_VALUE_PLATFORM: {
        struct platform_color *p = roles_platform(self.platform);
        return p ? p->fallback : transparent;
    }
    case COLOR_VALUE_WIDE: {
        struct wide_value *w = wide(self.wide);
        return w ? wide_value_fallback(w) : transparent;
    }
    case COLOR_VALUE_PROFILED:
        return transparent;
    case COLOR_VALUE_MOVING: {
        struct f64_x3_f64_pair_option moving = color_value_moving_linear(self);
        struct f64_x3_f64_pair pair = moving.some ? moving.value : (struct f64_x3_f64_pair){};
        return (struct color_value){
            .kind = COLOR_VALUE_FIXED,
            .fixed = style_color_from_linear_srgb(pair.first, pair.second),
        };
    }
    default:
        return self;
    }
}
