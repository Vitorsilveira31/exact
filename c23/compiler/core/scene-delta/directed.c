// engine/core/src/scene_delta/directed.rs
#include "../core.h"

enum : uint32_t { PAGE_SLOTS = 4096 };
enum : uint32_t { PAGE_WORDS = 64, SET_PAGES = 16 };

// directed.rs:14
_Static_assert(SLOT_LIMIT % PAGE_SLOTS == 0, "a slot limit fills whole pages");

// directed.rs:23-28
struct directed_page directed_page_default(void) {
    return (struct directed_page){};
}

// directed.rs:49-51
struct size_size_pair directed_place(uint32_t slot) {
    return (struct size_size_pair){(size_t)(slot / PAGE_SLOTS), (size_t)(slot % PAGE_SLOTS)};
}

// directed.rs:66-69
void node_sets_give_back(const struct node_sets *self) {
    (void)self;
}

// The directory that a set reads from: the root for directed nodes, else one of the two side
// directories. Null when the set has none.
static const struct dir *node_sets_dir(const struct node_sets *self, enum directed_members set) {
    const struct dir *root = self->root;
    if (!root || set == DIRECTED_MEMBERS_DIRECTED)
        return root;
    return set == DIRECTED_MEMBERS_PANE ? root->others.at[0] : root->others.at[1];
}

// directed.rs:81-87
struct bool_option_option node_sets_read_bool_option(const struct node_sets *self, enum directed_members set,
                                                     struct bool_option (*read)(void *context,
                                                                                const struct dir *),
                                                     void *context) {
    const struct dir *dir = node_sets_dir(self, set);
    if (!dir)
        return (struct bool_option_option){};
    return (struct bool_option_option){true, read(context, dir)};
}

// directed.rs:81-87
bool node_sets_read_unit(const struct node_sets *self, enum directed_members set,
                         void (*read)(void *context, const struct dir *), void *context) {
    const struct dir *dir = node_sets_dir(self, set);
    if (!dir)
        return false;
    read(context, dir);
    return true;
}

// directed.rs:90-102
bool node_sets_contains(const struct node_sets *self, enum directed_members set, uint32_t slot) {
    struct size_size_pair at = directed_place(slot);
    const struct dir *dir = node_sets_dir(self, set);
    if (!dir || at.first >= SET_PAGES)
        return false;
    const struct directed_page *page = dir->pages.at[at.first];
    if (!page)
        return false;
    return (page->words.at[at.second / 64] & ((uint64_t)1 << (at.second % 64))) != 0;
}

// Sets or clears one slot of a page, which counts its set slots.
static void directed_page_update(struct directed_page *pg, size_t w, uint64_t mask, bool present) {
    if (present) {
        pg->words.at[w] |= mask;
        pg->count += 1;
    } else {
        pg->words.at[w] &= ~mask;
        pg->count -= 1;
    }
}

// Puts a page at `p` of a directory: in place when the directory is private, else in a copy.
static void directed_dir_set_page(struct dir **dir, size_t p, struct directed_page *page) {
    if (*dir && !is_shared(*dir)) {
        (*dir)->pages.at[p] = page;
        return;
    }
    struct dir copy = *dir ? dir_clone(*dir) : (struct dir){};
    copy.pages.at[p] = page;
    *dir = BOX(copy);
}

// directed.rs:142-196
bool node_sets_change(const struct node_sets *self, struct dir **dir, uint32_t slot, bool present,
                      struct core_fault *error) {
    (void)self;
    (void)error;
    struct size_size_pair at = directed_place(slot);
    size_t p = at.first, w = at.second / 64;
    uint64_t mask = (uint64_t)1 << (at.second % 64);
    struct directed_page *page = *dir ? (*dir)->pages.at[p] : nullptr;
    if (page && !present && page->count == 1) {
        directed_dir_set_page(dir, p, nullptr);
        return true;
    }
    if (page && !is_shared(*dir) && !is_shared(page)) {
        directed_page_update(page, w, mask, present);
        return true;
    }
    struct directed_page next = page ? directed_page_clone(page) : directed_page_default();
    directed_page_update(&next, w, mask, present);
    directed_dir_set_page(dir, p, BOX(next));
    return true;
}

// directed.rs:105-139
bool node_sets_set(struct node_sets *self, enum directed_members set, uint32_t slot, bool present,
                   struct core_fault *error) {
    if (slot >= SLOT_LIMIT) {
        *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
        return false;
    }
    if (set == DIRECTED_MEMBERS_DIRECTED) {
        struct dir *root = TAKE(&self->root);
        bool changed = node_sets_change(self, &root, slot, present, error);
        self->root = root;
        return changed;
    }
    uint32_t other = set == DIRECTED_MEMBERS_PANE ? 0 : 1;
    // Take the directory out of a private root: another handle would make it look shared.
    struct dir *sole = self->root && !is_shared(self->root) ? self->root : nullptr;
    struct dir *dir = nullptr;
    if (sole)
        dir = TAKE(&sole->others.at[other]);
    else if (self->root && self->root->others.at[other])
        dir = SHARE(self->root->others.at[other]);
    bool changed = node_sets_change(self, &dir, slot, present, error);
    if (sole) {
        sole->others.at[other] = dir;
        return changed;
    }
    if (!changed)
        return false;
    struct dir root = self->root ? dir_clone(self->root) : (struct dir){};
    root.others.at[other] = dir;
    self->root = BOX(root);
    return true;
}

// directed.rs:199-216
void node_sets_for_each(const struct node_sets *self, enum directed_members set,
                        void (*visit)(void *context, uint32_t), void *context) {
    const struct dir *dir = node_sets_dir(self, set);
    if (!dir)
        return;
    for (size_t p = 0; p < SET_PAGES; p++) {
        const struct directed_page *page = dir->pages.at[p];
        if (!page)
            continue;
        uint32_t start = (uint32_t)p * PAGE_SLOTS;
        for (size_t w = 0; w < PAGE_WORDS; w++) {
            uint64_t rest = page->words.at[w];
            while (rest != 0) {
                visit(context, start + (uint32_t)w * 64 + (uint32_t)__builtin_ctzll(rest));
                rest &= rest - 1;
            }
        }
    }
}
