// contract/cli/src/edits/rewrite.rs
#include "../driver.h"

static struct slice_list rewrite_split_args_top(struct slice s);
static struct slice_list rewrite_split_space_attrs(struct slice s);

static bool rewrite_is_id(char b) {
    return is_ascii_alphanumeric((uint8_t)b) || b == '_' || b == '-';
}

// rewrite.rs:5-20
struct size_size_slice_triple rewrite_ident_at(struct slice text, size_t start, size_t end) {
    size_t len = text.length;
    size_t s = start < len ? start : len;
    size_t e = end > s ? end : s;
    if (e > len)
        e = len;
    bool ident = s != e;
    for (size_t i = s; ident && i < e; i++)
        ident = rewrite_is_id(text.at[i]);
    if (!ident) {
        while (s < len && !rewrite_is_id(text.at[s]))
            s++;
        e = s;
        while (e < len && rewrite_is_id(text.at[e]))
            e++;
    }
    return (struct size_size_slice_triple){s, e, slice_range(text, s, e)};
}

// rewrite.rs:22-57
struct size_option rewrite_find_matching_paren(struct slice text, size_t open) {
    if (open >= text.length || text.at[open] != '(')
        return (struct size_option){};
    size_t depth = 0;
    bool in_str = false, esc = false;
    for (size_t i = open; i < text.length; i++) {
        char b = text.at[i];
        if (in_str) {
            if (esc)
                esc = false;
            else if (b == '\\')
                esc = true;
            else if (b == '"')
                in_str = false;
        } else if (b == '"') {
            in_str = true;
        } else if (b == '(') {
            depth++;
        } else if (b == ')') {
            depth = depth > 0 ? depth - 1 : 0;
            if (depth == 0)
                return (struct size_option){true, i};
        }
    }
    return (struct size_option){};
}

// rewrite.rs:59-92
static struct slice_list rewrite_split_args_top(struct slice s) {
    struct slice_list out = {};
    size_t depth = 0;
    bool in_str = false, esc = false;
    uint32_t start = 0;
    for (uint32_t i = 0; i < s.length; i++) {
        char b = s.at[i];
        if (in_str) {
            if (esc)
                esc = false;
            else if (b == '\\')
                esc = true;
            else if (b == '"')
                in_str = false;
        } else if (b == '"') {
            in_str = true;
        } else if (b == '(' || b == '[' || b == '{') {
            depth++;
        } else if (b == ')' || b == ']' || b == '}') {
            depth = depth > 0 ? depth - 1 : 0;
        } else if (b == ',' && depth == 0) {
            PUSH(&out, slice_trim(slice_range(s, start, i)));
            start = i + 1;
        }
    }
    struct slice tail = slice_trim(slice_from(s, start));
    if (tail.length)
        PUSH(&out, tail);
    return out;
}

// rewrite.rs:94-122
struct size_slice_pair_option rewrite_method_form_call(struct slice text, size_t start) {
    struct size_size_slice_triple ident = rewrite_ident_at(text, start, start);
    struct slice name = ident.third;
    struct slice call = slice_trim_start(slice_from(text, ident.second));
    struct slice comment;
    while (slice_strip_prefix(call, TEXT("//"), &comment)) {
        struct slice after;
        if (!slice_split_once(comment, TEXT("\n"), nullptr, &after))
            return (struct size_slice_pair_option){};
        call = slice_trim_start(after);
    }
    size_t open = text.length - call.length;
    struct slice trivia = slice_range(text, ident.second, open);
    struct size_option close = rewrite_find_matching_paren(text, open);
    if (!close.some)
        return (struct size_slice_pair_option){};
    struct slice_list args = rewrite_split_args_top(slice_range(text, open + 1, close.value));
    if (!args.count)
        return (struct size_slice_pair_option){};
    struct slice recv = args.at[0];
    bool needs_parens =
        slice_contains(recv, TEXT(" ")) && !(slice_starts(recv, TEXT("(")) && slice_ends(recv, TEXT(")")));
    struct slice recv_fmt;
    if (slice_trim(trivia).length)
        recv_fmt = format("({}{})", trivia, recv);
    else if (needs_parens)
        recv_fmt = format("({})", recv);
    else
        recv_fmt = recv;
    struct slice rep;
    if (slice_is(name, "length") && args.count == 1) {
        rep = format("{}.length", recv_fmt);
    } else if (idioms_is_method(name)) {
        struct slice rest = slice_join(SUBLIST(args, 1, args.count), TEXT(", "));
        rep = format("{}.{}({})", recv_fmt, name, rest);
    } else {
        return (struct size_slice_pair_option){};
    }
    return (struct size_slice_pair_option){true, {close.value + 1, rep}};
}

