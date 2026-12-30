// host/linux/src/remote.rs (LLP 1231 D4)
#include "remote.h"

// Measure along the arrow, so that the same search serves all four directions.
// low and high bound the rectangle across the direction of travel.
struct focus_edges {
    float start, end, low, high;
};

static struct focus_edges project(enum linux_direction direction, struct linux_rect rect) {
    float left = (float)rect.x;
    float top = (float)rect.y;
    float right = (float)(int32_t)((uint32_t)rect.x + (uint32_t)rect.w);
    float bottom = (float)(int32_t)((uint32_t)rect.y + (uint32_t)rect.h);
    switch (direction) {
    case LINUX_UP:
        return (struct focus_edges){-bottom, -top, left, right};
    case LINUX_DOWN:
        return (struct focus_edges){top, bottom, left, right};
    case LINUX_LEFT:
        return (struct focus_edges){-right, -left, top, bottom};
    case LINUX_RIGHT:
        return (struct focus_edges){left, right, top, bottom};
    }
    UNREACHABLE("invalid focus direction");
}

static bool candidate(struct focus_edges from, struct focus_edges to) {
    return (from.start < to.start || from.end <= to.start) && from.end < to.end;
}

static bool in_beam(struct focus_edges from, struct focus_edges to) {
    return to.high > from.low && to.low < from.high;
}

static float gap(struct focus_edges from, struct focus_edges to) {
    return fmaxf(0.0f, to.start - from.end);
}

static float weight(struct focus_edges from, struct focus_edges to) {
    float major = gap(from, to);
    float minor = (from.low + from.high) / 2.0f - (to.low + to.high) / 2.0f;
    return 13.0f * major * major + minor * minor;
}

static bool better(bool horizontal, struct focus_edges from, struct focus_edges a, struct focus_edges b) {
    bool aligned = in_beam(from, a);
    if (aligned != in_beam(from, b)) {
        // A stop in the same row always wins. In a column a nearer diagonal
        // stop can win if its far edge falls short of the aligned stop.
        struct focus_edges straight = aligned ? a : b;
        struct focus_edges diagonal = aligned ? b : a;
        if (horizontal || from.end > diagonal.start
            || gap(from, straight) < fmaxf(1.0f, diagonal.end - from.end))
            return aligned;
    }
    return weight(from, a) < weight(from, b);
}

struct u32_option linux_nearest(enum linux_direction direction, struct linux_rect from,
                                const struct linux_focus_stop *candidates, uint32_t count) {
    bool horizontal = direction == LINUX_LEFT || direction == LINUX_RIGHT;
    struct focus_edges source = project(direction, from);
    struct focus_edges best = {};
    struct u32_option chosen = {};
    for (uint32_t i = 0; i < count; i++) {
        struct focus_edges target = project(direction, candidates[i].rect);
        if (candidate(source, target) && (!chosen.some || better(horizontal, source, target, best))) {
            best = target;
            chosen = (struct u32_option){true, candidates[i].id};
        }
    }
    return chosen;
}
