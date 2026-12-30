// markdown/src/inline.rs
#include "markdown.h"

static const uint8_t USER_1[] = {45, 46, 58, 37, 33, 36, 38, 39, 40, 41, 43, 44, 59, 61};
static const struct u8_list USER = {(void *)USER_1, 14, 0};

static bool scanner_valid_auth(const struct scanner *self, size_t start, size_t hi, size_t floor);
static struct bool_option scanner_is_bracket(struct scanner *self, size_t i, size_t hi, bool img, size_t *ws);
static struct size_size_option_pair scanner_step_cm(struct scanner *self, size_t k, struct cm_brackets *st);
static bool scanner_cm_link(struct scanner *self, size_t open);

// The UTF-8 length of a code point (`char::len_utf8`).
static uint32_t utf8_width(uint32_t c) {
    return c < 0x80 ? 1 : c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
}

// Adds the bytes of `cs[at]` to a destination span, one push per character of the source.
static void dest_feed(struct dest_span *top, struct size_scalar_pair_list cs, struct slice src, size_t end,
                      size_t at) {
    size_t p = cs.at[at].first;
    uint32_t c = cs.at[at].second;
    size_t next = at + 1 < cs.count ? cs.at[at + 1].first : end;
    if (next == p + utf8_width(c)) {
        dest_span_push(top, p, next, c);
        return;
    }
    struct slice text = slice_range(src, p, next);
    for (uint32_t i = 0; i < text.length;) {
        uint32_t rel = i, ch = next_code_point(text, &i);
        dest_span_push(top, p + rel, p + rel + utf8_width(ch), ch);
    }
}

static bool user_byte(uint32_t c) {
    for (uint32_t i = 0; i < USER.count; i++)
        if (USER.at[i] == c)
            return true;
    return false;
}

// The byte that ends a URL authority at `k`, skipping backslashes; `mark` allows `*` and `~`.
static struct size_option valid_auth_term(const struct scanner *self, size_t k, size_t hi, size_t floor,
                                          bool mark) {
    size_t m = hi;
    for (size_t i = k; i < hi; i++) {
        if (scanner_ch(self, i) != '\\') {
            m = i;
            break;
        }
    }
    uint32_t c = m < hi ? scanner_ch(self, m) : 0;
    bool ok = m >= floor || c == '/' || c == '?' || c == '#' || (mark && (c == '*' || c == '~'));
    return ok ? (struct size_option){true, m} : (struct size_option){};
}

// The host and optional port of an authority starting at `h`; gives the end of the port.
static struct size_option valid_auth_host_port(const struct scanner *self, size_t h, size_t hi, size_t floor,
                                               bool mark) {
    size_t d = hi;
    for (size_t k = h; k < hi; k++) {
        uint32_t c = scanner_ch(self, k);
        if (!is_ascii_alphanumeric(c) && c != '-' && c != '_' && c != '.') {
            d = k;
            break;
        }
    }
    while (d > h && d > floor && scanner_ch(self, d - 1) == '.')
        d--;
    size_t len = 0;
    bool prev_u = false, curr_u = false;
    for (size_t i = h; i < d; i++) {
        uint32_t c = scanner_ch(self, i);
        if (c == '.' && len > 0) {
            prev_u = curr_u;
            curr_u = false;
            len = 0;
        } else if (c == '.') {
            return (struct size_option){};
        } else if (len == 0 && !is_ascii_alphanumeric(c)) {
            return (struct size_option){};
        } else {
            curr_u = curr_u || c == '_';
            len++;
        }
    }
    if (len == 0 || prev_u || curr_u)
        return (struct size_option){};
    struct size_option m = valid_auth_term(self, d, hi, floor, mark);
    if (m.some)
        return m;
    if (!(d < hi && scanner_ch(self, d) == ':'))
        return (struct size_option){};
    size_t p = d + 1;
    while (p < hi && is_ascii_digit(scanner_ch(self, p)))
        p++;
    if (p > d + 1)
        return valid_auth_term(self, p, hi, floor, mark);
    return (struct size_option){};
}

// Whether a delimiter `o` can open for `closer`: the same character, the rule of multiples of three.
static bool emphasis_opens(struct inline_delim o, struct inline_delim closer) {
    bool thirds = ((o.open && o.close) || (closer.open && closer.close)) && (o.total + closer.total) % 3 == 0
                  && !(o.total % 3 == 0 && closer.total % 3 == 0);
    return o.ch == closer.ch && o.open && o.len > 0 && !thirds;
}

