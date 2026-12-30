// engine/core/src/directory.rs: a sparse directory from a number to a value, written once for every
// type of value. `directory.c` works on the bytes of values; the macros here make the typed functions.
#ifndef CORE_DIRECTORY_H
#define CORE_DIRECTORY_H
#include "core.h"

// How a directory keeps its values: their size, 0 for a set of keys, and how one is cloned when its
// node is copied. Values without `clone` are plain bytes.
struct directory_type {
    uint32_t size;
    void (*clone)(void *to, const void *from);
};

// The value of a key, or null. A set of keys gives any address for a key that it has.
void *directory_find(const struct directory_node *node, uint64_t key, uint32_t size);
// The value of a key where it may be changed, or null. An absent key copies nothing.
void *directory_find_owned(const struct directory_type *type, struct directory_node **root, uint64_t key);
void directory_put(const struct directory_type *type, struct directory_node **root, uint64_t key,
                   const void *value);
void directory_drop(const struct directory_type *type, struct directory_node **root, uint64_t key);
// Visits every value in ascending order of the keys.
void directory_each(const struct directory_node *node, uint32_t size,
                    void (*visit)(void *context, uint64_t key, void *value), void *context);
// Splices the subtree `new` into the one at `place`; its values win. Only for values that no leaf packs.
void directory_merge(const struct directory_type *type, struct directory_node **place,
                     struct directory_node *new);

// ---- The functions of each directory ------------------------------------------------------------

#define DIRECTORY_NAME(name, method) directory_directory_##name##_##method
#define DIRECTORY(name) struct directory_directory_##name
#define DIRECTORY_TYPE(name) (&name##_type)

// `CLONE` is an expression over `from`, a pointer to the value.
#define DIRECTORY_CLONED(name, VALUE, CLONE)                                                       \
    static void clone_##name(void *to, const void *from_) {                                        \
        VALUE const *from = from_;                                                                 \
        *(VALUE *)to = CLONE;                                                                      \
    }                                                                                              \
    static const struct directory_type name##_type = {sizeof(VALUE), clone_##name};
#define DIRECTORY_PLAIN(name, VALUE) static const struct directory_type name##_type = {sizeof(VALUE), nullptr};

#define DIRECTORY_CLONE(name)                                                                      \
    DIRECTORY(name) DIRECTORY_NAME(name, clone)(const DIRECTORY(name) * self) {                    \
        return (DIRECTORY(name)){SHARE(self->value)};                                              \
    }
#define DIRECTORY_DEFAULT(name)                                                                    \
    DIRECTORY(name) DIRECTORY_NAME(name, default)(void) {                                          \
        return (DIRECTORY(name)){};                                                                \
    }
#define DIRECTORY_IS_EMPTY(name)                                                                   \
    bool DIRECTORY_NAME(name, is_empty)(const DIRECTORY(name) * self) {                            \
        return !self->value;                                                                       \
    }
// Reading a value: a copy, the pointer that it is, or a pointer to it.
#define DIRECTORY_GET(name, VALUE, OPTION)                                                         \
    OPTION DIRECTORY_NAME(name, get)(const DIRECTORY(name) * self, uint64_t key) {                 \
        VALUE const *found = directory_find(self->value, key, sizeof(VALUE));                      \
        return found ? (OPTION){true, *found} : (OPTION){};                                        \
    }
#define DIRECTORY_GET_POINTER(name, VALUE)                                                         \
    VALUE DIRECTORY_NAME(name, get)(const DIRECTORY(name) * self, uint64_t key) {                  \
        VALUE const *found = directory_find(self->value, key, sizeof(VALUE));                      \
        return found ? *found : nullptr;                                                           \
    }
#define DIRECTORY_GET_PLACE(name, VALUE)                                                           \
    const VALUE *DIRECTORY_NAME(name, get)(const DIRECTORY(name) * self, uint64_t key) {           \
        return directory_find(self->value, key, sizeof(VALUE));                                    \
    }
#define DIRECTORY_GET_MUT(name, VALUE)                                                             \
    VALUE *DIRECTORY_NAME(name, get_mut)(DIRECTORY(name) * self, uint64_t key) {                   \
        return directory_find_owned(DIRECTORY_TYPE(name), &self->value, key);                      \
    }
#define DIRECTORY_PUT(name, VALUE)                                                                 \
    void DIRECTORY_NAME(name, put)(DIRECTORY(name) * self, uint64_t key, VALUE value) {            \
        directory_put(DIRECTORY_TYPE(name), &self->value, key, &value);                            \
    }
#define DIRECTORY_REMOVE(name)                                                                     \
    void DIRECTORY_NAME(name, remove)(DIRECTORY(name) * self, uint64_t key) {                      \
        directory_drop(DIRECTORY_TYPE(name), &self->value, key);                                   \
    }
// The pairs of a directory; `SECOND` is an expression over `value`, a pointer to the value.
#define DIRECTORY_ITER(name, VALUE, PAIR, SECOND)                                                  \
    static void push_##name(void *pairs, uint64_t key, void *value_) {                             \
        VALUE *value = value_;                                                                     \
        PUSH((PAIR##_list *)pairs, ((PAIR){key, SECOND}));                                         \
    }                                                                                              \
    PAIR##_list DIRECTORY_NAME(name, iter)(const DIRECTORY(name) * self) {                         \
        PAIR##_list pairs = {};                                                                    \
        directory_each(self->value, sizeof(VALUE), push_##name, &pairs);                           \
        return pairs;                                                                              \
    }
#endif
