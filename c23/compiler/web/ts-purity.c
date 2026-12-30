// web/src/app_data_esm.rs
#include "ts-purity.h"
#if CONTRACT_TS_IMPORTS

struct esm_checks {
    struct ts_tokens t;
    struct slice_set known;
    struct slice_set *exports;
    struct web_ts_grants *grants;
    struct slice *error;
    bool entry;
};

static bool refuse(struct esm_checks *c, struct slice reason) {
    *c->error = reason;
    return false;
}

static bool word(struct ts_tokens t, uint32_t i) {
    return i < t.count && t.at[i].kind == TS_WORD;
}

static bool member(struct ts_tokens t, uint32_t i) {
    return ts_is(t, i - 1, ".") || ts_is(t, i - 1, "?.");
}

static bool literal(struct ts_tokens t, uint32_t i) {
    return i < t.count && (t.at[i].kind == TS_STRING || t.at[i].kind == TS_TEMPLATE);
}

static bool atom(struct ts_tokens t, uint32_t i) {
    return word(t, i) || literal(t, i) || ts_is(t, i, "]") || ts_is(t, i, ")") || ts_is(t, i, "}") ||
           (i < t.count && (t.at[i].kind == TS_NUMBER || t.at[i].kind == TS_REGEX));
}

static uint32_t until(struct ts_tokens t, uint32_t at, uint32_t end, const char *token) {
    while (at < end && !ts_is(t, at, token))
        at = ts_next(t, at);
    return at;
}

static void inner(struct ts_tokens t, uint32_t *first, uint32_t *after) {
    while (*first < *after && ts_is(t, *first, "(") && ts_next(t, *first) == *after) {
        ++*first;
        --*after;
    }
}

static bool pure(struct esm_checks *c, uint32_t first, uint32_t end, uint32_t depth);

static bool frozen(struct esm_checks *c, uint32_t first, uint32_t end, uint32_t depth) {
    struct ts_tokens t = c->t;
    inner(t, &first, &end);
    bool object = ts_is(t, first, "{");
    if ((!object && !ts_is(t, first, "[")) || ts_next(t, first) != end)
        return pure(c, first, end, depth);
    for (uint32_t i = first + 1; i < end - 1;) {
        uint32_t comma = until(t, i, end - 1, ",");
        if (ts_is(t, i, "..."))
            return refuse(c, TEXT("spread inside top-level Object.freeze literal is forbidden in app.ts"));
        if (object) {
            if (ts_is(t, i, "["))
                return refuse(c, TEXT("computed key inside top-level Object.freeze literal is forbidden in app.ts"));
            if ((ts_is(t, i, "get") || ts_is(t, i, "set")) && word(t, i + 1))
                return refuse(c, TEXT("accessors inside top-level Object.freeze literal are forbidden in app.ts"));
            if (ts_is(t, i + 1, ":"))
                i += 2;
            else if (ts_is(t, i + 1, "("))
                i = comma;
        }
        if (i != comma)
            TRY(pure(c, i, comma, depth));
        i = comma + 1;
    }
    return true;
}

static bool stateful(struct esm_checks *c) {
    return refuse(c, TEXT("top-level mutable or stateful initializer is forbidden in app.ts; "
                          "use primitives, pure functions, or Object.freeze(...) literals"));
}

