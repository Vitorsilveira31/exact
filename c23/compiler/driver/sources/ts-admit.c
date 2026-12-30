// js/admit/src/secrets.rs and contract/cli/src/sources/data.rs (LLP 1172.009.000 D2).
#include "ts-admit.h"
#if CONTRACT_TS_IMPORTS
#include "../../grants/grants.h"

static struct compile_error_option refuse(const struct ts_module *source, struct syntax_span span,
                                          struct slice id, struct slice message) {
    struct compile_error error = helpers_name_error(id, message, span);
    error.file = (struct slice_option){true, source->file};
    return (struct compile_error_option){true, error};
}

static bool auth_name(const struct secret_reservations *reserved, struct slice name) {
    return reserved->auth.some && slice_equal(name, reserved->auth.value);
}

static bool eligible(struct secret_reservations *reserved, struct slice_list lines,
                     const struct loader *loader, const struct manifest *manifest, struct slice *error) {
    if (manifest) {
        struct json auth = json_member(&manifest->json, TEXT("auth"));
        struct json secret = json_member(&auth, TEXT("secret"));
        if (secret.kind == JSON_STRING)
            reserved->auth = (struct slice_option){true, secret.string};
    }
    EACH (unit, loader->units) {
        EACH (source, unit->file.sources) {
            EACH (row, fetches_header_secrets(source))
                slice_set_add(&reserved->headers, row->first);
        }
    }
    struct slice_set names = {};
    EACH (line, lines) {
        struct slice_list words = slice_split_whitespace(*line);
        bool hold = words.count && slice_is(words.at[0], "secret.hold");
        if (hold) {
            TRY(process_validate(*line, error));
        } else {
            struct grant_set grants = {};
            TRY(grant_set_parse(*line, &grants, error));
        }
        if (words.count < 2) {
            *error = TEXT("Give each secret grant a name.");
            return false;
        }
        struct slice name = words.at[1];
        if (!slice_set_add(&names, name)) {
            *error = format("Declare only one secret grant for `{}`.", name);
            return false;
        }
        if (auth_name(reserved, name) || slice_set_has(reserved->headers, name))
            continue;
        if (!slice_is(words.at[0], "secret.keep")) {
            slice_set_add(&reserved->held, name);
            continue;
        }
        slice_set_add(&reserved->kept, name);
        if (words.count > 2 && !reserved->policy.length) {
            reserved->policy_name = name;
            reserved->policy = words.at[2];
        }
    }
    return true;
}

static struct compile_error_option check_name(const struct secret_reservations *reserved,
                                              const struct ts_module *source, const struct ts_token *arg) {
    struct slice name = arg->text;
    struct slice id, why;
    if (slice_set_has(reserved->headers, name)) {
        id = TEXT("secret-name-header");
        why = TEXT("reserved by a request header");
    } else if (auth_name(reserved, name)) {
        id = TEXT("secret-name-auth");
        why = TEXT("reserved by app.json auth.secret");
    } else if (slice_set_has(reserved->held, name)) {
        id = TEXT("secret-name-held");
        why = TEXT("held for one launch by secret.hold");
    } else if (!slice_set_has(reserved->kept, name)) {
        id = TEXT("secret-name-missing");
        why = TEXT("missing a secret.keep grant");
    } else {
        return (struct compile_error_option){};
    }
    return refuse(source, ts_span(source->text, arg->start, arg->end), id,
                  format("`{}` is {}. Use a separate name with its own `secret.keep` grant.", name, why));
}

static uint32_t lookup(struct slice_u32_map names, struct slice name) {
    const uint32_t *value = slice_u32_map_get(names, name);
    return value ? *value : SECRET_UNRELATED;
}

static uint32_t imported(const struct secret_bindings *b, uint32_t source) {
    if (source >= b->tokens.count || b->tokens.at[source].kind != TS_STRING)
        return SECRET_UNRELATED;
    struct slice spec = b->tokens.at[source].text;
    if (slice_is(spec, "exact:secrets"))
        return SECRET_NAMESPACE;
    uint32_t module = lookup(b->file->links, spec);
    return module && b->all[module - SECRET_LOCAL_BASE].forwarded.count ? module : SECRET_UNRELATED;
}

static const struct slice operations[] = {TEXT("read"), TEXT("write"), TEXT("remove")};

