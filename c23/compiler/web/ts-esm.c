// web/src/app_data_esm.rs
#include "ts-esm.h"
#include "ts-purity.h"
#include "local-modules.h"

#if CONTRACT_TS_IMPORTS
struct esm_edit {
    uint32_t after;
    struct slice replacement;
};

struct esm_module {
    struct slice source;
    struct ts_tokens tokens;
    struct esm_edit *edits;
    bool types_only;
    web_ts_link link;
    void *context;
    struct slice *error;
};

static bool refuse(struct esm_module *m, struct slice message) {
    *m->error = message;
    return false;
}

static bool word(struct ts_tokens t, uint32_t i) {
    return i < t.count && t.at[i].kind == TS_WORD;
}

static void erase(struct esm_module *m, uint32_t first, uint32_t after) {
    if (first < after && after <= m->tokens.count && m->edits[first].after < after)
        m->edits[first] = (struct esm_edit){.after = after};
}

static struct slice apply_edits(const struct esm_module *m) {
    struct builder out = {};
    uint32_t at = 0;
    for (uint32_t i = 0; i < m->tokens.count; i++) {
        struct esm_edit edit = m->edits[i];
        if (!edit.after)
            continue;
        put(&out, slice_range(m->source, at, m->tokens.at[i].start));
        put(&out, edit.replacement);
        i = edit.after - 1;
        at = m->tokens.at[i].end;
    }
    put(&out, slice_from(m->source, at));
    return built(&out);
}

static bool type_link(struct esm_module *m, struct slice specifier) {
    if (!slice_starts(specifier, TEXT("./")) && !slice_starts(specifier, TEXT("../")))
        return true;
    struct slice ignored = {};
    struct web_ts_import item = {.specifier = specifier, .types_only = true};
    return m->link(m->context, item, &ignored, m->error);
}

static uint32_t terminated(struct ts_tokens t, uint32_t end) {
    return end + ts_is(t, end, ";");
}

static bool esm_named(struct esm_module *m, uint32_t start, bool importing) {
    struct ts_tokens t = m->tokens;
    uint32_t i = start + 1;
    bool types = m->types_only || ts_is(t, i, "type");
    if (ts_is(t, i, "type"))
        ++i;
    if (types && importing && !ts_is(t, i, "{")) {
        while (i < t.count && t.at[i].kind != TS_STRING && !ts_is(t, i, ";"))
            i = ts_next(t, i);
        if (i >= t.count || t.at[i].kind != TS_STRING)
            return refuse(m, TEXT("invalid module path"));
        TRY(type_link(m, t.at[i].text));
        erase(m, start, terminated(t, i + 1));
        return true;
    }
    if (!ts_is(t, i, "{"))
        return refuse(m, TEXT("app.ts needs a named import"));
    uint32_t close = t.at[i].mate;
    uint32_t next = close + 1;
    bool mixed = types;
    struct slice_list bindings = {};
    struct web_ts_import item = {};
    if (!importing && ts_is(t, next, "from")) {
        if (!m->types_only)
            return refuse(m, TEXT("app.ts re-exports are not admitted in static web ESM"));
        if (next + 1 < t.count && t.at[next + 1].kind == TS_STRING)
            return type_link(m, t.at[next + 1].text);
        return false;
    }
    if (importing) {
        if (!ts_is(t, next, "from") || next + 1 >= t.count || t.at[next + 1].kind != TS_STRING)
            return refuse(m, TEXT("app.ts needs a named import"));
        item.specifier = t.at[next + 1].text;
        next += 2;
        if (ts_is(t, next, "with") || ts_is(t, next, "assert"))
            return refuse(m, TEXT("app.ts requires ordinary named TypeScript imports"));
        if (!types && i + 1 == close)
            return refuse(m, TEXT("app.ts needs a named import"));
    }
    for (++i; i < close;) {
        uint32_t first = i;
        while (i < close && !ts_is(t, i, ","))
            ++i;
        if (first == i)
            return refuse(m, TEXT("Invalid named binding in app.ts"));
        if (types || (ts_is(t, first, "type") && i > first + 1 && !ts_is(t, first + 1, "as"))) {
            mixed = true;
        } else {
            PUSH(&item.names, t.at[first].text);
            if (importing) {
                PUSH(&bindings, slice_range(m->source, t.at[first].start, t.at[i - 1].end));
            } else {
                struct slice local = t.at[first].text, name = t.at[i - 1].text;
                PUSH(&bindings, slice_equal(local, name) ? local : format("{} as {}", local, name));
            }
        }
        ++i;
    }
    struct slice text = {};
    if (importing) {
        if (item.names.count) {
            struct slice path = {};
            TRY(m->link(m->context, item, &path, m->error));
            text = format("import {{{}}} from {};", slice_join(bindings, TEXT(",")),
                          json_print(json_text(path)));
        } else {
            TRY(type_link(m, item.specifier));
        }
    } else if (!mixed) {
        return true;
    } else if (bindings.count) {
        text = format("export {{{}}};", slice_join(bindings, TEXT(",")));
    }
    m->edits[start] = (struct esm_edit){terminated(t, next), text};
    return true;
}

