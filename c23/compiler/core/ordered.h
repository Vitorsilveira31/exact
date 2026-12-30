// engine/core/src/ordered.rs: a persistent map in the order of its keys, written once for every type
// of key and value. `ordered.c` works on their bytes; the macros here make the typed functions.
#ifndef CORE_ORDERED_H
#define CORE_ORDERED_H
#include "core.h"

// The key follows the node, and the value follows the key.
struct ordered_node {
    struct ordered_node *left, *right;
    uint64_t height;
};
// How a map keeps its entries. `clone` makes the value of a copied node; without it the bytes do.
struct ordered_type {
    uint32_t key, value; // sizes; a key's is a multiple of eight
    int (*compare)(const void *a, const void *b);
    void (*clone)(void *to, const void *from);
};

static inline void *ordered_key(const struct ordered_node *node) {
    return (void *)(node + 1);
}
static inline void *ordered_value(const struct ordered_node *node, const struct ordered_type *type) {
    return (char *)(node + 1) + type->key;
}
// The node of a key, or null.
const struct ordered_node *ordered_find(const struct ordered_type *type, const struct ordered_node *root,
                                        const void *key);
// Sets the value of a key. True when the key is new.
bool ordered_insert(const struct ordered_type *type, struct ordered_node **root, const void *key,
                    const void *value);
// Removes a key. False when it was absent: then nothing is copied.
bool ordered_remove(const struct ordered_type *type, struct ordered_node **root, const void *key);
// Visits the entries in order, those at or after `from` when it is not null, until `visit` returns true.
bool ordered_each(const struct ordered_type *type, const struct ordered_node *root, const void *from,
                  bool (*visit)(void *context, const void *key, void *value), void *context);

static inline int ordered_compare_slice(const void *a, const void *b) {
    return slice_compare(*(const struct slice *)a, *(const struct slice *)b);
}
static inline int ordered_compare_size(const void *a, const void *b) {
    size_t x = *(const size_t *)a, y = *(const size_t *)b;
    return (x > y) - (x < y);
}
static inline int ordered_compare_slot_id(const void *a, const void *b) {
    return slot_id_compare(*(const struct slot_id *)a, *(const struct slot_id *)b);
}

// ---- The functions of each map ------------------------------------------------------------------

#define ORDERED(map) struct ordered_ordered_##map
#define ORDERED_NAME(map, method) ordered_ordered_##map##_##method
#define ORDERED_TYPE(map) (&map##_type)

// `by` names the type of the key as the functions do. `CLONE` is an expression over `from`, a pointer
// to the value.
#define ORDERED_CLONED(map, KEY, by, VALUE, CLONE)                                                 \
    static void clone_##map(void *to, const void *from_) {                                         \
        VALUE const *from = from_;                                                                 \
        *(VALUE *)to = CLONE;                                                                      \
    }                                                                                              \
    static const struct ordered_type map##_type = {sizeof(KEY), sizeof(VALUE), ordered_compare_##by, clone_##map};
#define ORDERED_PLAIN(map, KEY, by, VALUE)                                                         \
    static const struct ordered_type map##_type = {sizeof(KEY), sizeof(VALUE), ordered_compare_##by, nullptr};

#define ORDERED_CLONE(map)                                                                         \
    ORDERED(map) ORDERED_NAME(map, clone)(const ORDERED(map) * self) {                             \
        return (ORDERED(map)){SHARE(self->root), self->len};                                       \
    }
#define ORDERED_DEFAULT(map)                                                                       \
    ORDERED(map) ORDERED_NAME(map, default)(void) {                                                \
        return (ORDERED(map)){};                                                                   \
    }
#define ORDERED_LEN(map)                                                                           \
    size_t ORDERED_NAME(map, len)(const ORDERED(map) * self) {                                     \
        return self->len;                                                                          \
    }
#define ORDERED_IS_EMPTY(map)                                                                      \
    bool ORDERED_NAME(map, is_empty)(const ORDERED(map) * self) {                                  \
        return !self->len;                                                                         \
    }
#define ORDERED_PTR_EQ(map)                                                                        \
    bool ORDERED_NAME(map, ptr_eq)(const ORDERED(map) * self, const ORDERED(map) * other) {        \
        return self->root == other->root;                                                          \
    }
#define ORDERED_CONTAINS_KEY(map, KEY, by)                                                         \
    bool ORDERED_NAME(map, contains_key_##by)(const ORDERED(map) * self, KEY key) {                \
        return ordered_find(ORDERED_TYPE(map), self->root, &key);                                  \
    }
#define ORDERED_INSERT(map, KEY, VALUE)                                                            \
    bool ORDERED_NAME(map, insert)(ORDERED(map) * self, KEY key, VALUE value) {                    \
        bool added = ordered_insert(ORDERED_TYPE(map), &self->root, &key, &value);                 \
        self->len += added;                                                                        \
        return added;                                                                              \
    }
#define ORDERED_REMOVE(map, KEY, by)                                                               \
    bool ORDERED_NAME(map, remove_##by)(ORDERED(map) * self, KEY key) {                            \
        bool removed = ordered_remove(ORDERED_TYPE(map), &self->root, &key);                       \
        self->len -= removed;                                                                      \
        return removed;                                                                            \
    }
// Reading a value: a copy, the pointer that it is, or a pointer to it. `FUNCTION` is the whole name.
#define ORDERED_GET(FUNCTION, map, KEY, VALUE, OPTION)                                             \
    OPTION FUNCTION(const ORDERED(map) * self, KEY key) {                                          \
        const struct ordered_node *node = ordered_find(ORDERED_TYPE(map), self->root, &key);       \
        return node ? (OPTION){true, *(VALUE const *)ordered_value(node, ORDERED_TYPE(map))} : (OPTION){}; \
    }
