// host/svg-file/src/xml.rs
#include "svg-file.h"

static bool xml_tokenize_within(struct slice text, size_t style_bytes, struct xml_tokens *out,
                                struct svg_file_error *error);
static bool tokenizer_skip_past(struct tokenizer *self, struct slice end, struct slice what,
                                struct svg_file_error *error);
static bool tokenizer_charge_style(struct tokenizer *self, size_t bytes, struct svg_file_error *error);
static bool tokenizer_start_tag(struct tokenizer *self, struct svg_file_error *error);
static bool xml_name(struct slice name);
static bool xml_name_start(uint32_t c);

// xml.rs:40-42
bool xml_tokenize(struct slice text, struct xml_tokens *out, struct svg_file_error *error) {
    return xml_tokenize_within(text, MAX_STYLE_BYTES, out, error);
}

// xml.rs:45-66
// `tokenize`, with `style_bytes` the most `<style>` text kept.
static bool xml_tokenize_within(struct slice text, size_t style_bytes, struct xml_tokens *out,
                                struct svg_file_error *error) {
    struct slice src = text;
    while (slice_starts(src, TEXT("\xEF\xBB\xBF")))
        src = slice_from(src, 3);
    struct tokenizer t = {
        .src = src,
        .at = 0,
        .line = 1,
        .style_left = style_bytes,
    };
    TRY(tokenizer_run(&t, error));
    struct slice_size_pair *top = POP(&t.open);
    if (top) {
        *error = svg_file_error_at(top->second, format("`<{}>` is never closed", top->first));
        return false;
    }
    *out = (struct xml_tokens){
        .events = t.out,
        .has_doctype = t.has_doctype,
        .has_cdata = t.has_cdata,
    };
    return true;
}

// xml.rs:108-113
bool tokenizer_run(struct tokenizer *self, struct svg_file_error *error) {
    while (self->at < self->src.length) {
        TRY(tokenizer_step(self, error));
    }
    return true;
}

// xml.rs:116-118
struct slice tokenizer_rest(const struct tokenizer *self) {
    return slice_from(self->src, self->at);
}

// xml.rs:120-123
void tokenizer_advance(struct tokenizer *self, size_t n) {
    struct slice passed = slice_range(self->src, self->at, self->at + n);
    self->line += slice_count(passed, TEXT("\n"));
    self->at += n;
}

// xml.rs:125-127
struct svg_file_error tokenizer_err(const struct tokenizer *self, struct slice message) {
    return svg_file_error_at(self->line, message);
}

// xml.rs:130-138
// Skip to just past `end`, or fail naming what was never closed.
static bool tokenizer_skip_past(struct tokenizer *self, struct slice end, struct slice what,
                                struct svg_file_error *error) {
    uint32_t i = slice_find(tokenizer_rest(self), end, 0);
    if (i == NONE) {
        *error = tokenizer_err(self, format("{} is never closed", what));
        return false;
    }
    tokenizer_advance(self, i + end.length);
    return true;
}

// xml.rs:142-150
// Charge `bytes` of text against the stylesheet budget if the element open now is a `<style>`,
// refusing past it.
static bool tokenizer_charge_style(struct tokenizer *self, size_t bytes, struct svg_file_error *error) {
    const struct slice_size_pair *top = LAST(self->open);
    bool in_style = top && slice_in(top->first, "style", "svg:style");
    if (in_style) {
        if (bytes > self->style_left) {
            *error = tokenizer_err(self, css_limit_text(CSS_LIMIT_BYTES));
            return false;
        }
        self->style_left -= bytes;
    }
    return true;
}