static bool pure(struct esm_checks *c, uint32_t first, uint32_t end, uint32_t depth) {
    struct ts_tokens t = c->t;
    if (depth >= 128 || first >= end)
        return refuse(c, TEXT("Invalid or deeply nested constant in app.ts"));
    inner(t, &first, &end);
    uint32_t param = first + ts_is(t, first, "async");
    if (param < end && (ts_is(t, param, "function") || ts_is(t, ts_next(t, param), "=>")))
        return true;
    for (uint32_t i = first; i < end; i = ts_next(t, i)) {
        if (ts_is(t, i, "Object") && ts_is(t, i + 1, ".") && ts_is(t, i + 2, "freeze") &&
            ts_is(t, i + 3, "(")) {
            uint32_t close = t.at[i + 3].mate;
            uint32_t comma = until(t, i + 4, close, ",");
            if (comma < close && comma + 1 != close)
                return stateful(c);
            TRY(frozen(c, i + 4, comma, depth + 1));
            i = close;
            continue;
        }
        if (ts_is(t, i, "`")) {
            for (uint32_t k = i + 1; k < t.at[i].mate; k = ts_next(t, k))
                if (ts_is(t, k, "{"))
                    TRY(pure(c, k + 1, t.at[k].mate, depth + 1));
        } else if (ts_is(t, i, "(")) {
            if (i > first && atom(t, i - 1) && !ts_is(t, i - 1, "typeof") && !ts_is(t, i - 1, "void"))
                return stateful(c);
            TRY(pure(c, i + 1, t.at[i].mate, depth + 1));
        } else if (ts_is(t, i, "[") || ts_is(t, i, "{") || ts_is(t, i, ".") || ts_is(t, i, "?.") ||
                   ts_is(t, i, "&&") || ts_is(t, i, "||") || ts_is(t, i, "??") || ts_is(t, i, "++") ||
                   ts_is(t, i, "--") || ts_is(t, i, "=") || ts_is(t, i, ",")) {
            if (ts_is(t, end - 1, ")"))
                return stateful(c);
            if (ts_is(t, i, ".") && i > first && i + 1 < end &&
                t.at[i - 1].kind == TS_NUMBER && t.at[i + 1].kind == TS_NUMBER)
                continue;
            return refuse(c, TEXT("top-level mutable collection/object is forbidden in app.ts; "
                                  "wrap constant literals in Object.freeze(...) or construct them inside functions"));
        } else if (word(t, i) && !slice_in(t.at[i].text, "true", "false", "null", "undefined",
                                          "typeof", "void", "delete", "in", "instanceof")) {
            struct slice name = t.at[i].text;
            if (ts_is(t, i + 1, "("))
                return stateful(c);
            if (!slice_set_has(c->known, name))
                return refuse(c, format("a top-level const in app.ts reads `{}`, which is not a const declared "
                                        "above it in this file; declare it above, or compute the value inside "
                                        "a function", name));
        }
    }
    return true;
}

static bool grants(struct esm_checks *c) {
    struct ts_tokens t = c->t;
    struct slice_slice_map constants = {};
    for (uint32_t i = 0; i < t.count; i = ts_next(t, i)) {
        if (!ts_is(t, i, "const") && !ts_is(t, i, "let") && !ts_is(t, i, "var"))
            continue;
        uint32_t end = until(t, i + 1, t.count, ";");
        for (uint32_t id = i + 1; id < end;) {
            uint32_t comma = until(t, id, end, ",");
            bool seeded = ts_is(t, i - 1, "export") && ts_is(t, id, "grants");
            struct slice value;
            bool fixed = ts_is(t, i, "const") && word(t, id) && ts_is(t, id + 1, "=") &&
                         ts_constant_grants(t, id + 2, comma, constants, seeded, &value);
            if (seeded) {
                if (id != i + 1 || comma != end || !fixed)
                    return refuse(c, TEXT("declare grants as a standalone export const grants = '…'. "
                                          "A build reads its value from strings, joined with a template, "
                                          "`+` or `['…', '…'].join('\\n')`, and from string constants declared "
                                          "above it in the same file. It does not call other functions or read other files."));
                EACH (raw, slice_lines(value)) {
                    struct slice line = slice_trim(*raw);
                    if (slice_is(line, "clock"))
                        c->grants->clock = true;
                    else if (slice_is(line, "crypto.random"))
                        c->grants->crypto_random = true;
                    else if (slice_is(line, "timers"))
                        return refuse(c, TEXT("The `timers` grant is unavailable in stateless app calls. "
                                              "Remove `timers` and replace `setTimeout` with `after(ms, action)` "
                                              "in a Contract task."));
                    else if (slice_is(line, "sqlite.open") || slice_starts(line, TEXT("sqlite.open ")))
                        return refuse(c, TEXT("Named TypeScript sources receive only their Contract arguments "
                                              "and have no SQLite provider. Remove `sqlite.open` from `grants`."));
                }
                return true;
            }
            if (fixed)
                slice_slice_map_put(&constants, t.at[id].text, value);
            id = comma + 1;
        }
        i = end;
    }
    return true;
}