#define ORDERED_GET_POINTER(FUNCTION, map, KEY, VALUE)                                             \
    VALUE FUNCTION(const ORDERED(map) * self, KEY key) {                                           \
        const struct ordered_node *node = ordered_find(ORDERED_TYPE(map), self->root, &key);       \
        return node ? *(VALUE const *)ordered_value(node, ORDERED_TYPE(map)) : nullptr;            \
    }
#define ORDERED_GET_PLACE(FUNCTION, map, KEY, VALUE)                                               \
    const VALUE *FUNCTION(const ORDERED(map) * self, KEY key) {                                    \
        const struct ordered_node *node = ordered_find(ORDERED_TYPE(map), self->root, &key);       \
        return node ? ordered_value(node, ORDERED_TYPE(map)) : nullptr;                            \
    }
// The entry of a key. `SECOND` is an expression over `value`, a pointer to the value.
#define ORDERED_ENTRY(FUNCTION, map, KEY, VALUE, OPTION, SECOND)                                   \
    OPTION FUNCTION(const ORDERED(map) * self, KEY key) {                                          \
        const struct ordered_node *node = ordered_find(ORDERED_TYPE(map), self->root, &key);       \
        if (!node)                                                                                 \
            return (OPTION){};                                                                     \
        VALUE const *value = ordered_value(node, ORDERED_TYPE(map));                               \
        return (OPTION){true, {*(KEY const *)ordered_key(node), SECOND}};                          \
    }
// The entries in order as a list of pairs, and those at or after a key.
#define ORDERED_PAIRS(map, KEY, VALUE, PAIR, SECOND)                                               \
    static bool push_##map(void *pairs, const void *key, void *value_) {                           \
        VALUE const *value = value_;                                                               \
        PUSH((PAIR##_list *)pairs, ((PAIR){*(KEY const *)key, SECOND}));                           \
        return false;                                                                              \
    }
#define ORDERED_ITER(map, PAIR)                                                                    \
    PAIR##_list ORDERED_NAME(map, iter)(const ORDERED(map) * self) {                               \
        PAIR##_list pairs = {};                                                                    \
        ordered_each(ORDERED_TYPE(map), self->root, nullptr, push_##map, &pairs);                  \
        return pairs;                                                                              \
    }
#define ORDERED_RANGE_FROM(map, KEY, PAIR)                                                         \
    PAIR##_list ORDERED_NAME(map, range_from)(const ORDERED(map) * self, KEY from) {               \
        PAIR##_list pairs = {};                                                                    \
        ordered_each(ORDERED_TYPE(map), self->root, &from, push_##map, &pairs);                    \
        return pairs;                                                                              \
    }
#define ORDERED_KEYS(map, method, KEY, LIST)                                                       \
    LIST ORDERED_NAME(map, method)(const ORDERED(map) * self) {                                    \
        LIST keys = {};                                                                            \
        ordered_each(ORDERED_TYPE(map), self->root, nullptr, push_key_##map, &keys);               \
        return keys;                                                                               \
    }
#define ORDERED_PUSH_KEY(map, KEY, LIST)                                                           \
    static bool push_key_##map(void *keys, const void *key, void *) {                              \
        PUSH((LIST *)keys, *(KEY const *)key);                                                     \
        return false;                                                                              \
    }
// `PARAMETER` is how the visitor takes a value, and `PASSED` makes it from `value`.
#define ORDERED_FOR_EACH(map, KEY, VALUE, PARAMETER, PASSED)                                       \
    struct visit_##map {                                                                           \
        void (*call)(void *context, KEY, PARAMETER);                                               \
        void *context;                                                                             \
    };                                                                                             \
    static bool visit_##map(void *with_, const void *key, void *value_) {                          \
        const struct visit_##map *with = with_;                                                    \
        VALUE const *value = value_;                                                               \
        with->call(with->context, *(KEY const *)key, PASSED);                                      \
        return false;                                                                              \
    }                                                                                              \
    void ORDERED_NAME(map, for_each)(const ORDERED(map) * self, void (*f)(void *context, KEY, PARAMETER), \
                                     void *context) {                                              \
        ordered_each(ORDERED_TYPE(map), self->root, nullptr, visit_##map, &(struct visit_##map){f, context}); \
    }
// Until the visitor returns true.
#define ORDERED_FOR_EACH_FROM(map, KEY, by, VALUE, PARAMETER, PASSED)                              \
    struct visit_from_##map {                                                                      \
        bool (*call)(void *context, KEY, PARAMETER);                                               \
        void *context;                                                                             \
    };                                                                                             \
    static bool visit_from_##map(void *with_, const void *key, void *value_) {                     \
        const struct visit_from_##map *with = with_;                                               \
        VALUE const *value = value_;                                                               \
        return with->call(with->context, *(KEY const *)key, PASSED);                               \
    }                                                                                              \
    void ORDERED_NAME(map, for_each_from_##by)(const ORDERED(map) * self, KEY from,                \
                                               bool (*f)(void *context, KEY, PARAMETER), void *context) { \
        ordered_each(ORDERED_TYPE(map), self->root, &from, visit_from_##map,                       \
                     &(struct visit_from_##map){f, context});                                      \
    }
// Collects a short list by insertion; a later entry replaces an earlier one of the same key.
#define ORDERED_SMALL_MAP(map)                                                                     \
    struct map##_map ordered_small_map_##map(struct map##_pair_list entries) {                     \
        struct map##_map all = {};                                                                 \
        EACH (entry, entries)                                                                      \
            map##_map_put(&all, entry->first, entry->second);                                      \
        return all;                                                                                \
    }
#endif