// The slot of a delimiter in `emphasis`'s openers_bottom table, 0 to 17.
static size_t emphasis_shape(struct inline_delim c) {
    size_t kind = c.ch == '*' ? 0 : c.ch == '_' ? 1 : 2;
    return kind * 6 + (c.open ? 3 : 0) + c.total % 3;
}

// inline.rs:958-1034
struct size_size_range_pair_option scanner_dest_entry(struct scanner *self, size_t open) {
    if (!self->destinations_ready) {
        // Pair raw parentheses and aggregate trim, whitespace, and newline offsets
        // in one linear pass, caching only valid `](` entries in unused `(` slots of `closes`.
        self->destinations->count = 0;
        self->dest_opens->count = 0;
        size_t n = self->cs.count;
        size_t at = 0;
        while (at < n) {
            uint32_t c = scanner_ch(self, at);
            if (c == '\\') {
                struct size_dest_span_pair *top = LAST(*self->dest_opens);
                if (top) {
                    dest_feed(&top->second, self->cs, self->source, self->end, at);
                    if (at + 1 < n)
                        dest_feed(&top->second, self->cs, self->source, self->end, at + 1);
                }
                at += at + 1 < n;
            } else if (c == '(') {
                PUSH(self->dest_opens, {at, DEST_SPAN_EMPTY});
            } else if (c == ')') {
                struct size_dest_span_pair *popped = POP(self->dest_opens);
                if (popped) {
                    struct size_dest_span_pair pair = *popped;
                    size_t op = pair.first;
                    struct dest_span inner = pair.second;
                    if (op > 0 && scanner_ch(self, op - 1) == ']') {
                        size_t close_pos = scanner_pos(self, at);
                        size_t t_lo = inner.first_nw < close_pos ? inner.first_nw : close_pos;
                        size_t t_hi = inner.last_nw > t_lo ? inner.last_nw : t_lo;
                        size_t href_hi = inner.ws_after_nw < t_hi ? inner.ws_after_nw : t_hi;
                        bool bad = false;
                        if (href_hi < t_hi && inner.nl_after_nw < t_hi) {
                            uint8_t after = (uint8_t)self->source.at[inner.nw_after_ws_after_nw];
                            bad = after != '"' && after != '\'' && after != '(';
                        }
                        if (!bad) {
                            self->closes->at[op] = self->destinations->count;
                            PUSH(self->destinations, {at, {t_lo, href_hi}});
                        }
                    }
                    struct size_dest_span_pair *parent = LAST(*self->dest_opens);
                    if (parent) {
                        size_t p_op = scanner_pos(self, op), p_cl = scanner_pos(self, at);
                        dest_span_push(&parent->second, p_op, p_op + 1, '(');
                        dest_span_extend(&parent->second, inner);
                        dest_span_push(&parent->second, p_cl, p_cl + 1, ')');
                    }
                }
            } else {
                struct size_dest_span_pair *top = LAST(*self->dest_opens);
                if (top)
                    dest_feed(&top->second, self->cs, self->source, self->end, at);
            }
            at++;
        }
        self->destinations_ready = true;
    }
    size_t k = self->closes->at[open];
    if (k < self->destinations->count)
        return (struct size_size_range_pair_option){true, self->destinations->at[k]};
    return (struct size_size_range_pair_option){};
}

// inline.rs:1036-1060
struct inline_delim scanner_delimiter(const struct scanner *self, size_t i, size_t len, size_t lo,
                                      size_t hi) {
    uint32_t c = scanner_ch(self, i);
    uint32_t before = i > lo ? scanner_ch(self, i - 1) : ' ';
    uint32_t after = i + len < hi ? scanner_ch(self, i + len) : ' ';
    bool left = !is_whitespace(after)
                && (!inline_punctuation(after) || is_whitespace(before) || inline_punctuation(before));
    bool right = !is_whitespace(before)
                 && (!inline_punctuation(before) || is_whitespace(after) || inline_punctuation(after));
    bool open = left, close = right;
    if (c == '_') {
        open = left && (!right || inline_punctuation(before));
        close = right && (!left || inline_punctuation(after));
    }
    return (struct inline_delim){c, i, len, len, open, close};
}