static uint32_t member(const struct secret_bindings *b, uint32_t value, const struct slice *name) {
    if (value == SECRET_NAMESPACE) {
        for (size_t i = 0; i < sizeof operations / sizeof *operations; i++)
            if (!name || slice_equal(*name, operations[i]))
                return SECRET_OPERATION;
    }
    if (value >= SECRET_LOCAL_BASE && name)
        return lookup(b->all[value - SECRET_LOCAL_BASE].forwarded, *name);
    return SECRET_UNRELATED;
}

static struct secret_symbol *symbol_at(const struct secret_bindings *b, uint32_t at) {
    struct secret_symbol *best = nullptr;
    uint32_t head = lookup(b->file->by_name, b->tokens.at[at].text);
    while (head) {
        struct secret_symbol *name = &b->file->names.at[head - 1];
        head = name->previous;
        if (at < name->scope.first || at >= name->scope.end)
            continue;
        if (!best || name->scope.first > best->scope.first)
            best = name;
    }
    return best;
}

static void declare(struct secret_bindings *b, uint32_t id, struct secret_scope scope, bool exported) {
    struct ts_tokens t = b->tokens;
    if (id >= t.count || t.at[id].kind != TS_WORD)
        return;
    struct secret_symbol name = {.name = t.at[id].text, .scope = scope, .token = id, .exported = exported};
    name.previous = lookup(b->file->by_name, name.name);
    uint32_t head = name.previous;
    while (head) {
        struct secret_symbol *other = &b->file->names.at[head - 1];
        head = other->previous;
        if (other->scope.first == scope.first && other->scope.end == scope.end) {
            other->reassigned = true;
            other->exported |= exported;
            return;
        }
    }
    PUSH(&b->file->names, name);
    slice_u32_map_put(&b->file->by_name, name.name, b->file->names.count);
}

static bool assign(struct secret_bindings *b, uint32_t id, uint32_t value) {
    if (!value || id >= b->tokens.count)
        return false;
    struct secret_symbol *name = symbol_at(b, id);
    if (!name || name->token != id || name->reassigned || name->value)
        return false;
    name->value = value;
    return true;
}

static uint32_t separator(struct ts_tokens t, uint32_t start, uint32_t end) {
    for (uint32_t i = start; i < end; i = ts_next(t, i)) {
        if (ts_is(t, i, ",") || ts_is(t, i, ";") || ts_is(t, i, ")")
            || ts_is(t, i, "]") || ts_is(t, i, "}"))
            return i;
    }
    return end;
}

static bool literal(struct ts_token token) {
    return token.kind == TS_STRING || token.kind == TS_TEMPLATE;
}

static const struct slice *property(struct ts_tokens t, uint32_t at) {
    if (!ts_is(t, at, "["))
        return &t.at[at].text;
    return at + 2 < t.count && t.at[at].mate == at + 2 && literal(t.at[at + 1])
               ? &t.at[at + 1].text
               : nullptr;
}

// The same walk declares shadowing names first and propagates values once the
// imports are known. Only an object pattern can extract a namespace member.
static bool pattern(struct secret_bindings *b, uint32_t start, struct secret_scope scope,
                    bool exported, uint32_t value) {
    struct ts_tokens t = b->tokens;
    if (start >= t.count)
        return false;
    if (t.at[start].kind == TS_WORD) {
        if (value)
            return assign(b, start, value);
        declare(b, start, scope, exported);
        return false;
    }
    bool changed = false;
    struct u32_u32_pair_list pending = {};
    PUSH(&pending, {start, value});
    while (pending.count) {
        struct u32_u32_pair pair = pending.at[--pending.count];
        uint32_t i = pair.first;
        if (i >= t.count)
            continue;
        if (t.at[i].kind == TS_WORD) {
            if (!value)
                declare(b, i, scope, exported);
            else
                changed |= assign(b, i, pair.second);
            continue;
        }
        bool object = ts_is(t, i, "{");
        if (!object && !ts_is(t, i, "["))
            continue;
        uint32_t end = t.at[i].mate;
        if (end >= t.count)
            continue;
        for (uint32_t k = i + 1; k < end; k = separator(t, k, end) + 1) {
            uint32_t child = k;
            uint32_t sub = SECRET_UNRELATED;
            if (ts_is(t, k, "...")) {
                child++;
                if (object)
                    sub = pair.second;
            } else if (object) {
                uint32_t next = ts_next(t, k);
                if (ts_is(t, next, ":"))
                    child = next + 1;
                sub = member(b, pair.second, property(t, k));
            }
            if (!value || sub)
                PUSH(&pending, {child, sub});
        }
    }
    return changed;
}

