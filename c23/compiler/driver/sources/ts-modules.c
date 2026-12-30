// contract/cli/src/module_scripts.rs
#include "ts-source.h"

#if CONTRACT_TS_IMPORTS
static const char browser_globals[] = {
#embed "../../../../contract/cli/src/module_scripts_globals.txt"
};

static int compare_paths(const void *a, const void *b) {
    return path_order(*(const struct slice *)a, *(const struct slice *)b);
}

// A module itself can be a link. Inside a module, follow only ordinary directories.
static void collect(struct slice directory, bool top, struct slice_list *files) {
    struct directory_entry_list entries = {};
    if (!directory_entries(directory, &entries, nullptr))
        return;
    EACH (entry, entries) {
        struct slice name = entry->name;
        if (entry->kind == FILE_DIRECTORY || (top && path_is_directory(entry->path))) {
            if (!slice_starts(name, TEXT(".")) && !slice_in(name, "node_modules", "build", "tests"))
                collect(entry->path, false, files);
        } else if (entry->kind == FILE_REGULAR
                   && (slice_ends(name, TEXT(".js")) || slice_ends(name, TEXT(".mjs"))
                       || slice_ends(name, TEXT(".ts")) || slice_ends(name, TEXT(".mts")))
                   && !slice_contains(name, TEXT(".d.")) && !slice_contains(name, TEXT(".min."))
                   && !slice_contains(name, TEXT(".test."))) {
            struct file_information info;
            if (file_link_status(entry->path, &info, nullptr) && info.size <= MODULE_SCRIPTS_MAX_BYTES)
                PUSH(files, entry->path);
        }
    }
}

struct script_scope {
    uint32_t first, end;
};
LIST(regions, struct script_scope);
struct script_declarations {
    uint32_t first;
    struct regions visible;
};
MAP(symbols, struct slice, struct script_declarations, slice_order);

struct script {
    struct ts_tokens tokens;
    struct symbols symbols;
    struct slice_u32_map unresolved;
    struct slice_set expected;
    bool *ignored;
    bool *function_body;
    bool typed, foreign, has_function;
};

static bool word(struct ts_tokens t, uint32_t i) {
    return i < t.count && t.at[i].kind == TS_WORD;
}

static bool member(struct ts_tokens t, uint32_t i) {
    return ts_is(t, i - 1, ".") || ts_is(t, i - 1, "?.") || ts_is(t, i - 1, "#");
}

static void ignore(struct script *s, uint32_t first, uint32_t end) {
    for (uint32_t i = first; i < end && i < s->tokens.count; i++)
        s->ignored[i] = true;
}

// Resolution follows declaration collection so a reference can precede its declaration.
static void declare(struct script *s, uint32_t i, struct script_scope scope) {
    if (!word(s->tokens, i))
        return;
    s->ignored[i] = true;
    bool fresh;
    struct script_declarations *d = symbols_entry(&s->symbols, s->tokens.at[i].text, &fresh);
    if (fresh || i < d->first)
        d->first = i;
    PUSH(&d->visible, scope);
}

static uint32_t expression_end(struct ts_tokens t, uint32_t i) {
    uint32_t questions = 0, first = i;
    for (; i < t.count; i = ts_next(t, i)) {
        if (ts_is(t, i, ",") || ts_is(t, i, ";") || ts_is(t, i, ")") || ts_is(t, i, "]")
            || ts_is(t, i, "}"))
            break;
        if (i > first && word(t, i) && !member(t, i)
            && slice_in(t.at[i].text, "const", "let", "var", "export", "return", "if", "for", "while"))
            break;
        if (ts_is(t, i, "?"))
            questions++;
        if (ts_is(t, i, ":")) {
            if (!questions)
                break;
            questions--;
        }
    }
    return i;
}

// Ignore type uses in parameter, variable and return annotations.
static uint32_t annotation(struct script *s, uint32_t first) {
    struct ts_tokens t = s->tokens;
    uint32_t i = first + 1, angles = 0;
    for (; i < t.count; i = ts_next(t, i)) {
        if (!angles && (ts_is(t, i, "=") || ts_is(t, i, "=>") || ts_is(t, i, ";")
                        || ts_is(t, i, ",") || ts_is(t, i, ")") || ts_is(t, i, "}")
                        || (i > first + 1 && ts_is(t, i, "{"))))
            break;
        if (ts_is(t, i, "<"))
            angles++;
        if (angles && ts_is(t, i, ">"))
            angles--;
    }
    ignore(s, first, i);
    return i;
}

