// layout/api/src/child_list.rs
#include "layout.h"

enum : uint8_t { INLINE_UNHELD = 0 };
enum : uint8_t { INLINE_HELD = 1 };
enum : uint8_t { INLINE_BORROWED = 2 };

static void child_list_hold_slow(struct child_list *self, const struct fragment_arena *arena);

// child_list.rs:564-631
void child_list_push_chunked(struct child_list *self, const struct fragment_arena *arena,
                             struct placed_child child) {
    if (self->value.kind == CHILD_LIST_CHUNKS_INLINE) {
        uint32_t len = self->value.inline_.len;
        uint16_t hint = self->value.inline_.hint;
        struct placed_child_list values = {};
        EXTEND(&values, ((struct placed_child_list){self->value.inline_.buf.at, len}));
        PUSH(&values, child);
        struct child_list_chunk *chunk = BOX(child_list_chunk_new(values));
        child_list_chunk_retain(chunk, arena->store);
        self->value = (struct child_list_chunks){
            .kind = CHILD_LIST_CHUNKS_ONE,
            .one = {.held = true, .hint = hint, .chunk = chunk},
        };
        return;
    }
    size_t len = child_list_len(self);
    uint16_t hint = 0;
    switch (self->value.kind) {
    case CHILD_LIST_CHUNKS_EMPTY:
        hint = self->value.empty.hint;
        break;
    case CHILD_LIST_CHUNKS_ONE:
        hint = self->value.one.hint;
        break;
    case CHILD_LIST_CHUNKS_MANY:
        hint = self->value.many.hint;
        break;
    default:
        UNREACHABLE("entered unreachable code");
    }
    size_t last = len / CHUNK_SIZE;
    if (len % CHUNK_SIZE == 0) {
        size_t cap = hint > len ? hint - len : 0;
        if (cap < 1)
            cap = 1;
        if (cap > CHUNK_SIZE)
            cap = CHUNK_SIZE;
        struct child_list_chunk *chunk = BOX(child_list_chunk_with_capacity(cap));
        child_list_chunk_retain(chunk, arena->store);
        if (self->value.kind == CHILD_LIST_CHUNKS_MANY) {
            self->value.many.held = true;
            PUSH(self->value.many.chunks, chunk);
        } else {
            struct child_list_chunks prev = REPLACE(&self->value, (struct child_list_chunks){});
            if (prev.kind == CHILD_LIST_CHUNKS_ONE) {
                struct child_list_chunk_shared_list dir = {};
                PUSH(&dir, prev.one.chunk);
                PUSH(&dir, chunk);
                self->value = (struct child_list_chunks){
                    .kind = CHILD_LIST_CHUNKS_MANY,
                    .many = {.held = true, .hint = hint, .len = (uint32_t)len, .chunks = BOX(dir)},
                };
            } else {
                self->value = (struct child_list_chunks){
                    .kind = CHILD_LIST_CHUNKS_ONE,
                    .one = {.held = true, .hint = hint, .chunk = chunk},
                };
            }
        }
    }
    struct child_list_chunk **slot = child_list_chunk_mut(self, last);
    if (!slot)
        UNREACHABLE("a list written alone");
    PUSH(&(*slot)->values, child);
    if (self->value.kind == CHILD_LIST_CHUNKS_MANY)
        self->value.many.len++;
}

// child_list.rs:633-649
// Only a debug assertion in the Rust: nothing to check.
void child_list_written_in(const struct child_list *self, const struct fragment_arena *arena) {
    (void)self;
    (void)arena;
}

// child_list.rs:653-657
void child_list_extend(struct child_list *self, struct fragment_arena_ref_placed_child_pair_list placed) {
    EACH (pair, placed)
        child_list_push(self, pair->first, pair->second);
}

