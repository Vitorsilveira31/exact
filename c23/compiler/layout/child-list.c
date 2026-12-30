// layout/api/src/child_list.rs
#include "layout.h"

enum : uint8_t { INLINE_UNHELD = 0 };
enum : uint8_t { INLINE_HELD = 1 };
enum : uint8_t { INLINE_BORROWED = 2 };

static struct placed_child_list_option child_list_single_slice(const struct child_list *self);
static void child_list_push_inner(struct child_list *self, const struct fragment_arena *arena,
                                  struct placed_child child);

// The inline buffer's children: the first `len` entries.
static struct placed_child_list inline_view(const struct child_list_chunks *self) {
    return (struct placed_child_list){.at = (struct placed_child *)self->inline_.buf.at,
                                      .count = self->inline_.len};
}

// Chunks::clone: the same storage, with each shared part counted once more.
static struct child_list_chunks chunks_clone(const struct child_list_chunks *self) {
    switch (self->kind) {
    case CHILD_LIST_CHUNKS_EMPTY:
        return (struct child_list_chunks){.kind = CHILD_LIST_CHUNKS_EMPTY, .empty = {.hint = 0}};
    case CHILD_LIST_CHUNKS_INLINE:
        return child_list_chunks_inline_from(inline_view(self));
    case CHILD_LIST_CHUNKS_ONE:
        return child_list_chunks_one(SHARE(self->one.chunk));
    case CHILD_LIST_CHUNKS_MANY:
        return child_list_chunks_many(self->many.len, SHARE(self->many.chunks));
    }
    UNREACHABLE("a list's storage");
}

// Two directories are equal when their chunks are equal, in order.
static bool chunk_directory_equal(const struct child_list_chunk_shared_list *a,
                                  const struct child_list_chunk_shared_list *b) {
    if (a->count != b->count)
        return false;
    for (uint32_t i = 0; i < a->count; i++)
        if (!child_list_chunk_equal(a->at[i], b->at[i]))
            return false;
    return true;
}

// Moves one retained reference from `old` to `item` when they name different fragments.
static void child_list_retarget_fragment(const struct fragment_arena *arena, struct placed_child old,
                                         struct placed_child item) {
    if (old.fragment.value != item.fragment.value) {
        fragment_arena_retain(arena, item.fragment);
        fragment_arena_release(arena, old.fragment);
    }
}

// Gives the list its own copy of a chunk that another list shares.
static void child_list_unshare_chunk(const struct fragment_arena *arena, struct child_list_chunk **chunk) {
    if (!is_shared(*chunk))
        return;
    struct child_list_chunk *copy = BOX(child_list_chunk_clone(*chunk));
    fragment_arena_own(arena, copy);
    struct child_list_chunk *old = *chunk;
    *chunk = copy;
    fragment_arena_disown(arena, old);
}

static void shift_placed(struct placed_child *p, struct layout_point delta) {
    p->offset.x = layout_unit_add_add(p->offset.x, delta.x);
    p->offset.y = layout_unit_add_add(p->offset.y, delta.y);
}

// The element `i` of a list of `len` elements, with the check of Rust's indexing.
static struct placed_child *child_slot(struct placed_child *at, size_t len, size_t i) {
    if (i >= len)
        panic(format("index out of bounds: the len is {} but the index is {}", len, i));
    return &at[i];
}

// child_list.rs:24-30
const struct placed_child ZERO_PLACED = {.offset = {.x = {0}, .y = {0}}, .fragment = {0}};

// child_list.rs:41-43
struct child_list_chunk child_list_chunk_clone(struct child_list_chunk *self) {
    return child_list_chunk_new(placed_child_list_clone(self->values));
}

// child_list.rs:51-53
bool child_list_chunk_equal(struct child_list_chunk *self, struct child_list_chunk *other) {
    return placed_child_list_equal(self->values, other->values);
}

// child_list.rs:64-66
struct placed_child_list child_list_chunk_deref(struct child_list_chunk *self) {
    return self->values;
}

// child_list.rs:69-75
struct child_list_chunk child_list_chunk_new(struct placed_child_list values) {
    return (struct child_list_chunk){.values = values};
}

// child_list.rs:76-78
struct child_list_chunk child_list_chunk_with_capacity(size_t cap) {
    (void)cap;
    return child_list_chunk_new((struct placed_child_list){});
}

// child_list.rs:79-81
bool child_list_chunk_foreign(struct child_list_chunk *self, struct fragment_storage *arena) {
    return self->owners != 0 && self->arena != arena;
}

