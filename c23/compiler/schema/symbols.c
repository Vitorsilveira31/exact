// kernel/schema/src/symbols.rs
#include "schema.h"

struct slice symbols_portable_role(struct slice name);
static struct slice_option symbols_icon_apple_template(const struct symbols_icon *self);

// symbols.rs:9-16
struct slice symbols_apple_symbol_name(struct slice role) {
    struct symbols_icon_option icon = symbols_icon_parse(role);
    if (icon.some) {
        struct slice_option template = symbols_icon_apple_template(&icon.value);
        return template.some ? template.value : icon.value.sf;
    }
    struct slice rest;
    if (slice_strip_prefix(role, TEXT("sf/"), &rest))
        return rest;
    struct slice_slice_bool_triple_option symbol = generated_symbol(symbols_portable_role(role));
    return symbol.some ? symbol.value.first : (struct slice){};
}

// symbols.rs:24-26
// The portable role `name` spells (itself, Apple's name for it or a table alias), or `name` as
// given when it spells none.
struct slice symbols_portable_role(struct slice name) {
    struct slice_option role = generated_symbol_role(name);
    return role.some ? role.value : name;
}

// symbols.rs:56-61
struct symbols_icon_option symbols_icon_parse(struct slice name) {
    struct slice rest, sf, view_box, path, svg;
    if (!slice_strip_prefix(name, TEXT("icon|"), &rest))
        return (struct symbols_icon_option){};
    if (!slice_split_once(rest, TEXT("|"), &sf, &rest))
        return (struct symbols_icon_option){};
    if (!slice_split_once(rest, TEXT("|"), &view_box, &rest))
        return (struct symbols_icon_option){};
    if (!slice_split_once(rest, TEXT("|"), &path, &svg))
        return (struct symbols_icon_option){};
    return symbols_icon_of_row(sf, view_box, path, svg);
}

// symbols.rs:67-80
struct symbols_icon_option symbols_icon_of_row(struct slice sf, struct slice view_box, struct slice path,
                                               struct slice svg) {
    bool even_odd = false;
    struct slice head, tail;
    if (slice_split_once(path, TEXT(":"), &head, &tail)) {
        if (!slice_is(head, "evenodd") || !slice_trim(tail).length || slice_contains(tail, TEXT(":")))
            return (struct symbols_icon_option){};
        path = tail;
        even_odd = true;
    }
    return (struct symbols_icon_option){
        .some = true,
        .value = {.sf = sf, .view_box = view_box, .path = path, .svg = svg, .even_odd = even_odd},
    };
}

// symbols.rs:84-86
// A monochrome template without an SF Symbol is keyed by its asset name. The host looks up that
// key in the baked catalogue, never on disk.
static struct slice_option symbols_icon_apple_template(const struct symbols_icon *self) {
    if (self->sf.length == 0 && self->path.length && self->svg.length)
        return (struct slice_option){true, self->svg};
    return (struct slice_option){};
}
