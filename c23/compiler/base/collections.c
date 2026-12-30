#include "common.h"

void list_grow(void **at, uint32_t *room, uint32_t count, uint32_t more, size_t size) {
    uint32_t next = count + count / 2 + 4;
    if (next < count + more) next = count + more;
    if (*room) {
        *at = reallocate(*at, (size_t)*room * size, (size_t)next * size);
    } else {
        // A list without room of its own shares its elements with another.
        void *own = reallocate(nullptr, 0, (size_t)next * size);
        if (count) memcpy(own, *at, count * size);
        *at = own;
    }
    *room = next;
}

int slice_order(const void *a, const void *b) {
    return slice_compare(*(const struct slice *)a, *(const struct slice *)b);
}
int u32_order(const void *a, const void *b) {
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return (x > y) - (x < y);
}
int size_order(const void *a, const void *b) {
    size_t x = *(const size_t *)a, y = *(const size_t *)b;
    return (x > y) - (x < y);
}

struct sorting {
    size_t size;
    order *plain;
    int (*by)(void *context, const void *a, const void *b);
    void *context;
};
static int in_order(const struct sorting *s, const void *a, const void *b) {
    return s->plain ? s->plain(a, b) : s->by(s->context, a, b);
}

// Merges upward from runs of eight sorted by insertion.
static void merge_sort(char *at, uint32_t count, const struct sorting *s) {
    size_t size = s->size;
    if (count < 2) return;
    char *other = allocate((size_t)count * size), *moved = allocate(size);
    for (uint32_t start = 0; start < count; start += 8) {
        uint32_t end = min_u32(start + 8, count);
        for (uint32_t i = start + 1; i < end; i++) {
            uint32_t to = i;
            while (to > start && in_order(s, at + (to - 1) * size, at + i * size) > 0) to--;
            if (to == i) continue;
            memcpy(moved, at + i * size, size);
            memmove(at + (to + 1) * size, at + to * size, (i - to) * size);
            memcpy(at + to * size, moved, size);
        }
    }
    char *from = at, *into = other;
    for (uint32_t run = 8; run < count; run *= 2) {
        for (uint32_t start = 0; start < count; start += 2 * run) {
            uint32_t middle = min_u32(start + run, count), end = min_u32(start + 2 * run, count);
            uint32_t a = start, b = middle, to = start;
            while (a < middle && b < end)
                memcpy(into + to++ * size, from + (in_order(s, from + a * size, from + b * size) <= 0 ? a++ : b++) * size, size);
            memcpy(into + to * size, from + a * size, (middle - a) * size);
            to += middle - a;
            memcpy(into + to * size, from + b * size, (end - b) * size);
        }
        char *swapped = from;
        from = into;
        into = swapped;
        if (run > count / 2) break;
    }
    if (from != at) memcpy(at, from, (size_t)count * size);
    release(other);
    release(moved);
}
void sort(void *at, uint32_t count, size_t size, order *by) {
    merge_sort(at, count, &(struct sorting){.size = size, .plain = by});
}
void sort_with(void *at, uint32_t count, size_t size, int (*by)(void *context, const void *a, const void *b),
               void *context) {
    merge_sort(at, count, &(struct sorting){.size = size, .by = by, .context = context});
}

uint32_t sorted_place(const void *at, uint32_t count, size_t size, const void *key, order *by) {
    uint32_t low = 0;
    while (low < count) {
        uint32_t middle = low + (count - low) / 2;
        if (by((const char *)at + middle * size, key) < 0)
            low = middle + 1;
        else
            count = middle;
    }
    return low;
}
uint32_t sorted_find(const void *at, uint32_t count, size_t size, const void *key, order *by) {
    uint32_t place = sorted_place(at, count, size, key, by);
    return place < count && !by((const char *)at + place * size, key) ? place : NONE;
}
uint32_t sorted_add(void **at, uint32_t *count, uint32_t *room, size_t size, const void *key, size_t key_size,
                    order *by, bool *added) {
    // Keys often arrive in order.
    uint32_t place = *count && by((char *)*at + (*count - 1) * size, key) < 0
                         ? *count
                         : sorted_place(*at, *count, size, key, by);
    if (place < *count && !by((char *)*at + place * size, key)) {
        *added = false;
        return place;
    }
    if (*count >= *room) list_grow(at, room, *count, 1, size);
    char *entry = (char *)*at + place * size;
    memmove(entry + size, entry, (*count - place) * size);
    memset(entry, 0, size);
    memcpy(entry, key, key_size);
    ++*count;
    *added = true;
    return place;
}

// ---- Numbers by hash -----------------------------------------------------------

uint32_t hash_index_find(struct hash_index index, uint64_t hash, bool (*equal)(void *context, uint32_t number),
                         void *context) {
    if (!index.count) return NONE;
    for (uint32_t i = (uint32_t)hash & (index.room - 1); index.at[i].used; i = (i + 1) & (index.room - 1))
        if (index.at[i].hash == hash && equal(context, index.at[i].number)) return index.at[i].number;
    return NONE;
}

static void place_number(struct hash_index *index, uint64_t hash, uint32_t number) {
    uint32_t i = (uint32_t)hash & (index->room - 1);
    while (index->at[i].used)
        i = (i + 1) & (index->room - 1);
    index->at[i] = (struct hash_place){hash, number, true};
}

void hash_index_add(struct hash_index *index, uint64_t hash, uint32_t number) {
    if ((index->count + 1) * 4 > index->room * 3) {
        struct hash_index old = *index;
        index->room = old.room ? old.room * 2 : 16;
        index->at = allocate(index->room * sizeof *index->at);
        for (uint32_t i = 0; i < old.room; i++)
            if (old.at[i].used) place_number(index, old.at[i].hash, old.at[i].number);
        release(old.at);
    }
    place_number(index, hash, number);
    index->count++;
}

bool hash_index_remove(struct hash_index *index, uint64_t hash, uint32_t number) {
    if (!index->count) return false;
    uint32_t mask = index->room - 1, i = (uint32_t)hash & mask;
    for (; index->at[i].used; i = (i + 1) & mask) {
        if (index->at[i].hash != hash || index->at[i].number != number) continue;
        // Close the gap: move back each later one that a search would no longer reach.
        for (uint32_t next = (i + 1) & mask; index->at[next].used; next = (next + 1) & mask) {
            uint32_t home = (uint32_t)index->at[next].hash & mask;
            if (((next - home) & mask) >= ((next - i) & mask)) {
                index->at[i] = index->at[next];
                i = next;
            }
        }
        index->at[i] = (struct hash_place){};
        index->count--;
        return true;
    }
    return false;
}

// ---- Lists and sets of text ----------------------------------------------------

struct slice_list slice_list_clone(struct slice_list x) { return COPY(x); }

bool slice_list_equal(struct slice_list a, struct slice_list b) {
    if (a.count != b.count)
        return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!slice_equal(a.at[i], b.at[i]))
            return false;
    return true;
}

int slice_list_compare(struct slice_list a, struct slice_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i], b.at[i]);
        if (order)
            return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}

static struct slice_list listed(struct slice_set x) { return (struct slice_list){x.at, x.count, x.room}; }

struct slice_set slice_set_clone(struct slice_set x) { return COPY(x); }
bool slice_set_equal(struct slice_set a, struct slice_set b) { return slice_list_equal(listed(a), listed(b)); }
int slice_set_compare(struct slice_set a, struct slice_set b) { return slice_list_compare(listed(a), listed(b)); }