// child_list.rs:82-89
bool child_list_chunk_retain(struct child_list_chunk *self, struct fragment_storage *arena) {
    bool first = self->owners == 0;
    if (first)
        self->arena = arena;
    self->owners++;
    return first;
}

// child_list.rs:90-94
bool child_list_chunk_release(struct child_list_chunk *self) {
    size_t n = self->owners - 1;
    self->owners = n;
    return n == 0;
}

// child_list.rs:111-113
struct child_list child_list_default(void) {
    return (struct child_list){.value = {.kind = CHILD_LIST_CHUNKS_EMPTY, .empty = {.hint = 0}}};
}

// child_list.rs:124-142
bool child_list_equal(const struct child_list *self, const struct child_list *other) {
    if (child_list_len(self) != child_list_len(other))
        return false;
    const struct child_list_chunks *a = &self->value;
    const struct child_list_chunks *b = &other->value;
    if (a->kind != b->kind)
        return false;
    switch (a->kind) {
    case CHILD_LIST_CHUNKS_EMPTY:
        return true;
    case CHILD_LIST_CHUNKS_INLINE:
        return placed_child_list_equal(inline_view(a), inline_view(b));
    case CHILD_LIST_CHUNKS_ONE:
        return child_list_chunk_equal(a->one.chunk, b->one.chunk);
    case CHILD_LIST_CHUNKS_MANY:
        return chunk_directory_equal(a->many.chunks, b->many.chunks);
    }
    UNREACHABLE("a list's storage");
}

// child_list.rs:158-165
struct child_list child_list_clone(const struct child_list *self) {
    return (struct child_list){.value = chunks_clone(&self->value)};
}

// child_list.rs:169-173
void child_list_drop(struct child_list *self) {
    if (child_list_is_held(self))
        child_list_abandon(self);
}

// child_list.rs:204-210
struct child_list_chunk_shared_list child_list_chunks_chunk_slice_all(const struct child_list_chunks *self) {
    switch (self->kind) {
    case CHILD_LIST_CHUNKS_EMPTY:
    case CHILD_LIST_CHUNKS_INLINE:
        return (struct child_list_chunk_shared_list){};
    case CHILD_LIST_CHUNKS_ONE:
        return (struct child_list_chunk_shared_list){.at = (struct child_list_chunk **)&self->one.chunk,
                                                     .count = 1};
    case CHILD_LIST_CHUNKS_MANY:
        return *self->many.chunks;
    }
    UNREACHABLE("a list's storage");
}

// child_list.rs:241-251
struct child_list_chunks child_list_chunks_inline_from(struct placed_child_list slice) {
    struct placed_child_x4 buf = {{ZERO_PLACED, ZERO_PLACED, ZERO_PLACED, ZERO_PLACED}};
    for (uint32_t i = 0; i < slice.count; i++)
        buf.at[i] = slice.at[i];
    return (struct child_list_chunks){
        .kind = CHILD_LIST_CHUNKS_INLINE,
        .inline_ =
            {.len = (uint8_t)slice.count, .state = INLINE_UNHELD, .hint = 0, .arena = nullptr, .buf = buf},
    };
}

// child_list.rs:252-258
struct child_list_chunks child_list_chunks_one(struct child_list_chunk *chunk) {
    return (struct child_list_chunks){
        .kind = CHILD_LIST_CHUNKS_ONE,
        .one = {.held = false, .hint = 0, .chunk = chunk},
    };
}

// child_list.rs:259-266
struct child_list_chunks child_list_chunks_many(size_t len, struct child_list_chunk_shared_list *chunks) {
    return (struct child_list_chunks){
        .kind = CHILD_LIST_CHUNKS_MANY,
        .many = {.held = false, .hint = 0, .len = (uint32_t)len, .chunks = chunks},
    };
}

// child_list.rs:331-337
bool child_list_is_held(const struct child_list *self) {
    switch (self->value.kind) {
    case CHILD_LIST_CHUNKS_EMPTY:
        return false;
    case CHILD_LIST_CHUNKS_INLINE:
        return self->value.inline_.state == INLINE_HELD;
    case CHILD_LIST_CHUNKS_ONE:
        return self->value.one.held;
    case CHILD_LIST_CHUNKS_MANY:
        return self->value.many.held;
    }
    UNREACHABLE("a list's storage");
}

// child_list.rs:339-345
bool child_list_is_retained(const struct child_list *self) {
    switch (self->value.kind) {
    case CHILD_LIST_CHUNKS_EMPTY:
        return false;
    case CHILD_LIST_CHUNKS_INLINE:
        return self->value.inline_.state != INLINE_UNHELD;
    case CHILD_LIST_CHUNKS_ONE:
        return self->value.one.held;
    case CHILD_LIST_CHUNKS_MANY:
        return self->value.many.held;
    }
    UNREACHABLE("a list's storage");
}

