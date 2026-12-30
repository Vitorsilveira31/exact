// text/engine/src/lines/prepared.rs
#include "../text.h"

// prepared.rs:25-30
struct break_point break_point_new(size_t byte, enum break_kind kind) {
    if (byte > UINT32_MAX)
        panic(TEXT("paragraph exceeds u32 byte range: TryFromIntError(())"));
    return (struct break_point){(uint32_t)byte, kind};
}

// prepared.rs:33-35
size_t break_point_byte(struct break_point self) {
    return self.byte;
}

// prepared.rs:58-64
struct line_offer line_offer_width(struct layout_unit width) {
    return (struct line_offer){width, LAYOUT_UNIT_ZERO, BREAK_FILTER_LAYOUT};
}

// prepared.rs:160-173
struct prepared_ref prepared_core_query_ref(const struct prepared_core *self, struct line_offer offer) {
    return (struct prepared_ref){
        .core = self,
        .settings =
            {
                .width = offer.width,
                .indent = offer.indent,
                .joining = self->joining,
                // Without rare data there are no vertical calc expressions.
                .vertical_calc = self->rare ? self->rare->vertical_calc : (struct calc_expression_list){},
            },
        .filter = offer.filter,
    };
}

// prepared.rs:776-781
bool query_settings_applies(struct query_settings self, enum place_rule _rule) {
    (void)self;
    (void)_rule;
    return true;
}

// prepared.rs:797-799
const struct prepared_core *prepared_ref_deref(const struct prepared_ref *self) {
    return self->core;
}

// prepared.rs:814-816
const struct prepared_core *prepared_prepared_deref(const struct prepared_prepared *self) {
    return self->core;
}

// prepared.rs:821-830
struct prepared_ref prepared_prepared_as_ref(const struct prepared_prepared *self) {
    // `self.offer()`: the width, indent and filter of this view.
    struct line_offer offer = {self->settings.width, self->settings.indent, self->filter};
    struct prepared_ref r = prepared_core_query_ref(self->core, offer);
    r.settings.joining = self->settings.joining;
    r.settings.vertical_calc = self->settings.vertical_calc;
    return r;
}
