// kernel/style/src/style/roles.rs
#include "../style.h"

static thread_local bool NEUTRAL = false;
static thread_local struct u8_u16_bool_triple_style_color_map REPORTED = {};

static struct slice_option roles_strip_prefix_ascii_ci(struct slice text, struct slice prefix);
static bool roles_eq_ascii_no_ws(struct slice text, struct slice target);
static struct u8_option roles_role_flat(struct slice text);
static struct u8_u16_pair_option roles_reference_key(struct color_value c);

// roles.rs:13-17
static struct slice_option roles_strip_prefix_ascii_ci(struct slice text, struct slice prefix) {
    if (text.length < prefix.length || !slice_is_boundary(text, prefix.length))
        return (struct slice_option){};
    if (!slice_equal_ignore_case(slice_to(text, prefix.length), prefix))
        return (struct slice_option){};
    return (struct slice_option){true, slice_from(text, prefix.length)};
}

// roles.rs:19-30
static bool roles_eq_ascii_no_ws(struct slice text, struct slice target) {
    uint32_t at = 0;
    for (uint32_t i = 0; i < target.length; i++) {
        uint32_t c = 0;
        do {
            if (at == text.length)
                return false;
            c = next_code_point(text, &at);
        } while (is_whitespace(c));
        if (c >= 0x80 || !slice_equal_ignore_case(character_text(c), slice_range(target, i, i + 1)))
            return false;
    }
    while (at < text.length)
        if (!is_whitespace(next_code_point(text, &at)))
            return false;
    return true;
}

// roles.rs:32-54
static struct u8_option roles_role_flat(struct slice text) {
    text = slice_trim(text);
    struct slice_option var = roles_strip_prefix_ascii_ci(text, TEXT("var(--exact-"));
    struct slice_option exact = {};
    if (var.some) {
        uint32_t end = 0;
        while (end < var.value.length && var.value.at[end] != ',' && var.value.at[end] != ')')
            end++;
        if (end == var.value.length)
            return (struct u8_option){};
        exact = (struct slice_option){true, slice_to(var.value, end)};
    } else {
        exact = roles_strip_prefix_ascii_ci(text, TEXT("-exact-"));
    }
    for (uint32_t i = 0; i < GENERATED_COLOR_ROLES.count; i++) {
        const struct color_role *r = &GENERATED_COLOR_ROLES.at[i];
        bool matched;
        if (exact.some) {
            matched = slice_equal_ignore_case(r->name, exact.value)
                      && (!roles_is_css_system(r) || (var.some && roles_web_accent(r)));
        } else {
            matched = (slice_equal_ignore_case(r->name, text) && roles_is_css_system(r))
                      || (r->alias.length && slice_equal_ignore_case(r->alias, text));
        }
        if (matched) {
            if (i > UINT8_MAX)
                return (struct u8_option){};
            return (struct u8_option){true, (uint8_t)i};
        }
    }
    return (struct u8_option){};
}

// roles.rs:61-75
struct u8_option roles_role(struct slice text) {
    text = slice_trim(text);
    // The tint as the web writes it, `var(--exact-accent, <name>)`, reads back as the named role
    // (`reference_css`).
    struct slice_option rest = roles_strip_prefix_ascii_ci(text, TEXT("var(--exact-accent,"));
    struct slice name;
    if (rest.some && slice_strip_suffix(rest.value, TEXT(")"), &name)) {
        struct u8_option id = roles_role_flat(name);
        const struct color_role *role = id.some ? roles_role_of(id.value) : nullptr;
        return role && roles_web_accent(role) ? id : (struct u8_option){};
    }
    // The ink on the accent as the web writes it (`reference_css`).
    if (roles_eq_ascii_no_ws(text, TEXT("var(--exact-accent-text,accentcolortext)")))
        return roles_role_flat(TEXT("AccentColorText"));
    return roles_role_flat(text);
}

// roles.rs:81-83
const struct color_role *roles_role_of(uint8_t id) {
    if (id < GENERATED_COLOR_ROLES.count)
        return &GENERATED_COLOR_ROLES.at[id];
    return nullptr;
}

// roles.rs:95-97
bool roles_is_css_system(const struct color_role *role) {
    uint32_t first = slice_first(role->name);
    return first >= 'A' && first <= 'Z';
}

// roles.rs:131-137
enum roles_column roles_column(void) {
    return NEUTRAL ? ROLES_COLUMN_NEUTRAL : ROLES_COLUMN_APPLE;
}

// roles.rs:140-145
struct color_value roles_role_pair(uint8_t id, enum roles_column column) {
    const struct color_role *r = roles_role_of(id);
    if (!r)
        return (struct color_value){.kind = COLOR_VALUE_FIXED, .fixed = STYLE_COLOR_TRANSPARENT};
    if (column == ROLES_COLUMN_NEUTRAL)
        return (struct color_value){
            .kind = COLOR_VALUE_LIGHT_DARK,
            .light_dark = {.light = {r->neutral_light}, .dark = {r->neutral_dark}},
        };
    return (struct color_value){
        .kind = COLOR_VALUE_LIGHT_DARK,
        .light_dark = {.light = {r->light}, .dark = {r->dark}},
    };
}

// roles.rs:149-151
struct color_value roles_role_fallback(uint8_t id) {
    return roles_role_pair(id, roles_column());
}

// roles.rs:180-186
static struct u8_u16_pair_option roles_reference_key(struct color_value c) {
    switch (c.kind) {
    case COLOR_VALUE_ROLE:
        return (struct u8_u16_pair_option){true, {0, c.role}};
    case COLOR_VALUE_PLATFORM:
        return (struct u8_u16_pair_option){true, {1, c.platform}};
    default:
        return (struct u8_u16_pair_option){};
    }
}

