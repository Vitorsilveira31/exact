// The original prose uses pre-wrap. Its only soft opportunities are
// spaces and hyphens. A trailing space hangs outside the width offered.
static const char *rf_line(const char *s, const RfFace *face, float size, float width, float *paint) {
    const char *start = s;
    double filled = 0;
    *paint = 0;
    while (*s) {
        if (*s == '\n') return s + 1;
        const char *word = s;
        int units = 0, previous = -1;
        while (*s && *s != ' ' && *s != '\n') {
            int g = rf_glyph(&s);
            units += face->advance[g] + (previous >= 0 ? face->kern[previous][g] : 0);
            previous = g;
            if (s[-1] == '-') break;
        }
        double next = filled + units * size / face->upem;
        if (next > width + .005 && word != start) return word;
        filled = next;
        *paint = (float)filled;
        while (*s == ' ') {
            filled += face->advance[0] * size / face->upem;
            ++s;
        }
    }
    return s;
}
static int rf_lines(const char *s, const RfFace *face, float size, float width) {
    int n = 0;
    float ink;
    while (*s) {
        s = rf_line(s, face, size, width, &ink);
        ++n;
    }
    return n;
}
static const char *rf_skip(const char *s) {
    while (*s == ' ' || *s == '\n')
        ++s;
    return s;
}
static int rf_leftover(const char *s) {
    int n = 0;
    while (*(s = rf_skip(s))) {
        while (*s && *s != ' ' && *s != '\n')
            ++s;
        ++n;
    }
    return n;
}
static void rf_copy(char *out, const char *start, const char *end) {
    while (end > start && (end[-1] == ' ' || end[-1] == '\n'))
        --end;
    while (start < end)
        *out++ = *start++;
    *out = 0;
}
[[maybe_unused]] static const Json *reflow_magazine(int width) {
    static Json rows[5];
    static ObjectStorage root, chunks[5];
    static char text[5][sizeof rf_ARTICLE], keys[5][24];
    static int old;
    if (old == width) return &root.root;
    old = width;
    int cols = (int)rf_clamp((width + 28) / 258, 1, 5);
    int col = (width - 28 * (cols - 1)) / cols;
    if (col < 120) col = 120;
    int limit = cols == 1 ? 60 : 22, n = 0;
    const char *s = rf_ARTICLE;
    while (*s && n < cols) {
        const char *start = s;
        int lines = 0;
        float ink;
        while (*s && lines < limit) {
            s = rf_line(s, &rf_Regular, 16, col, &ink);
            ++lines;
        }
        rf_copy(text[n], start, s);
        rows[n] = *RF_FIELDS(chunks[n], rf_str("id", rf_id(keys[n], "mag-", n)), rf_str("text", text[n]),
                             rf_num("lines", lines));
        s = rf_skip(s);
        ++n;
    }
    return RF_FIELDS(root, rf_num("cols", cols), rf_num("colWidth", col),
                     rf_num("colHeight", limit * 24), rf_array("columns", rows, n),
                     rf_num("leftover", rf_leftover(s)));
}
typedef struct {
    int x, y, w, h, r, margin;
} RfShape;
static const char *rf_band(const char *s, int x, int y, int w, const RfShape obstacles[3]) {
    // The three obstacles never overlap vertically. Each affected band
    // offers up to two fragments in reading order.
    float right = w, left = 0;
    for (int i = 0; i < 3; ++i) {
        RfShape a = obstacles[i];
        int r = a.r + a.margin;
        if (y + 24 <= a.y - a.margin || y >= a.y + a.h + a.margin) continue;
        int dy = a.y + a.r - y - 24;
        if (dy < 0) dy = y - (a.y + a.h - a.r);
        if (dy < 0) dy = 0;
        float dx = rf_root(r * r - dy * dy);
        float lo = a.x - x + a.r - dx, hi = a.x - x + a.w - a.r + dx;
        if (hi <= 0 || lo >= w) continue;
        right = lo;
        left = hi;
        break;
    }
    float offers[] = {right, left > 0 ? w - left : 0};
    for (int i = 0; i < 2 && *s; ++i) {
        if (offers[i] < 64) continue;
        float ink;
        const char *next = rf_line(s, &rf_Regular, 16, offers[i], &ink);
        if (offers[i] < w && ink > offers[i] + .005) continue;
        s = next;
        if (s[-1] == '\n') break;
    }
    return s;
}
[[maybe_unused]] static const Json *reflow_spread(int width, float quote_size) {
    static ObjectStorage root, chunks[3];
    static Json rows[3];
    static char text[3][sizeof rf_ARTICLE], keys[3][24];
    static int old;
    static float size;
    if (width == old && size == quote_size) return &root.root;
    old = width;
    size = quote_size;
    int cols = width >= 880 ? 3 : width >= 580 ? 2 : 1;
    int w = (width - 28 * (cols - 1)) / cols;
    if (w < 120) w = 120;
    RfShape q, d;
    if (cols == 3) {
        q = (RfShape){rf_pixel(w * .55f), 250, rf_pixel(w * 1.15f), 0, 14, 16};
        d = (RfShape){2 * w - 54, 540, 192, 192, 96, 16};
    } else if (cols == 2) {
        q = (RfShape){rf_pixel(w * .62f), 260, rf_pixel(w * .92f), 0, 14, 16};
        d = (RfShape){w - 76, 640, 180, 180, 90, 16};
    } else {
        q = (RfShape){rf_pixel(width * .44f), 300, rf_pixel(width * .56f), 0, 14, 14};
        d = (RfShape){rf_pixel(width * .05f), 700, 168, 168, 84, 14};
    }
    float line_height = size * 1.28f;
    q.h = (int)integral(rf_lines(rf_PULL_QUOTE, &rf_Italic, size, q.w - 42) * line_height + 40, true);
    int end = q.y + q.h + q.margin + d.margin + 24;
    if (end > d.y) d.y = end;
    RfShape shapes[] = {{0, 0, 58, 64, 0, 8}, q, d};
    int bands = cols == 3 ? 34 : cols == 2 ? 46 : 0, height = bands * 24, n = 0;
    const char *s = rf_ARTICLE + 1;
    while (n < cols && *s) {
        const char *start = s;
        int x = n * (w + 28), j = 0;
        while (*s && j < (bands ? bands : 1024)) {
            s = rf_band(s, x, j * 24, w, shapes);
            ++j;
        }
        if (!bands) height = j * 24;
        rf_copy(text[n], start, s);
        rows[n] = *RF_FIELDS(chunks[n], rf_str("id", rf_id(keys[n], "spread-", n)), rf_num("x", x),
                             rf_str("text", text[n]));
        ++n;
        s = rf_skip(s);
    }
    return RF_FIELDS(root, rf_num("cols", cols), rf_num("colWidth", w), rf_num("height", height),
                     rf_array("columns", rows, n), rf_num("capW", 58), rf_num("capH", 64),
                     rf_str("capShape", "inset(0)"), rf_num("capMargin", 8), rf_num("quoteX", q.x),
                     rf_num("quoteY", q.y), rf_num("quoteW", q.w), rf_num("quoteH", q.h),
                     rf_str("quoteShape", "inset(0 round 14px)"), rf_num("quoteMargin", q.margin),
                     rf_num("discX", d.x), rf_num("discY", d.y), rf_num("discW", d.w),
                     rf_str("discShape", "circle()"), rf_num("discMargin", d.margin),
                     rf_num("leftover", rf_leftover(s)), rf_str("quoteText", rf_PULL_QUOTE),
                     rf_num("quoteSize", size), rf_num("quoteLineHeight", line_height),
                     rf_num("quotePadding", 20));
}
