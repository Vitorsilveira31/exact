// Multiple senders and one receiver, as in std::sync::mpsc.
#ifndef COMPILER_CHANNEL_H
#define COMPILER_CHANNEL_H
#include <stddef.h>
#include <stdint.h>

struct channel_sender;
struct channel_receiver;
enum channel_answer : uint8_t {
    CHANNEL_OK,
    CHANNEL_DISCONNECTED,
    CHANNEL_FULL,
    CHANNEL_EMPTY,
    CHANNEL_TIMEOUT,
};

// SIZE_MAX gives an unbounded queue. At zero capacity, send waits for a receiver to take the value.
// A value of size zero carries only a signal. Its address may be null.
bool channel_open(size_t value_size, size_t capacity, struct channel_sender **sender,
                  struct channel_receiver **receiver);
struct channel_sender *channel_sender_clone(struct channel_sender *sender);
void channel_sender_drop(struct channel_sender *sender);
void channel_receiver_drop(struct channel_receiver *receiver);
// Close first, then give each buffered value to discard, in order, without the channel lock.
void channel_receiver_drain_drop(struct channel_receiver *receiver, void (*discard)(void *value));

// Send moves the value only on success. The queue keeps its engine pointers alive until receipt or
// discard. Send and receive in an engine call, and keep pointers into an arena out of the queue.
enum channel_answer channel_send(struct channel_sender *sender, const void *value);
enum channel_answer channel_try_send(struct channel_sender *sender, const void *value);
enum channel_answer channel_receive(struct channel_receiver *receiver, void *value);
enum channel_answer channel_try_receive(struct channel_receiver *receiver, void *value);
enum channel_answer channel_receive_for(struct channel_receiver *receiver, void *value, int64_t nanoseconds);

// A worker can wait outside an engine call so the collector can run. On CHANNEL_OK the next receive
// takes the value without blocking. The receiver has a single owner throughout the wait and receive.
enum channel_answer channel_wait(struct channel_receiver *receiver);
#endif
