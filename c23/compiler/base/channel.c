#ifndef __wasm__
#include "channel.h"
#include "thread.h"
#include "file.h"
#ifdef EXACT_COLLECTED
#include "../../engine/heap.h"
#endif

struct channel_sender {
    struct channel *channel;
};
struct channel_receiver {
    struct channel *channel;
};

struct packet {
    alignas(max_align_t) struct packet *next;
    // The value follows this header.
};

// A blocking sender on a zero-capacity channel keeps ownership until the receiver takes the value.
struct handoff {
    const void *value;
    bool accepted;
};

struct channel {
    struct channel_sender sender;
    struct channel_receiver receiver;
    struct mutex *lock;
    struct condition *readable, *writable;
    size_t size, capacity, count, senders;
    bool open, waiting;
    struct packet *first, *last;
    struct handoff *offer;
};

bool channel_open(size_t value_size, size_t capacity, struct channel_sender **sender,
                  struct channel_receiver **receiver) {
    *sender = nullptr;
    *receiver = nullptr;
    if (value_size > SIZE_MAX - sizeof(struct packet))
        return false;
    struct channel *c = heap_allocate(sizeof *c);
    c->size = value_size;
    c->capacity = capacity;
    c->senders = 1;
    c->open = true;
    c->lock = mutex_new();
    c->readable = condition_new();
    c->writable = condition_new();
    c->sender.channel = c;
    c->receiver.channel = c;
    *sender = &c->sender;
    *receiver = &c->receiver;
    return true;
}

struct channel_sender *channel_sender_clone(struct channel_sender *sender) {
    struct channel *c = sender->channel;
    mutex_lock(c->lock);
    if (c->senders == SIZE_MAX)
        __builtin_trap();
    c->senders++;
    mutex_unlock(c->lock);
    return sender;
}

static void finish_drop(struct channel *c) {
    bool last = !c->open && !c->senders;
    mutex_unlock(c->lock);
    if (last) {
        condition_free(c->readable);
        condition_free(c->writable);
        mutex_free(c->lock);
        heap_release(c);
    }
}

void channel_sender_drop(struct channel_sender *sender) {
    if (!sender)
        return;
    struct channel *c = sender->channel;
    mutex_lock(c->lock);
    if (--c->senders == 0)
        condition_signal(c->readable);
    finish_drop(c);
}

// One root at the front keeps the linked packets and the values inside them reachable.
static void keep_packet(struct packet *packet) {
#ifdef EXACT_COLLECTED
    heap_hold(packet);
#else
    (void)packet;
#endif
}

static struct packet *release_packet(struct packet *packet) {
    struct packet *next = packet->next;
#ifdef EXACT_COLLECTED
    if (next)
        keep_packet(next);
    heap_let_go(packet);
#else
    heap_release(packet);
#endif
    return next;
}

void channel_receiver_drain_drop(struct channel_receiver *receiver, void (*discard)(void *)) {
    if (!receiver)
        return;
    struct channel *c = receiver->channel;
    mutex_lock(c->lock);
    c->open = false;
    c->offer = nullptr;
    struct packet *packet = c->first;
    c->first = c->last = nullptr;
    condition_broadcast(c->writable);
    finish_drop(c);
    while (packet) {
        if (discard)
            discard(packet + 1);
        packet = release_packet(packet);
    }
}

void channel_receiver_drop(struct channel_receiver *receiver) {
    channel_receiver_drain_drop(receiver, nullptr);
}

static void enqueue(struct channel *c, const void *value) {
    size_t bytes = sizeof(struct packet) + c->size;
#ifdef EXACT_COLLECTED
    struct packet *packet = heap_block(bytes);
#else
    struct packet *packet = heap_allocate(bytes);
#endif
    if (c->size)
        memcpy(packet + 1, value, c->size);
    if (c->last)
        c->last->next = packet;
    else {
        keep_packet(packet);
        c->first = packet;
    }
    c->last = packet;
    c->count++;
    if (c->waiting)
        condition_signal(c->readable);
}