static void script_bindings(struct script *s, uint32_t i, uint32_t end, struct script_scope scope,
                            bool object, uint32_t depth) {
    struct ts_tokens t = s->tokens;
    if (depth > 256)
        return;
    while (i < end) {
        if (ts_is(t, i, ",")) {
            i++;
            continue;
        }
        if (ts_is(t, i, "..."))
            i++;
        if (i >= end)
            break;
        if (object && ts_is(t, ts_next(t, i), ":")) {
            if (word(t, i))
                s->ignored[i] = true;
            i = ts_next(t, i) + 1;
        }
        if (i >= end)
            break;
        if (ts_is(t, i, "{") || ts_is(t, i, "[")) {
            script_bindings(s, i + 1, t.at[i].mate, scope, ts_is(t, i, "{"), depth + 1);
        } else if (word(t, i)) {
            declare(s, i, scope);
        } else {
            break;
        }
        i = ts_next(t, i);
        if (s->typed && (ts_is(t, i, "?") || ts_is(t, i, "!")))
            i++;
        if (s->typed && ts_is(t, i, ":"))
            i = annotation(s, i);
        if (ts_is(t, i, "="))
            i = expression_end(t, i + 1);
        if (!ts_is(t, i, ","))
            break;
        i++;
    }
}

static void import_declarations(struct script *s, uint32_t first) {
    struct ts_tokens t = s->tokens;
    struct script_scope root = {0, t.count};
    uint32_t i = first + 1;
    if (ts_is(t, i, "type") && !ts_is(t, i + 1, "from"))
        i++;
    if (word(t, i)) {
        declare(s, i++, root);
        if (ts_is(t, i, ","))
            i++;
    }
    if (ts_is(t, i, "*") && ts_is(t, i + 1, "as")) {
        declare(s, i + 2, root);
        i += 3;
    } else if (ts_is(t, i, "{")) {
        uint32_t end = t.at[i].mate;
        for (i++; i < end; i++) {
            if (ts_is(t, i, ","))
                continue;
            if (ts_is(t, i, "type") && word(t, i + 1) && !ts_is(t, i + 1, "as"))
                i++;
            if (ts_is(t, i + 1, "as"))
                i += 2;
            declare(s, i, root);
        }
        i = end + 1;
    }
    if (ts_is(t, i, "from"))
        i++;
    if (i < t.count && t.at[i].kind == TS_STRING) {
        s->foreign |= slice_starts(t.at[i].text, TEXT("node:"));
        ignore(s, first, i + 1);
    }
}

static void parameters(struct script *s, uint32_t first, uint32_t end, uint32_t body, bool arrow) {
    struct ts_tokens t = s->tokens;
    bool block = ts_is(t, body, "{");
    if (body >= t.count || (!block && !arrow))
        return;
    struct script_scope scope = {first, block ? ts_next(t, body) : expression_end(t, body)};
    if (block)
        s->function_body[body] = true;
    s->has_function = true;
    script_bindings(s, first, end, scope, false, 0);
}

static bool control(struct ts_tokens t, uint32_t i) {
    return word(t, i) && slice_in(t.at[i].text, "if", "for", "while", "switch", "with", "catch");
}

static void parameter_list(struct script *s, uint32_t open) {
    struct ts_tokens t = s->tokens;
    uint32_t close = t.at[open].mate;
    uint32_t body = close + 1;
    if (ts_is(t, open - 1, "catch") && ts_is(t, body, "{")) {
        script_bindings(s, open + 1, close, (struct script_scope){open, ts_next(t, body)}, false, 0);
        return;
    }
    if (control(t, open - 1))
        return;
    if (s->typed && ts_is(t, body, ":")
        && (word(t, open - 1) || ts_is(t, open - 1, "=") || ts_is(t, open - 1, "async")))
        body = annotation(s, body);
    bool arrow = ts_is(t, body, "=>");
    if (!arrow && !ts_is(t, body, "{"))
        return;
    if (!arrow && word(t, open - 1))
        s->ignored[open - 1] = true;
    parameters(s, open + 1, close, body + arrow, arrow);
}

