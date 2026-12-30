// contract/lower/src/state_looks.rs
#include "lower.h"

// state_looks.rs:19-96
bool lower_lowerer_state_looks(struct lower_lowerer *self, struct slice tag,
                               struct slice_ast_attr_list_pair_list looks,
                               struct slice_syntax_span_set_pair_option class,
                               const struct types_scope *scope, uint16_t locals, struct font_use_list font,
                               struct state_looks *out, struct lower_error *error) {
    bool capture_omissions = self->sites && self->sites->capture_omissions;
    struct u8_bindings_row_list_pair_list look_rows = {};
    struct slice_generated_style_id_sites_origin_pair_list_pair_list look_sites = {};
    struct generated_style_id_syntax_span_slice_triple_list look_omissions = {};
    EACH (look, looks) {
        struct bindings_row_list bindings = {};
        // Each row's origin, for the map: its part's place, the class's
        // (by its span, as a base row's: a rewrite moves rows across
        // `class_len`, never their spans) or the node's.
        struct sites_origin_list origins = {};
        struct slice named = TEXT("focus-visible");
        if (slice_is(look->first, "hover"))
            named = TEXT("hover");
        EACH (a, look->second) {
            if (capture_omissions && lower_lowerer_inherited_attr(self, a))
                EXTEND(&look_omissions, class_omitted_style_rows(a));
            struct event_kind_u32_plan_code_list_triple_list handlers = {};
            struct u32_option surface = {};
            if (!lower_lowerer_attr(self, tag, (struct slice_option){},
                                    (struct ast_attr_ref_ast_attr_list_pair){a, look->second}, scope, locals,
                                    &bindings, &handlers, &surface, (struct u32_option){}, font, error))
                return false;
            if (!self->sites)
                continue;
            struct sites_origin of = {.kind = SITES_ORIGIN_OWN};
            if (class.some && syntax_span_set_has(class.value.second, a->span))
                of = (struct sites_origin){.kind = SITES_ORIGIN_CLASS, .class = {class.value.first, {}}};
            struct sites_origin state_origin = {.kind = SITES_ORIGIN_STATE,
                                                .state = {BOX(of), named, a->span}};
            while (origins.count < bindings.count)
                PUSH(&origins, state_origin);
        }
        if (!bindings.count)
            continue;
        if (self->sites)
            PUSH(&look_sites, ((struct slice_generated_style_id_sites_origin_pair_list_pair){
                                  named, sites_style_rows(bindings, origins)}));
        uint8_t state = slice_is(look->first, "hover") ? 1 : 2;
        PUSH(&look_rows, ((struct u8_bindings_row_list_pair){state, bindings}));
    }
    *out = (struct state_looks){look_rows, look_sites, look_omissions};
    return true;
}
