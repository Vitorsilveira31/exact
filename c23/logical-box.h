// LLP 1261.001. Resolve at layout time because a live ancestor can reverse
// the writing direction without changing a child's own declarations.
#ifdef EX_LOGICAL_EDGES
static const char *box_skip(const char *s) {
    while (*s == ' ' || (*s >= '\t' && *s <= '\r')) ++s;
    return s;
}

static bool box_take(const char **p, const char *prefix) {
    const char *s = *p;
    while (*prefix) if (*s++ != *prefix++) return false;
    *p = s;
    return true;
}

static int box_key(const char *key) {
    int family;
    if (box_take(&key, "padding-")) family = 0;
    else if (box_take(&key, "margin-")) family = 4;
    else return -1;
    if (equal(key, "inline")) return family;
    if (equal(key, "inline-start")) return family + 1;
    if (equal(key, "inline-end")) return family + 2;
    if (equal(key, "block")) return family + 3;
    return -1;
}

static bool box_rtl(int node) {
    for (; valid(node); node = ex_parent(node)) {
        const char *dir = property(node, "direction");
        if (equal(dir, "rtl")) return true;
        if (equal(dir, "ltr")) return false;
    }
    return false;
}

// A pair can contain spaces inside calc(). Parse a single term at a time,
// retaining fractional points until the host converts to device pixels.
static bool box_term(const char **p, float rem, float width, int depth, float *out) {
    if (depth > 16) return false;
    const char *s = box_skip(*p);
    bool maximum;
    if (box_take(&s, "var(")) {
        // The native hosts do not supply CSS custom properties. Resolve
        // the authored fallback, including the inset defaults in Duo Lab.
        s = box_skip(s);
        if (!box_take(&s, "--")) return false;
        while (*s && *s != ',' && *s != ')') ++s;
        if (*s++ != ',' || !box_term(&s, rem, width, depth + 1, out)) return false;
        s = box_skip(s);
        if (*s++ != ')') return false;
    } else if ((maximum = box_take(&s, "max(")) || box_take(&s, "min(")) {
        if (!box_term(&s, rem, width, depth + 1, out)) return false;
        s = box_skip(s);
        while (*s == ',') {
            ++s;
            float term;
            if (!box_term(&s, rem, width, depth + 1, &term)) return false;
            if (maximum ? term > *out : term < *out) *out = term;
            s = box_skip(s);
        }
        if (*s++ != ')') return false;
    } else if (box_take(&s, "calc(") || (depth && box_take(&s, "("))) {
        if (!box_term(&s, rem, width, depth + 1, out)) return false;
        s = box_skip(s);
        while (*s == '+' || *s == '-') {
            bool add = *s++ == '+';
            float term;
            if (!box_term(&s, rem, width, depth + 1, &term)) return false;
            *out += add ? term : -term;
            s = box_skip(s);
        }
        if (*s++ != ')') return false;
    } else {
        bool minus = *s == '-';
        if (*s == '+' || minus) ++s;
        double value = 0, place = 1;
        bool digits = false, dot = false;
        while ((*s >= '0' && *s <= '9') || (!dot && *s == '.')) {
            if (*s == '.') dot = true;
            else {
                digits = true;
                value = value * 10 + (*s - '0');
                if (dot) place *= 10;
            }
            ++s;
        }
        if (!digits) return false;
        if (box_take(&s, "rem")) value *= rem;
        else if (box_take(&s, "%")) {
            if (width < 0) return false;
            value *= width / 100.0;
        } else box_take(&s, "px");
        *out = (float)((minus ? -value : value) / place);
    }
    *p = s;
    return __builtin_isfinite(*out);
}

static float box_value(int node, const char *s, bool second, float rem, float width, float fallback) {
    for (int j = 0; j < ex_token_count(); ++j) {
        if (equal(ex_token_name(j), s)) {
            s = ex_token_value(node, j, 0);
            break;
        }
    }
    float value;
    for (int part = 0; part < 2; ++part) {
        s = box_skip(s);
        if (box_take(&s, "auto")) value = 0;
        else if (!box_term(&s, rem, width, 0, &value)) return fallback;
        if (!*s) return value;
        if (box_skip(s) == s) return fallback;
        if (!second || !*box_skip(s)) return value;
    }
    return fallback;
}
#endif

int ex_has_logical_edges(int i) {
#ifdef EX_LOGICAL_EDGES
    for (int j = 0; j < ex_style_count(i); ++j)
        if (box_key(ex_style_key(i, j)) >= 0) return 1;
#else
    (void)i;
#endif
    return 0;
}

float ex_box_edge(int i, int edge, float rem, float fallback) {
#ifdef EX_LOGICAL_EDGES
    if ((unsigned)edge >= 8) return fallback;
    bool block = (edge & 2) != 0;
    bool end = !block && ((edge & 1) != box_rtl(i));
    // Class defaults precede declarations at the use site. Resolve the
    // last matching shorthand or side, including an explicit zero.
    for (int j = ex_style_count(i) - 1; j >= 0; --j) {
        int key = box_key(ex_style_key(i, j));
        if (key < 0 || (key & 4) != (edge & 4)) continue;
        int axis = key & 3;
        if (block ? axis != 3 : axis != 0 && axis != 1 + end) continue;
        float px = box_value(i, ex_style_value(i, j), end && axis == 0, rem, -1, fallback);
        return edge < 4 && px < 0 ? 0 : px;
    }
#else
    (void)i; (void)edge; (void)rem;
#endif
    return fallback;
}

// Inline offsets are relative to the positioned container. Re-evaluate
// the percentage against its current width, even when no model state changed.
int ex_has_inline_offset(int i) {
#ifdef EX_LOGICAL_EDGES
    return *property(i, "inset-inline-start") || *property(i, "inset-inline-end");
#else
    (void)i;
    return 0;
#endif
}

float ex_inline_offset(int i, int right, float width, float rem, float fallback) {
#ifdef EX_LOGICAL_EDGES
    const char *key = !!right == box_rtl(i) ? "inset-inline-start" : "inset-inline-end";
    const char *s = property(i, key);
    if (*s && !equal(s, "auto")) return box_value(i, s, false, rem, width, fallback);
#else
    (void)i; (void)right; (void)width; (void)rem;
#endif
    return fallback;
}