// xml.rs:152-223
bool tokenizer_step(struct tokenizer *self, struct svg_file_error *error) {
    struct slice rest = tokenizer_rest(self);
    if (!slice_starts(rest, TEXT("<"))) {
        uint32_t found = slice_find(rest, TEXT("<"), 0);
        size_t end = found == NONE ? rest.length : found;
        TRY(tokenizer_charge_style(self, end, error));
        struct slice text;
        TRY(xml_decode(slice_to(rest, end), self->line, &text, error));
        if (self->open.count) {
            PUSH(&self->out, ((struct event){.kind = EVENT_TEXT, .text = text}));
        } else if (slice_trim(text).length) {
            *error = tokenizer_err(self, TEXT("text outside the root element"));
            return false;
        }
        tokenizer_advance(self, end);
        return true;
    }
    if (slice_starts(rest, TEXT("<!--")))
        return tokenizer_skip_past(self, TEXT("-->"), TEXT("a comment"), error);
    struct slice body;
    if (slice_strip_prefix(rest, TEXT("<![CDATA["), &body)) {
        self->has_cdata = true;
        uint32_t i = slice_find(body, TEXT("]]>"), 0);
        if (i == NONE) {
            *error = tokenizer_err(self, TEXT("a CDATA section is never closed"));
            return false;
        }
        TRY(tokenizer_charge_style(self, i, error));
        PUSH(&self->out, ((struct event){.kind = EVENT_TEXT, .text = slice_to(body, i)}));
        tokenizer_advance(self, 9 + i + 3);
        return true;
    }
    if (slice_starts(rest, TEXT("<?")))
        return tokenizer_skip_past(self, TEXT("?>"), TEXT("a processing instruction"), error);
    if (slice_starts(rest, TEXT("<!DOCTYPE")) || slice_starts(rest, TEXT("<!doctype"))) {
        self->has_doctype = true;
        // The internal subset (`[...]`) may declare entities: refused,
        // as the one way a small file expands without bound.
        uint32_t close = slice_find(rest, TEXT(">"), 0);
        if (close == NONE) {
            *error = tokenizer_err(self, TEXT("the DOCTYPE is never closed"));
            return false;
        }
        uint32_t bracket = slice_find(slice_to(rest, close), TEXT("["), 0);
        if (bracket != NONE) {
            uint32_t subset_end = slice_find(rest, TEXT("]>"), 0);
            if (subset_end == NONE) {
                *error = tokenizer_err(self, TEXT("the DOCTYPE's internal subset is never closed"));
                return false;
            }
            if (slice_contains(slice_range(rest, bracket, subset_end), TEXT("<!ENTITY"))) {
                *error = tokenizer_err(self, TEXT("an entity declaration in the DOCTYPE is refused: only the "
                                                  "predefined entities and numeric references are read"));
                return false;
            }
            tokenizer_advance(self, subset_end + 2);
            return true;
        }
        tokenizer_advance(self, close + 1);
        return true;
    }
    if (slice_starts(rest, TEXT("<!"))) {
        *error = tokenizer_err(self, TEXT("a declaration other than DOCTYPE is refused"));
        return false;
    }
    struct slice after;
    if (slice_strip_prefix(rest, TEXT("</"), &after)) {
        uint32_t close = slice_find(after, TEXT(">"), 0);
        if (close == NONE) {
            *error = tokenizer_err(self, TEXT("an end tag is never closed"));
            return false;
        }
        struct slice name = slice_trim(slice_to(after, close));
        size_t line = self->line;
        struct slice_size_pair *top = POP(&self->open);
        if (!top) {
            *error = tokenizer_err(self, format("`</{}>` closes nothing", name));
            return false;
        }
        if (!slice_equal(top->first, name)) {
            *error = tokenizer_err(
                self, format("`</{}>` closes `<{}>` from line {}", name, top->first, top->second));
            return false;
        }
        PUSH(&self->out, ((struct event){.kind = EVENT_END, .end = {name, line}}));
        tokenizer_advance(self, 2 + close + 1);
        return true;
    }
    return tokenizer_start_tag(self, error);
}

// xml.rs:225-324
static bool tokenizer_start_tag(struct tokenizer *self, struct svg_file_error *error) {
    if (!self->open.count) {
        if (self->root_seen) {
            *error = tokenizer_err(self, TEXT("a second root element"));
            return false;
        }
        self->root_seen = true;
    }
    size_t line = self->line;
    struct slice rest = tokenizer_rest(self);
    const uint8_t *bytes = (const uint8_t *)rest.at;
    size_t len = rest.length;
    size_t i = 1;
    while (i < len && !is_ascii_space(bytes[i]) && bytes[i] != '>' && bytes[i] != '/')
        i++;
    struct slice name = slice_range(rest, 1, i);
    if (!xml_name(name)) {
        *error = tokenizer_err(self, TEXT("a tag name is malformed"));
        return false;
    }
    struct slice_slice_pair_list attrs = {};
    for (;;) {
        while (i < len && is_ascii_space(bytes[i]))
            i++;
        if (i >= len) {
            *error = tokenizer_err(self, format("`<{}>` is never closed", name));
            return false;
        }
        if (bytes[i] == '>') {
            i++;
            break;
        }
        if (bytes[i] == '/') {
            if (i + 1 >= len || bytes[i + 1] != '>') {
                *error = tokenizer_err(self, format("`<{}>`: `/` is not followed by `>`", name));
                return false;
            }
            PUSH(&self->out, ((struct event){.kind = EVENT_START, .start = {name, attrs, true, line}}));
            tokenizer_advance(self, i + 2);
            return true;
        }
        size_t start = i;
        while (i < len && bytes[i] != '=' && !is_ascii_space(bytes[i]) && bytes[i] != '>' && bytes[i] != '/')
            i++;
        struct slice key = slice_range(rest, start, i);
        if (!xml_name(key)) {
            *error = tokenizer_err(self, format("`<{}>` has a malformed attribute", name));
            return false;
        }
        while (i < len && is_ascii_space(bytes[i]))
            i++;
        if (i >= len || bytes[i] != '=') {
            *error = tokenizer_err(self, format("`<{}>`: attribute `{}` has no value", name, key));
            return false;
        }
        i++;
        while (i < len && is_ascii_space(bytes[i]))
            i++;
        if (i >= len || (bytes[i] != '"' && bytes[i] != '\'')) {
            *error = tokenizer_err(self, format("`<{}>`: attribute `{}` is not quoted", name, key));
            return false;
        }
        uint8_t quote = bytes[i];
        size_t value_start = i + 1;
        size_t close = value_start;
        while (close < len && bytes[close] != quote)
            close++;
        if (close >= len) {
            *error = tokenizer_err(self, format("`<{}>`: attribute `{}` is never closed", name, key));
            return false;
        }
        struct slice raw = slice_range(rest, value_start, close);
        struct slice value;
        TRY(xml_decode(raw, line, &value, error));
        PUSH(&attrs, {key, value});
        i = close + 1;
        if (i < len && !is_ascii_space(bytes[i]) && bytes[i] != '/' && bytes[i] != '>') {
            *error = tokenizer_err(self, format("`<{}>`'s attributes are not apart", name));
            return false;
        }
    }
    PUSH(&self->open, {name, line});
    PUSH(&self->out, ((struct event){.kind = EVENT_START, .start = {name, attrs, false, line}}));
    tokenizer_advance(self, i);
    return true;
}