// End of an initializer, accounting for a declaration without a semicolon.
static uint32_t initializer_end(const struct secret_bindings *b, uint32_t start) {
    struct ts_tokens t = b->tokens;
    for (uint32_t i = start; i < t.count; i = ts_next(t, i)) {
        if (ts_is(t, i, ";") || ts_is(t, i, ",") || ts_is(t, i, "}") || ts_is(t, i, ")")
            || ts_is(t, i, "]"))
            return i;
        if (i != start && t.at[i].kind == TS_WORD && !ts_is(t, i, "as") && !ts_is(t, i, "satisfies")
            && !ts_is(t, i - 1, ".") && !ts_is(t, i - 1, "?.")
            && slice_contains(slice_range(b->file->source->text, t.at[i - 1].end, t.at[i].start), TEXT("\n")))
            return i;
    }
    return t.count;
}

// A comma inside a type argument list does not start a new declaration.
static uint32_t annotation_end(struct ts_tokens t, uint32_t i, bool result_type) {
    uint32_t angles = 0;
    if (result_type && ts_is(t, i, "{"))
        i = ts_next(t, i);
    for (; i < t.count; i = ts_next(t, i)) {
        if (!angles && (ts_is(t, i, "=") || ts_is(t, i, ",") || ts_is(t, i, ";")
                        || ts_is(t, i, ")") || ts_is(t, i, "}")
                        || (result_type && (ts_is(t, i, "{") || ts_is(t, i, "=>")))))
            break;
        if (ts_is(t, i, "<"))
            angles++;
        else if (angles && ts_is(t, i, ">"))
            angles--;
    }
    return i;
}

static void variables(struct secret_bindings *b, uint32_t start, struct secret_scope scope) {
    struct ts_tokens t = b->tokens;
    bool exported = start && ts_is(t, start - 1, "export");
    if (!ts_is(t, start, "var") && start >= 2 && ts_is(t, start - 1, "(")
        && (ts_is(t, start - 2, "for") || (start >= 3 && ts_is(t, start - 2, "await")
                                           && ts_is(t, start - 3, "for")))) {
        uint32_t body = ts_next(t, start - 1);
        scope.first = start;
        scope.end = ts_is(t, body, "{") ? t.at[body].mate : initializer_end(b, body);
    }
    for (uint32_t i = start + 1; i < t.count;) {
        pattern(b, i, scope, exported, SECRET_UNRELATED);
        uint32_t next = ts_next(t, i);
        if (ts_is(t, next, "!"))
            next++;
        if (ts_is(t, next, ":"))
            next = annotation_end(t, next + 1, false);
        if (ts_is(t, next, "=")) {
            uint32_t end = initializer_end(b, next + 1);
            PUSH(&b->file->aliases, {i, next + 1, end});
            next = end;
        }
        if (!ts_is(t, next, ","))
            break;
        i = next + 1;
    }
}

static void parameters(struct secret_bindings *b, uint32_t i, bool *function_body) {
    struct ts_tokens t = b->tokens;
    uint32_t open, close, body;
    if (ts_is(t, i, "=>")) {
        if (!i || ts_is(t, i - 1, ")"))
            return;
        open = i - 1;
        close = i;
        body = i + 1;
    } else {
        if (i && (ts_is(t, i - 1, "if") || ts_is(t, i - 1, "for") || ts_is(t, i - 1, "while")
                  || ts_is(t, i - 1, "switch") || ts_is(t, i - 1, "with")))
            return;
        open = i + 1;
        close = t.at[i].mate;
        if (close >= t.count)
            return;
        body = close + 1;
        if (ts_is(t, body, ":"))
            body = annotation_end(t, body + 1, true);
        if (ts_is(t, body, "=>"))
            body++;
        else if (!ts_is(t, body, "{"))
            return;
    }
    uint32_t end = ts_is(t, body, "{") ? t.at[body].mate : initializer_end(b, body);
    if (ts_is(t, body, "{") && !(i && ts_is(t, i - 1, "catch")))
        function_body[body] = true;
    struct secret_scope scope = {open, end};
    for (uint32_t k = open; k < close; k = separator(t, k, close) + 1) {
        uint32_t param = ts_is(t, k, "...") ? k + 1 : k;
        pattern(b, param, scope, false, SECRET_UNRELATED);
    }
}

