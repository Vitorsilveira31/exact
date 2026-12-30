// Mutexes, conditions and workers owned by sessions and channels.
#ifndef __wasm__
#ifdef __linux__
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <limits.h>
#include <stdatomic.h>
#include <stdlib.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <process.h>
#undef TEXT
#else
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#endif
#include "thread.h"
#ifdef EXACT_COLLECTED
#include "../../engine/heap.h"
#endif

// Failure to acquire a live lock would let two callers change its state at once.
static void require(bool ok) {
    if (!ok)
        abort();
}

#ifdef _WIN32
struct mutex {
    SRWLOCK native;
};

struct mutex *mutex_new(void) {
    struct mutex *mutex = heap_allocate(sizeof *mutex);
    InitializeSRWLock(&mutex->native);
    return mutex;
}

void mutex_lock(struct mutex *mutex) {
    AcquireSRWLockExclusive(&mutex->native);
}

bool mutex_try_lock(struct mutex *mutex) {
    return TryAcquireSRWLockExclusive(&mutex->native);
}

void mutex_unlock(struct mutex *mutex) {
    ReleaseSRWLockExclusive(&mutex->native);
}

void mutex_free(struct mutex *mutex) {
    heap_release(mutex);
}

struct condition {
    CONDITION_VARIABLE native;
};

struct condition *condition_new(void) {
    struct condition *condition = heap_allocate(sizeof *condition);
    InitializeConditionVariable(&condition->native);
    return condition;
}

void condition_signal(struct condition *condition) {
    WakeConditionVariable(&condition->native);
}

void condition_broadcast(struct condition *condition) {
    WakeAllConditionVariable(&condition->native);
}

void condition_wait(struct condition *condition, struct mutex *mutex) {
    require(SleepConditionVariableSRW(&condition->native, &mutex->native, INFINITE, 0));
}

bool condition_wait_for(struct condition *condition, struct mutex *mutex, int64_t nanoseconds) {
    uint64_t left = nanoseconds <= 0 ? 0 : 1 + (nanoseconds - 1) / 1000000;
    for (;;) {
        DWORD wait = left < INFINITE ? (DWORD)left : INFINITE - 1;
        if (SleepConditionVariableSRW(&condition->native, &mutex->native, wait, 0))
            return true;
        require(GetLastError() == ERROR_TIMEOUT);
        left -= wait;
        if (!left)
            return false;
    }
}

void condition_free(struct condition *condition) {
    heap_release(condition);
}

struct read_write_lock {
    SRWLOCK native;
};

struct read_write_lock *read_write_lock_new(void) {
    struct read_write_lock *lock = heap_allocate(sizeof *lock);
    InitializeSRWLock(&lock->native);
    return lock;
}

void read_lock(struct read_write_lock *lock) {
    AcquireSRWLockShared(&lock->native);
}

void read_unlock(struct read_write_lock *lock) {
    ReleaseSRWLockShared(&lock->native);
}

void write_lock(struct read_write_lock *lock) {
    AcquireSRWLockExclusive(&lock->native);
}

void write_unlock(struct read_write_lock *lock) {
    ReleaseSRWLockExclusive(&lock->native);
}

void read_write_lock_free(struct read_write_lock *lock) {
    heap_release(lock);
}

#else
struct mutex {
    pthread_mutex_t native;
};

struct mutex *mutex_new(void) {
    struct mutex *mutex = heap_allocate(sizeof *mutex);
    require(!pthread_mutex_init(&mutex->native, nullptr));
    return mutex;
}

void mutex_lock(struct mutex *mutex) {
    require(!pthread_mutex_lock(&mutex->native));
}

bool mutex_try_lock(struct mutex *mutex) {
    int result = pthread_mutex_trylock(&mutex->native);
    require(!result || result == EBUSY);
    return !result;
}

void mutex_unlock(struct mutex *mutex) {
    require(!pthread_mutex_unlock(&mutex->native));
}

