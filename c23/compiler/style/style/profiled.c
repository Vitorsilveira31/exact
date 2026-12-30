// kernel/style/src/style/profiled.rs
#include "../style.h"

enum : size_t { PROFILED_CAP = 1024 };
// Not const: profiled_parse_profiled appends to it.
thread_local struct profiled_value_shared_list PROFILED = {};

// profiled.rs:37-39
// Not const: profiled_declarations replaces it for the duration of a parse.
static thread_local struct slice_slice_slice_triple_list DECLARED = {};

// profiled.rs:52-63
struct declaration_scope profiled_declarations(struct slice_slice_slice_triple_list rows) {
    struct slice_slice_slice_triple_list next = slice_slice_slice_triple_list_clone(rows);
    return (struct declaration_scope){.previous = REPLACE(&DECLARED, next)};
}

// profiled.rs:66-70
void declaration_scope_drop(struct declaration_scope *self) {
    (void)REPLACE(&DECLARED, TAKE(&self->previous));
}

// profiled.rs:74-76
struct profiled_value *profiled(uint16_t id) {
    if (id >= PROFILED.count)
        return nullptr;
    return PROFILED.at[id];
}

// profiled.rs:80-128
struct color_value_option profiled_parse_profiled(struct slice text) {
    struct slice_f64_list_f64_triple_option parsed = color_parse_profiled(text);
    if (!parsed.some)
        return (struct color_value_option){};
    struct slice name = parsed.value.first;
    struct f64_list components = parsed.value.second;
    double alpha = parsed.value.third;
    if (wide_limited())
        return (struct color_value_option){};

    struct profiled_source source = {};
    struct slice_slice_size_triple *profile = nullptr;
    EACH (p, COLOR_PROFILES)
        if (slice_equal(p->first, name)) {
            profile = p;
            break;
        }
    if (profile) {
        if (components.count != profile->third)
            return (struct color_value_option){};
        source = (struct profiled_source){.kind = PROFILED_SOURCE_NAMED, .named = profile->second};
    } else {
        struct slice_slice_slice_triple *declared = nullptr;
        EACH (d, DECLARED)
            if (slice_equal(d->first, name)) {
                declared = d;
                break;
            }
        if (!declared)
            return (struct color_value_option){};
        source = (struct profiled_source){
            .kind = PROFILED_SOURCE_ICC,
            .icc = {declared->second, declared->third},
        };
    }

    struct builder canonical = {};
    put_format(&canonical, "color({}", name);
    EACH (c, components) {
        put_byte(&canonical, ' ');
        put(&canonical, js(*c));
    }
    if (alpha < 1.0) {
        put(&canonical, TEXT(" / "));
        put(&canonical, js(alpha));
    }
    put_byte(&canonical, ')');
    struct slice canonical_text = built(&canonical);

    for (uint32_t i = 0; i < PROFILED.count; i++) {
        const struct profiled_value *p = PROFILED.at[i];
        if (slice_equal(p->text, canonical_text) && profiled_source_equal(&p->source, &source)) {
            if (i > UINT16_MAX)
                return (struct color_value_option){};
            return (struct color_value_option){true, {COLOR_VALUE_PROFILED, .profiled = i}};
        }
    }
    if (PROFILED.count >= PROFILED_CAP)
        return (struct color_value_option){};

    struct f32_list stored = {};
    EACH (c, components)
        PUSH(&stored, (float)*c);
    if (!PROFILED.at)
        clear_at_end(&PROFILED, sizeof PROFILED);
    PUSH(&PROFILED, BOX(((struct profiled_value){source, stored, (float)alpha, canonical_text})));
    if (PROFILED.count - 1 > UINT16_MAX)
        return (struct color_value_option){};
    return (struct color_value_option){true, {COLOR_VALUE_PROFILED, .profiled = PROFILED.count - 1}};
}