static void declarations(struct secret_bindings *b) {
    struct ts_tokens t = b->tokens;
    struct u32_list blocks = {};
    bool *function_body = allocate(sizeof(bool) * t.count);
    for (uint32_t i = 0; i < t.count; i++) {
        if (ts_is(t, i, "{")) {
            PUSH(&blocks, i);
            continue;
        }
        if (ts_is(t, i, "}") && blocks.count) {
            blocks.count--;
            continue;
        }
        if (ts_is(t, i, "(") || ts_is(t, i, "=>")) {
            parameters(b, i, function_body);
            continue;
        }
        if (i && (ts_is(t, i - 1, ".") || ts_is(t, i - 1, "?.") || ts_is(t, i - 1, "as")))
            continue;
        struct secret_scope scope = {0, t.count};
        uint32_t depth = blocks.count;
        if (ts_is(t, i, "var"))
            while (depth && !function_body[blocks.at[depth - 1]])
                depth--;
        if (depth) {
            uint32_t open = blocks.at[depth - 1];
            scope = (struct secret_scope){open + 1, t.at[open].mate};
        }
        if (ts_is(t, i, "const") || ts_is(t, i, "let") || ts_is(t, i, "var")) {
            variables(b, i, scope);
        } else if (ts_is(t, i, "class") || ts_is(t, i, "function") || ts_is(t, i, "enum")
                   || ts_is(t, i, "namespace")) {
            uint32_t before = i && ts_is(t, i - 1, "async") ? i - 1 : i;
            bool exported = before && ts_is(t, before - 1, "export");
            declare(b, i + 1 + ts_is(t, i + 1, "*"), scope, exported);
        }
    }
    for (uint32_t i = 0; i < t.count; i++) {
        if (t.at[i].kind != TS_WORD || (i && (ts_is(t, i - 1, ".") || ts_is(t, i - 1, "?."))))
            continue;
        bool compound = i + 2 < t.count && ts_is(t, i + 2, "=") && t.at[i + 1].kind == TS_PUNCT
                        && slice_in(t.at[i + 1].text, "+", "-", "*", "/", "%", "^", "&", "|", "&&", "||", "??");
        if (!compound && !ts_is(t, i + 1, "=") && !ts_is(t, i + 1, "++") && !ts_is(t, i + 1, "--")
            && (!i || (!ts_is(t, i - 1, "++") && !ts_is(t, i - 1, "--"))))
            continue;
        struct secret_symbol *name = symbol_at(b, i);
        if (name && name->token != i)
            name->reassigned = true;
    }
}

static uint32_t type_arguments(struct ts_tokens t, uint32_t start, uint32_t end) {
    uint32_t depth = 1;
    for (uint32_t i = start + 1; i < end; i = ts_next(t, i)) {
        if (ts_is(t, i, "<"))
            depth++;
        if (ts_is(t, i, ">") && !--depth)
            return i + 1;
        if (ts_is(t, i, ";") || ts_is(t, i, ")") || ts_is(t, i, "}"))
            break;
    }
    return start;
}

