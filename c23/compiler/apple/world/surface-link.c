// gpu/surface/src/{args,link,rows}.rs and game/host/src/lib.rs
#if EXACT_WORLD_METER || EXACT_WORLD_TERMINAL || EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM || EXACT_WORLD_PLANT_LIFE
#include "world.h"
#include <stdio.h>
#include <stdarg.h>

static struct world_text pop(struct world_text *queue, size_t *count) {
    struct world_text first = queue[0];
    memmove(queue, queue + 1, --*count * sizeof *queue);
    return first;
}

static size_t cut(const char *bytes, size_t length, size_t room) {
    if (room >= length) return length;
    while (room && (bytes[room] & 0xc0) == 0x80) --room;
    return room;
}

void world_refuse_text(world_host *h, struct world_text text) {
    pthread_mutex_lock(&h->mutex);
    if (h->refusal_count < WORLD_REFUSALS) h->refusals[h->refusal_count++] = text;
    else heap_release(text.bytes);
    pthread_mutex_unlock(&h->mutex);
}

void world_refuse(world_host *h, const char *why) {
    world_refuse_text(h, world_copy(why, strlen(why)));
}

size_t exact_world_take_refusal(world_host *h, uint8_t *out, size_t room) {
    if (!h || !out || !room) return 0;
    pthread_mutex_lock(&h->mutex);
    struct world_text text = h->refusal_count ? pop(h->refusals, &h->refusal_count) : (struct world_text){};
    pthread_mutex_unlock(&h->mutex);
    if (!text.bytes) return 0;
    size_t length = cut(text.bytes, text.length, room);
    if (length) memcpy(out, text.bytes, length);
    heap_release(text.bytes);
    return length;
}

#if EXACT_WORLD_METER || EXACT_WORLD_TERMINAL
void world_send(void *context, const char *bytes, size_t length) {
    world_host *h = context;
    pthread_mutex_lock(&h->mutex);
    bool send = h->message_count < WORLD_MESSAGES && length <= WORLD_BYTES - h->message_bytes;
    if (send) {
        h->message_bytes += length;
        h->messages[h->message_count++] = world_copy(bytes, length);
    }
    pthread_mutex_unlock(&h->mutex);
    if (send) world_signal(h);
}

bool exact_world_take_message(world_host *h, uint8_t *out, size_t room, size_t *length) {
    if (!h || !out || room < WORLD_BYTES || !length) return false;
    pthread_mutex_lock(&h->mutex);
    bool available = h->message_count > 0;
    if (available) {
        struct world_text text = pop(h->messages, &h->message_count);
        h->message_bytes -= text.length;
        memcpy(out, text.bytes, text.length);
        *length = text.length;
        heap_release(text.bytes);
    }
    pthread_mutex_unlock(&h->mutex);
    return available;
}

static ptrdiff_t utf16(const char *text, size_t n) {
    ptrdiff_t count = 0;
    for (size_t i = 0; i < n; ++i) {
        uint8_t c = text[i];
        if ((c & 0xc0) != 0x80) count += 1 + (c >= 0xf0);
    }
    return count;
}

void world_describe(world_host *h, const char *bytes, size_t length, float top, float height,
                    ptrdiff_t start, ptrdiff_t end) {
    ExactWorldRows rows = {.top = top, .height = height, .selected = -1};
    size_t n = cut(bytes, length, WORLD_BYTES);
    if (start >= 0 && end >= start && (size_t)start <= n) {
        size_t last = (size_t)end > n ? n : (size_t)end;
        if (((size_t)start != last || start == end) && cut(bytes, n, start) == (size_t)start &&
            cut(bytes, n, last) == last) {
            rows.selected = utf16(bytes, start);
            rows.selected_len = utf16(bytes + start, last - start);
        }
    }
    pthread_mutex_lock(&h->mutex);
    bool deliver = height <= 0 || h->view.read;
    if (deliver) {
        heap_release(h->description.bytes);
        h->description = world_copy(bytes, n);
        h->rows = rows;
    }
    pthread_mutex_unlock(&h->mutex);
    if (deliver) world_signal(h);
}