// inline.rs:1065-1126
// CommonMark's delimiter algorithm: each closer takes its nearest opener.
// CommonMark's `openers_bottom`: once a closer of this shape finds no
// opener, no later closer of the same shape searches below it.
void scanner_emphasis(struct scanner *self, size_t base) {
    size_t len = self->delims->count - base;
    size_t active = 0;
    size_t bottoms[18] = {};
    // Processed delimiters occupy a compact prefix. The unread tail stays
    // in place; a match retires intervening entries by shortening the prefix.
    for (size_t read = 0; read < len; read++) {
        self->delims->at[base + active] = self->delims->at[base + read];
        for (;;) {
            size_t ci = active;
            struct inline_delim closer = self->delims->at[base + ci];
            if (!closer.close || closer.len == 0)
                break;
            size_t shape = emphasis_shape(closer);
            size_t bottom = bottoms[shape];
            size_t oi = ci;
            bool found = false;
            while (oi > bottom && !found) {
                oi--;
                found = emphasis_opens(self->delims->at[base + oi], closer);
            }
            if (!found) {
                bottoms[shape] = ci;
                break;
            }
            struct inline_delim opener = self->delims->at[base + oi];
            size_t take = opener.len >= 2 && closer.len >= 2 ? 2 : 1;
            uint8_t kind = closer.ch == '~' ? STRIKE : take == 2 ? BOLD : ITALIC;
            size_t open_end = opener.start + opener.len;
            size_t close_start = closer.start;
            struct size_range outer = {scanner_pos(self, open_end - take),
                                       scanner_pos(self, close_start + take)};
            struct size_range inner = {scanner_pos(self, open_end), scanner_pos(self, close_start)};
            scanner_construct(self, kind, outer, inner, (struct inline_href_option){});
            self->delims->at[base + oi].len -= take;
            self->delims->at[base + ci].start += take;
            self->delims->at[base + ci].len -= take;
            active = oi + (self->delims->at[base + oi].len != 0);
            self->delims->at[base + active] = self->delims->at[base + ci];
            for (size_t b = 0; b < 18; b++)
                if (active < bottoms[b])
                    bottoms[b] = active;
        }
        active++;
    }
}

// inline.rs:1129-1150
// Trims the punctuation and named character references at the end of a URL (GFM §6.9).
size_t scanner_trim(const struct scanner *self, size_t lo, size_t end, bool all) {
    size_t parens = SIZE_MAX;
    if (!all) {
        ptrdiff_t sum = 0;
        for (size_t i = lo; i < end; i++) {
            uint32_t c = self->cs.at[i].second;
            sum += (c == ')') - (c == '(');
        }
        parens = sum > 0 ? (size_t)sum : 0;
    }
    while (end > lo) {
        uint32_t c = scanner_ch(self, end - 1);
        if (c == ';') {
            size_t s = end - 1, k = s;
            bool found = false;
            while (k > lo && !found) {
                k--;
                found = !is_ascii_alphanumeric(scanner_ch(self, k));
            }
            end = found && k + 1 < s && scanner_ch(self, k) == '&' ? k : s;
        } else if (c == '?' || c == '!' || c == '.' || c == ',' || c == ':' || c == '*' || c == '_'
                   || c == '~' || c == '\'' || c == '"') {
            end--;
        } else if (c == ')' && parens > 0) {
            parens--;
            end--;
        } else {
            break;
        }
    }
    return end;
}

// inline.rs:1152-1157
struct size_option scanner_url_scheme(const struct scanner *self, size_t i, size_t hi) {
    struct slice t = slice_range(self->source, scanner_pos(self, i), scanner_pos(self, hi));
    if (slice_starts(t, TEXT("https://")))
        return (struct size_option){true, 8};
    if (slice_starts(t, TEXT("http://")))
        return (struct size_option){true, 7};
    return (struct size_option){};
}

// inline.rs:1160-1227
// Validates a GFM §6.5 authority (`[userinfo@]host[:digits]`, `allow_short = true`).
static bool scanner_valid_auth(const struct scanner *self, size_t start, size_t hi, size_t floor) {
    if (start == hi || !is_ascii_alphanumeric(scanner_ch(self, start)))
        return false;
    size_t u = hi;
    for (size_t k = start; k < hi; k++) {
        uint32_t c = scanner_ch(self, k);
        bool user = is_ascii_alphanumeric(c) || (c < 128 && user_byte(c))
                    || (c == '_' && k > start && k + 1 < hi && is_ascii_alphanumeric(scanner_ch(self, k - 1))
                        && is_ascii_alphanumeric(scanner_ch(self, k + 1)));
        if (!user) {
            u = k;
            break;
        }
    }
    size_t host = start;
    if (u < hi && scanner_ch(self, u) == '@')
        host = u + 1;
    struct size_option hp = valid_auth_host_port(self, host, hi, floor, host == start);
    if (!hp.some)
        return false;
    size_t m = hp.value;
    if (m >= floor || (scanner_ch(self, m) != '*' && scanner_ch(self, m) != '~'))
        return true;
    size_t ae = floor;
    for (size_t k = m; k < floor; k++) {
        uint32_t c = scanner_ch(self, k);
        if (c == '/' || c == '?' || c == '#') {
            ae = k;
            break;
        }
    }
    for (size_t k = m; k < ae; k++) {
        if (scanner_ch(self, k) == '@')
            return host == start && valid_auth_host_port(self, k + 1, hi, floor, false).some;
    }
    return true;
}