// xml.rs:329-336
// XML 1.0 (fifth edition), §2.3: NameStartChar and NameChar. https://www.w3.org/TR/xml/#NT-Name
static bool xml_name(struct slice name) {
    if (!name.length)
        return false;
    uint32_t at = 0;
    if (!xml_name_start(next_code_point(name, &at)))
        return false;
    while (at < name.length) {
        uint32_t c = next_code_point(name, &at);
        bool ok = xml_name_start(c) || c == '-' || c == '.' || is_ascii_digit(c) || c == 0xb7
                  || (c >= 0x300 && c <= 0x36f) || (c >= 0x203f && c <= 0x2040);
        if (!ok)
            return false;
    }
    return true;
}

// xml.rs:338-355
static bool xml_name_start(uint32_t c) {
    return c == ':' || (c >= 'A' && c <= 'Z') || c == '_' || (c >= 'a' && c <= 'z')
           || (c >= 0xc0 && c <= 0xd6) || (c >= 0xd8 && c <= 0xf6) || (c >= 0xf8 && c <= 0x2ff)
           || (c >= 0x370 && c <= 0x37d) || (c >= 0x37f && c <= 0x1fff) || (c >= 0x200c && c <= 0x200d)
           || (c >= 0x2070 && c <= 0x218f) || (c >= 0x2c00 && c <= 0x2fef) || (c >= 0x3001 && c <= 0xd7ff)
           || (c >= 0xf900 && c <= 0xfdcf) || (c >= 0xfdf0 && c <= 0xfffd) || (c >= 0x10000 && c <= 0xeffff);
}

// xml.rs:360-403
bool xml_decode(struct slice raw, size_t line, struct slice *out, struct svg_file_error *error) {
    if (!slice_contains(raw, TEXT("&"))) {
        *out = raw;
        return true;
    }
    struct builder b = {};
    struct slice rest = raw;
    uint32_t amp;
    while ((amp = slice_find(rest, TEXT("&"), 0)) != NONE) {
        put(&b, slice_to(rest, amp));
        struct slice after = slice_from(rest, amp + 1);
        uint32_t end = slice_find(after, TEXT(";"), 0);
        if (end == NONE) {
            *error = svg_file_error_at(line, TEXT("a `&` that starts no reference"));
            return false;
        }
        struct slice name = slice_to(after, end);
        uint32_t c = 0;
        if (slice_is(name, "lt"))
            c = '<';
        else if (slice_is(name, "gt"))
            c = '>';
        else if (slice_is(name, "amp"))
            c = '&';
        else if (slice_is(name, "quot"))
            c = '"';
        else if (slice_is(name, "apos"))
            c = '\'';
        else {
            bool number;
            if (slice_starts(name, TEXT("#x")) || slice_starts(name, TEXT("#X")))
                number = slice_u32_radix(slice_from(name, 2), 16, &c);
            else
                number = slice_starts(name, TEXT("#")) && slice_u32(slice_from(name, 1), &c);
            if (!number || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff)) {
                *error = svg_file_error_at(
                    line, format("the reference `&{};` names no predefined entity or character", name));
                return false;
            }
        }
        put_code_point(&b, c);
        rest = slice_from(after, end + 1);
    }
    put(&b, rest);
    *out = built(&b);
    return true;
}
