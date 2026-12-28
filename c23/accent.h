#include "accent-data.h"

// Number of transition points at or below a key.
static int accent_bound(const uint32_t *points, int hi, uint32_t key) {
    int lo = 0;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (points[mid] <= key) lo = mid + 1;
        else hi = mid;
    }
    return lo;
}

[[maybe_unused]] static bool is_ideographic(const char *s) {
    int count = sizeof ideographic_edges / sizeof ideographic_edges[0];
    while (*s) {
        unsigned u = next_character(&s);
        if (u >= ideographic_edges[0] && (accent_bound(ideographic_edges, count, u) & 1))
            return true;
    }
    return false;
}

typedef struct {
    const char *s;
    unsigned offset;
} AccentCursor;

// A replacement encodes the scalar in bits 0..20, its combining class
// rank above it and a continuation flag in bit 31. A zero scalar marks
// a deleted starter that still closes the current combining sequence.
static unsigned accent_next(AccentCursor *cursor) {
    while (!cursor->offset) {
        if (!*cursor->s) return UINT32_MAX;
        unsigned u = next_character(&cursor->s);
        if (u < 128) return u;
        int count = sizeof accent_runs / sizeof accent_runs[0];
        int end = accent_bound(accent_runs, count, (u << 11) | 2047u);
        unsigned offset = end ? accent_runs[end - 1] & 2047u : 0;
        if (!offset) return u;
        if (offset > 1) cursor->offset = offset;
    }
    unsigned value = accent_values[cursor->offset];
    cursor->offset = value >> 31 ? cursor->offset + 1 : 0;
    return value & 0x7fffffffu;
}

[[maybe_unused]] static const char *fold_accents(char *out, const char *s) {
    int n = 0;
    AccentCursor cursor = {s, 0};
    while (!overflow) {
        AccentCursor start = cursor;
        unsigned u = accent_next(&cursor), classes = 0;
        while (u != UINT32_MAX && (u >> 21)) {
            classes |= 1u << (u >> 21);
            u = accent_next(&cursor);
        }
        // Visit each retained combining class once in canonical order.
        // This is stable and uses constant space for runs of any length.
        for (unsigned rank = 0; classes && !overflow; ++rank, classes >>= 1) {
            if (!(classes & 1)) continue;
            AccentCursor scan = start;
            for (;;) {
                unsigned c = accent_next(&scan);
                if (c == UINT32_MAX || !(c >> 21) || overflow) break;
                if ((c >> 21) == rank) n = append_scalar(out, n, c & 0x1fffff);
            }
        }
        if (u == UINT32_MAX) break;
        if (u) n = append_scalar(out, n, u);
    }
    out[n] = 0;
    return out;
}