// roles.rs:189-192
struct style_color_option roles_reported(struct color_value c, bool dark) {
    struct u8_u16_pair_option key = roles_reference_key(c);
    if (!key.some)
        return (struct style_color_option){};
    struct style_color *found = u8_u16_bool_triple_style_color_map_get(
        REPORTED, (struct u8_u16_bool_triple){key.value.first, key.value.second, dark});
    if (!found)
        return (struct style_color_option){};
    return (struct style_color_option){true, *found};
}

// roles.rs:212-214
// Whether a role is the tint itself on an Apple platform (`@tint`, at full strength: on iOS
// `AccentColor`, a link and a button's text; on the Mac `AccentColor`), which resolves to the
// nearest `accent-color` a node or an ancestor sets, else the platform's (LLP 1116.001 D2; LLP
// 1115.000 D3.4 for the Mac), as UIKit's inherited `tintColor` does: iOS sets an authored accent
// as the view's tint, and the Mac's presenter reads the nearest one up the view chain. The web's
// own two are `web_accent`.
bool roles_follows_accent(uint8_t id, bool macos) {
    const struct color_role *r = roles_role_of(id);
    return r && slice_is(macos ? r->macos : r->ios, "@tint");
}

// roles.rs:218-222
// Whether an `accent-color` around a role changes what it draws on Apple's platforms: the tint, a
// share of it, or the ink on it.
bool roles_takes_accent(uint8_t id, bool macos) {
    const struct color_role *r = roles_role_of(id);
    return r
           && (slice_starts(macos ? r->macos : r->ios, TEXT("@tint"))
               || slice_is(r->name, "AccentColorText"));
}

// roles.rs:231-233
bool roles_web_accent(const struct color_role *r) {
    return slice_is(r->name, "AccentColor") || slice_is(r->name, "LinkText")
           || (!roles_is_css_system(r) && slice_is(r->ios, "@tint"));
}

// roles.rs:237-239
// Whether a role is the app's tint (`@tint` on a platform: `AccentColor`, `Highlight`), which a
// host reports app-wide, one tint per process.
bool roles_is_tint_role(uint8_t id) {
    const struct color_role *r = roles_role_of(id);
    return r && (slice_starts(r->ios, TEXT("@tint")) || slice_starts(r->macos, TEXT("@tint")));
}

// roles.rs:444-458
void roles_write_theme_property(struct builder *out, const struct color_role *role) {
    put(out, TEXT("--exact-"));
    if (slice_is(role->name, "AccentColor")) {
        put(out, TEXT("accent"));
    } else if (roles_is_css_system(role)) {
        uint32_t index = 0;
        for (uint32_t at = 0; at < role->name.length; index++) {
            uint32_t c = next_code_point(role->name, &at);
            if (c >= 'A' && c <= 'Z') {
                if (index > 0)
                    put_byte(out, '-');
                c += 'a' - 'A';
            }
            put_code_point(out, c);
        }
    } else {
        put(out, role->name);
    }
}

// roles.rs:470-472
thread_local bool LIVE_PROPERTIES = false;

// roles.rs:511-513
bool roles_tint(uint8_t id) {
    return roles_follows_accent(id, false) || roles_follows_accent(id, true);
}

// roles.rs:515-519
thread_local struct color_value_option ROLES_AUTHORED = {};

// roles.rs:536-545
struct accent_scope roles_authored_accent(struct color_value_option accent) {
    if (accent.some && accent.value.kind == COLOR_VALUE_ROLE && accent.value.role == roles_accent())
        accent = ROLES_AUTHORED;
    struct accent_scope scope = {ROLES_AUTHORED};
    ROLES_AUTHORED = accent;
    return scope;
}

// roles.rs:560-562
void accent_scope_drop(struct accent_scope *self) {
    ROLES_AUTHORED = self->previous;
}

// roles.rs:580-588
struct style_color_option roles_painted_accent(struct color_value c, bool dark) {
    if (c.kind != COLOR_VALUE_ROLE)
        return (struct style_color_option){};
    const struct color_role *role = roles_role_of(c.role);
    if (!role || !roles_web_accent(role))
        return (struct style_color_option){};
    if (!ROLES_AUTHORED.some)
        return (struct style_color_option){};
    struct color_value accent = ROLES_AUTHORED.value;
    struct accent_scope cleared = roles_authored_accent((struct color_value_option){});
    struct style_color_option painted = {true, color_value_resolve(accent, dark)};
    accent_scope_drop(&cleared);
    return painted;
}

// roles.rs:594-614
struct color_value_option roles_painted_override(struct color_value c) {
    if (c.kind != COLOR_VALUE_ROLE)
        return (struct color_value_option){};
    uint8_t accent = roles_accent();
    uint8_t id = c.role;
    if (id != accent && roles_tint(id) && roles_overridden(accent).some)
        id = accent;
    struct color_value_option found = roles_overridden(id);
    if (!found.some || (found.value.kind == COLOR_VALUE_ROLE && found.value.role == id))
        return (struct color_value_option){};
    // A role replaced by a tint role is the tint: the theme's when it sets one. The tint itself
    // never names one (the compiler refuses it; a built plan that does is read as no override, so
    // nothing recurses).
    if (found.value.kind == COLOR_VALUE_ROLE && roles_tint(found.value.role)) {
        if (id == accent)
            return (struct color_value_option){};
        struct color_value_option theme = roles_overridden(accent);
        if (theme.some && !(theme.value.kind == COLOR_VALUE_ROLE && roles_tint(theme.value.role)))
            return theme;
        return (struct color_value_option){.some = true,
                                           .value = {.kind = COLOR_VALUE_ROLE, .role = found.value.role}};
    }
    return found;
}
