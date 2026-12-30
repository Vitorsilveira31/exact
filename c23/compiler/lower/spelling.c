// contract/lower/src/spelling.rs
#include "lower.h"

static struct slice_option spelling_similar(struct slice name, bool (*admitted)(void *context, struct slice),
                                            void *context);

// The lookup's answer for an attribute: a style row, a flex or shorthand attribute, or (unless `style_only`) any other.
static bool spelling_attr_admits(void *context, struct slice candidate) {
    bool style_only = *(const bool *)context;
    if (slice_equal(candidate, PRESS_OPACITY_TO) || slice_is(candidate, "alertPart"))
        return false;
    struct attr_target_option target = tags_attr(candidate);
    if (!target.some)
        return false;
    switch (target.value.kind) {
    case ATTR_TARGET_STYLES:
    case ATTR_TARGET_FLEX:
    case ATTR_TARGET_SHORTHAND:
        return true;
    default:
        return !style_only;
    }
}

static bool spelling_tag_admits(void *context, struct slice candidate) {
    (void)context;
    return tags_tag(candidate).some;
}

// spelling.rs:6-15
struct slice_option spelling_similar_attr(struct slice name, bool style_only) {
    return spelling_similar(name, spelling_attr_admits, &style_only);
}

// spelling.rs:17-19
struct slice_option spelling_similar_tag(struct slice name) {
    return spelling_similar(name, spelling_tag_admits, nullptr);
}

// The state of one search over the names: the one admitted spelling found so far, which the
// search abandons when it finds a second.
struct spelling_search {
    struct slice name;
    bool (*admitted)(void *context, struct slice);
    void *context;
    struct slice_option found;
};

// Offers a candidate spelling to the search. False when it is a second admitted spelling.
static bool spelling_consider(struct spelling_search *search, struct u8_list candidate) {
    struct slice text = text_of_bytes(candidate);
    if (slice_equal(text, search->name))
        return true;
    if (search->admitted(search->context, text)) {
        if (search->found.some && !slice_equal(search->found.value, text))
            return false;
        search->found = (struct slice_option){true, slice_copy(text)};
    }
    return true;
}

static void spelling_swap(struct u8_list bytes, uint32_t a, uint32_t b) {
    uint8_t moved = bytes.at[a];
    bytes.at[a] = bytes.at[b];
    bytes.at[b] = moved;
}

// spelling.rs:23-25
// One unambiguous single-edit spelling of `name` that `admitted` accepts, found by trying every
// edit against the lookup itself.
static struct slice_option spelling_similar(struct slice name, bool (*admitted)(void *context, struct slice),
                                            void *context) {
    return spelling_similar_in(LIST_OF(struct slice_list, name), admitted, context);
}

// spelling.rs:28-85
struct slice_option spelling_similar_in(struct slice_list names,
                                        bool (*admitted)(void *context, struct slice), void *context) {
    static const char LETTERS[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_";
    struct spelling_search search = {.admitted = admitted, .context = context};
    EACH (name, names) {
        if (name->length < 3 || name->length > 64)
            continue;
        bool ascii = true;
        for (uint32_t i = 0; i < name->length; i++)
            ascii &= (uint8_t)name->at[i] < 0x80;
        if (!ascii)
            continue;
        search.name = *name;
        struct u8_list candidate = {};
        EXTEND(&candidate, bytes_of_text(*name));
        for (uint32_t index = 0; index < name->length; index++) {
            uint8_t original = candidate.at[index];
            REMOVE(&candidate, index, 1);
            if (!spelling_consider(&search, candidate))
                return (struct slice_option){};
            INSERT(&candidate, index, original);
            for (size_t k = 0; k < sizeof LETTERS - 1; k++) {
                candidate.at[index] = (uint8_t)LETTERS[k];
                if (!spelling_consider(&search, candidate))
                    return (struct slice_option){};
            }
            candidate.at[index] = original;
            if (index + 1 < name->length) {
                spelling_swap(candidate, index, index + 1);
                if (!spelling_consider(&search, candidate))
                    return (struct slice_option){};
                spelling_swap(candidate, index, index + 1);
            }
        }
        for (uint32_t index = 0; index <= name->length; index++) {
            INSERT(&candidate, index, (uint8_t)'a');
            for (size_t k = 0; k < sizeof LETTERS - 1; k++) {
                candidate.at[index] = (uint8_t)LETTERS[k];
                if (!spelling_consider(&search, candidate))
                    return (struct slice_option){};
            }
            REMOVE(&candidate, index, 1);
        }
    }
    return search.found;
}
