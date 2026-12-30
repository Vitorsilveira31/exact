// exact-schema/out/schema.rs
#include "../schema.h"

// schema.rs:1315-1318
struct slice generated_packed_name(struct slice names, struct u16_list ends, size_t i) {
    size_t start = i == 0 ? 0 : ends.at[i - 1];
    return slice_range(names, start, ends.at[i]);
}

// schema.rs:1320-1330
struct size_option generated_packed_find(struct slice names, struct u16_list ends, struct slice name) {
    uint32_t start = 0;
    for (size_t i = 0; i < ends.count; i++) {
        uint32_t end = ends.at[i];
        if (slice_equal(slice_range(names, start, end), name))
            return (struct size_option){true, i};
        start = end;
    }
    return (struct size_option){};
}

// schema.rs:1333-1343
void generated_debug_pascal(struct slice name, struct builder *f) {
    uint32_t start = 0;
    for (uint32_t i = 0; i <= name.length; i++) {
        bool split = i == name.length || name.at[i] == '_' || name.at[i] == '-' || is_ascii_space(name.at[i]);
        if (!split)
            continue;
        if (i > start) {
            char first = name.at[start];
            put_byte(f, first >= 'a' && first <= 'z' ? (char)(first - 'a' + 'A') : first);
            put(f, slice_range(name, start + 1, i));
        }
        start = i + 1;
    }
}

// schema.rs:1395-1437
struct generated_node_type_option generated_node_type_from_wire(uint8_t value) {
    if (value > GENERATED_NODE_TYPE_SVG_FE)
        return (struct generated_node_type_option){};
    return (struct generated_node_type_option){true, value};
}
