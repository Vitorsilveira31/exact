// contract/cli/src/edits/rewrite.rs
#include "../driver.h"

enum rewrite_sibling_kind {
    REWRITE_SIBLING_COMPONENT,
    REWRITE_SIBLING_TYPE,
    REWRITE_SIBLING_STYLE,
    REWRITE_SIBLING_ANY,
};

static size_t rewrite_leading_spaces(struct slice text) {
    size_t count = 0;
    while (count < text.length && text.at[count] == ' ')
        count++;
    return count;
}

static bool rewrite_sibling_declares(const struct ast_file *file, enum rewrite_sibling_kind kind,
                                     struct slice sym) {
    switch (kind) {
    case REWRITE_SIBLING_COMPONENT:
        EACH (c, file->components)
            if (slice_equal(c->name, sym))
                return true;
        return false;
    case REWRITE_SIBLING_TYPE: {
        EACH (s, file->shapes)
            if (slice_equal(s->name, sym))
                return true;
        EACH (e, file->enums)
            if (slice_equal(e->name, sym))
                return true;
        const struct v_next_syntax *vnext = ast_file_vnext(file);
        return vnext && slice_enum_vocab_map_has(vnext->enum_vocabs, sym);
    }
    case REWRITE_SIBLING_STYLE:
        EACH (s, file->styles)
            if (slice_equal(s->name, sym))
                return true;
        return false;
    case REWRITE_SIBLING_ANY:
        EACH (f, file->fns)
            if (slice_equal(f->name, sym))
                return true;
        EACH (c, file->components)
            if (slice_equal(c->name, sym))
                return true;
        EACH (s, file->shapes)
            if (slice_equal(s->name, sym))
                return true;
        EACH (e, file->enums)
            if (slice_equal(e->name, sym))
                return true;
        EACH (s, file->styles)
            if (slice_equal(s->name, sym))
                return true;
        EACH (s, file->sources)
            if (slice_equal(s->name, sym))
                return true;
        return false;
    }
    UNREACHABLE("sibling kind");
}

// rewrite.rs:259-271
bool rewrite_needs_argument_comma(struct slice prefix) {
    struct slice prev = slice_trim_end_of(prefix, TEXT(" \t"));
    bool line_break = prev.length && (prev.at[prev.length - 1] == '\n' || prev.at[prev.length - 1] == '\r');
    // A line comment can hide the delimiter only across a line break.
    if (!line_break)
        return slice_ends(prev, TEXT(",")) || slice_ends(prev, TEXT("("));
    struct raw_token_list tokens = lex_raw_scan_raw(prefix);
    EACH_BACK (token, tokens)
        if (!raw_token_is_trivia(*token))
            return slice_in(raw_token_text(*token, prefix), ",", "(");
    return false;
}

// rewrite.rs:273-290
struct size_slice_pair_option rewrite_insert_virtualized_attr(struct slice text, size_t start, size_t end) {
    uint32_t newline = slice_find(text, TEXT("\n"), start);
    uint32_t line_end = newline == NONE ? text.length : newline;
    struct slice line = slice_range(text, start, line_end);
    uint32_t open = slice_find(line, TEXT("("), 0);
    if (open != NONE) {
        size_t abs_open = start + open;
        struct size_option close = rewrite_find_matching_paren(text, abs_open);
        if (close.some) {
            struct slice inside = slice_trim(slice_range(text, abs_open + 1, close.value));
            struct slice sep = inside.length ? TEXT(", ") : TEXT("");
            return (struct size_slice_pair_option){true, {close.value, format("{}virtualized=true", sep)}};
        }
    }
    struct size_size_slice_triple ident = rewrite_ident_at(text, start, end);
    return (struct size_slice_pair_option){true, {ident.second, TEXT("(virtualized=true)")}};
}

// rewrite.rs:292-297
struct slice_slice_pair_option rewrite_parse_refinement_bounds(struct slice msg) {
    struct slice rest;
    if (!slice_split_once(msg, TEXT("satisfies `"), nullptr, &rest))
        return (struct slice_slice_pair_option){};
    struct slice range;
    if (!slice_split_once(rest, TEXT("`"), &range, nullptr))
        range = rest;
    struct slice_slice_pair bounds;
    if (!slice_split_once(range, TEXT(".."), &bounds.first, &bounds.second))
        return (struct slice_slice_pair_option){};
    return (struct slice_slice_pair_option){true, bounds};
}