static bool declarations(struct esm_checks *c) {
    struct ts_tokens t = c->t;
    for (uint32_t i = 0; i < t.count;) {
        bool exported = ts_is(t, i, "export");
        if (exported)
            i++;
        if (ts_is(t, i, "import") || (exported && ts_is(t, i, "{"))) {
            bool importing = !exported;
            uint32_t open = i + importing;
            if (!ts_is(t, open, "{"))
                return refuse(c, TEXT("app.ts needs a named import"));
            uint32_t end = t.at[open].mate;
            for (uint32_t j = open + 1; j < end;) {
                uint32_t comma = until(t, j, end, ",");
                if (!importing && j < comma)
                    slice_set_add(c->exports, t.at[comma - 1].text);
                j = comma + 1;
            }
            i = until(t, end + 1, t.count, ";");
        } else if (ts_is(t, i, "const")) {
            uint32_t end = until(t, i + 1, t.count, ";");
            for (uint32_t id = i + 1; id < end;) {
                uint32_t comma = until(t, id, end, ",");
                uint32_t equals = ts_next(t, id);
                if (!ts_is(t, equals, "="))
                    return refuse(c, TEXT("top-level const in app.ts needs an initializer"));
                bool seeded = c->entry && exported && ts_is(t, id, "grants");
                if (!seeded)
                    TRY(pure(c, equals + 1, comma, 0));
                if (word(t, id)) {
                    slice_set_add(&c->known, t.at[id].text);
                    if (exported)
                        slice_set_add(c->exports, t.at[id].text);
                }
                id = comma + 1;
            }
            i = end;
        } else if (ts_is(t, i, "let") || ts_is(t, i, "var")) {
            return refuse(c, TEXT("top-level mutable state (`let`/`var`) is forbidden in app.ts"));
        } else if (ts_is(t, i, "function") || ts_is(t, i, "class") ||
                   (ts_is(t, i, "async") && ts_is(t, i + 1, "function"))) {
            i += ts_is(t, i, "async");
            uint32_t id = i + 1 + ts_is(t, i + 1, "*");
            if (!word(t, id))
                return refuse(c, TEXT("app.ts must use named exports matching Contract resources"));
            if (exported && ts_is(t, i, "function"))
                slice_set_add(c->exports, t.at[id].text);
            uint32_t body = until(t, id + 1, t.count, "{");
            if (body == t.count)
                return refuse(c, TEXT("invalid app.ts function body"));
            i = ts_next(t, body);
        } else if (!ts_is(t, i, ";")) {
            return refuse(c, TEXT("top-level executable statements are forbidden in pure app.ts modules"));
        }
        if (ts_is(t, i, ";"))
            ++i;
    }
    return true;
}

static bool forbidden_global(struct slice name) {
    return slice_in(name, "__exactNativeCall", "Date", "localStorage", "sessionStorage", "indexedDB",
                    "fetch", "XMLHttpRequest", "WebSocket", "EventSource", "navigator", "window",
                    "document", "location", "history", "performance", "crypto", "eval", "Function",
                    "setTimeout", "setInterval", "requestAnimationFrame", "queueMicrotask", "Worker",
                    "SharedWorker", "BroadcastChannel", "process", "Bun", "Deno", "require", "globalThis",
                    "self", "top", "parent", "frames");
}

static bool forbidden_key(struct slice name) {
    return slice_in(name, "constructor", "__proto__", "prototype", "__defineGetter__", "__defineSetter__",
                    "__lookupGetter__", "__lookupSetter__");
}

static bool restricted(struct ts_tokens t, uint32_t i) {
    return word(t, i) && slice_in(t.at[i].text, "Math", "Object", "Reflect") && !member(t, i);
}

