// markdown/src/inline.rs
#include "markdown.h"

enum : size_t { NO_CODE = SIZE_MAX - 1 };
enum : size_t { MAX_DESTINATION_DEPTH = 32 };
static const uint8_t EMAIL_LOCAL_1[] = {46, 33, 35, 36, 37, 38,  39,  42,  43,  47,
                                        61, 63, 94, 95, 96, 123, 124, 125, 126, 45};
static const struct u8_list EMAIL_LOCAL = {(void *)EMAIL_LOCAL_1, 20, 0};
const struct dest_span DEST_SPAN_EMPTY = {.first_nw = SIZE_MAX,
                                          .last_nw = 0,
                                          .first_ws = SIZE_MAX,
                                          .ws_after_nw = SIZE_MAX,
                                          .nw_after_ws = SIZE_MAX,
                                          .nw_after_ws_after_nw = SIZE_MAX,
                                          .first_nl = SIZE_MAX,
                                          .nl_after_nw = SIZE_MAX};

static bool inline_strict_email(struct slice t);
static void inline_match_brackets_into(struct size_scalar_pair_list cs, struct size_list *closes,
                                       struct size_list *stack, struct size_list *code_next);

// A byte that `EMAIL_LOCAL` lists.
static bool email_local_byte(uint8_t b) {
    EACH (c, EMAIL_LOCAL)
        if (*c == b)
            return true;
    return false;
}

// A domain label: 1 to 63 letters, digits and hyphens, not starting or ending with a hyphen.
static bool email_label_ok(struct slice label) {
    if (!label.length || label.length > 63)
        return false;
    if (!is_ascii_alphanumeric(label.at[0]) || !is_ascii_alphanumeric(label.at[label.length - 1]))
        return false;
    for (uint32_t i = 0; i < label.length; i++)
        if (!is_ascii_alphanumeric(label.at[i]) && label.at[i] != '-')
            return false;
    return true;
}

// The first byte of `t` that is neither alphanumeric nor one of `+.-`, as a scheme ends.
static struct size_option scheme_break(struct slice t) {
    for (uint32_t i = 0; i < t.length; i++) {
        uint8_t c = t.at[i];
        if (!is_ascii_alphanumeric(c) && c != '+' && c != '.' && c != '-')
            return (struct size_option){true, i};
    }
    return (struct size_option){};
}

// The length of the code run that `next` records for `len`, or `NO_CODE`.
static size_t code_run_at(const struct size_list *next, size_t len) {
    return len < next->count ? next->at[len] : NO_CODE;
}

// inline.rs:28-33
struct slice inline_href_as_str(const struct inline_href *self, struct slice source) {
    if (self->kind == INLINE_HREF_RANGE)
        return slice_range(source, self->range.start, self->range.end);
    return self->owned;
}

// inline.rs:63-69
void out_clear(struct out *self) {
    self->marks.count = 0;
    self->hidden.count = 0;
    self->footnotes.count = 0;
    self->references.count = 0;
    self->constructs.count = 0;
}

// inline.rs:101-118
static bool inline_strict_email(struct slice t) {
    struct slice local = {}, dom = {};
    if (!slice_split_once(t, TEXT("@"), &local, &dom))
        return false;
    if (!local.length)
        return false;
    for (uint32_t i = 0; i < local.length; i++)
        if (!is_ascii_alphanumeric(local.at[i]) && !email_local_byte(local.at[i]))
            return false;
    if (!dom.length)
        return false;
    struct slice_list labels = slice_split(dom, TEXT("."));
    EACH (label, labels)
        if (!email_label_ok(*label))
            return false;
    return true;
}