// rewrite.rs:299-303
struct slice_option rewrite_extract_backticked_after(struct slice msg, struct slice prefix) {
    struct slice rest;
    if (!slice_split_once(msg, prefix, nullptr, &rest))
        return (struct slice_option){};
    struct slice token;
    if (!slice_split_once(rest, TEXT("`"), &token, nullptr))
        token = rest;
    if (!token.length)
        return (struct slice_option){};
    return (struct slice_option){true, token};
}

// rewrite.rs:308-322
struct slice_list rewrite_extract_missing_match_arms(struct slice msg) {
    struct slice_list arms = {};
    struct slice rest;
    if (!slice_split_once(msg, TEXT("): "), nullptr, &rest))
        return arms;
    // The pieces alternate: text outside the backticks, then the name inside them.
    struct slice_list parts = slice_split(rest, TEXT("`"));
    for (uint32_t i = 1; i < parts.count; i += 2)
        if (parts.at[i].length)
            PUSH(&arms, parts.at[i]);
    return arms;
}

// rewrite.rs:324-329
struct size_option rewrite_find_app_uses_close_bracket(struct slice text) {
    uint32_t uses = slice_find(text, TEXT("uses ["), 0);
    if (uses == NONE)
        return (struct size_option){};
    uint32_t open = uses + 5;
    uint32_t close = slice_find(text, TEXT("]"), open);
    if (close == NONE)
        return (struct size_option){};
    return (struct size_option){true, close};
}

// rewrite.rs:333-381
struct size_bool_pair_option rewrite_find_match_insert_point(struct slice text, size_t start) {
    uint32_t newline = slice_find(text, TEXT("\n"), start);
    size_t line_end = newline == NONE ? text.length : newline;
    struct slice head = slice_range(text, start, line_end);
    uint32_t brace = slice_find(head, TEXT("{"), 0);
    if (brace != NONE) {
        size_t open = start + brace;
        size_t depth = 0;
        for (size_t off = 0; open + off < text.length; off++) {
            char b = text.at[open + off];
            if (b == '{') {
                depth++;
            } else if (b == '}') {
                depth = depth > 0 ? depth - 1 : 0;
                if (depth == 0)
                    return (struct size_bool_pair_option){true, {open + off, true}};
            }
        }
        return (struct size_bool_pair_option){};
    }
    uint32_t previous = slice_rfind(slice_to(text, start), TEXT("\n"));
    size_t line_start = previous == NONE ? 0 : previous + 1;
    size_t base_indent = rewrite_leading_spaces(slice_range(text, line_start, start));
    size_t pos = line_end + 1 < text.length ? line_end + 1 : text.length;
    size_t last_end = pos;
    while (pos < text.length) {
        uint32_t next = slice_find(text, TEXT("\n"), pos);
        size_t next_nl = next == NONE ? text.length : next;
        struct slice line = slice_range(text, pos, next_nl);
        if (slice_trim(line).length) {
            if (rewrite_leading_spaces(line) <= base_indent)
                break;
            last_end = next_nl < text.length ? next_nl + 1 : next_nl;
        }
        if (next_nl >= text.length)
            break;
        pos = next_nl + 1;
    }
    return (struct size_bool_pair_option){true, {last_end, false}};
}

