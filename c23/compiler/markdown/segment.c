// markdown/src/segment.rs
#include "markdown.h"

// The longest host that `embed` reads: `mobile.youtube-nocookie.com`.
enum : size_t { HOST_BUF = 27 };

// Whether `s` has one of the bytes of `set`. Both are ASCII, so no character is cut.
static bool has_ascii(struct slice s, struct slice set) {
    for (uint32_t i = 0; i < s.length; i++)
        for (uint32_t j = 0; j < set.length; j++)
            if (s.at[i] == set.at[j])
                return true;
    return false;
}

static bool has_whitespace(struct slice s) {
    for (uint32_t i = 0; i < s.length;)
        if (is_whitespace(next_code_point(s, &i)))
            return true;
    return false;
}

static bool all_digits(struct slice s) {
    for (uint32_t i = 0; i < s.length; i++)
        if (!is_ascii_digit(s.at[i]))
            return false;
    return true;
}

static bool url_text(struct slice t) {
    return (slice_starts(t, TEXT("https://")) || slice_starts(t, TEXT("http://"))) && !has_whitespace(t);
}

static struct slice first_word(struct slice s) {
    struct slice_list words = slice_split_whitespace(s);
    return words.count ? words.at[0] : (struct slice){};
}

// Each character with its byte offset, as `char_indices` gives them.
static struct size_scalar_pair_list chars_with_offsets(struct slice s) {
    struct size_scalar_pair_list out = {};
    for (uint32_t i = 0; i < s.length;) {
        uint32_t at = i;
        uint32_t c = next_code_point(s, &i);
        PUSH(&out, {at, c});
    }
    return out;
}

static struct embed_option embed_made(struct slice url, enum provider provider, struct slice id,
                                      struct slice frame, struct slice poster) {
    return (struct embed_option){true, {provider, id, url, frame, poster}};
}

// `parts.next()` on the non-empty parts of a path.
static struct slice_option next_part(struct slice_list parts, uint32_t *at) {
    if (*at >= parts.count)
        return (struct slice_option){};
    struct slice part = parts.at[*at];
    (*at)++;
    return (struct slice_option){true, part};
}

static struct slice_option watch_id(struct slice query) {
    struct slice_list pieces = slice_split(query, TEXT("&"));
    EACH (p, pieces) {
        struct slice v;
        if (slice_strip_prefix(*p, TEXT("v="), &v))
            return segment_identifier(v);
    }
    return (struct slice_option){};
}

// The start time of a YouTube link, without trailing `s`s; empty when it is not digits.
static struct slice youtube_start(struct slice query) {
    struct slice_list pieces = slice_split(query, TEXT("&"));
    EACH (p, pieces) {
        struct slice t;
        if (slice_strip_prefix(*p, TEXT("t="), &t) || slice_strip_prefix(*p, TEXT("start="), &t)) {
            t = slice_trim_end_of(t, TEXT("s"));
            return t.length && all_digits(t) ? t : (struct slice){};
        }
    }
    return (struct slice){};
}

// segment.rs:117-167
struct slice_slice_bool_triple_option segment_figure(struct slice text) {
    struct slice t = slice_trim(text);
    struct slice inner;
    if (slice_strip_prefix(t, TEXT("<"), &inner) && slice_strip_suffix(inner, TEXT(">"), &inner)) {
        if (!url_text(inner))
            return (struct slice_slice_bool_triple_option){};
        return (struct slice_slice_bool_triple_option){true,
                                                       {TEXT(""), reference_decode(inner, false), false}};
    }
    if (url_text(t))
        return (struct slice_slice_bool_triple_option){true, {TEXT(""), t, false}};
    struct slice body = t;
    bool image = slice_strip_prefix(t, TEXT("!"), &body);
    if (!slice_strip_prefix(body, TEXT("["), &body))
        return (struct slice_slice_bool_triple_option){};
    uint32_t at = slice_find(body, TEXT("]("), 0);
    if (at == NONE)
        return (struct slice_slice_bool_triple_option){};
    struct slice caption = slice_to(body, at);
    struct slice target = slice_range(body, at + 2, body.length);
    if (has_ascii(caption, TEXT("[]\n")))
        return (struct slice_slice_bool_triple_option){};
    target = slice_trim_start_of(target, TEXT(" \t\n\r"));
    struct slice bare;
    if (!slice_strip_suffix(target, TEXT(")"), &bare))
        return (struct slice_slice_bool_triple_option){};
    struct slice decoded;
    if (!slice_starts(bare, TEXT("<")) && !has_ascii(bare, TEXT("()\\"))) {
        decoded = reference_decode(first_word(bare), true);
    } else {
        struct size_scalar_pair_list cs = chars_with_offsets(target);
        if (slice_starts(target, TEXT("<"))) {
            struct size_size_range_pair_option angle = inline_angle_destination(cs, 0, cs.count);
            if (!angle.some || angle.value.first + 1 != cs.count)
                return (struct slice_slice_bool_triple_option){};
            struct size_range r = angle.value.second;
            decoded = reference_decode(slice_range(target, r.start, r.end), true);
        } else {
            struct slice dest = bare;
            struct size_size_range_pair_option titled = inline_titled_destination(cs, 0, cs.count);
            if (titled.some) {
                if (titled.value.first + 1 != cs.count)
                    return (struct slice_slice_bool_triple_option){};
                struct size_range r = titled.value.second;
                dest = slice_range(target, r.start, r.end);
            }
            if (has_ascii(dest, TEXT(")(")))
                return (struct slice_slice_bool_triple_option){};
            decoded = reference_decode(first_word(dest), true);
        }
    }
    if (!image && (decoded.length == 0 || has_whitespace(decoded) || has_ascii(decoded, TEXT("()"))))
        return (struct slice_slice_bool_triple_option){};
    return (struct slice_slice_bool_triple_option){true, {slice_trim(caption), decoded, image}};
}

