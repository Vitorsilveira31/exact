// The memory of a running engine: blocks that nobody frees. A collection gives back what nothing reaches.
//
// A block is kept while a root or another kept block holds its address, or an address inside it, in an
// aligned word. The roots are what `heap_hold` was given and the places named to `heap_root`. Local
// variables are not roots, so a collection runs only while no thread is in an engine call: `heap_enter`
// makes it the first thing of an outermost call.
//
// Each thread allocates from pages of its own. A block may be held, shared and read by any thread.
#ifndef ENGINE_HEAP_H
#define ENGINE_HEAP_H
#include "base.h"

// Around everything that a host calls. Calls nest: an engine call may reach the host and come back.
void heap_enter(void);
void heap_leave(void);

[[nodiscard]] void *heap_block(size_t size); // zeroed
// The block at `at` with room for `size` bytes: the same one when it has the room.
[[nodiscard]] void *heap_block_grow(void *at, size_t old, size_t size);
// The bytes of the block at `at` hold no addresses.
void heap_block_is_text(const void *at);
// Names a variable of this thread, or of the program, whose value outlives the calls. It is forgotten
// when the thread ends.
void heap_root(const void *at, size_t size);

// A block remembers that it may have more than one owner. A collection forgets it when it finds one.
void heap_share(const void *at);
bool heap_is_shared(const void *at); // true for what is not a block, such as a constant

// Keeps a block for the host until `heap_let_go`.
void heap_hold(const void *at);
void heap_let_go(const void *at);

// Calls `release(object)`, once, after a collection finds that nothing reaches the block at `at`. It is how a
// block owns something of the host's.
void heap_owns(const void *at, void (*release)(void *), void *object);
// The outermost call collects when it ends, if no other thread is in one.
void heap_ask(void);

// For a program of one thread that does not use `heap_enter`: collects, always or when enough was
// allocated since the last time.
void heap_collect(void);
void heap_rest(void);
struct heap_use {
    size_t blocks, bytes; // kept by the last collection
    size_t since;         // bytes allocated after it
    size_t pages;         // bytes taken from the system
    size_t times;         // collections
};
struct heap_use heap_use(void);
#endif