static bool imports(struct esm_module *m) {
    struct ts_tokens t = m->tokens;
    for (uint32_t i = 0; i < t.count; i++) {
        if (!ts_is(t, i, "import") || ts_is(t, i - 1, ".") || ts_is(t, i - 1, "?."))
            continue;
        if (ts_is(t, i + 1, ".") && !m->types_only)
            return refuse(m, TEXT("app.ts reads `import.meta`; add \"modules\": [\"app-sources\"] to app.json, "
                                  "which runs app.ts in the page"));
        if (ts_is(t, i + 1, "(") && i + 2 < t.count && t.at[i + 2].kind == TS_STRING)
            TRY(type_link(m, t.at[i + 2].text));
    }
    for (uint32_t i = 0; i < t.count; i = ts_next(t, i)) {
        if (ts_is(t, i, "import") && !ts_is(t, i + 1, "(") && !ts_is(t, i + 1, ".")) {
            TRY(esm_named(m, i, true));
        } else if (ts_is(t, i, "export")) {
            uint32_t at = i + 1 + ts_is(t, i + 1, "type");
            if (ts_is(t, at, "{"))
                TRY(esm_named(m, i, false));
            else if (!m->types_only && ts_is(t, at, "*"))
                return refuse(m, TEXT("app.ts re-exports are not admitted in static web ESM"));
            else if (!m->types_only && ts_is(t, at, "default"))
                return refuse(m, TEXT("app.ts must use named exports matching Contract resources"));
        }
    }
    return true;
}

// Type arguments nest without lexical delimiter pairs. A comparison operator
// in ordinary code is left intact unless a closed list introduces a call.
static uint32_t angles(struct ts_tokens t, uint32_t i) {
    uint32_t depth = 0;
    for (; i < t.count; i = ts_next(t, i)) {
        if (ts_is(t, i, "<"))
            depth++;
        else if (ts_is(t, i, ">") && depth && !--depth)
            return i + 1;
        else if (ts_is(t, i, ";") || ts_is(t, i, ")") || ts_is(t, i, "}"))
            break;
    }
    return NONE;
}

static uint32_t type_end(struct ts_tokens t, uint32_t i) {
    bool atom = true;
    uint32_t first = i;
    while (i < t.count) {
        if (ts_is(t, i, "<")) {
            uint32_t after = angles(t, i);
            if (after == NONE)
                break;
            i = after;
            continue;
        }
        if (ts_is(t, i, "|") || ts_is(t, i, "&") || ts_is(t, i, ".") || ts_is(t, i, "is") ||
            ts_is(t, i, "keyof") || ts_is(t, i, "readonly") || ts_is(t, i, "typeof") ||
            (ts_is(t, i, "=>") && ts_is(t, first, "("))) {
            atom = true;
        } else if (ts_is(t, i, "[") || (atom && (ts_is(t, i, "{") || ts_is(t, i, "("))) ||
                   (ts_is(t, i, "(") && ts_is(t, i - 1, "import"))) {
            atom = false;
        } else if (atom && (word(t, i) || t.at[i].kind == TS_STRING || t.at[i].kind == TS_NUMBER ||
                            t.at[i].kind == TS_TEMPLATE || ts_is(t, i, "`"))) {
            atom = false;
        } else {
            break;
        }
        i = ts_next(t, i);
    }
    return i;
}

static void parameters(struct esm_module *m, uint32_t open) {
    struct ts_tokens t = m->tokens;
    uint32_t end = t.at[open].mate;
    uint32_t body = end + 1;
    if (ts_is(t, body, ":"))
        body = type_end(t, body + 1);
    if (!ts_is(t, body, "{") && !ts_is(t, body, "=>"))
        return;
    if (word(t, open - 1) && slice_in(t.at[open - 1].text, "for", "if", "switch", "while", "with"))
        return;
    erase(m, end + 1, body);
    for (uint32_t i = open + 1; i < end;) {
        if (ts_is(t, i, "..."))
            ++i;
        if (i >= end)
            break;
        i = ts_next(t, i);
        if (ts_is(t, i, "?")) {
            erase(m, i, i + 1);
            ++i;
        }
        if (ts_is(t, i, ":")) {
            uint32_t after = type_end(t, i + 1);
            erase(m, i, after);
            i = after;
        }
        while (i < end && !ts_is(t, i, ","))
            i = ts_next(t, i);
        ++i;
    }
}

