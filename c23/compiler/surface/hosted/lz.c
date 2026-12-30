// game/core/src/save/lz.rs
#include "lz.h"

enum { HASH_BITS = 12, HASH_SIZE = 1 << HASH_BITS, MIN_MATCH = 4 };

static uint32_t word(const uint8_t *p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint32_t hash4(const uint8_t *p) {
    return word(p) * UINT32_C(2654435761) >> (32 - HASH_BITS);
}

struct output {
    uint8_t *bytes;
    size_t at, limit;
};

static bool extra(struct output *out, size_t count) {
    if (count < 15)
        return true;
    count -= 15;
    while (count >= 255) {
        if (out->at == out->limit)
            return false;
        out->bytes[out->at++] = 255;
        count -= 255;
    }
    if (out->at == out->limit)
        return false;
    out->bytes[out->at++] = (uint8_t)count;
    return true;
}

static bool literals(struct output *out, const uint8_t *start, size_t count, size_t match) {
    if (out->at == out->limit)
        return false;
    uint8_t high = count < 15 ? (uint8_t)count : 15;
    uint8_t low = match < 15 ? (uint8_t)match : 15;
    out->bytes[out->at++] = (uint8_t)(high << 4 | low);
    if (!extra(out, count) || count > out->limit - out->at)
        return false;
    for (size_t i = 0; i < count; ++i)
        out->bytes[out->at++] = start[i];
    return true;
}

size_t hosted_lz_compress(const uint8_t *input, size_t size, uint8_t *out, size_t capacity) {
    if (!input || !out || size < HOSTED_LZ_MIN_BYTES || size > UINT32_MAX || capacity < 4)
        return 0;
    size_t limit = size - (size >> 3);
    struct output dst = {out, 4, capacity < limit ? capacity : limit};
    for (unsigned i = 0; i < 4; ++i)
        out[i] = (uint8_t)(size >> (8 * i));
    uint32_t table[HASH_SIZE];
    for (unsigned i = 0; i < HASH_SIZE; ++i)
        table[i] = UINT32_MAX;
    size_t anchor = 0, pos = 0;
    const size_t search_end = size - 12, match_end = size - 5;
    while (pos < search_end) {
        size_t step = 1, counter = 64, candidate = 0;
        while (pos < search_end) {
            uint32_t hash = hash4(input + pos);
            candidate = table[hash];
            table[hash] = (uint32_t)pos;
            if (candidate < pos && pos - candidate <= UINT16_MAX
                && word(input + pos) == word(input + candidate))
                break;
            if (step >= search_end - pos) {
                pos = search_end;
                break;
            }
            pos += step;
            step = ++counter >> 6;
        }
        if (pos >= search_end)
            break;
        while (pos > anchor && candidate > 0 && input[pos - 1] == input[candidate - 1]) {
            --pos;
            --candidate;
        }
        size_t match = MIN_MATCH;
        while (pos + match < match_end && input[candidate + match] == input[pos + match])
            ++match;
        if (!literals(&dst, input + anchor, pos - anchor, match - MIN_MATCH) || dst.limit - dst.at < 2)
            return 0;
        size_t offset = pos - candidate;
        out[dst.at++] = (uint8_t)offset;
        out[dst.at++] = (uint8_t)(offset >> 8);
        if (!extra(&dst, match - MIN_MATCH) || dst.at >= limit)
            return 0;
        pos += match;
        anchor = pos;
        if (pos < search_end)
            table[hash4(input + pos - 2)] = (uint32_t)(pos - 2);
    }
    if (!literals(&dst, input + anchor, size - anchor, 0) || dst.at >= limit)
        return 0;
    return dst.at;
}

static bool extend(const uint8_t *input, size_t size, size_t *at, size_t *count) {
    uint8_t next;
    do {
        if (*at == size)
            return false;
        next = input[(*at)++];
        if (*count > SIZE_MAX - next)
            return false;
        *count += next;
    } while (next == 255);
    return true;
}

bool hosted_lz_decompress(const uint8_t *input, size_t size, uint8_t *out, size_t capacity, size_t *length) {
    if (!input || !length || size < 4)
        return false;
    size_t expected = word(input);
    if (expected > HOSTED_LZ_MAX_DECODED || expected > capacity || (expected && !out))
        return false;
    size_t at = 4, written = 0;
    while (at < size) {
        uint8_t token = input[at++];
        size_t count = token >> 4;
        if (count == 15 && !extend(input, size, &at, &count))
            return false;
        if (count > size - at || count > expected - written)
            return false;
        for (size_t i = 0; i < count; ++i)
            out[written++] = input[at++];
        if (at == size) {
            if (token & 15)
                return false;
            break;
        }
        if (size - at < 2)
            return false;
        size_t offset = input[at] | (size_t)input[at + 1] << 8;
        at += 2;
        if (!offset || offset > written)
            return false;
        size_t match = (token & 15) + MIN_MATCH;
        if ((token & 15) == 15 && !extend(input, size, &at, &match))
            return false;
        if (match > expected - written)
            return false;
        // Matches can repeat bytes written earlier in the same match.
        for (size_t i = 0; i < match; ++i) {
            out[written] = out[written - offset];
            written++;
        }
    }
    if (written != expected)
        return false;
    *length = written;
    return true;
}