// segment.rs:170-178
bool segment_video(struct slice target) {
    uint32_t end = 0;
    while (end < target.length && target.at[end] != '?' && target.at[end] != '#')
        end++;
    struct slice ext;
    if (!slice_rsplit_once(slice_to(target, end), TEXT("."), nullptr, &ext))
        return false;
    return slice_is_ignore_case(ext, "mp4") || slice_is_ignore_case(ext, "mov")
           || slice_is_ignore_case(ext, "m4v") || slice_is_ignore_case(ext, "webm");
}

// segment.rs:181-192
struct block_kind_option segment_kind(struct slice text) {
    struct slice_slice_bool_triple_option figure = segment_figure(text);
    if (!figure.some)
        return (struct block_kind_option){};
    struct slice target = figure.value.second;
    bool image = figure.value.third;
    if (!image && segment_embed(target).some)
        return (struct block_kind_option){true, {.kind = BLOCK_KIND_EMBED}};
    if (image && segment_video(target))
        return (struct block_kind_option){true, {.kind = BLOCK_KIND_VIDEO}};
    if (image)
        return (struct block_kind_option){true, {.kind = BLOCK_KIND_IMAGE}};
    return (struct block_kind_option){};
}

// segment.rs:194-199
struct slice_option segment_identifier(struct slice s) {
    uint32_t end = 0;
    while (end < s.length && (is_ascii_alphanumeric(s.at[end]) || s.at[end] == '_' || s.at[end] == '-'))
        end++;
    return end > 0 ? (struct slice_option){true, slice_to(s, end)} : (struct slice_option){};
}

// Recognizes a YouTube, X, Instagram or TikTok URL.
// segment.rs:202-295
struct embed_option segment_embed(struct slice url) {
    struct slice rest;
    if (!slice_strip_prefix(url, TEXT("https://"), &rest) && !slice_strip_prefix(url, TEXT("http://"), &rest))
        return (struct embed_option){};
    struct slice raw_host = rest, path = {};
    struct slice before, after;
    if (slice_split_once(rest, TEXT("/"), &before, &after)) {
        raw_host = before;
        path = after;
    }
    if (raw_host.length > HOST_BUF)
        return (struct embed_option){};
    struct slice host = slice_ascii_lower(raw_host);
    if (!slice_strip_prefix(host, TEXT("www."), &host) && !slice_strip_prefix(host, TEXT("m."), &host))
        slice_strip_prefix(host, TEXT("mobile."), &host);
    struct slice route = path, query = {};
    if (slice_split_once(path, TEXT("?"), &before, &after)) {
        route = before;
        query = after;
    }
    struct slice_list pieces = slice_split(route, TEXT("/"));
    struct slice_list parts = {};
    EACH (p, pieces)
        if (p->length)
            PUSH(&parts, *p);
    uint32_t at = 0;