// child_list.rs:668-684
struct layout_point *child_list_index_mut(struct child_list *self, size_t idx) {
    if (idx >= child_list_len(self))
        panic(TEXT("a child"));
    switch (self->value.kind) {
    case CHILD_LIST_CHUNKS_EMPTY:
        panic(TEXT("a child"));
    case CHILD_LIST_CHUNKS_INLINE:
        return &self->value.inline_.buf.at[idx].offset;
    case CHILD_LIST_CHUNKS_ONE:
        return &self->value.one.chunk->values.at[idx].offset;
    case CHILD_LIST_CHUNKS_MANY:
        return &self->value.many.chunks->at[idx / CHUNK_SIZE]->values.at[idx % CHUNK_SIZE].offset;
    }
    UNREACHABLE("entered unreachable code");
}

// child_list.rs:689-695
struct child_list_chunk **child_list_chunk_mut(struct child_list *self, size_t at) {
    switch (self->value.kind) {
    case CHILD_LIST_CHUNKS_EMPTY:
    case CHILD_LIST_CHUNKS_INLINE:
        return nullptr;
    case CHILD_LIST_CHUNKS_ONE:
        return &self->value.one.chunk;
    case CHILD_LIST_CHUNKS_MANY: {
        struct child_list_chunk_shared_list *chunks = self->value.many.chunks;   // held by this list alone
        return at < chunks->count ? &chunks->at[at] : nullptr;
    }
    }
    UNREACHABLE("entered unreachable code");
}

// child_list.rs:699-704
void child_list_hold(struct child_list *self, const struct fragment_arena *arena) {
    if (!child_list_is_retained(self) && !child_list_is_empty(self))
        child_list_hold_slow(self, arena);
}

// child_list.rs:706-733
static void child_list_hold_slow(struct child_list *self, const struct fragment_arena *arena) {
    switch (self->value.kind) {
    case CHILD_LIST_CHUNKS_EMPTY:
        break;
    case CHILD_LIST_CHUNKS_INLINE:
        for (uint8_t i = 0; i < self->value.inline_.len; i++)
            fragment_arena_retain(arena, self->value.inline_.buf.at[i].fragment);
        self->value.inline_.arena = arena->store;
        self->value.inline_.state = INLINE_HELD;
        break;
    case CHILD_LIST_CHUNKS_ONE:
    case CHILD_LIST_CHUNKS_MANY:
        child_list_bind(self, arena->store);
        EACH (chunk, child_list_chunks(self))
            fragment_arena_own(arena, *chunk);
        if (self->value.kind == CHILD_LIST_CHUNKS_ONE)
            self->value.one.held = true;
        else
            self->value.many.held = true;
        break;
    }
}

// child_list.rs:736-749
void child_list_give(struct child_list *self) {
    switch (self->value.kind) {
    case CHILD_LIST_CHUNKS_EMPTY:
        break;
    case CHILD_LIST_CHUNKS_INLINE:
        if (self->value.inline_.state == INLINE_HELD)
            self->value.inline_.arena = nullptr;
        self->value.inline_.state = INLINE_UNHELD;
        break;
    case CHILD_LIST_CHUNKS_ONE:
        self->value.one.held = false;
        break;
    case CHILD_LIST_CHUNKS_MANY:
        self->value.many.held = false;
        break;
    }
}

// child_list.rs:753-781
void child_list_take_into(struct child_list *self, const struct fragment_arena *arena) {
    switch (self->value.kind) {
    case CHILD_LIST_CHUNKS_EMPTY:
        return;
    case CHILD_LIST_CHUNKS_INLINE:
        if (self->value.inline_.state == INLINE_BORROWED) {
            self->value.inline_.state = INLINE_UNHELD;
            return;
        }
        if (self->value.inline_.state == INLINE_HELD) {
            self->value.inline_.state = INLINE_UNHELD;
            self->value.inline_.arena = nullptr;
            return;
        }
        break;
    case CHILD_LIST_CHUNKS_ONE:
        if (self->value.one.held) {
            self->value.one.held = false;
            return;
        }
        break;
    case CHILD_LIST_CHUNKS_MANY:
        if (self->value.many.held) {
            self->value.many.held = false;
            return;
        }
        break;
    }
    child_list_hold_slow(self, arena);
    child_list_give(self);
}