static enum channel_answer send_locked(struct channel *c, const void *value, bool wait) {
    while (c->open) {
        if (c->count < c->capacity) {
            enqueue(c, value);
            return CHANNEL_OK;
        }
        if (!c->capacity && !c->offer && !c->first) {
            if (!wait) {
                if (!c->waiting)
                    return CHANNEL_FULL;
                // The single receiver is already waiting. Keep the value until it resumes.
                enqueue(c, value);
                return CHANNEL_OK;
            }
            struct handoff offer = {.value = value};
            c->offer = &offer;
            condition_signal(c->readable);
            while (c->open && !offer.accepted)
                condition_wait(c->writable, c->lock);
            return offer.accepted ? CHANNEL_OK : CHANNEL_DISCONNECTED;
        }
        if (!wait)
            return CHANNEL_FULL;
        condition_wait(c->writable, c->lock);
    }
    return CHANNEL_DISCONNECTED;
}

static enum channel_answer send_value(struct channel_sender *sender, const void *value, bool wait) {
    struct channel *c = sender->channel;
    mutex_lock(c->lock);
    enum channel_answer status = send_locked(c, value, wait);
    mutex_unlock(c->lock);
    return status;
}

enum channel_answer channel_send(struct channel_sender *sender, const void *value) {
    return send_value(sender, value, true);
}

enum channel_answer channel_try_send(struct channel_sender *sender, const void *value) {
    return send_value(sender, value, false);
}

static void take(struct channel *c, void *value) {
    if (c->offer) {
        if (c->size)
            memcpy(value, c->offer->value, c->size);
        c->offer->accepted = true;
        c->offer = nullptr;
        // Wake both the sender whose value was taken and those waiting to offer one.
        condition_broadcast(c->writable);
        return;
    }
    struct packet *packet = c->first;
    if (c->size)
        memcpy(value, packet + 1, c->size);
    c->first = release_packet(packet);
    if (!c->first)
        c->last = nullptr;
    c->count--;
    if (c->capacity != SIZE_MAX)
        condition_signal(c->writable);
}

// A negative duration waits indefinitely. Check for a message even when the timer expired while
// reacquiring the lock, as a sender may already have handed ownership to the waiting receiver.
static enum channel_answer receive(struct channel_receiver *receiver, void *value, int64_t duration,
                                   bool consume) {
    struct channel *c = receiver->channel;
    int64_t start = duration > 0 ? clock_monotonic() : 0;
    mutex_lock(c->lock);
    while (!c->first && !c->offer && c->senders) {
        if (duration == 0)
            break;
        c->waiting = true;
        if (duration < 0)
            condition_wait(c->readable, c->lock);
        else {
            int64_t elapsed = clock_monotonic() - start;
            if (elapsed >= duration || !condition_wait_for(c->readable, c->lock, duration - elapsed))
                break;
        }
    }
    c->waiting = false;
    enum channel_answer status = CHANNEL_OK;
    if (c->first || c->offer) {
        if (consume)
            take(c, value);
    } else
        status = c->senders ? CHANNEL_EMPTY : CHANNEL_DISCONNECTED;
    mutex_unlock(c->lock);
    return status;
}

enum channel_answer channel_wait(struct channel_receiver *receiver) {
    return receive(receiver, nullptr, -1, false);
}

enum channel_answer channel_receive(struct channel_receiver *receiver, void *value) {
    return receive(receiver, value, -1, true);
}

enum channel_answer channel_try_receive(struct channel_receiver *receiver, void *value) {
    return receive(receiver, value, 0, true);
}

enum channel_answer channel_receive_for(struct channel_receiver *receiver, void *value, int64_t nanoseconds) {
    enum channel_answer status = receive(receiver, value, nanoseconds > 0 ? nanoseconds : 0, true);
    return status == CHANNEL_EMPTY ? CHANNEL_TIMEOUT : status;
}
#endif
