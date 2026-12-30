// markdown/src/inline.rs
#include "markdown.h"

enum : size_t { NO_CODE = SIZE_MAX - 1 };
enum : size_t { MAX_DESTINATION_DEPTH = 32 };

static struct slice_option scanner_cell_pipes(struct scanner *self, struct size_range inner,
                                              struct size_range outer, bool caption);
static struct size_option scanner_bare_url(struct scanner *self, size_t i, size_t hi);
static size_t scanner_push_link(struct scanner *self, size_t i, size_t j);
static struct size_option scanner_bracket(struct scanner *self, size_t i, size_t hi, bool img, size_t depth);

// The four characters that CommonMark reads as spaces in a link destination or title.
static bool is_link_space(uint32_t c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

static bool has_whitespace(struct slice text) {
    for (uint32_t at = 0; at < text.length;) {
        if (is_whitespace(next_code_point(text, &at)))
            return true;
    }
    return false;
}

// inline.rs:567-599
struct size_option inline_title_end(struct size_scalar_pair_list cs, size_t end, size_t hi) {
    size_t close = end;
    while (close < hi && is_link_space(cs.at[close].second))
        close++;
    if (close < hi && close > end && cs.at[close].second != ')') {
        uint32_t delimiter;
        switch (cs.at[close].second) {
        case '\'':
            delimiter = '\'';
            break;
        case '"':
            delimiter = '"';
            break;
        case '(':
            delimiter = ')';
            break;
        default:
            return (struct size_option){};
        }
        close++;
        while (close < hi && cs.at[close].second != delimiter) {
            uint32_t c = cs.at[close].second;
            if (c == '(' && delimiter == ')')
                return (struct size_option){};
            if (c == '\\' && close + 1 < hi && is_ascii_punctuation(cs.at[close + 1].second))
                close++;
            close++;
        }
        if (close == hi)
            return (struct size_option){};
        close++;
        while (close < hi && is_link_space(cs.at[close].second))
            close++;
    }
    if (close < hi && cs.at[close].second == ')')
        return (struct size_option){true, close};
    return (struct size_option){};
}

// inline.rs:602-604
size_t scanner_pos(const struct scanner *self, size_t i) {
    return i < self->cs.count ? self->cs.at[i].first : self->end;
}

// inline.rs:606-608
uint32_t scanner_ch(const struct scanner *self, size_t i) {
    return self->cs.at[i].second;
}

// inline.rs:610-613
size_t scanner_run(const struct scanner *self, size_t i, size_t hi) {
    uint32_t c = scanner_ch(self, i);
    size_t n = 0;
    while (i + n < hi && scanner_ch(self, i + n) == c)
        n++;
    return n;
}

// inline.rs:615-646
void scanner_construct(struct scanner *self, uint8_t kind, struct size_range outer, struct size_range inner,
                       struct inline_href_option href) {
    // A closer that spans a line break (a link's title on the next line)
    // stays shown, its opener with it: hidden, its line break would draw
    // an empty line.
    bool has_break = false;
    for (size_t k = inner.end; k < outer.end && !has_break; k++)
        has_break = self->source.at[k] == '\n' || self->source.at[k] == '\r';
    if (!has_break) {
        PUSH(&self->out->hidden, {{outer.start, inner.start}, outer});
        PUSH(&self->out->hidden, {{inner.end, outer.end}, outer});
    }
    struct slice_option construct_href = {};
    if (self->need_constructs && self->need_construct_href && href.some)
        construct_href = (struct slice_option){true, inline_href_as_str(&href.value, self->source)};
    PUSH(&self->out->marks, ((struct inline_mark){.range = inner, .flags = kind, .href = href}));
    if (self->need_constructs)
        PUSH(&self->out->constructs,
             ((struct construct){.kind = kind, .outer = outer, .inner = inner, .href = construct_href}));
}

// inline.rs:648-734
void scanner_scan(struct scanner *self, size_t lo, size_t hi, size_t depth) {
    if (depth >= MAX_LABEL_DEPTH)
        return;
    size_t delims_base = self->delims->count;
    struct autolink_end autolink = {};
    size_t i = lo;
    while (i < hi) {
        uint32_t c = scanner_ch(self, i);
        uint32_t prev = i == lo ? ' ' : scanner_ch(self, i - 1);
        struct size_option next = {};
        if (c == '\\' && self->cell && i + 2 < hi && scanner_ch(self, i + 1) == '\\'
            && scanner_ch(self, i + 2) == '|') {
            // The cell takes the second backslash, and the first then escapes the pipe.
            PUSH(&self->out->hidden, {{scanner_pos(self, i), scanner_pos(self, i + 2)},
                                      {scanner_pos(self, i), scanner_pos(self, i + 3)}});
            next = (struct size_option){true, i + 3};
        } else if (c == '\\' && i + 1 < hi && is_ascii_punctuation(scanner_ch(self, i + 1))) {
            PUSH(&self->out->hidden, {{scanner_pos(self, i), scanner_pos(self, i + 1)},
                                      {scanner_pos(self, i), scanner_pos(self, i + 2)}});
            next = (struct size_option){true, i + 2};
        } else if (c == '`') {
            next = scanner_code(self, i, hi);
        } else if (c == '&') {
            // Nothing after its `&` is syntax, so the scan can go on there.
            scanner_reference(self, i);
        } else if (c == '<') {
            next = scanner_autolink(self, i, hi, &autolink);
        } else if (c == '!' && i + 1 < hi && scanner_ch(self, i + 1) == '[') {
            next = scanner_bracket(self, i + 1, hi, true, depth);
        } else if (c == '[') {
            next = scanner_bracket(self, i, hi, false, depth);
        } else if (c == 'h' && depth == 0 && i + 7 < hi && scanner_ch(self, i + 1) == 't'
                   && scanner_ch(self, i + 2) == 't' && scanner_ch(self, i + 3) == 'p'
                   && (is_whitespace(prev) || prev == '(')) {
            // Past depth 0 is a link's label, where GFM links no bare URL.
            next = scanner_bare_url(self, i, hi);
        } else if (c == 'h' && depth == 0 && i + 7 < hi && scanner_ch(self, i + 1) == 't'
                   && scanner_ch(self, i + 2) == 't' && scanner_ch(self, i + 3) == 'p'
                   && self->cm_stack->count == 0 && i >= self->url.code_end
                   && (prev == '*' || prev == '_' || prev == '~')) {
            struct size_option end = scanner_gfm_url_end(self, i, hi);
            if (end.some)
                next = (struct size_option){true, scanner_push_link(self, i, end.value)};
        } else if (c == '*' || c == '_' || c == '~') {
            size_t len = scanner_run(self, i, hi);
            if (c != '~' || len == 2) {
                struct inline_delim d = scanner_delimiter(self, i, len, lo, hi);
                PUSH(self->delims, d);
            }
            next = (struct size_option){true, i + len};
        }
        if (depth == 0) {
            size_t to = next.some ? next.value : i + 1;
            if (i < self->url.code_end) {
                if (to > self->url.code_end)
                    scanner_track_fallback(self, self->url.code_end, to);
            } else if (c == '<' || c == '[' || c == ']'
                       || (c == '!' && i + 1 < hi && scanner_ch(self, i + 1) == '[')) {
                scanner_track_fallback(self, i, to);
            }
        }
        i = next.some ? next.value : i + 1;
    }
    if (self->delims->count > delims_base) {
        scanner_emphasis(self, delims_base);
        self->delims->count = (uint32_t)delims_base;
    }
}

// inline.rs:738-744
void scanner_reference(struct scanner *self, size_t i) {
    size_t at = scanner_pos(self, i);
    struct scalar_size_pair_option found = reference(slice_from(self->source, at));
    if (!found.some)
        return;
    uint32_t c = found.value.first;
    if (is_ascii_space(c))
        c = ' ';
    PUSH(&self->out->references,
         ((struct size_range_scalar_pair){.first = {at, at + found.value.second}, .second = c}));
}

// inline.rs:750-760
// Hides the backslash of each `\|` in `inner`, text that keeps its other backslashes, and returns
// the text without them. GFM §4.10 (example 200) unescapes a cell's pipes before it reads the
// cell's inline content. In a `caption`, a second backslash then escapes the pipe and hides too.
static struct slice_option scanner_cell_pipes(struct scanner *self, struct size_range inner,
                                              struct size_range outer, bool caption) {
    if (!self->cell)
        return (struct slice_option){};
    struct slice text = slice_range(self->source, inner.start, inner.end);
    struct slice pipe = TEXT("\\|");
    size_t before = self->out->hidden.count;
    for (uint32_t at = slice_find(text, pipe, 0); at != NONE; at = slice_find(text, pipe, at + 2)) {
        uint32_t from = at - (uint32_t)(caption && at > 0 && text.at[at - 1] == '\\');
        PUSH(&self->out->hidden, {{inner.start + from, inner.start + at + 1}, outer});
    }
    if (self->out->hidden.count == before)
        return (struct slice_option){};
    return (struct slice_option){true, slice_replace(text, pipe, TEXT("|"))};
}

// inline.rs:762-775
struct size_option scanner_code_close(struct scanner *self, size_t i, size_t len, size_t hi) {
    if (self->closes->at[i] == SIZE_MAX) {
        // URLs and link targets can skip an opener seen by the bracket
        // pass, leaving its closer to open code here instead. Search the
        // full block so an inner label's `hi` cannot poison `self.closes`.
        struct size_bool_pair found = inline_find_code(self->cs, i + len, len, self->cs.count);
        self->closes->at[i] = found.first;
        if (found.first == NO_CODE && found.second)
            inline_index_code(self->cs, self->closes, self->code_next);
    }
    size_t j = self->closes->at[i];
    if (j < hi && len <= hi - j)
        return (struct size_option){true, j};
    return (struct size_option){};
}

// inline.rs:777-798
struct size_option scanner_code(struct scanner *self, size_t i, size_t hi) {
    size_t len = scanner_run(self, i, hi);
    struct size_option close = scanner_code_close(self, i, len, hi);
    if (!close.some)
        return (struct size_option){true, i + len};
    size_t from = i + len, to = close.value;
    // CommonMark 0.31.2 §6.1 strips one space from each end when both
    // are spaces and the content is not all spaces; `construct` hides
    // them with the backticks. A line ending is not a space here.
    if (scanner_ch(self, from) == ' ' && scanner_ch(self, to - 1) == ' ') {
        bool not_all_spaces = false;
        for (size_t k = from; k < to && !not_all_spaces; k++)
            not_all_spaces = scanner_ch(self, k) != ' ';
        if (not_all_spaces) {
            from++;
            to--;
        }
    }
    struct size_range outer = {scanner_pos(self, i), scanner_pos(self, close.value + len)};
    struct size_range inner = {scanner_pos(self, from), scanner_pos(self, to)};
    scanner_cell_pipes(self, inner, outer, false);
    scanner_construct(self, CODE, outer, inner, (struct inline_href_option){});
    return (struct size_option){true, close.value + len};
}

// inline.rs:800-824
struct size_option scanner_autolink(struct scanner *self, size_t i, size_t hi, struct autolink_end *end) {
    struct size_bool_pair_option found = autolink_end_find(end, self->source, SUBLIST(self->cs, 0, hi), i);
    if (!found.some)
        return (struct size_option){};
    size_t c = found.value.first;
    bool scheme = found.value.second;
    struct size_range inner = {scanner_pos(self, i + 1), scanner_pos(self, c)};
    struct size_range outer = {scanner_pos(self, i), scanner_pos(self, c + 1)};
    struct slice_option unescaped = scanner_cell_pipes(self, inner, outer, false);
    for (size_t k = i + 1; k < c; k++)
        scanner_reference(self, k);
    struct slice source_text = slice_range(self->source, inner.start, inner.end);
    struct slice t = reference_decode(unescaped.some ? unescaped.value : source_text, false);
    struct inline_href href;
    if (!scheme) {
        href = (struct inline_href){.kind = INLINE_HREF_OWNED, .owned = format("mailto:{}", t)};
    } else if (!unescaped.some && t.at == source_text.at) {
        href = (struct inline_href){.kind = INLINE_HREF_RANGE, .range = inner};
    } else {
        href = (struct inline_href){.kind = INLINE_HREF_OWNED, .owned = t};
    }
    scanner_construct(self, MARKDOWN_LINK, outer, inner, (struct inline_href_option){true, href});
    return (struct size_option){true, c + 1};
}

// inline.rs:826-840
static struct size_option scanner_bare_url(struct scanner *self, size_t i, size_t hi) {
    struct size_option scheme = scanner_url_scheme(self, i, hi);
    if (!scheme.some)
        return (struct size_option){};
    size_t h = i + scheme.value;
    size_t end = hi;
    for (size_t k = h; k < hi; k++) {
        uint32_t c = scanner_ch(self, k);
        if (is_whitespace(c) || c == '<' || c == '>') {
            end = k;
            break;
        }
    }
    size_t j = scanner_trim(self, h, end, false);
    if (j <= h)
        return (struct size_option){};
    if (i >= self->url.code_end) {
        bool fallback = self->cm_stack->count != 0;
        if (!fallback) {
            struct size_option gfm = scanner_gfm_url_end(self, i, hi);
            fallback = !gfm.some || gfm.value != j;
        }
        if (fallback)
            scanner_track_fallback(self, i, j);
    }
    return (struct size_option){true, scanner_push_link(self, i, j)};
}

// inline.rs:842-852
static size_t scanner_push_link(struct scanner *self, size_t i, size_t j) {
    struct size_range range = {scanner_pos(self, i), scanner_pos(self, j)};
    struct slice_option unescaped = scanner_cell_pipes(self, range, range, false);
    struct inline_href href = unescaped.some
                                  ? (struct inline_href){.kind = INLINE_HREF_OWNED, .owned = unescaped.value}
                                  : (struct inline_href){.kind = INLINE_HREF_RANGE, .range = range};
    PUSH(&self->out->marks,
         ((struct inline_mark){.range = range, .flags = MARKDOWN_LINK, .href = {true, href}}));
    return j;
}

// inline.rs:855-870
// Exact's displayed link `)` and destination byte range from the `]` at `j`.
struct size_size_range_pair_option scanner_exact_link_dest(struct scanner *self, size_t j, size_t hi) {
    if (j >= hi || j + 1 == hi || scanner_ch(self, j + 1) != '(')
        return (struct size_size_range_pair_option){};
    size_t start = j + 2;
    while (start < hi && is_link_space(scanner_ch(self, start)))
        start++;
    if (start < hi && scanner_ch(self, start) == '<')
        return inline_angle_destination(self->cs, start, hi);
    struct size_size_range_pair_option titled = inline_titled_destination(self->cs, start, hi);
    if (titled.some)
        return titled;
    struct size_size_range_pair_option entry = scanner_dest_entry(self, j + 1);
    if (entry.some && entry.value.first < hi)
        return entry;
    return (struct size_size_range_pair_option){};
}

// inline.rs:873-914
// CommonMark 0.31.2 §6.3 strict inline link destination + optional title closing `)`.
struct size_option scanner_strict_link_dest(const struct scanner *self, size_t j, size_t hi) {
    if (j + 1 >= hi || scanner_ch(self, j + 1) != '(')
        return (struct size_option){};
    size_t start = j + 2;
    while (start < hi && is_link_space(scanner_ch(self, start)))
        start++;
    if (start == hi)
        return (struct size_option){};
    if (scanner_ch(self, start) == ')')
        return (struct size_option){true, start};
    if (scanner_ch(self, start) == '<') {
        struct size_size_range_pair_option angle = inline_angle_destination(self->cs, start, hi);
        if (!angle.some)
            return (struct size_option){};
        return (struct size_option){true, angle.value.first};
    }
    size_t depth = 0, end = start;
    while (end < hi) {
        uint32_t c = scanner_ch(self, end);
        if (c == ' ' || c < 0x20 || c == 0x7f)
            break;
        if (c == '\\' && end + 1 < hi && is_ascii_punctuation(scanner_ch(self, end + 1))) {
            end += 1;
        } else if (c == '(' && depth == MAX_DESTINATION_DEPTH) {
            return (struct size_option){};
        } else if (c == '(') {
            depth += 1;
        } else if (c == ')' && depth == 0) {
            return (struct size_option){true, end};
        } else if (c == ')') {
            depth -= 1;
        }
        end += 1;
    }
    if (end == start || end == hi || depth > 0 || !is_link_space(scanner_ch(self, end)))
        return (struct size_option){};
    return inline_title_end(self->cs, end, hi);
}

// inline.rs:917-956
// `[label](target)`, `![alt](src)` or `[^label]`, from the `[` at `i`.
static struct size_option scanner_bracket(struct scanner *self, size_t i, size_t hi, bool img, size_t depth) {
    if (i >= self->closes->count || self->closes->at[i] >= hi)
        return (struct size_option){};
    size_t j = self->closes->at[i];
    if (!img && (j + 1 == hi || scanner_ch(self, j + 1) != '(') && j > i + 2
        && scanner_ch(self, i + 1) == '^') {
        struct slice label = slice_range(self->source, scanner_pos(self, i + 2), scanner_pos(self, j));
        if (!has_whitespace(label)) {
            PUSH(&self->out->footnotes, {{scanner_pos(self, i), scanner_pos(self, j + 1)}, label});
            return (struct size_option){true, j + 1};
        }
    }
    struct size_size_range_pair_option dest = scanner_exact_link_dest(self, j, hi);
    if (!dest.some)
        return (struct size_option){};
    size_t k = dest.value.first;
    struct size_range target = dest.value.second;
    struct slice raw = slice_range(self->source, target.start, target.end);
    if (self->cell && slice_contains(raw, TEXT("\\\\|")))
        // The cell takes one backslash, and the other then escapes the pipe.
        raw = slice_replace(raw, TEXT("\\\\|"), TEXT("\\|"));
    struct slice decoded = reference_decode(raw, true);
    // A decoded text that is the raw text itself is borrowed, and reads from the source range.
    struct inline_href href = decoded.at == raw.at
                                  ? (struct inline_href){.kind = INLINE_HREF_RANGE, .range = target}
                                  : (struct inline_href){.kind = INLINE_HREF_OWNED, .owned = decoded};
    size_t start = img ? i - 1 : i;
    uint8_t kind = img ? MARKDOWN_IMAGE : MARKDOWN_LINK;
    struct size_range inner = {scanner_pos(self, i + 1), scanner_pos(self, j)};
    struct size_range outer = {scanner_pos(self, start), scanner_pos(self, k + 1)};
    if (img) {
        scanner_cell_pipes(self, inner, outer, true);
        // A backslash stays in a caption, and keeps the reference after it.
        for (size_t m = i + 1; m < j; m++) {
            if (scanner_ch(self, m - 1) != '\\')
                scanner_reference(self, m);
        }
    } else {
        scanner_scan(self, i + 1, j, depth + 1);
    }
    scanner_construct(self, kind, outer, inner, (struct inline_href_option){true, href});
    return (struct size_option){true, k + 1};
}