// inline.rs:1230-1239
// `Some(true)` for a footnote reference, `Some(false)` for a link or image.
static struct bool_option scanner_is_bracket(struct scanner *self, size_t i, size_t hi, bool img,
                                             size_t *ws) {
    if (i >= self->closes->count || self->closes->at[i] >= hi)
        return (struct bool_option){};
    size_t j = self->closes->at[i];
    if (!img && (j + 1 == hi || scanner_ch(self, j + 1) != '(') && j > i + 2
        && scanner_ch(self, i + 1) == '^') {
        if (*ws <= i) {
            size_t m = i;
            while (m < hi && !is_whitespace(scanner_ch(self, m)))
                m++;
            *ws = m;
        }
        return *ws >= j ? (struct bool_option){true, true} : (struct bool_option){};
    }
    return scanner_exact_link_dest(self, j, hi).some ? (struct bool_option){true, false}
                                                     : (struct bool_option){};
}

// inline.rs:1243-1283
// Advances `k` by one CommonMark 0.31.2 §6.5 structural token, returning the opener index when a
// strict link or image closes.
static struct size_size_option_pair scanner_step_cm(struct scanner *self, size_t k, struct cm_brackets *st) {
    size_t hi = self->cs.count;
    uint32_t c = scanner_ch(self, k);
    if (c == '\\' && k + 1 < hi && is_ascii_punctuation(scanner_ch(self, k + 1)))
        return (struct size_size_option_pair){k + 2, {}};
    if (c == '`') {
        size_t len = scanner_run(self, k, hi);
        struct size_option close = scanner_code_close(self, k, len, hi);
        return (struct size_size_option_pair){(close.some ? close.value : k) + len, {}};
    }
    if (c == '<') {
        struct size_option autolink = inline_strict_autolink(self->source, self->cs, k);
        if (autolink.some) {
            st->link_floor = st->stack.count;
            return (struct size_size_option_pair){autolink.value + 1, {}};
        }
        return (struct size_size_option_pair){k + 1, {}};
    }
    if (c == '!' && k + 1 < hi && scanner_ch(self, k + 1) == '[') {
        PUSH(&st->stack, {k, true});
        return (struct size_size_option_pair){k + 2, {}};
    }
    if (c == '[') {
        PUSH(&st->stack, {k, false});
        return (struct size_size_option_pair){k + 1, {}};
    }
    if (c == ']') {
        struct size_bool_pair *popped = POP(&st->stack);
        if (popped) {
            size_t op = popped->first;
            bool is_img = popped->second;
            bool active = is_img || st->stack.count >= st->link_floor;
            if (st->stack.count < st->link_floor)
                st->link_floor = st->stack.count;
            if (active) {
                struct size_option dest = scanner_strict_link_dest(self, k, hi);
                if (dest.some) {
                    if (!is_img)
                        st->link_floor = st->stack.count;
                    return (struct size_size_option_pair){dest.value + 1, {true, op}};
                }
            }
        }
        return (struct size_size_option_pair){k + 1, {}};
    }
    return (struct size_size_option_pair){k + 1, {}};
}

// inline.rs:1287-1304
// CommonMark 0.31.2 §6.5: whether `open` (`[` or `![`) starts a strict link or image, computed
// once lazily with destinations, angle autolinks, code spans, and escapes skipped.
static bool scanner_cm_link(struct scanner *self, size_t open) {
    if (!self->url.cm_links_ready) {
        size_t hi = self->cs.count;
        self->cm_links->count = 0;
        for (size_t i = 0; i < (hi + 63) / 64; i++)
            PUSH(self->cm_links, 0);
        struct cm_brackets st = {};
        size_t k = 0;
        while (k < hi) {
            struct size_size_option_pair step = scanner_step_cm(self, k, &st);
            if (step.second.some) {
                size_t op = step.second.value;
                self->cm_links->at[op >> 6] |= (uint64_t)1 << (op & 63);
            }
            k = step.first;
        }
        self->url.cm_links_ready = true;
    }
    return ((self->cm_links->at[open >> 6] >> (open & 63)) & 1) != 0;
}