// child_list.rs:784-808
void child_list_abandon(struct child_list *self) {
    switch (self->value.kind) {
    case CHILD_LIST_CHUNKS_EMPTY:
        break;
    case CHILD_LIST_CHUNKS_INLINE: {
        struct fragment_storage *store = self->value.inline_.arena;
        if (store) {
            struct fragment_arena arena = {.store = store};
            for (uint8_t i = 0; i < self->value.inline_.len; i++)
                fragment_arena_release(&arena, self->value.inline_.buf.at[i].fragment);
        }
        break;
    }
    case CHILD_LIST_CHUNKS_ONE:
    case CHILD_LIST_CHUNKS_MANY: {
        struct child_list_chunk_shared_list chunks = child_list_chunks(self);
        struct child_list_chunk **first = FIRST(chunks);
        struct fragment_storage *store = first ? (*first)->arena : nullptr;
        if (store) {
            struct fragment_arena arena = {.store = store};
            fragment_arena_retire_children(&arena, child_list_released(self));
        }
        break;
    }
    }
}

// child_list.rs:810-834
struct child_list child_list_prefix(const struct child_list *self, const struct fragment_arena *arena,
                                    size_t len) {
    if (len == 0)
        return child_list_default();
    struct child_list list = {};
    if (len <= INLINE_LIST_CAP) {
        list.value = child_list_chunks_inline_from(SUBLIST(child_list_chunk_slice(self, 0), 0, len));
    } else {
        size_t whole = len / CHUNK_SIZE;
        size_t rem = len % CHUNK_SIZE;
        struct child_list_chunk_shared_list all = child_list_chunks_chunk_slice_all(&self->value);
        if (whole == 0) {
            struct placed_child_list values = COPY(SUBLIST(child_list_chunk_slice(self, 0), 0, rem));
            list.value = child_list_chunks_one(BOX(child_list_chunk_new(values)));
        } else if (whole == 1 && rem == 0) {
            list.value = child_list_chunks_one(SHARE(all.at[0]));
        } else {
            struct child_list_chunk_shared_list dir = {};
            for (size_t i = 0; i < whole; i++)
                PUSH(&dir, SHARE(all.at[i]));
            if (rem > 0) {
                struct placed_child_list values = COPY(SUBLIST(child_list_chunk_slice(self, whole), 0, rem));
                PUSH(&dir, BOX(child_list_chunk_new(values)));
            }
            list.value = child_list_chunks_many(len, BOX(dir));
        }
    }
    child_list_hold(&list, arena);
    return list;
}

// child_list.rs:835-849
void child_list_bind(struct child_list *self, struct fragment_storage *arena) {
    bool any_foreign = false;
    EACH (chunk, child_list_chunks(self)) {
        any_foreign = child_list_chunk_foreign(*chunk, arena);
        if (any_foreign)
            break;
    }
    if (!any_foreign)
        return;
    switch (self->value.kind) {
    case CHILD_LIST_CHUNKS_EMPTY:
    case CHILD_LIST_CHUNKS_INLINE:
        return;
    case CHILD_LIST_CHUNKS_ONE:
        if (child_list_chunk_foreign(self->value.one.chunk, arena))
            self->value.one.chunk = BOX(child_list_chunk_clone(self->value.one.chunk));
        return;
    case CHILD_LIST_CHUNKS_MANY:
        OWN(&self->value.many.chunks, child_list_chunk_shared_list_clone(*self->value.many.chunks));
        EACH (chunk, *self->value.many.chunks) {
            if (child_list_chunk_foreign(*chunk, arena))
                *chunk = BOX(child_list_chunk_clone(*chunk));
        }
        return;
    }
}

// child_list.rs:851-853
struct child_list_chunk_shared_list child_list_chunks(const struct child_list *self) {
    return child_list_chunks_chunk_slice_all(&self->value);
}

// child_list.rs:870-880
struct released child_list_released(const struct child_list *self) {
    struct released out = {.len = child_list_len(self)};
    switch (self->value.kind) {
    case CHILD_LIST_CHUNKS_EMPTY:
    case CHILD_LIST_CHUNKS_INLINE:
        break;
    case CHILD_LIST_CHUNKS_ONE:
        out.chunks.kind = RELEASED_CHUNKS_ONE;
        out.chunks.one = SHARE(self->value.one.chunk);
        break;
    case CHILD_LIST_CHUNKS_MANY:
        out.chunks.kind = RELEASED_CHUNKS_MANY;
        out.chunks.many = SHARE(self->value.many.chunks);
        break;
    }
    return out;
}