static bool allowed(struct esm_checks *c, uint32_t i, bool function) {
    struct ts_tokens t = c->t;
    if (!function)
        return false;
    if (ts_is(t, i, "Date") && ts_is(t, i - 1, "new") && ts_is(t, i + 1, "("))
        return c->grants->clock;
    if (!ts_is(t, i + 1, ".") || !ts_is(t, i + 3, "("))
        return false;
    if (ts_is(t, i, "Date"))
        return ts_is(t, i + 2, "UTC") || ts_is(t, i + 2, "parse") ||
               (c->grants->clock && ts_is(t, i + 2, "now"));
    return ts_is(t, i, "crypto") && ts_is(t, i + 2, "randomUUID") && c->grants->crypto_random;
}

static uint32_t operand(struct ts_tokens t, uint32_t end) {
    if (!end)
        return NONE;
    uint32_t i = end - 1;
    if (ts_is(t, i, ")") || ts_is(t, i, "]") || ts_is(t, i, "}"))
        i = t.at[i].mate;
    inner(t, &i, &end);
    return i;
}

static bool static_string(struct ts_tokens t, uint32_t start, uint32_t end,
                          struct builder *text, uint32_t depth) {
    if (depth > 128 || start >= end)
        return false;
    inner(t, &start, &end);
    for (uint32_t i = start; i < end;) {
        if (literal(t, i))
            put(text, t.at[i].text);
        else if (ts_is(t, i, "("))
            TRY(static_string(t, i + 1, t.at[i].mate, text, depth + 1));
        else
            return false;
        i = ts_next(t, i);
        if (i != end && !ts_is(t, i++, "+"))
            return false;
    }
    return true;
}

static bool indexed(struct esm_checks *c, uint32_t open, uint32_t before) {
    struct ts_tokens t = c->t;
    uint32_t close = t.at[open].mate;
    uint32_t object = operand(t, before);
    if (restricted(t, object))
        return refuse(c, TEXT("computed member access on `Math`/`Object`/`Reflect` is forbidden in app.ts"));
    struct builder text = {};
    if (static_string(t, open + 1, close, &text, 0)) {
        struct slice key = built(&text);
        if (forbidden_key(key) || slice_is(key, "random"))
            return refuse(c, format("app.ts cannot access property `{}`", key));
    } else if (ts_is(t, before - 1, "]") || ts_is(t, object, "{") || ts_is(t, object, "function") ||
               (ts_is(t, before - 1, ")") && ts_is(t, object, "(") && ts_is(t, ts_next(t, object), "=>"))) {
        return refuse(c, TEXT("app.ts cannot index an object literal, a function or the result of another "
                              "computed access, as in `rows[i][j]`; for an array, use `rows.at(i)`"));
    }
    uint32_t next = close + 1;
    while (ts_is(t, next, ")") && t.at[next].mate < object && !atom(t, t.at[next].mate - 1))
        ++next;
    next += ts_is(t, next, "?.");
    if (ts_is(t, next, "(")) {
        if (ts_is(t, object - 1, "new"))
            return refuse(c, TEXT("constructing via a computed member expression is forbidden in app.ts"));
        return refuse(c, TEXT("calling a computed member expression is forbidden in app.ts"));
    }
    return true;
}

static bool pattern(struct esm_checks *c, uint32_t open, bool math) {
    struct ts_tokens t = c->t;
    uint32_t end = t.at[open].mate;
    for (uint32_t i = open + 1; i < end;) {
        if (ts_is(t, i, "["))
            return refuse(c, TEXT("computed destructuring key is forbidden in app.ts"));
        struct slice name = t.at[i].text;
        if (forbidden_key(name))
            return refuse(c, format("app.ts cannot destructure property `{}`", name));
        if (math && slice_is(name, "random"))
            return refuse(c, TEXT("app.ts cannot access `Math.random`"));
        i = until(t, i, end, ",") + 1;
    }
    return true;
}

static bool can_index(struct ts_tokens t, uint32_t i) {
    if (!atom(t, i))
        return false;
    return !word(t, i) || !slice_in(t.at[i].text, "return", "let", "var", "const", "case", "throw",
                                    "yield", "of", "in", "await", "typeof", "else", "void");
}

