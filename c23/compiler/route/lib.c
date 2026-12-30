// route/src/lib.rs
#include "route.h"

// lib.rs:64-66
struct route_params route_params_new(void) {
    return (struct route_params){};
}

// lib.rs:69-71
struct route_params route_params_with_capacity(size_t capacity) {
    struct route_params params = {};
    array_reserve(&params.value, capacity);
    return params;
}

// lib.rs:73-75
bool route_params_find(const struct route_params *self, struct slice name, size_t *out, size_t *error) {
    size_t low = 0, high = self->value.count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        int order = slice_compare(self->value.at[mid].first, name);
        if (order == 0) {
            *out = mid;
            return true;
        }
        if (order < 0)
            low = mid + 1;
        else
            high = mid;
    }
    *error = low;
    return false;
}

// lib.rs:77-79
struct size_option route_params_index_of(const struct route_params *self, struct slice name) {
    size_t index = 0, error = 0;
    if (route_params_find(self, name, &index, &error))
        return (struct size_option){true, index};
    return (struct size_option){};
}

// lib.rs:81-83
void route_params_set_at(struct route_params *self, size_t index, struct slice value) {
    if (index >= self->value.count)
        UNREACHABLE("a parameter index is in range");
    self->value.at[index].second = value;
}

// lib.rs:85-89
void route_params_set_existing(struct route_params *self, struct slice name, struct slice value) {
    struct size_option index = route_params_index_of(self, name);
    if (index.some)
        self->value.at[index.value].second = value;
}

// lib.rs:92-94
struct slice_option route_params_get(const struct route_params *self, struct slice name) {
    struct size_option index = route_params_index_of(self, name);
    if (!index.some)
        return (struct slice_option){};
    return (struct slice_option){true, self->value.at[index.value].second};
}

// lib.rs:97-113
struct slice_option route_params_insert(struct route_params *self, struct slice name, struct slice value) {
    struct slice_slice_pair *last = LAST(self->value);
    if (!last || slice_compare(last->first, name) < 0) {
        PUSH(&self->value, {name, value});
        return (struct slice_option){};
    }
    size_t index = 0, error = 0;
    if (!route_params_find(self, name, &index, &error)) {
        INSERT(&self->value, error, {name, value});
        return (struct slice_option){};
    }
    struct slice old = self->value.at[index].second;
    self->value.at[index].second = value;
    return (struct slice_option){true, old};
}

// lib.rs:116-118
size_t route_params_len(const struct route_params *self) {
    return self->value.count;
}

// lib.rs:126-128
struct slice_slice_pair_list route_params_iter(const struct route_params *self) {
    return COPY(self->value);
}

// lib.rs:132-139
struct route_params route_params_from_iter(struct slice_slice_pair_list iter) {
    struct route_params params = route_params_with_capacity(iter.count);
    EACH (pair, iter)
        route_params_insert(&params, pair->first, pair->second);
    return params;
}
