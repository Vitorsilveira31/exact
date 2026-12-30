// kernel/schema/src/symbols.rs
#include "schema.h"

// The role of the table whose Apple name is `sf`, the first in the table's order.
static struct slice_option symbols_role_of_sf(struct slice sf) {
    EACH (role, SYMBOL_ROLES) {
        struct slice_slice_bool_triple_option symbol = generated_symbol(*role);
        if (symbol.some && slice_equal(symbol.value.first, sf))
            return (struct slice_option){true, *role};
    }
    return (struct slice_option){};
}

// symbols.rs:146-177
struct symbol_path_option symbols_symbol_path_in(struct slice name, enum symbol_set set) {
    struct symbols_icon_option icon = symbols_icon_parse(name);
    if (icon.some) {
        if (!icon.value.path.length)
            return (struct symbol_path_option){};
        return (struct symbol_path_option){true,
                                           {.d = icon.value.path,
                                            .filled = true,
                                            .even_odd = icon.value.even_odd,
                                            .view_box = icon.value.view_box}};
    }
    struct slice role;
    struct slice sf;
    if (slice_strip_prefix(name, TEXT("sf/"), &sf)) {
        struct slice_option found = symbols_role_of_sf(sf);
        if (!found.some)
            return (struct symbol_path_option){};
        role = found.value;
    } else {
        role = symbols_portable_role(name);
    }
    struct slice_bool_pair_option glyph = {};
    if (set == SYMBOL_SET_FLUENT)
        glyph = generated_symbol_glyph(role, TEXT("fluent"));
    else if (set == SYMBOL_SET_MATERIAL)
        glyph = generated_symbol_glyph(role, TEXT("material"));
    struct slice d;
    bool filled;
    if (glyph.some) {
        d = glyph.value.first;
        filled = glyph.value.second;
    } else {
        struct slice_slice_bool_triple_option symbol = generated_symbol(role);
        if (!symbol.some)
            return (struct symbol_path_option){};
        d = symbol.value.second;
        filled = symbol.value.third;
    }
    return (struct symbol_path_option){
        true, {.d = d, .filled = filled, .even_odd = filled, .view_box = TEXT("0 0 24 24")}};
}