    if (slice_in(host, "youtube.com", "youtube-nocookie.com", "youtu.be")) {
        struct slice_option first = next_part(parts, &at);
        if (!first.some)
            return (struct embed_option){};
        struct slice_option second = next_part(parts, &at);
        if (slice_split_once(query, TEXT("#"), &before, nullptr))
            query = before;
        struct slice_option id;
        if (slice_is(host, "youtu.be"))
            id = segment_identifier(first.value);
        else if (slice_is(first.value, "watch") && !second.some)
            id = watch_id(query);
        else if (second.some && slice_in(first.value, "shorts", "embed", "live"))
            id = segment_identifier(second.value);
        else
            id = (struct slice_option){};
        if (!id.some)
            return (struct embed_option){};
        // A start time is the one playback parameter worth carrying.
        struct slice start = youtube_start(query);
        struct slice frame;
        if (start.length)
            frame = format("https://www.youtube-nocookie.com/embed/{}?start={}", id.value, start);
        else
            frame = format("https://www.youtube-nocookie.com/embed/{}", id.value);
        struct slice poster = format("https://i.ytimg.com/vi/{}/hqdefault.jpg", id.value);
        return embed_made(url, PROVIDER_YOU_TUBE, id.value, frame, poster);
    }
    if (slice_in(host, "twitter.com", "x.com")) {
        struct slice_option a = next_part(parts, &at);
        if (!a.some)
            return (struct embed_option){};
        struct slice_option b = next_part(parts, &at);
        if (!b.some)
            return (struct embed_option){};
        struct slice_option c = next_part(parts, &at);
        if (!c.some)
            return (struct embed_option){};
        if (!slice_is(b.value, "status") || !all_digits(c.value))
            return (struct embed_option){};
        return embed_made(url, PROVIDER_X, c.value,
                          format("https://platform.twitter.com/embed/Tweet.html?id={}", c.value),
                          (struct slice){});
    }
    if (slice_is(host, "instagram.com")) {
        struct slice_option kind = next_part(parts, &at);
        if (!kind.some)
            return (struct embed_option){};
        struct slice_option raw = next_part(parts, &at);
        if (!raw.some)
            return (struct embed_option){};
        if (!slice_in(kind.value, "p", "reel", "tv"))
            return (struct embed_option){};
        struct slice_option id = segment_identifier(raw.value);
        if (!id.some)
            return (struct embed_option){};
        return embed_made(url, PROVIDER_INSTAGRAM, id.value,
                          format("https://www.instagram.com/{}/{}/embed", kind.value, id.value),
                          (struct slice){});
    }
    if (slice_is(host, "tiktok.com")) {
        struct slice_option a = next_part(parts, &at);
        if (!a.some)
            return (struct embed_option){};
        struct slice_option b = next_part(parts, &at);
        if (!b.some)
            return (struct embed_option){};
        struct slice_option c = next_part(parts, &at);
        if (!c.some)
            return (struct embed_option){};
        if (!slice_starts(a.value, TEXT("@")) || !slice_is(b.value, "video") || !all_digits(c.value))
            return (struct embed_option){};
        return embed_made(url, PROVIDER_TIK_TOK, c.value,
                          format("https://www.tiktok.com/player/v1/{}", c.value), (struct slice){});
    }
    // A short link names the content only after a redirect.
    if (slice_in(host, "vm.tiktok.com", "vt.tiktok.com")) {
        struct slice_option a = next_part(parts, &at);
        if (!a.some)
            return (struct embed_option){};
        struct slice_option id = segment_identifier(a.value);
        if (!id.some)
            return (struct embed_option){};
        return embed_made(url, PROVIDER_TIK_TOK, id.value, (struct slice){}, (struct slice){});
    }
    return (struct embed_option){};
}

// Skip the alignment row. The remaining cells borrow their original source.
// segment.rs:298-308
struct slice_list_list segment_table_rows(struct slice source, const struct block_block *block) {
    struct slice_list_list rows = {};
    for (uint32_t n = 0; n < block->content.count; n++) {
        if (n == 1)
            continue;
        struct size_range r = block->content.at[n];
        PUSH(&rows, segment_cells(slice_range(source, r.start, r.end)));
    }
    return rows;
}

// A pipe directly after a backslash is text, even in code and after another
// backslash (GFM §4.10).
// segment.rs:312-328
struct slice_list segment_cells(struct slice line) {
    struct slice t = slice_trim(line);
    slice_strip_prefix(t, TEXT("|"), &t);
    struct slice inner;
    if (slice_strip_suffix(t, TEXT("|"), &inner) && !slice_ends(inner, TEXT("\\")))
        t = inner;
    struct slice_list out = {};
    uint32_t start = 0;
    for (uint32_t i = 0; i < t.length; i++) {
        if (t.at[i] != '|' || (i && t.at[i - 1] == '\\'))
            continue;
        PUSH(&out, slice_trim(slice_range(t, start, i)));
        start = i + 1;
    }
    PUSH(&out, slice_trim(slice_from(t, start)));
    return out;
}