// Read an identifier and its chain of static accesses. A computed property on
// the native namespace can only be a secret operation. Other modules can also
// provide unrelated functions under a computed name.
static uint32_t expression(const struct secret_bindings *b, uint32_t at, uint32_t end, uint32_t *after) {
    struct ts_tokens t = b->tokens;
    uint32_t i = at;
    while (i < end && (ts_is(t, i, "(") || ts_is(t, i, "<"))) {
        uint32_t next = ts_is(t, i, "(") ? i + 1 : type_arguments(t, i, end);
        if (next == i)
            return SECRET_UNRELATED;
        i = next;
    }
    if (i >= end || t.at[i].kind != TS_WORD)
        return SECRET_UNRELATED;
    struct secret_symbol *name = symbol_at(b, i++);
    if (!name || !name->value)
        return SECRET_UNRELATED;
    uint32_t value = name->value;
    while (i < end && value) {
        if (ts_is(t, i, "!")) {
            i++;
        } else if (ts_is(t, i, ")") && t.at[i].mate >= at && t.at[i].mate < i) {
            i++;
        } else if (ts_is(t, i, "<")) {
            uint32_t next = type_arguments(t, i, end);
            if (next == i)
                break;
            i = next;
        } else if (ts_is(t, i, "?.") && (ts_is(t, i + 1, "[") || ts_is(t, i + 1, "(")
                                         || ts_is(t, i + 1, "<"))) {
            i++;
        } else if (ts_is(t, i, ".") || ts_is(t, i, "?.")) {
            if (i + 1 >= end || t.at[i + 1].kind != TS_WORD)
                return SECRET_UNRELATED;
            value = member(b, value, &t.at[i + 1].text);
            i += 2;
        } else if (ts_is(t, i, "[")) {
            value = member(b, value, property(t, i));
            i = ts_next(t, i);
        } else if (ts_is(t, i, "as") || ts_is(t, i, "satisfies")) {
            while (i < end && !ts_is(t, i, ")"))
                i = ts_next(t, i);
        } else {
            break;
        }
    }
    *after = i;
    return value;
}

static uint32_t alias_value(const struct secret_bindings *b, uint32_t start, uint32_t end) {
    uint32_t after = start;
    uint32_t value = expression(b, start, end, &after);
    return after == end ? value : SECRET_UNRELATED;
}

static bool type_only(struct ts_tokens t, uint32_t i) {
    return ts_is(t, i, "type") && i + 1 < t.count && !ts_is(t, i + 1, "as")
           && !ts_is(t, i + 1, "from") && !ts_is(t, i + 1, ",") && !ts_is(t, i + 1, "}");
}

static void import_binding(struct secret_bindings *b, uint32_t token, uint32_t value, bool first) {
    if (first)
        declare(b, token, (struct secret_scope){0, b->tokens.count}, false);
    assign(b, token, value);
}

static void import_clause(struct secret_bindings *b, uint32_t i, bool first) {
    struct ts_tokens t = b->tokens;
    if (i >= t.count || type_only(t, i) || ts_is(t, i, "(") || t.at[i].kind == TS_STRING)
        return;
    uint32_t default_name = NONE;
    if (t.at[i].kind == TS_WORD) {
        default_name = i++;
        if (ts_is(t, i, ","))
            i++;
    }
    uint32_t from = i;
    if (ts_is(t, i, "*") && ts_is(t, i + 1, "as"))
        from += 3;
    else if (ts_is(t, i, "{"))
        from = ts_next(t, i);
    if (!ts_is(t, from, "from"))
        return;
    uint32_t module = imported(b, from + 1);
    if (default_name != NONE) {
        struct slice key = TEXT("default");
        import_binding(b, default_name, member(b, module, &key), first);
    }
    if (ts_is(t, i, "*")) {
        import_binding(b, i + 2, module, first);
    } else if (ts_is(t, i, "{")) {
        for (uint32_t k = i + 1; k + 1 < from; k = separator(t, k, from - 1) + 1) {
            if (type_only(t, k))
                continue;
            uint32_t local = ts_is(t, k + 1, "as") ? k + 2 : k;
            import_binding(b, local, member(b, module, &t.at[k].text), first);
        }
    }
}

static void bind_names(struct secret_bindings *b, bool first) {
    struct ts_tokens t = b->tokens;
    for (uint32_t i = 0; i < t.count; i = ts_next(t, i))
        if (ts_is(t, i, "import"))
            import_clause(b, i + 1, first);
    if (first)
        declarations(b);
    bool changed;
    do {
        changed = false;
        EACH (alias, b->file->aliases) {
            uint32_t value = alias_value(b, alias->expression, alias->end);
            if (value)
                changed |= pattern(b, alias->pattern, (struct secret_scope){}, false, value);
        }
    } while (changed);
}