void mutex_free(struct mutex *mutex) {
    if (mutex)
        require(!pthread_mutex_destroy(&mutex->native));
    heap_release(mutex);
}

struct condition {
    pthread_cond_t native;
};

struct condition *condition_new(void) {
    struct condition *condition = heap_allocate(sizeof *condition);
#ifdef __APPLE__
    require(!pthread_cond_init(&condition->native, nullptr));
#else
    pthread_condattr_t attributes;
    require(!pthread_condattr_init(&attributes));
    require(!pthread_condattr_setclock(&attributes, CLOCK_MONOTONIC));
    require(!pthread_cond_init(&condition->native, &attributes));
    require(!pthread_condattr_destroy(&attributes));
#endif
    return condition;
}

void condition_signal(struct condition *condition) {
    require(!pthread_cond_signal(&condition->native));
}

void condition_broadcast(struct condition *condition) {
    require(!pthread_cond_broadcast(&condition->native));
}

void condition_wait(struct condition *condition, struct mutex *mutex) {
    require(!pthread_cond_wait(&condition->native, &mutex->native));
}

bool condition_wait_for(struct condition *condition, struct mutex *mutex, int64_t nanoseconds) {
    if (nanoseconds < 0)
        nanoseconds = 0;
    struct timespec time = {nanoseconds / 1000000000, nanoseconds % 1000000000};
#ifdef __APPLE__
    int result = pthread_cond_timedwait_relative_np(&condition->native, &mutex->native, &time);
#else
    struct timespec now;
    require(!clock_gettime(CLOCK_MONOTONIC, &now));
    time.tv_nsec += now.tv_nsec;
    time.tv_sec += now.tv_sec + time.tv_nsec / 1000000000;
    time.tv_nsec %= 1000000000;
    int result = pthread_cond_timedwait(&condition->native, &mutex->native, &time);
#endif
    require(!result || result == ETIMEDOUT);
    return !result;
}

void condition_free(struct condition *condition) {
    if (condition)
        require(!pthread_cond_destroy(&condition->native));
    heap_release(condition);
}

struct read_write_lock {
    pthread_rwlock_t native;
};

struct read_write_lock *read_write_lock_new(void) {
    struct read_write_lock *lock = heap_allocate(sizeof *lock);
    require(!pthread_rwlock_init(&lock->native, nullptr));
    return lock;
}

void read_lock(struct read_write_lock *lock) {
    require(!pthread_rwlock_rdlock(&lock->native));
}

void read_unlock(struct read_write_lock *lock) {
    require(!pthread_rwlock_unlock(&lock->native));
}

void write_lock(struct read_write_lock *lock) {
    require(!pthread_rwlock_wrlock(&lock->native));
}

void write_unlock(struct read_write_lock *lock) {
    require(!pthread_rwlock_unlock(&lock->native));
}

void read_write_lock_free(struct read_write_lock *lock) {
    if (lock)
        require(!pthread_rwlock_destroy(&lock->native));
    heap_release(lock);
}
#endif

struct thread {
#ifdef _WIN32
    HANDLE native;
#else
    pthread_t native;
#endif
    atomic_uint owners;
    void *(*run)(void *);
    void *context;
    void *result;
    char name[];
};

void thread_idle_begin(void) {
#ifdef EXACT_COLLECTED
    heap_leave();
#endif
}

void thread_idle_end(void) {
#ifdef EXACT_COLLECTED
    heap_enter();
#endif
}

// Either owner can finish first. In particular a detached worker may already have returned.
static void drop_owner(struct thread *thread) {
    if (atomic_fetch_sub(&thread->owners, 1) == 1) {
        if (thread->result)
            let_go(thread->result);
        heap_release(thread);
    }
}