static bool inspect(struct esm_checks *c) {
    struct ts_tokens t = c->t;
    bool *unbound = ts_unbound_references(t);
    uint32_t inside = 0;
    for (uint32_t i = 0; i < t.count; ++i) {
        if (ts_is(t, i, "=>") && i + 1 < t.count) {
            uint32_t end = i + 1;
            if (ts_is(t, end, "{")) {
                end = ts_next(t, end);
            } else {
                while (end < t.count && !ts_is(t, end, ",") && !ts_is(t, end, ";") &&
                       !ts_is(t, end, ")") && !ts_is(t, end, "}") && !ts_is(t, end, "]"))
                    end = ts_next(t, end);
            }
            if (end > inside)
                inside = end;
        }
        if (ts_is(t, i, "(") && ts_is(t, ts_next(t, i), "{") &&
            !(word(t, i - 1) && slice_in(t.at[i - 1].text, "if", "with", "while", "switch", "catch", "for"))) {
            uint32_t end = ts_next(t, ts_next(t, i));
            if (end > inside)
                inside = end;
        }
        struct slice name = t.at[i].text;
        if (unbound[i] && forbidden_global(name) && !allowed(c, i, i < inside))
            return refuse(c, format("app.ts references forbidden global `{}`", name));
        if (word(t, i) && member(t, i)) {
            uint32_t object = operand(t, i - 1);
            if (ts_is(t, object, "Math") && slice_is(name, "random"))
                return refuse(c, TEXT("app.ts cannot call `Math.random`"));
            if ((ts_is(t, object, "Object") || ts_is(t, object, "Reflect")) &&
                slice_in(name, "getPrototypeOf", "setPrototypeOf", "getOwnPropertyDescriptor",
                         "getOwnPropertyDescriptors", "defineProperty", "defineProperties"))
                return refuse(c, format("app.ts cannot access prototype/descriptor helper `{}`", name));
            if (forbidden_key(name))
                return refuse(c, format("app.ts cannot access property `{}`", name));
        }
        if (ts_is(t, i, "[") && i) {
            uint32_t before = i - ts_is(t, i - 1, "?.");
            if (can_index(t, before - 1))
                TRY(indexed(c, i, before));
        }
        if (ts_is(t, i, "{")) {
            uint32_t next = ts_next(t, i);
            bool equals = ts_is(t, next, "=");
            if (equals || ts_is(t, i - 1, "const") || ts_is(t, i - 1, "let") || ts_is(t, i - 1, "var") ||
                ((ts_is(t, i - 1, "(") || ts_is(t, i - 1, ",")) && ts_is(t, next, ")") &&
                 (ts_is(t, next + 1, "=>") || ts_is(t, next + 1, "{"))))
                TRY(pattern(c, i, equals && ts_is(t, next + 1, "Math")));
        }
        if (restricted(t, i) && !ts_is(t, i + 1, ".") && !ts_is(t, i + 1, "?.")) {
            if (ts_is(t, i - 1, "=") && !ts_is(t, i - 2, "}"))
                return refuse(c, TEXT("aliasing `Math`, `Object`, or `Reflect` is forbidden in app.ts"));
            if ((ts_is(t, i - 1, "(") || ts_is(t, i - 1, ",")) &&
                (ts_is(t, i + 1, ")") || ts_is(t, i + 1, ",")))
                return refuse(c, TEXT("passing `Math`, `Object`, or `Reflect` as an argument is forbidden in app.ts"));
        }
        if (ts_is(t, i, "with") && !member(t, i) && ts_is(t, i + 1, "("))
            return refuse(c, TEXT("`with` statement is forbidden in app.ts"));
        if (ts_is(t, i, "import") && !member(t, i) && ts_is(t, i + 1, "("))
            return refuse(c, TEXT("dynamic import is forbidden in app.ts"));
    }
    return true;
}

bool web_ts_admit(struct ts_tokens t, bool entry, struct web_ts_grants *capabilities,
                  struct slice_set *exports, struct slice *error) {
    struct esm_checks checks = {.t = t, .entry = entry, .grants = capabilities,
                                .exports = exports, .error = error};
    if (entry)
        TRY(grants(&checks));
    TRY(declarations(&checks));
    return inspect(&checks);
}
#endif