// inline.rs:1307-1329
// Walks `lo..end` in the CommonMark/GFM fallback stream, updating bracket stack and `code_end`.
void scanner_track_fallback(struct scanner *self, size_t lo, size_t end) {
    size_t hi = self->cs.count;
    size_t k = lo > self->url.code_end ? lo : self->url.code_end;
    while (k < end) {
        uint32_t prev = k == 0 ? ' ' : scanner_ch(self, k - 1);
        if (scanner_ch(self, k) == 'h' && self->cm_stack->count == 0
            && (is_whitespace(prev) || prev == '(' || prev == '*' || prev == '_' || prev == '~')) {
            struct size_option url = scanner_gfm_url_end(self, k, hi);
            k = url.some ? url.value : k + 1;
        } else {
            struct cm_brackets cm = {.stack = TAKE(self->cm_stack), .link_floor = self->url.cm_link_floor};
            struct size_size_option_pair step = scanner_step_cm(self, k, &cm);
            *self->cm_stack = cm.stack;
            self->url.cm_link_floor = cm.link_floor;
            k = step.first;
        }
    }
    if (self->url.code_end < k)
        self->url.code_end = k;
}

// inline.rs:1332-1392
// End of a GFM §6.5 bare `http(s)` URL at `i`, advancing `self.url` monotonically.
struct size_option scanner_gfm_url_end(struct scanner *self, size_t i, size_t hi) {
    struct size_option scheme = scanner_url_scheme(self, i, hi);
    if (!scheme.some)
        return (struct size_option){};
    size_t h = i + scheme.value;
    if (self->url.end <= i) {
        size_t k = h, ws = self->url.next_ws;
        bool is_fn = false;
        while (k < hi) {
            uint32_t c = scanner_ch(self, k);
            if (is_whitespace(c) || c == '<' || c == '>')
                break;
            if (c == '\\' && k + 1 < hi
                && (scanner_ch(self, k + 1) == '\\' || scanner_ch(self, k + 1) == '!'
                    || scanner_ch(self, k + 1) == '`' || scanner_ch(self, k + 1) == '<')) {
                uint32_t nc = scanner_ch(self, k + 1);
                size_t n = k + 2;
                bool stop = false;
                if (nc == '<') {
                    stop =
                        autolink_end_find(&self->url.url_auto, self->source, SUBLIST(self->cs, 0, hi), k + 1)
                            .some
                        || inline_strict_autolink(self->source, SUBLIST(self->cs, 0, hi), k + 1).some;
                } else if (nc == '!' && n < hi && scanner_ch(self, n) == '[') {
                    struct bool_option bracket = scanner_is_bracket(self, n, hi, false, &ws);
                    if (bracket.some)
                        is_fn = bracket.value;
                    stop = bracket.some || scanner_cm_link(self, n);
                } else if (nc == '`' && n < hi && scanner_ch(self, n) == '`') {
                    stop = scanner_code_close(self, n, scanner_run(self, n, hi), hi).some;
                }
                if (stop)
                    break;
                k = nc == '<' ? k + 1 : n;
            } else if (c == '`') {
                size_t len = scanner_run(self, k, hi);
                if (scanner_code_close(self, k, len, hi).some)
                    break;
                k += len;
            } else if (c == '[' || (c == '!' && k + 1 < hi && scanner_ch(self, k + 1) == '[')) {
                bool img = c == '!';
                struct bool_option bracket = scanner_is_bracket(self, k + (size_t)img, hi, img, &ws);
                if (bracket.some) {
                    is_fn = bracket.value;
                    break;
                }
                if (scanner_cm_link(self, k))
                    break;
                k++;
            } else {
                k++;
            }
        }
        size_t fl = scanner_trim(self, h, k, true);
        self->url.end = k;
        self->url.is_fn = is_fn;
        self->url.floor = fl;
        self->url.next_ws = ws;
    }
    size_t tok_hi = self->url.end, fl = self->url.floor;
    if (!(fl > h && scanner_valid_auth(self, h, self->url.is_fn ? tok_hi : fl, fl)))
        return (struct size_option){};
    size_t j = scanner_trim(self, h, tok_hi, false);
    if (j == fl || scanner_valid_auth(self, h, self->url.is_fn ? tok_hi : j, j))
        return (struct size_option){true, j};
    return (struct size_option){};
}
