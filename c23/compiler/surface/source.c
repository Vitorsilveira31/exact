// apps/surface-terminal/src/source.rs
#if EXACT_WORLD_TERMINAL
#include "source.h"
#include "../../engine/base.h"
#ifdef __wasm__
#include "../web/surface/terminal-runtime.h"
#else
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#endif

static void two_digits(struct builder *text, unsigned value) {
    put_byte(text, '0' + value / 10);
    put_byte(text, '0' + value % 10);
}

void surface_log_add(struct surface_log *log) {
    static const struct slice requests[] = {
        TEXT("GET /"), TEXT("GET /feed?page=2"), TEXT("POST /messages"),
        TEXT("GET /images/café.png"), TEXT("PUT /profile"),
    };
    uint64_t number = log->count++;
    struct surface_line *line = &log->lines[number % SURFACE_KEPT];
    unsigned seconds = (number / 10) % 86400;
    // The source mixes line numbers with wrapping multiplication at the target's word width.
    size_t mixed = ((size_t)number * (size_t)2654435761u) >> 7;
    unsigned index = mixed % 5;
    line->failed = mixed % 23 == 0;
    struct builder text = {.at = line->text, .room = sizeof line->text};
    two_digits(&text, seconds / 3600);
    put_byte(&text, ':');
    two_digits(&text, seconds / 60 % 60);
    put_byte(&text, ':');
    two_digits(&text, seconds % 60);
    put(&text, line->failed ? TEXT(" 500 ") : TEXT(" 200 "));
    put(&text, requests[index]);
    // The accented character in the fourth path takes two bytes but one column.
    put_bytes(&text, ' ', 23 + (index == 3) - requests[index].length);
    unsigned took = 3 + mixed % 180;
    put_bytes(&text, ' ', took < 10 ? 3 : took < 100 ? 2 : 1);
    put_unsigned(&text, took);
    put(&text, TEXT(" ms  #"));
    put_unsigned(&text, number);
}

char *surface_log_title(uint64_t count, const char *name, size_t name_length, size_t *length) {
    char bytes[40];
    struct builder suffix = {.at = bytes, .room = sizeof bytes};
    put(&suffix, TEXT(": "));
    put_unsigned(&suffix, count);
    put(&suffix, TEXT(" lines"));
    if (name_length > SURFACE_MESSAGE_BYTES - suffix.length)
        return nullptr;
    *length = name_length + suffix.length;
    char *message = malloc(*length + 1);
    if (message) {
        memcpy(message, name, name_length);
        memcpy(message + name_length, suffix.at, suffix.length + 1);
    }
    return message;
}

#ifndef __wasm__
struct surface_source {
    void *owner;
    void (*wake)(void *);
    void (*send)(void *, const char *, size_t);
    pthread_t worker;
    pthread_mutex_t lock;
    pthread_cond_t changed;
    bool stop, enabled;
    size_t name_length;
    char name[SURFACE_MESSAGE_BYTES];
    struct surface_log log;
};

static int wait_for_line(struct surface_source *source) {
#if defined(__APPLE__)
    struct timespec delay = {.tv_nsec = PACE_NS};
    return pthread_cond_timedwait_relative_np(&source->changed, &source->lock, &delay);
#else
    struct timespec until;
    timespec_get(&until, TIME_UTC);
    until.tv_nsec += PACE_NS;
    if (until.tv_nsec >= 1000000000) {
        ++until.tv_sec;
        until.tv_nsec -= 1000000000;
    }
    return pthread_cond_timedwait(&source->changed, &source->lock, &until);
#endif
}

static void *read_lines(void *context) {
    struct surface_source *source = context;
    pthread_mutex_lock(&source->lock);
    while (!source->stop) {
        if (!source->enabled) {
            pthread_cond_wait(&source->changed, &source->lock);
            continue;
        }
        int result = wait_for_line(source);
        if (!result || !source->enabled || source->stop)
            continue;
        if (result != ETIMEDOUT)
            break;
        do {
            surface_log_add(&source->log);
        } while (source->log.count < SURFACE_KEPT);
        size_t length = 0;
        char *message = nullptr;
        if (source->log.count % 100 == 0)
            message = surface_log_title(source->log.count, source->name, source->name_length, &length);
        pthread_mutex_unlock(&source->lock);
        source->wake(source->owner);
        if (message) {
            source->send(source->owner, message, length);
            free(message);
        }
        pthread_mutex_lock(&source->lock);
    }
    pthread_mutex_unlock(&source->lock);
    return nullptr;
}

struct surface_source *surface_source_new(void *owner, void (*wake)(void *),
                                          void (*send)(void *, const char *, size_t)) {
    struct surface_source *source = calloc(1, sizeof *source);
    if (!source)
        return nullptr;
    source->owner = owner;
    source->wake = wake;
    source->send = send;
    if (!pthread_mutex_init(&source->lock, nullptr)) {
        if (!pthread_cond_init(&source->changed, nullptr)) {
            if (!pthread_create(&source->worker, nullptr, read_lines, source))
                return source;
            pthread_cond_destroy(&source->changed);
        }
        pthread_mutex_destroy(&source->lock);
    }
    free(source);
    return nullptr;
}

void surface_source_drop(struct surface_source *source) {
    pthread_mutex_lock(&source->lock);
    source->stop = true;
    pthread_cond_signal(&source->changed);
    pthread_mutex_unlock(&source->lock);
    pthread_join(source->worker, nullptr);
    pthread_cond_destroy(&source->changed);
    pthread_mutex_destroy(&source->lock);
    free(source);
}

void surface_source_write(struct surface_source *source, bool enabled, const char *name, size_t length) {
    pthread_mutex_lock(&source->lock);
    source->enabled = enabled;
    source->name_length = length;
    if (enabled && length && length <= sizeof source->name)
        memcpy(source->name, name, length);
    pthread_cond_signal(&source->changed);
    pthread_mutex_unlock(&source->lock);
}

const struct surface_log *surface_source_lock(struct surface_source *source) {
    pthread_mutex_lock(&source->lock);
    return &source->log;
}

void surface_source_unlock(struct surface_source *source) {
    pthread_mutex_unlock(&source->lock);
}
#endif
#endif