static void export_clause(struct secret_bindings *b, uint32_t i, struct slice_u32_map *own,
                          struct slice_u32_map *stars) {
    struct ts_tokens t = b->tokens;
    if (ts_is(t, i, "default")) {
        uint32_t end = initializer_end(b, i + 1);
        slice_u32_map_put(own, TEXT("default"), alias_value(b, i + 1, end));
    } else if (ts_is(t, i, "*")) {
        bool named = ts_is(t, i + 1, "as");
        uint32_t from = named ? i + 3 : i + 1;
        if (!ts_is(t, from, "from"))
            return;
        uint32_t module = imported(b, from + 1);
        if (named) {
            slice_u32_map_put(own, t.at[i + 2].text, module);
        } else if (module == SECRET_NAMESPACE) {
            for (size_t k = 0; k < sizeof operations / sizeof *operations; k++)
                slice_u32_map_put(stars, operations[k], SECRET_OPERATION);
        } else if (module >= SECRET_LOCAL_BASE) {
            EACH (row, b->all[module - SECRET_LOCAL_BASE].forwarded)
                if (!slice_is(row->key, "default"))
                    slice_u32_map_put(stars, row->key, row->value);
        }
    } else if (ts_is(t, i, "{")) {
        uint32_t end = t.at[i].mate;
        if (end >= t.count)
            return;
        bool from = ts_is(t, end + 1, "from");
        uint32_t module = from ? imported(b, end + 2) : SECRET_UNRELATED;
        for (uint32_t k = i + 1; k < end; k = separator(t, k, end) + 1) {
            if (type_only(t, k))
                continue;
            uint32_t id = ts_is(t, k + 1, "as") ? k + 2 : k;
            if (id >= end)
                continue;
            struct secret_symbol *sym = from ? nullptr : symbol_at(b, k);
            uint32_t value = from ? member(b, module, &t.at[k].text) : sym ? sym->value : SECRET_UNRELATED;
            slice_u32_map_put(own, t.at[id].text, value);
        }
    }
}

// Explicit exports mask a star even when the explicit name is unrelated.
static bool forward(struct secret_bindings *b) {
    struct ts_tokens t = b->tokens;
    struct slice_u32_map own = {}, stars = {};
    EACH (name, b->file->names)
        if (name->exported && !name->scope.first)
            slice_u32_map_put(&own, name->name, name->value);
    for (uint32_t i = 0; i < t.count; i = ts_next(t, i))
        if (ts_is(t, i, "export"))
            export_clause(b, i + 1, &own, &stars);
    EACH (row, own)
        slice_u32_map_put(&stars, row->key, row->value);
    uint32_t before = b->file->forwarded.count;
    EACH (row, stars)
        if (row->value && !slice_u32_map_has(b->file->forwarded, row->key))
            slice_u32_map_put(&b->file->forwarded, row->key, row->value);
    return b->file->forwarded.count != before;
}

static const struct ts_token *first_argument(struct ts_tokens t, uint32_t call) {
    if (!ts_is(t, call, "(") || t.at[call].mate >= t.count)
        return nullptr;
    uint32_t i = call + 1;
    uint32_t end = separator(t, i, t.at[call].mate);
    while (i < end) {
        if (ts_is(t, i, "<")) {
            uint32_t next = type_arguments(t, i, end);
            if (next == i)
                return nullptr;
            i = next;
        } else if (ts_is(t, i, "(")) {
            uint32_t next = ts_next(t, i);
            if (next != end && !ts_is(t, next, "as") && !ts_is(t, next, "satisfies")
                && !ts_is(t, next, "!"))
                return nullptr;
            end = t.at[i++].mate;
        } else {
            break;
        }
    }
    if (i >= end || !literal(t.at[i]))
        return nullptr;
    uint32_t next = i + 1;
    while (next < end && ts_is(t, next, "!"))
        next++;
    return next == end || ts_is(t, next, "as") || ts_is(t, next, "satisfies") ? &t.at[i] : nullptr;
}

// Parentheses around a reference preserve it. The arguments of a call do
// not make its result an alias of its argument.
static bool grouped(struct ts_tokens t, uint32_t open) {
    if (!open)
        return true;
    const struct ts_token *left = &t.at[open - 1];
    if (left->kind == TS_WORD)
        return slice_in(left->text, "return", "await", "yield", "throw", "void", "typeof", "delete",
                        "case", "default", "new");
    return left->kind == TS_PUNCT && !slice_in(left->text, ")", "]", "?.", "}", "`");
}

