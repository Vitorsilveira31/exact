// layout/api/src/style_forms.rs
#include "layout.h"

// style_forms.rs:15-23
struct slice size_keyword_name(enum size_keyword self) {
    switch (self) {
    case SIZE_KEYWORD_MIN_CONTENT:
        return TEXT("min-content");
    case SIZE_KEYWORD_MAX_CONTENT:
        return TEXT("max-content");
    case SIZE_KEYWORD_FIT_CONTENT:
        return TEXT("fit-content");
    case SIZE_KEYWORD_STRETCH:
        return TEXT("stretch");
    case SIZE_KEYWORD_CONTENT:
        return TEXT("content");
    }
    UNREACHABLE("size keyword");
}

// style_forms.rs:25-27
bool size_keyword_is_intrinsic(enum size_keyword self) {
    return self == SIZE_KEYWORD_MIN_CONTENT || self == SIZE_KEYWORD_MAX_CONTENT
           || self == SIZE_KEYWORD_FIT_CONTENT;
}

// style_forms.rs:32-46
// Evaluate an intrinsic size keyword given `(min_content, max_content)` and an optional definite
// available offer (all in the same box model: border-box or content-box).
struct layout_unit_option size_keyword_evaluate(enum size_keyword self, struct min_max_sizes sizes,
                                                struct layout_unit_option available) {
    switch (self) {
    case SIZE_KEYWORD_MIN_CONTENT:
        return (struct layout_unit_option){true, sizes.min_content};
    case SIZE_KEYWORD_MAX_CONTENT:
        return (struct layout_unit_option){true, sizes.max_content};
    case SIZE_KEYWORD_FIT_CONTENT: {
        if (!available.some)
            return (struct layout_unit_option){true, sizes.max_content};
        struct layout_unit offer = MIN_OF(layout_unit_compare, available.value, sizes.max_content);
        return (struct layout_unit_option){true, MAX_OF(layout_unit_compare, offer, sizes.min_content)};
    }
    case SIZE_KEYWORD_STRETCH:
    case SIZE_KEYWORD_CONTENT:
        return (struct layout_unit_option){};
    }
    UNREACHABLE("size keyword");
}

// style_forms.rs:123-125
const struct text_properties *shared_text_properties_deref(const struct shared_text_properties *self) {
    return &self->value->values;
}

// style_forms.rs:133-135
bool shared_text_properties_equal(const struct shared_text_properties *self,
                                  const struct shared_text_properties *other) {
    return text_properties_equal(&self->value->values, &other->value->values);
}

// style_forms.rs:138-144
struct slice_option shared_text_properties_unsupported(const struct shared_text_properties *self,
                                                       const struct style_text_style *style,
                                                       struct writing_option paragraph) {
    return self->value->check(&self->value->values, style, paragraph, false);
}

// style_forms.rs:146-152
// A computed property the host's paragraph measurement cannot express.
struct slice_option shared_text_properties_unsupported_measurement(const struct shared_text_properties *self,
                                                                   const struct style_text_style *style,
                                                                   struct writing writing) {
    return self->value->check(&self->value->values, style, (struct writing_option){true, writing}, true);
}

// style_forms.rs:272-274
// Computed font size (`1em`) converted once to `layout_unit` (nearest, ties away from zero).
bool style_text_style_font_size_unit(const struct style_text_style *self, struct layout_unit *out,
                                     enum unit_diagnostic *error) {
    return layout_unit_saturating_from_f64(fmaxf(self->font.size, 0.f), ROUNDING_NEAREST_AWAY, out, error);
}
