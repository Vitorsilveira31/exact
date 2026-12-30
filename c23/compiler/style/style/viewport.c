// kernel/style/src/style/viewport.rs
#include "../style.h"

static const enum viewport_unit VIEWPORT_UNIT_ALL_1[] = {
    VIEWPORT_UNIT_VW,  VIEWPORT_UNIT_VH,  VIEWPORT_UNIT_VMIN, VIEWPORT_UNIT_VMAX, VIEWPORT_UNIT_SVW,
    VIEWPORT_UNIT_SVH, VIEWPORT_UNIT_LVW, VIEWPORT_UNIT_LVH,  VIEWPORT_UNIT_DVW,  VIEWPORT_UNIT_DVH,
};
const struct viewport_unit_list VIEWPORT_UNIT_ALL = {(void *)VIEWPORT_UNIT_ALL_1, 10, 0};

// viewport.rs:46-50
struct slice viewport_unit_name(enum viewport_unit self) {
    static const struct slice NAMES[] = {
        TEXT("vw"),  TEXT("vh"),  TEXT("vmin"), TEXT("vmax"), TEXT("svw"),
        TEXT("svh"), TEXT("lvw"), TEXT("lvh"),  TEXT("dvw"),  TEXT("dvh"),
    };
    return NAMES[self];
}

// viewport.rs:53-65
float viewport_unit_basis(enum viewport_unit self, const struct env_env *env) {
    float w = env->viewport_width, h = env->viewport_height;
    if (env->screen.some) {
        w = env->screen.value.first;
        h = env->screen.value.second;
    }
    switch (self) {
    case VIEWPORT_UNIT_VW:
    case VIEWPORT_UNIT_SVW:
    case VIEWPORT_UNIT_LVW:
    case VIEWPORT_UNIT_DVW:
        return w;
    case VIEWPORT_UNIT_VH:
    case VIEWPORT_UNIT_SVH:
    case VIEWPORT_UNIT_LVH:
    case VIEWPORT_UNIT_DVH:
        return h;
    case VIEWPORT_UNIT_VMIN:
        return fminf(w, h);
    case VIEWPORT_UNIT_VMAX:
        return fmaxf(w, h);
    }
    UNREACHABLE("viewport unit");
}

// viewport.rs:68-78
struct dimension_option viewport_parse(struct slice text) {
    text = slice_trim_of(text, TEXT("\t\n\f\r "));
    for (uint32_t i = 0; i < VIEWPORT_UNIT_ALL.count; i++) {
        enum viewport_unit unit = VIEWPORT_UNIT_ALL.at[i];
        struct slice name = viewport_unit_name(unit);
        if (text.length < name.length)
            continue;
        uint32_t split = text.length - name.length;
        if (!slice_is_boundary(text, split))
            continue;
        struct slice number = slice_to(text, split), suffix = slice_from(text, split);
        if (!slice_equal_ignore_case(suffix, name))
            continue;
        struct f32_option value = style_parse_css_f32(number);
        if (value.some) {
            struct dimension d = {.kind = DIMENSION_VIEWPORT, .viewport = {unit, value.value}};
            return (struct dimension_option){true, d};
        }
    }
    return (struct dimension_option){};
}
