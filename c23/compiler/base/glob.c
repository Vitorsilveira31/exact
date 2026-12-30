// Unix shell patterns as the glob crate (0.3) reads and matches them, with `require_literal_separator`
// set and the other options at their defaults: case-sensitive, and a leading dot is not literal.
#include "outside.h"
#include "base.h"

enum glob_token_kind : uint8_t {
    GLOB_CHAR,
    GLOB_ANY_CHAR,
    GLOB_ANY_SEQUENCE,
    GLOB_ANY_RECURSIVE_SEQUENCE,
    GLOB_ANY_WITHIN,
    GLOB_ANY_EXCEPT,
};
// A single character is a range of one.
struct glob_range {
    uint32_t low, high;
};
LIST(glob_range_list, struct glob_range);
struct glob_token {
    enum glob_token_kind kind;
    uint32_t code;
    struct glob_range_list ranges;
};
LIST(glob_token_list, struct glob_token);
LIST(glob_code_list, uint32_t);

enum glob_result : uint8_t {
    GLOB_MATCH,
    GLOB_PART_MISMATCH,   // the sub-pattern from here does not match; other starts may
    GLOB_ENTIRE_MISMATCH, // the path ended early; no other start can match
};

static bool is_separator(uint32_t code) {
    return code == '/';
}

static struct glob_code_list decode_codes(struct slice text) {
    struct glob_code_list codes = {};
    for (uint32_t offset = 0; offset < text.length;)
        PUSH(&codes, next_code_point(text, &offset));
    return codes;
}

// The next character of the path from `*offset`, which then moves past it; NONE at the end.
static uint32_t path_next(struct slice path, uint32_t *offset) {
    return *offset < path.length ? next_code_point(path, offset) : NONE;
}

// `a-z` is a range; a character followed by something else is a single one.
static struct glob_range_list parse_ranges(const uint32_t *at, uint32_t count) {
    struct glob_range_list ranges = {};
    for (uint32_t i = 0; i < count;) {
        if (i + 3 <= count && at[i + 1] == '-') {
            PUSH(&ranges, ((struct glob_range){at[i], at[i + 2]}));
            i += 3;
        } else {
            PUSH(&ranges, ((struct glob_range){at[i], at[i]}));
            i += 1;
        }
    }
    return ranges;
}

// The index of the first `]` at or after `from`, or NONE.
static uint32_t find_close(const struct glob_code_list *codes, uint32_t from) {
    for (uint32_t i = from; i < codes->count; i++)
        if (codes->at[i] == ']') return i;
    return NONE;
}

// A bracket expression at `*i`, which is `[`: `[ab]` or `[!ab]`. False when it is not closed.
static bool parse_bracket(const struct glob_code_list *codes, uint32_t *i, struct glob_token *token) {
    uint32_t start = *i, n = codes->count;
    if (start + 4 <= n && codes->at[start + 1] == '!') {
        uint32_t close = find_close(codes, start + 3);
        if (close == NONE) return false;
        token->kind = GLOB_ANY_EXCEPT;
        token->ranges = parse_ranges(codes->at + start + 2, close - (start + 2));
        *i = close + 1;
        return true;
    }
    if (start + 3 <= n && codes->at[start + 1] != '!') {
        uint32_t close = find_close(codes, start + 2);
        if (close == NONE) return false;
        token->kind = GLOB_ANY_WITHIN;
        token->ranges = parse_ranges(codes->at + start + 1, close - (start + 1));
        *i = close + 1;
        return true;
    }
    return false;
}