bool exact_world_take_description(world_host *h, uint8_t *out, size_t room, size_t *length,
                                  ExactWorldRows *rows) {
    if (!h || !out || room < WORLD_BYTES || !length || !rows) return false;
    pthread_mutex_lock(&h->mutex);
    bool available = h->description.bytes != nullptr;
    if (available) {
        memcpy(out, h->description.bytes, h->description.length);
        *length = h->description.length;
        *rows = h->rows;
        heap_release(h->description.bytes);
        h->description = (struct world_text){};
    }
    pthread_mutex_unlock(&h->mutex);
    return available;
}

void exact_world_read(world_host *h, bool active) {
    if (!h) return;
    pthread_mutex_lock(&h->mutex);
    if (!active && h->rows.height > 0) {
        heap_release(h->description.bytes);
        h->description = (struct world_text){};
    }
    h->stopped_reading |= !active;
    if (active != h->view.read) world_request_locked(h);
    h->view.read = active;
    pthread_mutex_unlock(&h->mutex);
}

static void mark(world_host *h) {
    const char *json = h->published.bytes;
    if (!json) return;
    struct world_text text;
    if (h->origin == 3) {
        text = world_copy(json, h->published.length);
    } else {
        const char *origin[] = {"device", "wake", "tool"};
        const char *members = json + strspn(json, " \r\t\n") + 1;
        members += strspn(members, " \r\t\n");
        char prefix[32];
        int n = snprintf(prefix, sizeof prefix, "{\"_origin\":\"%s\"%s", origin[h->origin],
                         *members == '}' ? "" : ",");
        size_t length = n + strlen(members);
        if (length > WORLD_BYTES) {
            world_refuse(h, "The surface published more than 65536 bytes with its mark.");
            world_signal(h);
            return;
        }
        text = (struct world_text){heap_allocate(length + 1), length};
        memcpy(text.bytes, prefix, n);
        memcpy(text.bytes + n, members, length - n);
    }
    pthread_mutex_lock(&h->mutex);
    heap_release(h->record.bytes);
    h->record = text;
    pthread_mutex_unlock(&h->mutex);
    world_signal(h);
}

void world_publish(world_host *h, const char *json, size_t length) {
    heap_release(h->published.bytes);
    h->published = world_copy(json, length);
    mark(h);
}

void world_origin(world_host *h, struct world_event *event) {
    struct world_text *text = &event->text;
    static const char prefix[] = "\1origin:";
    if (text->length < sizeof prefix || memcmp(text->bytes, prefix, sizeof prefix - 1)) return;
    char *word = text->bytes + sizeof prefix - 1;
    char *end = memchr(word, 1, text->length - (sizeof prefix - 1));
    if (!end) return;
    unsigned origin = 0;
    if (end - word == 4 && !memcmp(word, "wake", 4)) origin = 1;
    if (end - word == 4 && !memcmp(word, "tool", 4)) origin = 2;
    text->length -= end + 1 - text->bytes;
    memmove(text->bytes, end + 1, text->length + 1);
    if (origin < h->origin) {
        h->origin = origin;
        mark(h);
    }
}

#else
void world_publish(world_host *h, const char *json, size_t length) {
    if (length > WORLD_BYTES) {
        world_refuse(h, "surface record exceeds MAX_RECORD_BYTES");
    } else {
        pthread_mutex_lock(&h->mutex);
        heap_release(h->record.bytes);
        h->record = world_copy(json, length);
        pthread_mutex_unlock(&h->mutex);
    }
    world_signal(h);
}
#endif

size_t exact_world_take_record(world_host *h, uint8_t *out, size_t room) {
    if (!h || !out || !room) return 0;
    pthread_mutex_lock(&h->mutex);
    size_t length = h->record.length <= room ? h->record.length : 0;
    if (length) {
        memcpy(out, h->record.bytes, length);
        heap_release(h->record.bytes);
        h->record = (struct world_text){};
    }
    pthread_mutex_unlock(&h->mutex);
    return length;
}