// inline.rs:122-142
struct size_option inline_strict_autolink(struct slice src, struct size_scalar_pair_list cs, size_t i) {
    size_t end = i + 1;
    while (end < cs.count) {
        uint32_t c = cs.at[end].second;
        if (c == '>' || c == '<' || c == ' ' || c < 32 || c == 127)
            break;
        end++;
    }
    if (end == cs.count || end == i + 1 || cs.at[end].second != '>')
        return (struct size_option){};
    struct slice t = slice_range(src, cs.at[i + 1].first, cs.at[end].first);
    struct size_option colon = scheme_break(t);
    bool uri = is_ascii_letter(t.at[0]) && colon.some && t.at[colon.value] == ':' && colon.value >= 2
               && colon.value <= 32;
    if (uri || inline_strict_email(t))
        return (struct size_option){true, end};
    return (struct size_option){};
}

// inline.rs:146-170
struct size_bool_pair_option autolink_end_find(struct autolink_end *self, struct slice src,
                                               struct size_scalar_pair_list cs, size_t i) {
    if (self->close <= i) {
        self->close = i + 1;
        self->last_at = (struct size_option){};
        while (self->close < cs.count) {
            uint32_t c = cs.at[self->close].second;
            if (c == '>' || is_whitespace(c))
                break;
            if (c == '@')
                self->last_at = (struct size_option){true, self->close};
            self->close++;
        }
    }
    size_t close = self->close;
    if (!(close < cs.count && close > i + 1 && cs.at[close].second == '>'))
        return (struct size_bool_pair_option){};
    struct slice t = slice_range(src, cs.at[i + 1].first, cs.at[close].first);
    // Stop at the first invalid scheme byte so later '<' do not rescan.
    struct size_option colon = scheme_break(t);
    bool scheme = colon.some && t.at[colon.value] == ':' && colon.value >= 2 && colon.value + 1 < t.length;
    bool email = self->last_at.some && self->last_at.value > i && !slice_starts(t, TEXT("@"))
                 && !slice_ends(t, TEXT("@"));
    if (!(scheme || email))
        return (struct size_bool_pair_option){};
    return (struct size_bool_pair_option){true, {close, scheme}};
}

// inline.rs:218-246
void dest_span_push(struct dest_span *self, size_t start, size_t end, uint32_t c) {
    if (is_whitespace(c)) {
        if (self->first_ws == SIZE_MAX)
            self->first_ws = start;
        if (self->first_nw != SIZE_MAX && self->ws_after_nw == SIZE_MAX)
            self->ws_after_nw = start;
        if (c == '\n' || c == '\r') {
            if (self->first_nl == SIZE_MAX)
                self->first_nl = start;
            if (self->first_nw != SIZE_MAX && self->nl_after_nw == SIZE_MAX)
                self->nl_after_nw = start;
        }
    } else {
        if (self->first_nw == SIZE_MAX)
            self->first_nw = start;
        self->last_nw = end;
        if (self->first_ws != SIZE_MAX && self->nw_after_ws == SIZE_MAX)
            self->nw_after_ws = start;
        if (self->ws_after_nw != SIZE_MAX && self->nw_after_ws_after_nw == SIZE_MAX)
            self->nw_after_ws_after_nw = start;
    }
}

// inline.rs:248-291
void dest_span_extend(struct dest_span *self, struct dest_span b) {
    if (self->nw_after_ws_after_nw == SIZE_MAX) {
        if (self->ws_after_nw != SIZE_MAX)
            self->nw_after_ws_after_nw = b.first_nw;
        else if (self->first_nw != SIZE_MAX)
            self->nw_after_ws_after_nw = b.nw_after_ws;
        else
            self->nw_after_ws_after_nw = b.nw_after_ws_after_nw;
    }
    if (self->ws_after_nw == SIZE_MAX)
        self->ws_after_nw = self->first_nw != SIZE_MAX ? b.first_ws : b.ws_after_nw;
    if (self->nw_after_ws == SIZE_MAX)
        self->nw_after_ws = self->first_ws != SIZE_MAX ? b.first_nw : b.nw_after_ws;
    if (self->nl_after_nw == SIZE_MAX)
        self->nl_after_nw = self->first_nw != SIZE_MAX ? b.first_nl : b.nl_after_nw;
    if (self->first_nw == SIZE_MAX)
        self->first_nw = b.first_nw;
    if (b.last_nw != 0)
        self->last_nw = b.last_nw;
    if (self->first_ws == SIZE_MAX)
        self->first_ws = b.first_ws;
    if (self->first_nl == SIZE_MAX)
        self->first_nl = b.first_nl;
}

