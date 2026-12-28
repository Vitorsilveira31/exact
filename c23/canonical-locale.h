// RFC 5646 ordering and case with Exact's spelling of obsolete codes.
// The source is split once. Reordering and removing duplicates never
// lengthens it, so the output fits in the same byte budget.
typedef struct {
    char *out;
    char tag[CAP + 1];
} LocaleTag;

static bool locale_letter(char c) { return c >= 'a' && c <= 'z'; }
static bool locale_digit(char c) { return c >= '0' && c <= '9'; }

static bool locale_letters(const char *p) {
    while (*p) if (!locale_letter(*p++)) return false;
    return true;
}
static char *locale_next(char *p) {
    while (*p) ++p;
    return p + 1;
}
static int locale_length(char *p) {
    return (int)(locale_next(p) - p) - 1;
}
static char *locale_end(char *p) {
    while (*p && p[1]) p = locale_next(p);
    return p;
}
static void locale_append(LocaleTag *tag, char *p, char *end) {
    while (p < end) {
        if (p != tag->tag) *tag->out++ = '-';
        while (*p) *tag->out++ = *p++;
        ++p;
    }
}

// A Unicode keyword or transformed field sorts with all its values.
// The source position breaks ties so duplicate keys keep their order.
enum LocaleGroup { LOCALE_VARIANTS, LOCALE_ATTRIBUTES, LOCALE_UNICODE, LOCALE_TRANSFORMED };
static char *locale_after(char *p, char *end, enum LocaleGroup kind) {
    p = locale_next(p);
    if (kind == LOCALE_UNICODE || kind == LOCALE_TRANSFORMED)
        while (p < end && locale_length(p) > 2) p = locale_next(p);
    return p;
}
static bool locale_transform_key(char *p) {
    return locale_length(p) == 2 && locale_letter(p[0]) && locale_digit(p[1]);
}
static bool locale_group(LocaleTag *tag, char *p, char *end, enum LocaleGroup kind) {
    if (p == end) return true;
    // Each sort key occupies at least two bytes plus its separator.
    static_assert(CAP - 2 <= UINT16_MAX);
    uint16_t keys[CAP / 3 + 1];
    int count = 0;
    while (p < end) {
        int width = locale_length(p);
        char *next = locale_after(p, end, kind);
        if (kind == LOCALE_VARIANTS && !(width > 4 || (width == 4 && locale_digit(*p))))
            return false;
        if (kind == LOCALE_UNICODE && (width != 2 || !locale_letter(p[1]))) return false;
        if (kind == LOCALE_TRANSFORMED && (!locale_transform_key(p) || next == locale_next(p)))
            return false;
        keys[count++] = (uint16_t)(p - tag->tag);
        p = next;
    }
    int gap = 1;
    while (gap < count / 3) gap = 3 * gap + 1;
    for (; gap; gap /= 3) {
        for (int i = gap; i < count; ++i) {
            uint16_t key = keys[i];
            int at = i;
            while (at >= gap) {
                uint16_t before = keys[at - gap];
                int cmp = compare(tag->tag + before, tag->tag + key);
                if (cmp < 0 || (!cmp && before < key)) break;
                keys[at] = before;
                at -= gap;
            }
            keys[at] = key;
        }
    }
    for (int i = 0; i < count; ++i) {
        char *key = tag->tag + keys[i];
        if (i && equal(key, tag->tag + keys[i - 1])) {
            if (kind == LOCALE_VARIANTS) return false;
            if (kind != LOCALE_TRANSFORMED) continue;
        }
        char *next = locale_after(key, end, kind);
        if (kind == LOCALE_UNICODE) {
            char *value = locale_next(key);
            if (value < next && equal(value, "true") && locale_next(value) == next) next = value;
        }
        locale_append(tag, key, next);
    }
    return true;
}

static bool locale_language(LocaleTag *tag, char *p, char *end, bool title) {
    if (p == end || !locale_letters(p) || locale_length(p) == 4) return false;
    char *base = p;
    p = locale_next(p);
    if (p < end && locale_length(p) == 4 && locale_letters(p)) {
        if (title) *p -= 'a' - 'A';
        p = locale_next(p);
    }
    if (p < end && locale_length(p) == 2 && locale_letters(p)) {
        if (title) {
            p[0] -= 'a' - 'A';
            p[1] -= 'a' - 'A';
        }
        p = locale_next(p);
    } else if (p < end && locale_length(p) == 3 &&
               locale_digit(p[0]) && locale_digit(p[1]) && locale_digit(p[2])) {
        p = locale_next(p);
    }
    locale_append(tag, base, p);
    return locale_group(tag, p, end, LOCALE_VARIANTS);
}

static bool locale_extension(LocaleTag *tag, char *kind) {
    char *start = locale_next(kind);
    char *end = locale_end(start);
    char *p = start;
    locale_append(tag, kind, start);
    if (*kind == 'u') {
        while (p < end && locale_length(p) > 2) p = locale_next(p);
        return locale_group(tag, start, p, LOCALE_ATTRIBUTES) &&
               locale_group(tag, p, end, LOCALE_UNICODE);
    }
    if (*kind == 't') {
        while (p < end && !locale_transform_key(p)) p = locale_next(p);
        return (start == p || locale_language(tag, start, p, false)) &&
               locale_group(tag, p, end, LOCALE_TRANSFORMED);
    }
    locale_append(tag, start, end);
    return true;
}

static bool locale_parse(LocaleTag *tag, const char *s) {
    int width = 0, n = 0;
    while (*s) {
        char c = *s++;
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (c == '-') {
            if (!width) return false;
            width = 0;
            c = 0;
        } else if ((!locale_letter(c) && !locale_digit(c)) || ++width > 8) {
            return false;
        }
        if (n == CAP - 1) {
            overflow = 1;
            return false;
        }
        tag->tag[n++] = c;
    }
    if (!width) return false;
    tag->tag[n] = tag->tag[n + 1] = 0;
    char *p = locale_end(tag->tag);
    if (!locale_language(tag, tag->tag, p, true)) return false;
    char *extensions[36] = {0};
    while (*p && *p != 'x') {
        int slot = locale_digit(*p) ? *p - '0' : *p - 'a' + 10;
        char *body = locale_next(p);
        if (extensions[slot] || !*body || !body[1]) return false;
        extensions[slot] = p;
        p = locale_end(body);
    }
    for (int i = 0; i < 36; ++i)
        if (extensions[i] && !locale_extension(tag, extensions[i])) return false;
    if (*p) {
        if (!*locale_next(p)) return false;
        locale_append(tag, p, tag->tag + n + 1);
    }
    return true;
}
[[maybe_unused]] static const char *canonical_locale(char *out, const char *s) {
    LocaleTag tag;
    tag.out = out;
    if (!locale_parse(&tag, s)) tag.out = out;
    *tag.out = 0;
    return out;
}