// A run of stars at `*i`. Two stars make a recursive sequence only as a whole path component.
static bool parse_stars(const struct glob_code_list *codes, uint32_t *i, struct glob_token_list *tokens) {
    uint32_t old = *i, n = codes->count;
    while (*i < n && codes->at[*i] == '*')
        (*i)++;
    uint32_t count = *i - old;
    if (count > 2) return false;
    if (count == 1) {
        PUSH(tokens, ((struct glob_token){.kind = GLOB_ANY_SEQUENCE}));
        return true;
    }
    if (old != 0 && !is_separator(codes->at[old - 1])) return false;
    if (*i < n && is_separator(codes->at[*i]))
        (*i)++;
    else if (*i != n)
        return false;
    bool repeated = tokens->count > 1 && tokens->at[tokens->count - 1].kind == GLOB_ANY_RECURSIVE_SEQUENCE;
    if (!repeated) PUSH(tokens, ((struct glob_token){.kind = GLOB_ANY_RECURSIVE_SEQUENCE}));
    return true;
}

// Tokens of a pattern, or false when the glob crate refuses it.
static bool parse_pattern(struct slice text, struct glob_token_list *tokens) {
    struct glob_code_list codes = decode_codes(text);
    uint32_t i = 0;
    while (i < codes.count) {
        uint32_t code = codes.at[i];
        if (code == '?') {
            PUSH(tokens, ((struct glob_token){.kind = GLOB_ANY_CHAR}));
            i++;
        } else if (code == '*') {
            if (!parse_stars(&codes, &i, tokens)) return false;
        } else if (code == '[') {
            struct glob_token token = {};
            if (!parse_bracket(&codes, &i, &token)) return false;
            PUSH(tokens, token);
        } else {
            PUSH(tokens, ((struct glob_token){.kind = GLOB_CHAR, .code = code}));
            i++;
        }
    }
    return true;
}

static bool in_ranges(struct glob_range_list ranges, uint32_t code) {
    EACH (range, ranges)
        if (range->low <= code && code <= range->high) return true;
    return false;
}

// Whether one character matches a token that takes exactly one character.
static bool token_matches(const struct glob_token *token, uint32_t code) {
    if (token->kind == GLOB_CHAR) return code == token->code;
    if (code == '/') return false;
    switch (token->kind) {
    case GLOB_ANY_CHAR: return true;
    case GLOB_ANY_WITHIN: return in_ranges(token->ranges, code);
    case GLOB_ANY_EXCEPT: return !in_ranges(token->ranges, code);
    default: return false;
    }
}

static bool is_sequence(const struct glob_token *token) {
    return token->kind == GLOB_ANY_SEQUENCE || token->kind == GLOB_ANY_RECURSIVE_SEQUENCE;
}

// Matches the tokens from `first` on against the path from `offset`. `follows` says whether the
// last character matched was a separator, for `**`, which must start a path component.
static enum glob_result match_from(const struct glob_token_list *tokens, bool follows, struct slice path,
                                   uint32_t offset, uint32_t first) {
    for (uint32_t t = first; t < tokens->count; t++) {
        const struct glob_token *token = &tokens->at[t];
        if (!is_sequence(token)) {
            uint32_t code = path_next(path, &offset);
            if (code == NONE) return GLOB_ENTIRE_MISMATCH;
            if (!token_matches(token, code)) return GLOB_PART_MISMATCH;
            follows = is_separator(code);
            continue;
        }
        enum glob_result result = match_from(tokens, follows, path, offset, t + 1);
        if (result != GLOB_PART_MISMATCH) return result;
        for (uint32_t code = path_next(path, &offset); code != NONE; code = path_next(path, &offset)) {
            follows = is_separator(code);
            if (token->kind == GLOB_ANY_RECURSIVE_SEQUENCE && !follows) continue;
            if (token->kind == GLOB_ANY_SEQUENCE && follows) return GLOB_PART_MISMATCH;
            result = match_from(tokens, follows, path, offset, t + 1);
            if (result != GLOB_PART_MISMATCH) return result;
        }
    }
    return path_next(path, &offset) == NONE ? GLOB_MATCH : GLOB_PART_MISMATCH;
}

bool glob_matches(struct slice pattern, struct slice path) {
    struct glob_token_list tokens = {};
    if (!parse_pattern(pattern, &tokens)) return false;
    return match_from(&tokens, true, path, 0, 0) == GLOB_MATCH;
}