// rewrite.rs:386-503
struct diagnostic_fix_option rewrite_sibling_use_fix(struct active_policy *policy,
                                                     const struct compile_error *error,
                                                     struct slice file_path, struct slice file_display,
                                                     struct slice text, struct file_fix_cache *cache) {
    enum rewrite_sibling_kind kind;
    if (slice_is(error->id, "type-unknown-component")) {
        kind = REWRITE_SIBLING_COMPONENT;
    } else if (slice_in(error->id, "type-unknown-type", "type-unknown-shape")) {
        kind = REWRITE_SIBLING_TYPE;
    } else if (slice_in(error->id, "type-unknown-style", "lower-unknown-style")) {
        kind = REWRITE_SIBLING_STYLE;
    } else if (slice_is(error->id, "type-unknown-name")
               && slice_find(error->message, TEXT("` in `style "), 0) != NONE) {
        // A style's row takes a parameter, which no `use` line brings.
        return (struct diagnostic_fix_option){};
    } else if (slice_in(error->id, "type-unknown-fn", "type-unknown-call", "type-unknown-ident",
                        "type-unknown-name")) {
        kind = REWRITE_SIBLING_ANY;
    } else {
        return (struct diagnostic_fix_option){};
    }
    static const struct slice PREFIXES[] = {
        TEXT("unknown component `"),
        TEXT("unknown type `"),
        TEXT("unknown shape `"),
        TEXT("unknown style `"),
        TEXT("unknown function `"),
        TEXT("unknown name `"),
        TEXT("`"),
    };
    struct slice_option found = {};
    for (size_t i = 0; i < sizeof PREFIXES / sizeof *PREFIXES && !found.some; i++)
        found = rewrite_extract_backticked_after(error->message, PREFIXES[i]);
    if (!found.some)
        return (struct diagnostic_fix_option){};
    struct slice sym = found.value;

    struct slice_option parent = path_parent(file_path);
    if (!parent.some)
        return (struct diagnostic_fix_option){};
    struct slice dir = parent.value;
    if (policy) {
        struct slice canonical_dir;
        struct file_error canonical_error;
        if (!path_canonical(dir, &canonical_dir, &canonical_error))
            return (struct diagnostic_fix_option){};
        if (!path_starts_with(canonical_dir, policy->root))
            return (struct diagnostic_fix_option){};
    }
    struct slice_option self_name_option = path_file_name(file_path);
    if (!self_name_option.some)
        return (struct diagnostic_fix_option){};
    struct slice self_name = self_name_option.value;

    struct directory_entry_list entries = {};
    struct file_error directory_error;
    if (!directory_entries(dir, &entries, &directory_error))
        return (struct diagnostic_fix_option){};
    struct slice_list matches = {};
    EACH (entry, entries) {
        struct slice p = entry->path;
        if (!path_is_file(p))
            continue;
        struct slice_option name_option = path_file_name(p);
        if (!name_option.some)
            continue;
        struct slice fname = name_option.value;
        if (slice_equal(fname, self_name) || !slice_ends(fname, TEXT(".contract"))
            || slice_ends(fname, TEXT(".test.contract")))
            continue;
        struct slice_option sibling_text = workspace_policy_read_for_diagnostics(policy, p);
        if (!sibling_text.some)
            continue;
        struct ast_file sibling = {};
        struct syntax_error sibling_error;
        if (!parser_parse(sibling_text.value, &sibling, &sibling_error))
            continue;
        // Avoid introducing a direct `use` cycle.
        bool cycle = false;
        EACH (u, sibling.uses)
            if (slice_ends(u->path, self_name))
                cycle = true;
        if (cycle)
            continue;
        if (rewrite_sibling_declares(&sibling, kind, sym))
            PUSH(&matches, fname);
    }
    if (matches.count != 1)
        return (struct diagnostic_fix_option){};
    struct slice spec = format("./{}", matches.at[0]);

    // A name in a `by platform` line must be in each platform's file, so the fix adds none there.
    struct ast_file self_file = {};
    struct syntax_error self_error;
    bool parsed_self = parser_parse(text, &self_file, &self_error);
    const struct use_decl *existing = nullptr;
    if (parsed_self)
        EACH (u, self_file.uses)
            if (!existing && slice_equal(u->path, spec) && !u->by_platform)
                existing = u;
    struct use_line line;
    if (existing) {
        struct slice_list all = {};
        EACH (n, existing->names)
            PUSH(&all, n->alias.some ? format("{} as {}", n->name, n->alias.value) : n->name);
        bool has = false;
        EACH (n, all)
            if (slice_equal(*n, sym))
                has = true;
        if (!has)
            PUSH(&all, sym);
        line = (struct use_line){{true, existing->span.line},
                                 format("use {} from \"{}\"", slice_join(all, TEXT(", ")), spec)};
    } else {
        line = (struct use_line){{false, 0}, format("use {} from \"{}\"", sym, spec)};
    }
    struct use_line_list lines = {};
    PUSH(&lines, line);
    return edits_use_fix_to_diagnostic_fix(file_display, text, lines, cache);
}
