// forma/src/check/pairs.rs
#include "../forma.h"

// What `t` (token `i`) says it is drawn on (`pair=`, comma-separated,
// once or more): each a colour token or a role, and never `t` itself
// (`forma-pair`). Every token is a colour today, so a token is one.
// pairs.rs:10-78
struct slice_list check_checker_pairs(struct check_checker *self, size_t i, const struct syntax_token *t) {
    struct slice_list out = {};
    if (!t->meta.count)
        return out;
    struct slice_set seen = {};
    struct slice_list named = {};
    EACH (m, t->meta) {
        if (slice_is(m->first, "pair")) {
            struct slice_list pieces = slice_split(m->second, TEXT(","));
            EACH (piece, pieces)
                PUSH(&named, slice_trim(*piece));
        }
    }
    if (named.count && self->kinds.at[i] != MEASURE_KIND_COLOR) {
        check_checker_at_slice(self, &t->name, TEXT("forma-pair"),
                               format("`{}` is a {}: `pair=` says what a colour is drawn on", t->name.value,
                                      measure_kind_name(self->kinds.at[i])));
        return out;
    }
    // An empty list, or an empty name in one, names nothing.
    EACH (n, named) {
        if (!n->length) {
            check_checker_at_slice(
                self, &t->name, TEXT("forma-pair"),
                format("`{}` has an empty `pair=` name: `pair=` names what it is drawn on, "
                       "`pair=surface.page` or several, comma-separated",
                       t->name.value));
            break;
        }
    }
    EACH (n, named) {
        struct slice name = *n;
        if (!name.length)
            continue;
        struct size_option token = {};
        size_t *index = slice_size_map_get(self->names, name);
        if (index) {
            token = (struct size_option){true, *index};
        } else {
            struct slice_slice_pair_option role = check_checker_role_key(self, name);
            size_t *row_index =
                role.some ? slice_size_map_get(self->names, slice_ascii_lower(role.value.second)) : nullptr;
            if (row_index)
                token = (struct size_option){true, *row_index};
        }
        struct slice found = {};
        if (token.some && token.value == i) {
            check_checker_at_slice(
                self, &t->name, TEXT("forma-pair"),
                format("`{}` says it is drawn on itself: `pair=` names what it is drawn on, "
                       "another token or a role",
                       t->name.value));
            continue;
        }
        if (token.some && self->kinds.at[token.value] != MEASURE_KIND_COLOR) {
            check_checker_at_slice(self, &t->name, TEXT("forma-pair"),
                                   format("`pair={}` names a {}: `pair=` names the colour `{}` is drawn on",
                                          name, measure_kind_name(self->kinds.at[token.value]),
                                          t->name.value));
            continue;
        }
        if (token.some) {
            struct slice token_name = self->design->tokens.at[token.value].name.value;
            struct slice_slice_pair_option role = check_checker_role_key(self, token_name);
            found = role.some ? role.value.second : token_name;
        } else {
            struct slice_slice_pair_option role = check_checker_role_key(self, name);
            if (!role.some) {
                check_checker_at_slice(
                    self, &t->name, TEXT("forma-pair"),
                    format("`pair={}` names no colour token or role of this design: `pair=` "
                           "names what `{}` is drawn on",
                           name, t->name.value));
                continue;
            }
            found = role.value.second;
        }
        if (slice_set_add(&seen, found))
            PUSH(&out, found);
    }
    return out;
}