static void type_declaration(struct script *s, uint32_t i) {
    struct ts_tokens t = s->tokens;
    uint32_t end = i + 2;
    if (ts_is(t, i, "interface")) {
        while (end < t.count && !ts_is(t, end, "{"))
            end++;
        if (end < t.count)
            end = ts_next(t, end);
    } else {
        while (end < t.count && !ts_is(t, end, ";") && !ts_is(t, end, "export")
               && !ts_is(t, end, "const") && !ts_is(t, end, "function"))
            end = ts_next(t, end);
    }
    ignore(s, i, end);
}

static void type_arguments(struct script *s, uint32_t open) {
    struct ts_tokens t = s->tokens;
    uint32_t depth = 1;
    for (uint32_t i = open + 1; i < t.count; i = ts_next(t, i)) {
        if (ts_is(t, i, ";") || ts_is(t, i, ")") || ts_is(t, i, "}"))
            return;
        if (ts_is(t, i, "<"))
            depth++;
        if (ts_is(t, i, ">") && !--depth) {
            if (ts_is(t, i + 1, "(") || ts_is(t, i + 1, "{") || ts_is(t, i + 1, "extends"))
                ignore(s, open, i + 1);
            return;
        }
    }
}

static void declarations(struct script *s) {
    struct ts_tokens t = s->tokens;
    struct script_scope block = {0, t.count}, function = block;
    struct frame {
        struct script_scope block, function;
    };
    LIST(frames, struct frame);
    struct frames stack = {};
    for (uint32_t i = 0; i < t.count; i++) {
        if (ts_is(t, i, "{")) {
            PUSH(&stack, {block, function});
            block = (struct script_scope){i, ts_next(t, i)};
            if (s->function_body[i])
                function = block;
        } else if (ts_is(t, i, "}")) {
            if (stack.count) {
                struct frame parent = stack.at[--stack.count];
                block = parent.block;
                function = parent.function;
            }
        } else if (s->ignored[i] || member(t, i)) {
            continue;
        } else if (ts_is(t, i, "import") && !ts_is(t, i + 1, "(") && !ts_is(t, i + 1, ".")) {
            import_declarations(s, i);
        } else if (ts_is(t, i, "export") && ts_is(t, i + 1, "{")) {
            uint32_t end = t.at[i + 1].mate;
            if (ts_is(t, end + 1, "from"))
                ignore(s, i, end + 2);
            else
                for (uint32_t j = i + 2; j < end; j++)
                    if (ts_is(t, j, "as"))
                        ignore(s, j, j + 2);
        } else if (s->typed && (ts_is(t, i, "type") || ts_is(t, i, "interface")) && word(t, i + 1)) {
            type_declaration(s, i);
        } else if (s->typed && ts_is(t, i, "<") && word(t, i + 1)) {
            type_arguments(s, i);
        } else if (s->typed && (ts_is(t, i, "as") || ts_is(t, i, "satisfies"))) {
            annotation(s, i);
        } else if (ts_is(t, i, "function") || ts_is(t, i, "class")) {
            uint32_t id = i + 1 + ts_is(t, i + 1, "*");
            if (word(t, id) && !ts_is(t, id, "extends")) {
                struct script_scope scope = block;
                if (ts_is(t, i - 1, "=") || ts_is(t, i - 1, "(") || ts_is(t, i - 1, ":")
                    || ts_is(t, i - 1, ","))
                    scope = (struct script_scope){i, expression_end(t, id + 1)};
                declare(s, id, scope);
            }
        } else if (ts_is(t, i, "let") || ts_is(t, i, "const") || ts_is(t, i, "var")) {
            struct script_scope scope = ts_is(t, i, "var") ? function : block;
            if (!ts_is(t, i, "var") && ts_is(t, i - 1, "(") && ts_is(t, i - 2, "for")) {
                uint32_t body = ts_next(t, i - 1);
                scope.first = i;
                scope.end = ts_is(t, body, "{") ? ts_next(t, body) : expression_end(t, body);
            }
            script_bindings(s, i + 1, t.count, scope, false, 0);
        } else if (ts_is(t, i, "(")) {
            parameter_list(s, i);
        } else if (ts_is(t, i, "=>") && word(t, i - 1) && !s->ignored[i - 1]) {
            parameters(s, i - 1, i, i + 1, true);
        }
    }
}