static struct compile_error_option calls(const struct secret_bindings *b,
                                         const struct secret_reservations *reserved) {
    struct ts_tokens t = b->tokens;
    for (uint32_t i = 0; i < t.count; i++) {
        if (t.at[i].kind != TS_WORD || (i && (ts_is(t, i - 1, ".") || ts_is(t, i - 1, "?."))))
            continue;
        uint32_t start = i;
        while (start && ts_is(t, start - 1, "(") && grouped(t, start - 1))
            start--;
        if (start && ts_is(t, start - 1, "new"))
            continue;
        uint32_t call = start;
        if (expression(b, start, t.count, &call) != SECRET_OPERATION)
            continue;
        const struct ts_token *arg = first_argument(t, call);
        if (!arg)
            continue;
        struct compile_error_option failure = check_name(reserved, b->file->source, arg);
        if (failure.some)
            return failure;
    }
    return (struct compile_error_option){};
}

static bool reaches(const struct secret_file *file, const struct secret_file *all) {
    if (file->source->direct.some)
        return true;
    EACH (row, file->links)
        if (all[row->value - SECRET_LOCAL_BASE].forwarded.count)
            return true;
    return false;
}

static struct compile_error_option check_calls(struct ts_modules modules,
                                               const struct secret_reservations *reserved) {
    struct slice_u32_map numbers = {};
    struct secret_file *all = allocate(sizeof(*all) * modules.count);
    bool *visited = allocate(sizeof(*visited) * modules.count);
    for (uint32_t i = 0; i < modules.count; i++) {
        all[i].source = modules.at + i;
        slice_u32_map_put(&numbers, all[i].source->file, i + SECRET_LOCAL_BASE);
    }
    for (uint32_t i = 0; i < modules.count; i++) {
        EACH (row, all[i].source->local) {
            uint32_t value = lookup(numbers, row->value);
            if (value)
                slice_u32_map_put(&all[i].links, row->key, value);
        }
    }
    bool changed;
    do {
        changed = false;
        for (uint32_t i = 0; i < modules.count; i++) {
            if (!reaches(&all[i], all))
                continue;
            struct secret_bindings b = {&all[i], all, modules.at[i].tokens};
            bind_names(&b, !visited[i]);
            visited[i] = true;
            changed |= forward(&b);
        }
    } while (changed);
    for (uint32_t i = 0; i < modules.count; i++) {
        if (!visited[i])
            continue;
        struct secret_bindings b = {&all[i], all, modules.at[i].tokens};
        struct compile_error_option failure = calls(&b, reserved);
        if (failure.some)
            return failure;
    }
    return (struct compile_error_option){};
}

struct compile_error_option ts_secret_refusal(struct ts_modules modules, struct slice_list lines,
                                              struct slice_option target, const struct loader *loader,
                                              const struct manifest *manifest) {
    const struct ts_module *source = nullptr;
    EACH (file, modules) {
        if (file->direct.some) {
            source = file;
            break;
        }
    }
    if (!source)
        return (struct compile_error_option){};
    struct syntax_span site = source->direct.value;
    struct secret_reservations reserved = {};
    struct slice why = {};
    if (!eligible(&reserved, lines, loader, manifest, &why))
        return refuse(source, site, TEXT("contract-ts-grants"), why);
    struct compile_error_option failure = check_calls(modules, &reserved);
    if (failure.some)
        return failure;
    if (!reserved.kept.count)
        return refuse(source, site, TEXT("contract-ts-grants"),
                      TEXT("Declare a separate `secret.keep` name for `exact:secrets` in app.ts."));
    struct slice_option name = path_file_name(modules.at[0].file);
    if (name.some && !slice_is(name.value, "app.ts"))
        return refuse(source, site, TEXT("contract-module-entry-unsupported"),
                      TEXT("`exact build` reads only `app.ts`, so it cannot load `exact:secrets` from "
                           "this entry. Rename the entry to `app.ts`."));
    if (!target.some)
        return (struct compile_error_option){};
    if (slice_is(target.value, "ios")) {
        if (!reserved.policy.length)
            return (struct compile_error_option){};
        why = format("{} cannot apply the `{}` policy of `{}` yet. Remove the policy from "
                     "its `secret.keep` grant.", target.value, reserved.policy, reserved.policy_name);
    } else {
        why = format("{} cannot load `exact:secrets`. Remove the import from this target's entry.",
                     target.value);
    }
    return refuse(source, site, TEXT("contract-module-target-unsupported"), why);
}
#endif
