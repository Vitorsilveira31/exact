// Synchronization and ownership of native workers.
#ifndef COMPILER_THREAD_H
#define COMPILER_THREAD_H
#include "file.h"
#include "channel.h"

struct thread;
struct mutex;
struct condition;
struct read_write_lock;

// A successful spawn gives the caller one handle. Consume it once, by joining or detaching.
// The worker keeps the context rooted until run returns. A caller using an arena must keep it
// alive for that long. Join within an engine call to take a result from the collected heap.
[[nodiscard]] bool thread_spawn(struct slice name, size_t stack_size, void *(*run)(void *), void *context,
                                struct thread **out, struct file_error *error);
void *thread_join(struct thread *thread);
void thread_detach(struct thread *thread);

// The worker starts in an engine call. Before a long wait, save live values in its context
// and leave the call. Enter again before reading any collected value.
void thread_idle_begin(void);
void thread_idle_end(void);

struct mutex *mutex_new(void);
void mutex_lock(struct mutex *mutex);
bool mutex_try_lock(struct mutex *mutex);
void mutex_unlock(struct mutex *mutex);
void mutex_free(struct mutex *mutex);

struct condition *condition_new(void);
void condition_signal(struct condition *condition);
void condition_broadcast(struct condition *condition);
// Both return with the mutex held. Check the predicate again even after a timeout.
void condition_wait(struct condition *condition, struct mutex *mutex);
bool condition_wait_for(struct condition *condition, struct mutex *mutex, int64_t nanoseconds);
void condition_free(struct condition *condition);

struct read_write_lock *read_write_lock_new(void);
void read_lock(struct read_write_lock *lock);
void read_unlock(struct read_write_lock *lock);
void write_lock(struct read_write_lock *lock);
void write_unlock(struct read_write_lock *lock);
void read_write_lock_free(struct read_write_lock *lock);

#endif