// rewrite.rs:124-171
struct size_size_slice_triple_option rewrite_brace_call_parens(struct slice text, size_t start) {
    // Find tag identifier start on the line (backing up to the tag name before `start`).
    uint32_t line_end = slice_find(text, TEXT("\n"), start);
    if (line_end == NONE)
        line_end = text.length;
    uint32_t line_start = slice_rfind(slice_to(text, start), TEXT("\n"));
    line_start = line_start == NONE ? 0 : line_start + 1;
    uint32_t tag_start = line_start;
    while (tag_start < line_end && is_ascii_space((uint8_t)text.at[tag_start]))
        tag_start++;
    uint32_t tag_end = rewrite_ident_at(text, tag_start, tag_start).second;
    if (tag_end >= line_end)
        return (struct size_size_slice_triple_option){};
    uint32_t args_end = line_end;
    // Strip trailing `{` or `// comment`.
    struct slice tail = slice_range(text, tag_end, line_end);
    bool in_str = false, esc = false;
    struct slice suffix = {};
    for (uint32_t i = 0; i < tail.length; i++) {
        char b = tail.at[i];
        if (in_str) {
            if (esc)
                esc = false;
            else if (b == '\\')
                esc = true;
            else if (b == '"')
                in_str = false;
        } else if (b == '"') {
            in_str = true;
        } else if (b == '{' || (b == '/' && i + 1 < tail.length && tail.at[i + 1] == '/')) {
            args_end = tag_end + i;
            suffix = format(" {}", slice_trim_end(slice_from(tail, i)));
            break;
        }
    }
    struct slice raw_args = slice_trim(slice_range(text, tag_end, args_end));
    if (!raw_args.length)
        return (struct size_size_slice_triple_option){};
    // Insert commas between space-separated top-level arguments (`text "hi" testId="x"` -> `text("hi", testId="x")`).
    struct slice comma_args = slice_join(rewrite_split_space_attrs(raw_args), TEXT(", "));
    struct slice rep = format("({}){}", comma_args, suffix);
    return (struct size_size_slice_triple_option){true, {tag_end, line_end, rep}};
}

// rewrite.rs:173-222
static struct slice_list rewrite_split_space_attrs(struct slice s) {
    struct slice_list out = {};
    size_t depth = 0;
    bool in_str = false, in_tpl = false, esc = false;
    struct size_option start = {};
    for (uint32_t i = 0; i < s.length; i++) {
        char b = s.at[i];
        if (in_str || in_tpl) {
            if (esc)
                esc = false;
            else if (b == '\\')
                esc = true;
            else if ((in_str && b == '"') || (in_tpl && b == '`'))
                in_str = in_tpl = false;
            continue;
        }
        if (b == ')' || b == ']' || b == '}') {
            depth = depth > 0 ? depth - 1 : 0;
            continue;
        }
        if ((b == ' ' || b == '\t') && depth == 0) {
            if (start.some)
                PUSH(&out, slice_range(s, start.value, i));
            start = (struct size_option){};
            continue;
        }
        if (!start.some)
            start = (struct size_option){true, i};
        if (b == '"')
            in_str = true;
        else if (b == '`')
            in_tpl = true;
        else if (b == '(' || b == '[' || b == '{')
            depth++;
    }
    if (start.some)
        PUSH(&out, slice_from(s, start.value));
    return out;
}

// rewrite.rs:224-257
struct size_size_slice_slice_tuple_option rewrite_exact_idiom(struct slice text, size_t start, size_t end) {
    // Only rename the diagnosed call. A name elsewhere on the line may
    // belong to an argument or a string. An optional call needs a match.
    struct slice receiver;
    if (!slice_strip_suffix(slice_to(text, start), TEXT("."), &receiver))
        return (struct size_size_slice_slice_tuple_option){};
    if (slice_ends(receiver, TEXT("?")) || !slice_starts(slice_from(text, end), TEXT("(")))
        return (struct size_size_slice_slice_tuple_option){};
    struct slice name = slice_range(text, start, end);
    if (slice_in(name, "floor", "ceil", "round")) {
        struct slice prefix;
        if (!slice_strip_suffix(receiver, TEXT("Math"), &prefix))
            return (struct size_size_slice_slice_tuple_option){};
        uint32_t last = slice_last(prefix);
        if ((last != NONE && (is_ascii_alphanumeric(last) || last == '_' || last == '-'))
            || slice_ends(slice_trim_end(prefix), TEXT(".")))
            return (struct size_size_slice_slice_tuple_option){};
        struct slice title = format("Replace `Math.{}` with `{}`", name, name);
        return (struct size_size_slice_slice_tuple_option){true, {prefix.length, end, name, title}};
    }
    struct slice_option replacement = idioms_method_replacement(name);
    if (!replacement.some)
        return (struct size_size_slice_slice_tuple_option){};
    struct slice title = format("Replace `.{}` with `.{}`", name, replacement.value);
    return (struct size_size_slice_slice_tuple_option){true, {start, end, replacement.value, title}};
}