// child_list.rs:883-885
bool released_is_empty(const struct released *self) {
    return self->len == 0;
}

// child_list.rs:887-907
struct child_list_chunk *released_take_last_chunk(struct released *self) {
    if (self->len == 0)
        return nullptr;
    size_t index = (self->len - 1) / CHUNK_SIZE;
    struct child_list_chunk *chunk = nullptr;
    switch (self->chunks.kind) {
    case RELEASED_CHUNKS_EMPTY:
        return nullptr;
    case RELEASED_CHUNKS_ONE:
        chunk = REPLACE(&self->chunks, (struct released_chunks){}).one;
        break;
    case RELEASED_CHUNKS_MANY: {
        struct child_list_chunk_shared_list *chunks = self->chunks.many;
        if (!is_shared(chunks) && chunks->count == index + 1)
            chunk = *POP(chunks);
        else
            chunk = SHARE(chunks->at[index]);
        break;
    }
    }
    self->len -= chunk->values.count;
    return chunk;
}

// child_list.rs:908-914
struct child_list_chunk_shared_list_option released_take_directory(struct released self) {
    switch (self.chunks.kind) {
    case RELEASED_CHUNKS_EMPTY:
        return (struct child_list_chunk_shared_list_option){true, {}};
    case RELEASED_CHUNKS_ONE:
        return (struct child_list_chunk_shared_list_option){
            true,
            LIST_OF(struct child_list_chunk_shared_list, self.chunks.one),
        };
    case RELEASED_CHUNKS_MANY:
        if (is_shared(self.chunks.many))
            return (struct child_list_chunk_shared_list_option){};
        return (struct child_list_chunk_shared_list_option){true, *self.chunks.many};
    }
    UNREACHABLE("entered unreachable code");
}

// child_list.rs:926-931
struct placed_children placed_children_with_hint(const struct fragment_arena *arena, size_t expected) {
    return (struct placed_children){.arena = arena, .list = child_list_with_hint(expected)};
}

// child_list.rs:934-936
size_t placed_children_len(const struct placed_children *self) {
    return child_list_len(&self->list);
}

// child_list.rs:944-964
void placed_children_push_retained(struct placed_children *self, struct placed_child child) {
    // Written where it stays: a list built with its first child would be copied.
    if (self->list.value.kind == CHILD_LIST_CHUNKS_EMPTY) {
        uint16_t hint = self->list.value.empty.hint;
        self->list.value = (struct child_list_chunks){
            .kind = CHILD_LIST_CHUNKS_INLINE,
            .inline_ =
                {
                    .len = 0,
                    .state = INLINE_BORROWED,
                    .hint = hint,
                    .arena = nullptr,
                    .buf = {{ZERO_PLACED, ZERO_PLACED, ZERO_PLACED, ZERO_PLACED}},
                },
        };
    }
    if (self->list.value.kind == CHILD_LIST_CHUNKS_INLINE
        && (size_t)self->list.value.inline_.len < INLINE_LIST_CAP) {
        self->list.value.inline_.buf.at[self->list.value.inline_.len] = child;
        self->list.value.inline_.len++;
        return;
    }
    child_list_push_chunked(&self->list, self->arena, child);
}

// child_list.rs:966-968
struct placed_child_list placed_children_iter(const struct placed_children *self) {
    return child_list_iter(&self->list);
}

// child_list.rs:971-973
struct child_list placed_children_finish(struct placed_children self) {
    return TAKE(&self.list);
}

// child_list.rs:978-990
void placed_children_drop(struct placed_children *self) {
    const struct child_list_chunks *value = &self->list.value;
    if (value->kind == CHILD_LIST_CHUNKS_INLINE && value->inline_.state == INLINE_BORROWED) {
        for (uint8_t i = 0; i < value->inline_.len; i++)
            fragment_arena_release(self->arena, value->inline_.buf.at[i].fragment);
    }
}