static void strip(struct esm_module *m) {
    struct ts_tokens t = m->tokens;
    for (uint32_t i = 0; i < t.count; ++i) {
        if (m->edits[i].after) {
            i = m->edits[i].after - 1;
            continue;
        }
        if (ts_is(t, i - 1, ".") || ts_is(t, i - 1, "?."))
            continue;
        if ((ts_is(t, i, "type") || ts_is(t, i, "interface")) && word(t, i + 1)) {
            uint32_t at = i + 2;
            if (ts_is(t, at, "<"))
                at = angles(t, at);
            if (at >= t.count)
                continue;
            if (ts_is(t, i, "interface")) {
                while (at < t.count && !ts_is(t, at, "{"))
                    at = ts_next(t, at);
                if (at >= t.count)
                    continue;
                at = ts_next(t, at);
            } else {
                if (!ts_is(t, at, "="))
                    continue;
                at = type_end(t, at + 1);
            }
            erase(m, i - ts_is(t, i - 1, "export"), terminated(t, at));
            i = at - 1;
        } else if (ts_is(t, i, "(")) {
            parameters(m, i);
        } else if (ts_is(t, i, "const") || ts_is(t, i, "let") || ts_is(t, i, "var")) {
            if (i + 1 < t.count) {
                uint32_t colon = ts_next(t, i + 1);
                if (ts_is(t, colon, ":"))
                    erase(m, colon, type_end(t, colon + 1));
            }
        } else if (ts_is(t, i, "as") || ts_is(t, i, "satisfies")) {
            if (i && !ts_is(t, i + 1, ":") && !ts_is(t, i + 1, ","))
                erase(m, i, type_end(t, i + 1));
        } else if (ts_is(t, i, "!")) {
            if ((word(t, i - 1) && !slice_in(t.at[i - 1].text, "return", "throw", "typeof", "void")) ||
                ts_is(t, i - 1, ")") || ts_is(t, i - 1, "]"))
                erase(m, i, i + 1);
        } else if (ts_is(t, i, "<")) {
            uint32_t after = angles(t, i);
            if (after != NONE && (ts_is(t, after, "(") || ts_is(t, i - 1, "=") || ts_is(t, i - 1, "return")))
                erase(m, i, after);
        }
    }
}

// Parse both versions with the project's TypeScript tool. The parser sees a
// single input on stdin and cannot load or run any of the module's imports.
static bool esm_parse(struct slice executable, struct slice input, bool typed, struct slice *out,
                  struct slice *error) {
    struct process command = {.input = {true, input}, .output = PROCESS_CAPTURED, .errors = PROCESS_CAPTURED};
    command.words = TEXTS(executable, typed ? TEXT("--loader=ts") : TEXT("--loader=js"),
                          TEXT("--target=esnext"), TEXT("--charset=utf8"), TEXT("--log-level=error"),
                          TEXT("--tree-shaking=false"), TEXT("--ignore-annotations"),
                          TEXT("--tsconfig-raw={\"compilerOptions\":{\"verbatimModuleSyntax\":true}}"));
    struct process_result result;
    struct file_error io;
    if (!process_run(&command, &result, &io)) {
        *error = format("Cannot start {}: {}", executable, io.text);
        return false;
    }
    if (result.code != 0) {
        *error = format("app.ts failed to parse: {}", slice_trim(result.errors));
        return false;
    }
    *out = result.output;
    return true;
}

bool web_ts_transpile(struct slice source, bool entry, bool type_only, struct web_ts_grants *grants,
                      web_ts_link link, void *context, struct slice *js, struct slice_set *exports,
                      struct slice *error) {
    struct esm_module m = {.source = source, .types_only = type_only, .context = context, .link = link,
                           .error = error};
    if (!ts_lex(source, &m.tokens))
        return refuse(&m, TEXT("app.ts failed to parse"));
    m.edits = allocate(m.tokens.count * sizeof *m.edits);
    TRY(imports(&m));
    struct slice tool, parsed;
    TRY(web_bundler_path(&tool, error));
    TRY(esm_parse(tool, type_only ? source : apply_edits(&m), true, &parsed, error));
    if (type_only) {
        *js = (struct slice){};
        return true;
    }
    // Keep the original trivia and line breaks when the range edits give
    // the same JavaScript as the parser, including automatic semicolons.
    strip(&m);
    struct slice stripped = apply_edits(&m), checked, problem;
    if (esm_parse(tool, stripped, false, &checked, &problem) && slice_equal(checked, parsed))
        *js = stripped;
    else
        *js = parsed;
    struct ts_tokens tokens;
    if (!ts_lex(parsed, &tokens))
        return refuse(&m, TEXT("transpiled app.ts is not valid ESM"));
    return web_ts_admit(tokens, entry, grants, exports, error);
}
#else
bool web_ts_transpile(struct slice, bool, bool, struct web_ts_grants *, web_ts_link, void *,
                      struct slice *, struct slice_set *, struct slice *error) {
    *error = TEXT("Enable TypeScript imports to publish app.ts");
    return false;
}
#endif