static void set_name(char *name) {
    if (!*name)
        return;
#ifdef _WIN32
    // Thread descriptions are optional on older systems.
    union {
        FARPROC address;
        HRESULT(WINAPI *describe)(HANDLE, PCWSTR);
    } api = {.address = GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "SetThreadDescription")};
    if (!api.address)
        return;
    int length = MultiByteToWideChar(CP_UTF8, 0, name, -1, nullptr, 0);
    if (length > 0) {
        WCHAR *text = heap_allocate((size_t)length * sizeof *text);
        if (MultiByteToWideChar(CP_UTF8, 0, name, -1, text, length))
            api.describe(GetCurrentThread(), text);
        heap_release(text);
    }
#else
#ifdef __APPLE__
    size_t cap = 63;
#else
    size_t cap = 15;
#endif
    if (strlen(name) > cap) {
        while (cap && ((unsigned char)name[cap] & 0xc0) == 0x80)
            --cap;
        name[cap] = 0;
    }
#ifdef __APPLE__
    pthread_setname_np(name);
#else
    pthread_setname_np(pthread_self(), name);
#endif
#endif
}

#ifdef _WIN32
static unsigned __stdcall start(void *raw) {
#else
static void *start(void *raw) {
#endif
    struct thread *thread = raw;
    set_name(thread->name);
    thread_idle_end();
    void *result = thread->run(thread->context);
    if (result)
        thread->result = hold(result);
    if (thread->context)
        let_go(thread->context);
    drop_owner(thread);
    thread_idle_begin();
    return 0;
}

#ifndef _WIN32
static int launch(struct thread *thread, size_t size) {
    pthread_attr_t attr;
    int code = pthread_attr_init(&attr);
    if (code)
        return code;
    // Rust workers use a two MiB stack by default. Darwin also requires a page multiple.
    if (!size)
        size = 2 << 20;
    if (size < (size_t)PTHREAD_STACK_MIN)
        size = PTHREAD_STACK_MIN;
    size_t page = (size_t)sysconf(_SC_PAGESIZE);
    if (!page || page == SIZE_MAX || size > SIZE_MAX - (page - 1))
        code = EINVAL;
    else
        code = pthread_attr_setstacksize(&attr, (size + page - 1) / page * page);
    if (!code)
        code = pthread_create(&thread->native, &attr, start, thread);
    require(!pthread_attr_destroy(&attr));
    return code;
}
#endif

bool thread_spawn(struct slice name, size_t stack_size, void *(*run)(void *), void *context,
                  struct thread **out, struct file_error *error) {
    if (name.length && memchr(name.at, 0, name.length)) {
        if (error)
            *error = file_error_of(FILE_INVALID_INPUT, TEXT("thread name contains a NUL byte"));
        return false;
    }
    struct thread *thread = heap_allocate(sizeof *thread + (size_t)name.length + 1);
    thread->owners = 2;
    thread->run = run;
    if (context)
        thread->context = hold(context);
    if (name.length)
        memcpy(thread->name, name.at, name.length);
#ifdef _WIN32
    if (stack_size <= UINT32_MAX) {
        thread->native = (HANDLE)_beginthreadex(nullptr, (unsigned)stack_size, start, thread,
                                                STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
    } else {
        errno = EINVAL;
    }
    bool ok = thread->native != nullptr;
    if (!ok && error)
        *error = file_error_other(slice_copy(slice_of(strerror(errno))));
#else
    int code = launch(thread, stack_size);
    bool ok = !code;
    if (!ok && error) {
        errno = code;
        *error = file_error_last();
    }
#endif
    if (!ok) {
        if (context)
            let_go(context);
        heap_release(thread);
        return false;
    }
    *out = thread;
    return true;
}

void *thread_join(struct thread *thread) {
#ifdef _WIN32
    require(WaitForSingleObject(thread->native, INFINITE) == WAIT_OBJECT_0);
    require(CloseHandle(thread->native));
#else
    require(!pthread_join(thread->native, nullptr));
#endif
    void *result = thread->result;
    drop_owner(thread);
    return result;
}

void thread_detach(struct thread *thread) {
#ifdef _WIN32
    require(CloseHandle(thread->native));
#else
    require(!pthread_detach(thread->native));
#endif
    drop_owner(thread);
}
#endif