// inline.rs:319-360
// Closing brackets and encountered code openers, skipping escapes and code spans.
static void inline_match_brackets_into(struct size_scalar_pair_list cs, struct size_list *closes,
                                       struct size_list *stack, struct size_list *code_next) {
    closes->count = 0;
    for (uint32_t k = 0; k < cs.count; k++)
        PUSH(closes, SIZE_MAX);
    stack->count = 0;
    size_t i = 0;
    while (i < cs.count) {
        uint32_t c = cs.at[i].second;
        if (c == '\\') {
            i += 1;
        } else if (c == '`') {
            size_t len = 0;
            for (size_t j = i; j < cs.count && cs.at[j].second == '`'; j++)
                len++;
            size_t close;
            if (closes->at[i] != SIZE_MAX) {
                close = closes->at[i];
            } else {
                struct size_bool_pair found = inline_find_code(cs, i + len, len, cs.count);
                close = found.first;
                closes->at[i] = close;
                if (close == NO_CODE && found.second)
                    inline_index_code(cs, closes, code_next);
            }
            i = close < cs.count ? close + len - 1 : i + len - 1;
        } else if (c == '[') {
            PUSH(stack, i);
        } else if (c == ']') {
            size_t *open = POP(stack);
            if (open)
                closes->at[*open] = i;
        }
        i += 1;
    }
}

// inline.rs:363-378
struct size_bool_pair inline_find_code(struct size_scalar_pair_list cs, size_t i, size_t len, size_t hi) {
    bool other_runs = false;
    while (i < hi) {
        if (cs.at[i].second == '`') {
            size_t run = 0;
            for (size_t j = i; j < hi && cs.at[j].second == '`'; j++)
                run++;
            if (run == len)
                return (struct size_bool_pair){i, false};
            other_runs = true;
            i += run;
        } else {
            i++;
        }
    }
    return (struct size_bool_pair){NO_CODE, other_runs};
}

// inline.rs:384-407
void inline_index_code(struct size_scalar_pair_list cs, struct size_list *closes, struct size_list *next) {
    next->count = 0;
    size_t i = cs.count;
    while (i > 0) {
        if (cs.at[i - 1].second != '`') {
            i--;
            continue;
        }
        size_t end = i;
        while (i > 0 && cs.at[i - 1].second == '`')
            i--;
        size_t len = end - i;
        closes->at[i] = code_run_at(next, len);
        if (len > 1)
            closes->at[i + 1] = code_run_at(next, len - 1);
        while (next->count <= len)
            PUSH(next, NO_CODE);
        next->at[len] = i;
    }
}