static bool keyword(struct ts_tokens t, uint32_t i) {
    struct slice name = t.at[i].text;
    if (slice_in(name, "await", "break", "case", "catch", "class", "const", "continue", "debugger",
                 "default", "delete", "do", "else", "enum", "export", "extends", "false", "finally",
                 "for", "function", "if", "import", "in", "instanceof", "let", "new", "null", "return",
                 "static", "super", "switch", "this", "throw", "true", "try", "typeof", "var", "void",
                 "while", "with", "yield"))
        return true;
    if (slice_is(name, "async"))
        return word(t, i + 1) || ts_is(t, i + 1, "(") || ts_is(t, i + 1, "*");
    if (slice_in(name, "get", "set"))
        return word(t, i + 1) && ts_is(t, i + 2, "(");
    if (slice_is(name, "of"))
        return word(t, i - 1) || ts_is(t, i - 1, "]") || ts_is(t, i - 1, "}");
    return false;
}

static bool resolved(struct script *s, uint32_t i) {
    const struct script_declarations *d = symbols_get(s->symbols, s->tokens.at[i].text);
    if (d) {
        EACH (scope, d->visible)
            if (scope->first <= i && i < scope->end)
                return true;
    }
    return false;
}

static void build_scopes(struct script *s, bool typed) {
    s->typed = typed;
    s->ignored = allocate(s->tokens.count * sizeof(bool));
    s->function_body = allocate(s->tokens.count * sizeof(bool));
    declarations(s);
}

// An exported name can shadow a browser global. A value followed by the
// colon of a conditional expression is still a reference.
bool *ts_unbound_references(struct ts_tokens t) {
    struct script script = {.tokens = t};
    build_scopes(&script, false);
    bool *unbound = allocate(t.count * sizeof *unbound);
    for (uint32_t i = 0; i < t.count; i++) {
        if (!word(t, i) || script.ignored[i] || member(t, i) || keyword(t, i))
            continue;
        if (ts_is(t, i + 1, ":") && (ts_is(t, i - 1, "{") || ts_is(t, i - 1, ",")))
            continue;
        unbound[i] = !resolved(&script, i);
    }
    return unbound;
}

// A namespace binding is visible throughout the module except where another declaration hides it.
bool *ts_outer_references(struct ts_tokens t, bool typed) {
    struct script script = {.tokens = t};
    build_scopes(&script, typed);
    bool *outer = allocate(t.count * sizeof(bool));
    for (uint32_t i = 0; i < t.count; i++) {
        if (!word(t, i) || script.ignored[i] || member(t, i)
            || (ts_is(t, i + 1, ":") && !ts_is(t, i - 1, "?")))
            continue;
        outer[i] = true;
        const struct script_declarations *d = symbols_get(script.symbols, t.at[i].text);
        if (d) {
            EACH (scope, d->visible) {
                if (scope->first && scope->first <= i && i < scope->end) {
                    outer[i] = false;
                    break;
                }
            }
        }
    }
    return outer;
}

static bool read_script(struct script *s, struct slice text, bool typed) {
    if (!ts_lex(text, &s->tokens))
        return false;
    struct ts_tokens t = s->tokens;
    build_scopes(s, typed);
    s->foreign |= slice_contains(text, TEXT("/// <reference"));
    for (uint32_t i = 0; i < t.count; i++) {
        if (!word(t, i) || s->ignored[i])
            continue;
        struct slice name = t.at[i].text;
        if (member(t, i)) {
            if (word(t, i - 2) && slice_in(t.at[i - 2].text, "window", "self", "globalThis"))
                slice_set_add(&s->expected, name);
            continue;
        }
        if (keyword(t, i) || (ts_is(t, i + 1, ":") && !ts_is(t, i - 1, "?"))
            || ts_is(t, i - 1, "break") || ts_is(t, i - 1, "continue"))
            continue;
        if (ts_is(t, i - 1, "typeof") && !ts_is(t, i + 1, ".") && !ts_is(t, i + 1, "?.")
            && !ts_is(t, i + 1, "[") && !ts_is(t, i + 1, "("))
            slice_set_add(&s->expected, name);
        if (!resolved(s, i) && !slice_u32_map_has(s->unresolved, name))
            slice_u32_map_put(&s->unresolved, name, i);
    }
    return true;
}

static bool mistaken(struct slice name) {
    return slice_in(name, "name", "event", "status", "length", "top", "parent", "origin", "closed");
}

