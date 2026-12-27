// Horizontal free intervals around Textflow's positioned siblings. The
// presenter supplies each paragraph's origin and its font's line height.
// It retains responsibility for shaping, minimum fragment width and bidi.
#ifdef EX_FLOW
enum { FLOW_SPANS = PARTS + 1 };
typedef struct {
    double left, right;
} Interval;
static Interval spans[FLOW_SPANS];
static int span_count;
static double flow_coord(const char **at, double size) {
    const char *p = *at;
    while (*p == ' ' || *p == ',')
        ++p;
    bool negative = *p == '-';
    if (negative) ++p;
    double x = 0;
    while (*p >= '0' && *p <= '9')
        x = x * 10 + (*p++ - '0');
    if (*p == '.') {
        double scale = .1;
        ++p;
        while (*p >= '0' && *p <= '9') {
            x += (*p++ - '0') * scale;
            scale *= .1;
        }
    }
    if (*p == '%') {
        x = x * size / 100;
        ++p;
    } else if (*p == 'p' && p[1] == 'x')
        p += 2;
    *at = p;
    return negative ? -x : x;
}
static double flow_px(int i, const char *key, double fallback) {
    const char *p = property(i, key);
    return *p ? flow_coord(&p, 0) : fallback;
}
// Subtract a closed horizontal band. Encounter order of the original
// siblings must not change the order in which a line is read.
static void exclude_interval(double left, double right) {
    if (!(left < right)) return;
    for (int j = 0; j < span_count; ++j) {
        Interval a = spans[j];
        if (left >= a.right || right <= a.left) continue;
        if (left > a.left && right < a.right) {
            if (span_count == FLOW_SPANS) {
                spans[j].right = left;
                continue;
            }
            for (int k = span_count; k > j + 1; --k)
                spans[k] = spans[k - 1];
            ++span_count;
            spans[j].right = left;
            spans[++j] = (Interval){right, a.right};
        } else if (left > a.left)
            spans[j].right = left;
        else if (right < a.right)
            spans[j].left = right;
        else {
            --span_count;
            for (int k = j; k < span_count; ++k)
                spans[k] = spans[k + 1];
            --j;
        }
    }
}
static void exclude_polygon(const char *p, double left, double top, double w, double h, double margin,
                            double y, double end) {
    Point points[128];
    int n = 0;
    double bottom = 0;
    while (n < 128 && *p && *p != ')') {
        const char *start = p;
        points[n].x = flow_coord(&p, w);
        points[n].y = flow_coord(&p, h);
        bottom = choose(bottom, points[n].y, 0);
        ++n;
        if (p == start) return;
    }
    if (n < 3 || !(bottom > 0)) return;
    double low = y - top, high = end - top;
    // The original walker grows a polygon by sampling 64 horizontal
    // rows, extending each band vertically and horizontally by margin.
    if (margin > 0) {
        double row = (bottom + 2 * margin) / 64;
        low = integral((low + margin) / row, false) * row - 2 * margin;
        high = integral((high + margin) / row, true) * row;
    }
    double start = 1e9, stop = -1e9;
    for (int k = 0; k < n; ++k) {
        Point a = points[k], b = points[(k + 1) % n];
        if (a.y > b.y) {
            Point t = b;
            b = a;
            a = t;
        }
        if (a.y > high || b.y < low) continue;
        double dx = b.x - a.x, dy = b.y - a.y;
        double from = a.y >= low ? a.x : a.x + dx * ((low - a.y) / dy);
        double to = b.y <= high ? b.x : a.x + dx * ((high - a.y) / dy);
        start = choose(start, choose(from, to, 1), 1);
        stop = choose(stop, choose(from, to, 0), 0);
    }
    exclude_interval(left + start - margin, left + stop + margin);
}
int ex_flow_line(int text, double x, double y, double width, double height) {
    span_count = 0;
    if (!ex_visible(text) || ex_kind(text) != EX_TEXT ||
        !(width > 0 && height > 0 && width < 1e6 && height < 1e6 && x >= -1e6 && x <= 1e6 && y >= -1e6 &&
          y <= 1e6))
        return -1;
    int parent = ex_parent(text);
    bool found = false;
    spans[span_count++] = (Interval){0, width};
    for (int i = parent + 1; i < ex_count(); ++i) {
        if (ex_parent(i) != parent || !ex_visible(i) || !equal(property(i, "wrap-flow"), "both"))
            continue;
        found = true;
        double top = flow_px(i, "top", 0), h = flow_px(i, "height", ex_height(i));
        double margin = flow_px(i, "shape-margin", 0);
        if (y + height <= top - margin || y >= top + h + margin) continue;
        double left = flow_px(i, "left", 0) - x, w = flow_px(i, "width", ex_width(i));
        const char *shape = property(i, "shape-outside");
        if (equal(shape, "circle()")) {
            double cy = top + h * .5, cx = left + w * .5;
            double dy = choose(0, choose(y - cy, cy - y - height, 0), 0);
            double r = flow_sqrt((w * w + h * h) / 8) + margin;
            if (dy < r) {
                double dx = flow_sqrt(r * r - dy * dy);
                exclude_interval(cx - dx, cx + dx);
            }
        } else if (*shape == 'p') {
            const char *prefix = "polygon(";
            while (*prefix && *prefix == *shape) {
                ++prefix;
                ++shape;
            }
            if (!*prefix) exclude_polygon(shape, left, top, w, h, margin, y, y + height);
        } else {
            double corner = equal(shape,"inset(0 round 14px)") ? 14 : 0;
            double r = corner + margin;
            double dy = choose(0, choose(y - (top + h - corner), top + corner - y - height, 0), 0);
            double dx = dy < r ? flow_sqrt(r * r - dy * dy) : 0;
            exclude_interval(left + corner - dx, left + w - corner + dx);
        }
    }
    if (!found) {
        span_count = 0;
        return -1;
    }
    return span_count;
}
double ex_flow_left(int j) { return j >= 0 && j < span_count ? spans[j].left : 0; }
double ex_flow_right(int j) { return j >= 0 && j < span_count ? spans[j].right : 0; }
#else
int ex_flow_line(int text, double x, double y, double width, double height) {
    (void)text;
    (void)x;
    (void)y;
    (void)width;
    (void)height;
    return -1;
}
double ex_flow_left(int j) {
    (void)j;
    return 0;
}
double ex_flow_right(int j) {
    (void)j;
    return 0;
}
#endif

int ex_reflow_line(int i, int offset, double width) {
#ifdef EX_REFLOW
    if (!ex_visible(i) || ex_kind(i)!=EX_TEXT || offset<0 || !(width>0 && width<1e6)) return 0;
    const char *start=ex_text(i);
    for (int j=0;j<offset;++j) {
        if (!*start) return 0;
        ++start;
    }
    if (!*start || ((unsigned char)*start & 0xc0)==0x80) return 0;
    const RfFace *face=equal(property(i,"font-weight"),"700") ? &rf_Bold :
                        equal(property(i,"font-style"),"italic") ? &rf_Italic : &rf_Regular;
    float ink;
    int size=ex_font_size(i);
    const char *end=rf_line(start,face,size>0?size:16,(float)width,&ink);
    return ink>width+.005 ? 0 : (int)(end-start);
#else
    (void)i; (void)offset; (void)width;
    return 0;
#endif
}