// child_list.rs:348-352
struct child_list child_list_with_hint(size_t expected) {
    size_t capped = expected < UINT16_MAX ? expected : UINT16_MAX;
    return (struct child_list){
        .value = {.kind = CHILD_LIST_CHUNKS_EMPTY, .empty = {.hint = (uint16_t)capped}}};
}

// child_list.rs:355-362
// Contiguous slice when the list fits in a single inline buffer or single chunk.
static struct placed_child_list_option child_list_single_slice(const struct child_list *self) {
    switch (self->value.kind) {
    case CHILD_LIST_CHUNKS_EMPTY:
        return (struct placed_child_list_option){true, {}};
    case CHILD_LIST_CHUNKS_INLINE:
        return (struct placed_child_list_option){true, inline_view(&self->value)};
    case CHILD_LIST_CHUNKS_ONE:
        return (struct placed_child_list_option){true, self->value.one.chunk->values};
    case CHILD_LIST_CHUNKS_MANY:
        return (struct placed_child_list_option){};
    }
    UNREACHABLE("a list's storage");
}

// child_list.rs:364-371
size_t child_list_len(const struct child_list *self) {
    switch (self->value.kind) {
    case CHILD_LIST_CHUNKS_EMPTY:
        return 0;
    case CHILD_LIST_CHUNKS_INLINE:
        return self->value.inline_.len;
    case CHILD_LIST_CHUNKS_ONE:
        return self->value.one.chunk->values.count;
    case CHILD_LIST_CHUNKS_MANY:
        return self->value.many.len;
    }
    UNREACHABLE("a list's storage");
}

// child_list.rs:373-375
bool child_list_is_empty(const struct child_list *self) {
    return self->value.kind == CHILD_LIST_CHUNKS_EMPTY;
}

// child_list.rs:377-379
struct placed_child_option child_list_get(const struct child_list *self, size_t idx) {
    struct placed_child_list chunk = child_list_chunk_slice(self, idx / CHUNK_SIZE);
    size_t at = idx % CHUNK_SIZE;
    if (at >= chunk.count)
        return (struct placed_child_option){};
    return (struct placed_child_option){true, chunk.at[at]};
}

// child_list.rs:381-386
struct placed_child_list_option child_list_inline_slice(const struct child_list *self) {
    if (self->value.kind != CHILD_LIST_CHUNKS_INLINE)
        return (struct placed_child_list_option){};
    return (struct placed_child_list_option){true, inline_view(&self->value)};
}

// child_list.rs:389-395
struct placed_child_list child_list_chunk_slice(const struct child_list *self, size_t chunk_idx) {
    if (self->value.kind == CHILD_LIST_CHUNKS_MANY) {
        struct child_list_chunk_shared_list *chunks = self->value.many.chunks;
        if (chunk_idx < chunks->count)
            return chunks->at[chunk_idx]->values;
        return (struct placed_child_list){};
    }
    if (chunk_idx == 0)
        return child_list_single_slice(self).value;
    return (struct placed_child_list){};
}

// child_list.rs:397-407
struct placed_child_list child_list_iter(const struct child_list *self) {
    switch (self->value.kind) {
    case CHILD_LIST_CHUNKS_EMPTY:
        return (struct placed_child_list){};
    case CHILD_LIST_CHUNKS_INLINE:
        return inline_view(&self->value);
    case CHILD_LIST_CHUNKS_ONE:
        return self->value.one.chunk->values;
    case CHILD_LIST_CHUNKS_MANY: {
        struct placed_child_list out = {};
        EACH (chunk, *self->value.many.chunks)
            EACH (child, (*chunk)->values)
                PUSH(&out, *child);
        return out;
    }
    }
    UNREACHABLE("a list's storage");
}

// child_list.rs:409-415
bool child_list_chunk_ptr_eq(const struct child_list *self, const struct child_list *other, size_t chunk) {
    struct child_list_chunk_shared_list a = child_list_chunks_chunk_slice_all(&self->value);
    struct child_list_chunk_shared_list b = child_list_chunks_chunk_slice_all(&other->value);
    return chunk < a.count && chunk < b.count && a.at[chunk] == b.at[chunk];
}