static struct slice elsewhere(struct script *s, struct slice name, struct slice text, uint32_t above) {
    const struct script_declarations *d = symbols_get(s->symbols, name);
    if (!d)
        return (struct slice){};
    struct ts_token token = s->tokens.at[d->first];
    uint32_t line = ts_span(text, token.start, token.end).line + above;
    return format(" (the `{}` that line {} declares is out of scope here)", name, line);
}

static void warn(struct compile_error_list *found, struct slice file, struct syntax_span span,
                 struct slice name, struct slice place, struct slice other) {
    struct compile_error warning = {.pass = TEXT("warning"), .span = span, .file = {true, file}};
    if (mistaken(name)) {
        warning.id = TEXT("module-name-global");
        warning.message = format("{}nothing in scope declares `{}`, so this reads the global `{}` of the "
                                 "window or worker{}. Declare or import the `{}` you mean, or write "
                                 "`globalThis.{}` for the global",
                                 place, name, name, other, name, name);
    } else {
        warning.id = TEXT("module-name-undeclared");
        warning.message = format("nothing in scope declares `{}`, and a browser has no global `{}`, so "
                                 "this throws a ReferenceError when it runs{}. Declare or import it, or "
                                 "write `globalThis.{}` if another script defines it",
                                 name, name, other, name);
    }
    PUSH(found, warning);
}

// A worker may evaluate several strings together. Only warn about names which silently
// pick up a global when a declaration in another scope was intended.
static void held_script(struct compile_error_list *found, struct slice file, struct slice text,
                        struct ts_token literal) {
    struct script inner = {};
    if (!read_script(&inner, literal.text, false) || !inner.has_function)
        return;
    struct syntax_span outer = ts_span(text, literal.start, literal.end);
    bool verbatim = literal.kind == TS_TEMPLATE
                    && slice_equal(literal.text, slice_range(text, literal.start + 1, literal.end - 1));
    EACH (use, inner.unresolved) {
        if (!mistaken(use->key))
            continue;
        struct ts_token token = inner.tokens.at[use->value];
        struct syntax_span span = outer;
        struct slice place = {};
        if (verbatim) {
            uint32_t offset = literal.start + 1;
            span = ts_span(text, offset + token.start, offset + token.end);
        } else {
            uint32_t line = ts_span(literal.text, token.start, token.end).line;
            place = format("in line {} of the script that this string holds, ", line);
        }
        struct slice other = elsewhere(&inner, use->key, literal.text, verbatim ? outer.line - 1 : 0);
        warn(found, file, span, use->key, place, other);
    }
}

static void findings(struct compile_error_list *found, struct slice_set globals, struct slice root,
                     struct slice file, struct slice text) {
    struct script script = {};
    bool typed = slice_ends(file, TEXT(".ts")) || slice_ends(file, TEXT(".mts"));
    if (!read_script(&script, text, typed))
        return;
    struct slice_option relative = path_strip_prefix(file, root);
    bool browser = false;
    EACH (part, path_components(relative.some ? relative.value : file))
        if (slice_is(part->text, "web"))
            browser = !script.foreign;
    EACH (use, script.unresolved) {
        struct slice name = use->key;
        if (!mistaken(name)
            && (!browser || slice_set_has(script.expected, name) || slice_set_has(globals, name)))
            continue;
        struct ts_token token = script.tokens.at[use->value];
        warn(found, file, ts_span(text, token.start, token.end), name, (struct slice){},
             elsewhere(&script, name, text, 0));
    }
    EACH (literal, script.tokens)
        if (literal->kind == TS_TEMPLATE
            || (literal->kind == TS_STRING && slice_contains(literal->text, TEXT("\n"))))
            held_script(found, file, text, *literal);
}

struct compile_error_list ts_module_scripts(struct slice root) {
    struct compile_error_list found = {};
    struct slice_list files = {};
    collect(path_join(root, TEXT("modules")), true, &files);
    if (!files.count)
        return found;
    SORT(&files, compare_paths);
    struct slice_set globals = {};
    struct slice names = {browser_globals, sizeof browser_globals};
    EACH (name, slice_split_whitespace(names))
        slice_set_add(&globals, *name);
    EACH (file, files) {
        struct slice text;
        if (file_read_text(*file, &text, nullptr))
            findings(&found, globals, root, *file, text);
    }
    return found;
}
#endif