#if EXACT_WORLD_METER || EXACT_WORLD_TERMINAL
void exact_world_set_args(world_host *h, const uint8_t *args, size_t length) {
    if (!h || !args || !h->product || !h->product->args) return;
    pthread_mutex_lock(&h->mutex);
    if (!h->args.bytes || h->args.length != length || memcmp(h->args.bytes, args, length)) {
        heap_release(h->args.bytes);
        h->args = world_copy(args, length);
        h->fresh = true;
        world_request_locked(h);
    }
    pthread_mutex_unlock(&h->mutex);
}

static bool take_field(struct world_text *wire, struct world_text *field) {
    uint32_t n;
    if (wire->length < sizeof n) return false;
    memcpy(&n, wire->bytes, sizeof n);
    if (n > wire->length - sizeof n) return false;
    *field = (struct world_text){wire->bytes + sizeof n, n};
    wire->bytes += sizeof n + n;
    wire->length -= sizeof n + n;
    return true;
}

static bool field_is(struct world_text field, const char *s) {
    return field.length == strlen(s) && !memcmp(field.bytes, s, field.length);
}

static const char *invalid(world_host *h, const char *format, ...) {
    char *message;
    va_list ap;
    va_start(ap, format);
    int n = vasprintf(&message, format, ap);
    va_end(ap);
    if (n < 0) return "cannot format surface refusal";
    world_refuse_text(h, world_copy(message, n));
    free(message);
    world_signal(h);
    return nullptr;
}

const char *world_apply_args(world_host *h, struct world_text bytes) {
    const struct world_product *p = h->product;
    struct world_text fields[2] = {}, name, kind, value;
    struct world_value values[2] = {};
    size_t counts[2] = {};
    struct world_text rest = bytes;
    while (take_field(&rest, &name) && take_field(&rest, &kind) && take_field(&rest, &value)) {
        for (size_t i = 0; i < p->count; ++i) counts[i] += field_is(name, p->arguments[i]);
    }
    const char *takes = p->takes;
    while (take_field(&bytes, &name) && take_field(&bytes, &kind) && take_field(&bytes, &value)) {
        size_t i = 0;
        while (i < p->count && !field_is(name, p->arguments[i])) ++i;
        if (!name.length || !valid_utf8(name.bytes, name.length))
            return invalid(h, "surface %s takes %s, each by its name.", p->name, takes);
        if (i == p->count)
            return invalid(h, "surface %s takes %s, not %.*s.", p->name, takes, (int)name.length, name.bytes);
        const char *expected = p->number[i] ? "number" : "string";
        if (kind.length && valid_utf8(kind.bytes, kind.length) && !field_is(kind, expected))
            return invalid(h, "surface %s takes %s as a %s, not a %.*s.", p->name, p->arguments[i],
                           expected, (int)kind.length, kind.bytes);
        if (counts[i] > 1) return invalid(h, "surface %s takes %s once.", p->name, p->arguments[i]);
        fields[i] = value;
    }
    for (size_t i = 0; i < p->count; ++i) {
        if (!counts[i]) return invalid(h, "surface %s takes %s. Pass %s.", p->name, takes, p->arguments[i]);
        if (p->number[i]) {
            if (fields[i].length != sizeof(double))
                return invalid(h, "The canvas passes no number named %s. Declare it in ARGS.", p->arguments[i]);
            memcpy(&values[i].number, fields[i].bytes, sizeof(double));
        } else if (valid_utf8(fields[i].bytes, fields[i].length)) {
            values[i].text = fields[i].bytes;
            values[i].length = fields[i].length;
        } else {
            values[i].text = "";
        }
    }
    const char *error = p->args(h, h->state, values);
    if (!error) h->argued = true;
    return error;
}
#endif
#endif