// inline.rs:411-506
void inline_scan_with(struct slice source, struct size_range_list content, struct inline_scratch *scratch,
                      struct out *out, bool need_constructs, bool need_construct_href, bool cell) {
    if (!content.count)
        return;
    size_t end = content.at[content.count - 1].end;
    bool has_inline = false;
    bool has_bracket_or_tick = false;
    EACH (range, content) {
        struct slice bytes = slice_range(source, range->start, range->end);
        if (has_inline && has_bracket_or_tick)
            continue;
        for (uint32_t i = 0; i < bytes.length; i++) {
            uint8_t b = bytes.at[i];
            if (b == '[' || b == '`') {
                has_inline = true;
                has_bracket_or_tick = true;
                break;
            }
            if (b == '\\' || b == '<' || b == '&' || b == '*' || b == '_' || b == '~')
                has_inline = true;
            else if (b == ':' && !has_inline && bytes.length - (i + 1) >= 2 && bytes.at[i + 1] == '/'
                     && bytes.at[i + 2] == '/')
                has_inline = true;
        }
    }
    if (!has_inline)
        return;

    scratch->cs.count = 0;
    for (uint32_t n = 0; n < content.count; n++) {
        if (n > 0)
            PUSH(&scratch->cs, {content.at[n - 1].end, '\n'});
        struct slice slice = slice_range(source, content.at[n].start, content.at[n].end);
        for (uint32_t i = 0; i < slice.length;) {
            uint32_t at = i, c = next_code_point(slice, &i);
            PUSH(&scratch->cs, {content.at[n].start + at, c});
        }
    }
    size_t hi = scratch->cs.count;
    if (has_bracket_or_tick)
        inline_match_brackets_into(scratch->cs, &scratch->closes, &scratch->bracket_stack,
                                   &scratch->code_next);
    else
        scratch->closes.count = 0;
    scratch->delims.count = 0;
    scratch->cm_stack.count = 0;
    struct scanner scanner = {
        .source = source,
        .cs = scratch->cs,
        .end = end,
        .closes = &scratch->closes,
        .delims = &scratch->delims,
        .code_next = &scratch->code_next,
        .destinations = &scratch->destinations,
        .dest_opens = &scratch->dest_opens,
        .destinations_ready = false,
        .cm_stack = &scratch->cm_stack,
        .cm_links = &scratch->cm_links,
        .url = {},
        .need_constructs = need_constructs,
        .need_construct_href = need_construct_href,
        .cell = cell,
        .out = out,
    };
    scanner_scan(&scanner, 0, hi, 0);
}

// inline.rs:508-510
bool inline_punctuation(uint32_t c) {
    return is_ascii_punctuation(c) || (!is_alphanumeric(c) && !is_whitespace(c) && c >= 128);
}

// inline.rs:512-534
struct size_size_range_pair_option inline_angle_destination(struct size_scalar_pair_list cs, size_t start,
                                                            size_t hi) {
    // CommonMark 0.31.2 §6.3: parentheses and spaces inside <…> are literal.
    // Stopping at the next unescaped '<' also bounds failed scans across links.
    size_t end = start + 1;
    while (end < hi) {
        uint32_t c = cs.at[end].second;
        if (c == '<' || c == '\n' || c == '\r')
            return (struct size_size_range_pair_option){};
        if (c == '>')
            break;
        if (c == '\\' && end + 1 < hi && is_ascii_punctuation(cs.at[end + 1].second))
            end++;
        end++;
    }
    if (end == hi)
        return (struct size_size_range_pair_option){};
    struct size_range target = {cs.at[start + 1].first, cs.at[end].first};
    struct size_option title = inline_title_end(cs, end + 1, hi);
    if (!title.some)
        return (struct size_size_range_pair_option){};
    return (struct size_size_range_pair_option){true, {title.value, target}};
}

// inline.rs:538-562
struct size_size_range_pair_option inline_titled_destination(struct size_scalar_pair_list cs, size_t start,
                                                             size_t hi) {
    // Each unclosed link before a character is a level open there, so the
    // bound on depth also bounds how many links read that character.
    size_t depth = 0;
    size_t end = start;
    while (end < hi && !is_whitespace(cs.at[end].second)) {
        uint32_t c = cs.at[end].second;
        if (c == '\\' && end + 1 < hi && is_ascii_punctuation(cs.at[end + 1].second))
            end++;
        else if (c == '(' && depth == MAX_DESTINATION_DEPTH)
            return (struct size_size_range_pair_option){};
        else if (c == '(')
            depth++;
        else if (c == ')' && depth == 0)
            return (struct size_size_range_pair_option){};
        else if (c == ')')
            depth--;
        end++;
    }
    if (end == start || end == hi || depth > 0)
        return (struct size_size_range_pair_option){};
    struct size_option title = inline_title_end(cs, end, hi);
    if (!title.some)
        return (struct size_size_range_pair_option){};
    return (struct size_size_range_pair_option){true, {title.value, {cs.at[start].first, cs.at[end].first}}};
}
