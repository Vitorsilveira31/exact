// modules/schema/src/local/install.rs
#include "../modules.h"

// A part of the group id: non-empty, and only ASCII letters, digits and `-`.
static bool group_part_valid(struct slice part) {
    if (part.length == 0)
        return false;
    for (uint32_t i = 0; i < part.length; i++) {
        uint32_t byte = (unsigned char)part.at[i];
        if (!is_ascii_alphanumeric(byte) && byte != '-')
            return false;
    }
    return true;
}

// install.rs:218-226
struct slice_option install_group_id(struct slice grant) {
    struct slice id, rest;
    if (!slice_strip_prefix(grant, TEXT("group:"), &id) || !slice_strip_suffix(id, TEXT("/"), &id))
        return (struct slice_option){};
    if (!slice_strip_prefix(id, TEXT("group."), &rest))
        return (struct slice_option){};
    EACH (part, slice_split(rest, TEXT("."))) {
        if (!group_part_valid(*part))
            return (struct slice_option){};
    }
    return (struct slice_option){true, id};
}