// child_list.rs:419-447
void child_list_replace(struct child_list *self, const struct fragment_arena *arena, size_t idx,
                        struct placed_child item) {
    struct placed_child_option current = child_list_get(self, idx);
    if (current.some && placed_child_equal(current.value, item))
        return;
    child_list_hold(self, arena);
    if (self->value.kind == CHILD_LIST_CHUNKS_INLINE) {
        struct placed_child *slot = child_slot(self->value.inline_.buf.at, INLINE_LIST_CAP, idx);
        struct placed_child old = *slot;
        *slot = item;
        child_list_retarget_fragment(arena, old, item);
        return;
    }
    if (self->value.kind == CHILD_LIST_CHUNKS_MANY)
        OWN(&self->value.many.chunks, child_list_chunk_shared_list_clone(*self->value.many.chunks));
    struct child_list_chunk **chunk = child_list_chunk_mut(self, idx / CHUNK_SIZE);
    if (!chunk)
        UNREACHABLE("a child's chunk");
    child_list_unshare_chunk(arena, chunk);
    struct child_list_chunk *owned = *chunk;
    struct placed_child *slot = child_slot(owned->values.at, owned->values.count, idx % CHUNK_SIZE);
    struct placed_child old = *slot;
    *slot = item;
    child_list_retarget_fragment(arena, old, item);
}

// child_list.rs:450-464
void child_list_shift_y_from(struct child_list *self, const struct fragment_arena *arena, size_t start,
                             struct layout_unit dy) {
    child_list_shift_from(self, arena, start, (struct layout_point){.x = LAYOUT_UNIT_ZERO, .y = dy});
}

// child_list.rs:466-513
void child_list_shift_from(struct child_list *self, const struct fragment_arena *arena, size_t start,
                           struct layout_point delta) {
    size_t len = child_list_len(self);
    if (layout_point_equal(delta, (struct layout_point){}) || start >= len)
        return;
    child_list_hold(self, arena);
    switch (self->value.kind) {
    case CHILD_LIST_CHUNKS_EMPTY:
        break;
    case CHILD_LIST_CHUNKS_INLINE:
        for (size_t i = start; i < self->value.inline_.len; i++)
            shift_placed(&self->value.inline_.buf.at[i], delta);
        break;
    case CHILD_LIST_CHUNKS_ONE: {
        child_list_unshare_chunk(arena, &self->value.one.chunk);
        struct child_list_chunk *chunk = self->value.one.chunk;
        for (size_t i = start; i < chunk->values.count; i++)
            shift_placed(&chunk->values.at[i], delta);
        break;
    }
    case CHILD_LIST_CHUNKS_MANY: {
        OWN(&self->value.many.chunks, child_list_chunk_shared_list_clone(*self->value.many.chunks));
        struct child_list_chunk_shared_list *dir = self->value.many.chunks;
        size_t first_chunk = start / CHUNK_SIZE;
        for (size_t ci = first_chunk; ci < dir->count; ci++) {
            child_list_unshare_chunk(arena, &dir->at[ci]);
            size_t lo = ci == first_chunk ? start % CHUNK_SIZE : 0;
            struct child_list_chunk *chunk = dir->at[ci];
            for (size_t i = lo; i < chunk->values.count; i++)
                shift_placed(&chunk->values.at[i], delta);
        }
        break;
    }
    }
}

// child_list.rs:516-519
void child_list_push(struct child_list *self, const struct fragment_arena *arena, struct placed_child child) {
    child_list_push_inner(self, arena, child);
    fragment_arena_retain(arena, child.fragment);
}

// child_list.rs:523-525
void child_list_push_retained(struct child_list *self, const struct fragment_arena *arena,
                              struct placed_child child) {
    child_list_push_inner(self, arena, child);
}

// child_list.rs:527-562
static void child_list_push_inner(struct child_list *self, const struct fragment_arena *arena,
                                  struct placed_child child) {
    if (self->value.kind == CHILD_LIST_CHUNKS_EMPTY) {
        uint16_t hint = self->value.empty.hint;
        if (hint <= INLINE_LIST_CAP)
            self->value = (struct child_list_chunks){
                .kind = CHILD_LIST_CHUNKS_INLINE,
                .inline_ = {.len = 0,
                            .state = INLINE_HELD,
                            .hint = hint,
                            .arena = arena->store,
                            .buf = {{ZERO_PLACED, ZERO_PLACED, ZERO_PLACED, ZERO_PLACED}}},
            };
    }
    if (self->value.kind == CHILD_LIST_CHUNKS_INLINE && self->value.inline_.len < INLINE_LIST_CAP) {
        self->value.inline_.buf.at[self->value.inline_.len] = child;
        self->value.inline_.len++;
        return;
    }
    child_list_push_chunked(self, arena, child);
}
