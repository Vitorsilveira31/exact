// contract/cli/src/sources/data.rs
#include "ts-source.h"
#if CONTRACT_TS_IMPORTS

static bool same_word(struct ts_tokens t, uint32_t i, struct slice name) {
    return i < t.count && t.at[i].kind == TS_WORD && slice_equal(t.at[i].text, name);
}

static bool property(struct ts_tokens t, uint32_t i) {
    return i && (ts_is(t, i - 1, ".") || ts_is(t, i - 1, "?."));
}

// Skip the initializer of a named variable export to its next declarator.
static uint32_t expression_end(struct ts_tokens t, uint32_t i) {
    for (; i < t.count; i = ts_next(t, i)) {
        if (t.at[i].kind == TS_PUNCT && slice_in(t.at[i].text, ")", "]", "}", ",", ";"))
            break;
        if (ts_is(t, i, "export") || ts_is(t, i, "const") || ts_is(t, i, "let"))
            break;
    }
    return i;
}

static bool destructured(struct ts_tokens t, uint32_t equal, struct slice_set *names) {
    if (!equal || !ts_is(t, equal - 1, "}"))
        return false;
    uint32_t open = t.at[equal - 1].mate;
    if (!open || open == NONE || !slice_in(t.at[open - 1].text, "const", "let", "var"))
        return false;
    struct slice_list keys = {};
    for (uint32_t i = open + 1; i < equal - 1;) {
        if (t.at[i].kind != TS_WORD && t.at[i].kind != TS_STRING && t.at[i].kind != TS_NUMBER)
            return false;
        PUSH(&keys, t.at[i].text);
        while (i < equal - 1 && !ts_is(t, i, ","))
            i = ts_next(t, i);
        i++;
    }
    EACH (key, keys)
        slice_set_add(names, *key);
    return true;
}

static struct slice_set members(struct ts_tokens t, uint32_t binding, const bool *outer) {
    struct slice name = t.at[binding].text;
    struct slice_set result = {};
    for (uint32_t i = 0; i < t.count; ++i) {
        if (!outer[i] || i == binding || !same_word(t, i, name))
            continue;
        uint32_t left = i, right = i + 1;
        for (;;) {
            if (ts_is(t, right, "!")) {
                right++;
            } else if (ts_is(t, right, "as") || ts_is(t, right, "satisfies")) {
                if (right + 1 >= t.count)
                    break;
                right = ts_next(t, right + 1);
            } else if (left && ts_is(t, left - 1, "(") && t.at[left - 1].mate == right) {
                left--;
                right++;
            } else {
                break;
            }
        }
        if (ts_is(t, right, "?.") && ts_is(t, right + 1, "["))
            ++right;
        if ((ts_is(t, right, ".") || ts_is(t, right, "?.")) && right + 1 < t.count) {
            slice_set_add(&result, t.at[right + 1].text);
        } else if (ts_is(t, right, "[") && t.at[right].mate == right + 2
                   && (t.at[right + 1].kind == TS_STRING || t.at[right + 1].kind == TS_TEMPLATE)) {
            slice_set_add(&result, t.at[right + 1].text);
        } else if (!left || !ts_is(t, left - 1, "=") || !destructured(t, left - 1, &result)) {
            slice_set_add(&result, TEXT("*"));
        }
    }
    return result;
}

static void record(struct ts_module *file, struct ts_imports *out, uint32_t at,
                   struct imported_names bindings, bool dynamic) {
    struct ts_token source = file->tokens.at[at];
    if (slice_is(source.text, "exact:secrets") && !file->direct.some) {
        file->direct.some = true;
        file->direct.value = ts_span(file->text, source.start, source.end);
    }
    PUSH(out, {source.text, bindings, dynamic});
}

static void declared_names(struct ts_module *file, uint32_t i) {
    struct ts_tokens t = file->tokens;
    if (ts_is(t, i, "default")) {
        slice_set_add(&file->names, TEXT("default"));
        return;
    }
    if (ts_is(t, i, "async") || ts_is(t, i, "declare"))
        i++;
    if (i >= t.count || !slice_in(t.at[i].text, "const", "let", "var", "function", "class", "enum"))
        return;
    bool variables = slice_in(t.at[i].text, "const", "let", "var");
    ++i;
    if (ts_is(t, i, "*"))
        ++i;
    while (i < t.count && t.at[i].kind == TS_WORD) {
        slice_set_add(&file->names, t.at[i].text);
        if (!variables)
            break;
        i = expression_end(t, i + 1);
        if (!ts_is(t, i, ","))
            break;
        ++i;
    }
}

static const bool *outer_references(const struct ts_module *file, const bool **cache) {
    if (!*cache) {
        struct slice_option extension = path_extension(file->file);
        bool typed = !extension.some || !slice_in(extension.value, "js", "mjs", "jsx", "cjs");
        *cache = ts_outer_references(file->tokens, typed);
    }
    return *cache;
}

static void declaration(struct ts_module *file, struct ts_imports *out, uint32_t i, bool exporting,
                        const bool **outer) {
    struct ts_tokens t = file->tokens;
    if (i == t.count)
        return;
    struct imported_names bindings = {};
    if (!exporting && t.at[i].kind == TS_STRING) {
        record(file, out, i, bindings, false);
        return;
    }
    bool type_only = ts_is(t, i, "type") && !ts_is(t, i + 1, "from") && !ts_is(t, i + 1, ",");
    i += type_only;
    if (exporting && !ts_is(t, i, "*") && !ts_is(t, i, "{")) {
        declared_names(file, i);
        return;
    }
    if (!exporting && i < t.count && t.at[i].kind == TS_WORD) {
        slice_set_add(type_only ? &bindings.types : &bindings.names, TEXT("default"));
        ++i;
        i += ts_is(t, i, ",");
    }
    bool empty = false;
    if (ts_is(t, i, "*")) {
        ++i;
        bool alias = ts_is(t, i, "as");
        bindings.all = !type_only;
        bindings.star = exporting && !alias && !type_only;
        if (alias) {
            if (++i >= t.count)
                return;
            if (exporting && !type_only) {
                slice_set_add(&file->names, t.at[i].text);
                slice_set_add(&bindings.members, TEXT("*"));
            } else if (!type_only) {
                bindings.members = members(t, i, outer_references(file, outer));
            }
            i++;
        }
    } else if (ts_is(t, i, "{")) {
        uint32_t end = t.at[i].mate;
        if (end == NONE)
            return;
        empty = ++i == end;
        while (i < end) {
            bool type = ts_is(t, i, "type") && i + 1 < end && !ts_is(t, i + 1, ",")
                        && (!ts_is(t, i + 1, "as") || ts_is(t, i + 2, "as"));
            i += type;
            struct slice name = t.at[i++].text;
            struct slice alias = name;
            if (ts_is(t, i, "as") && i + 1 < end) {
                alias = t.at[i + 1].text;
                i += 2;
            }
            if (type || type_only) {
                slice_set_add(&bindings.types, name);
            } else {
                slice_set_add(&bindings.names, name);
                if (exporting)
                    slice_set_add(&file->names, alias);
            }
            if (ts_is(t, i, ","))
                i++;
        }
        i = end + 1;
    }
    if (!ts_is(t, i, "from") || i + 1 >= t.count || t.at[i + 1].kind != TS_STRING)
        return;
    i++;
    bool local = slice_starts(t.at[i].text, TEXT("local/"));
    if (local || (!type_only && (empty || bindings.all || bindings.names.count)))
        record(file, out, i, bindings, false);
}

void ts_collect_imports(struct ts_module *file, struct ts_imports *imports) {
    struct ts_tokens t = file->tokens;
    uint32_t depth = 0;
    const bool *outer = nullptr;
    for (uint32_t i = 0; i < t.count; ++i) {
        if (t.at[i].mate != NONE) {
            if (t.at[i].mate > i)
                depth++;
            else
                depth--;
            continue;
        }
        if (property(t, i))
            continue;
        if (!depth && ts_is(t, i, "export"))
            declaration(file, imports, i + 1, true, &outer);
        if (!ts_is(t, i, "import"))
            continue;
        if (ts_is(t, i + 1, "(")) {
            // Type queries and import types do not request a runtime namespace.
            if (outer_references(file, &outer)[i] && i + 2 < t.count && t.at[i + 2].kind == TS_STRING
                && (ts_is(t, i + 3, ")") || ts_is(t, i + 3, ","))) {
                struct imported_names bindings = {.all = true};
                slice_set_add(&bindings.members, TEXT("*"));
                record(file, imports, i + 2, bindings, true);
            }
        } else if (!depth) {
            declaration(file, imports, i + 1, false, &outer);
        }
    }
}

static bool exported(struct ts_modules files, struct slice_size_map index, struct slice file,
                     struct slice name, struct slice_slice_pair_list *packages) {
    struct slice_set seen = {};
    struct slice_list next = {};
    PUSH(&next, file);
    while (next.count) {
        struct slice path = next.at[--next.count];
        size_t *number = slice_size_map_get(index, path);
        if (!number || !slice_set_add(&seen, path))
            continue;
        const struct ts_module *own = files.at + *number;
        EXTEND(packages, own->packages);
        if (slice_set_has(own->names, name))
            return true;
        if (!slice_is(name, "*")) {
            EACH (pair, own->packages)
                if (!slice_starts(pair->second, TEXT("local/")) && !slice_starts(pair->second, TEXT("@exact/")))
                    return true;
        }
        EACH_BACK (child, own->files)
            PUSH(&next, *child);
    }
    return false;
}

static bool installed(struct slice file) {
    EACH (part, path_components(file))
        if (slice_is(part->text, "node_modules"))
            return true;
    return false;
}

static void merge(struct imported_names *into, struct imported_names bindings) {
    into->all |= bindings.all;
    EACH (name, bindings.names)
        slice_set_add(&into->names, *name);
    EACH (name, bindings.types)
        slice_set_add(&into->types, *name);
    EACH (name, bindings.members)
        slice_set_add(&into->members, *name);
}

bool data_imported(struct slice module, struct slice app, struct fetch_grants *grants,
                   struct slice_option target, const struct loader *loader, const struct manifest *manifest,
                   struct slice_slice_pair_imported_names_map *out, struct compile_error_list *error) {
    struct slice_set seen = {};
    struct slice_list next = {}, secret_lines = {};
    struct slice_size_map index = {};
    struct ts_modules walked = {};
    struct slice_slice_pair_list asked = {};
    bool secrets = false, stars = false;
    PUSH(&next, module);
    while (next.count) {
        struct slice file = next.at[--next.count];
        if (!slice_set_add(&seen, file) || installed(file))
            continue;
        struct ts_module own = {.file = file};
        struct file_error failure = {};
        if (!file_read_text(file, &own.text, &failure))
            continue;
        if (!ts_lex(own.text, &own.tokens)) {
            uint32_t at = own.tokens.count ? own.tokens.at[own.tokens.count - 1].end : 0;
            struct compile_error e = helpers_name_error(
                TEXT("contract-ts-imports"), TEXT("Cannot inspect the TypeScript imports. Check the module syntax."),
                ts_span(own.text, at, at));
            e.file = (struct slice_option){true, file};
            *error = compile_error_list_from_compile_error(e);
            return false;
        }
        struct ts_imports imports = {};
        ts_collect_imports(&own, &imports);
        if (slice_equal(file, module))
            ts_read_grants(&own, grants, &secret_lines);
        secrets |= own.direct.some;
        struct slice_option parent = path_parent(file);
        struct slice dir = parent.some ? parent.value : app;
        EACH (row, imports) {
            struct slice spec = row->spec;
            if (slice_is(spec, "exact:http")) {
                *grants = (struct fetch_grants){};
            } else if (slice_starts(spec, TEXT("."))) {
                struct slice_option resolved = data_ts_file(resolve_lexical(path_join(dir, spec)));
                if (!resolved.some)
                    continue;
                slice_slice_map_put(&own.local, spec, resolved.value);
                EACH (name, row->bindings.names)
                    PUSH(&asked, {resolved.value, *name});
                EACH (name, row->bindings.members)
                    PUSH(&asked, {resolved.value, *name});
                if (row->bindings.star)
                    PUSH(&own.files, resolved.value);
                PUSH(&next, resolved.value);
            } else if (!slice_starts(spec, TEXT("exact:")) && !slice_starts(spec, TEXT("node:"))) {
                struct slice_slice_pair key = {dir, spec};
                if (row->bindings.star) {
                    stars = true;
                    PUSH(&own.packages, key);
                }
                merge(slice_slice_pair_imported_names_map_entry(out, key, nullptr), row->bindings);
            }
        }
        slice_size_map_put(&index, file, walked.count);
        PUSH(&walked, own);
    }
    if (secrets) {
        struct slice_option host = target.some ? target : loader->cx->page_target;
        struct compile_error_option refused = ts_secret_refusal(walked, secret_lines, host, loader, manifest);
        if (refused.some) {
            *error = compile_error_list_from_compile_error(refused.value);
            return false;
        }
    }
    if (stars) {
        struct file_ref_summary_list summaries = {};
        EACH (unit, loader->units)
            PUSH(&summaries, summary(&unit->file));
        EACH (name, loader_data_sources_from(loader, summaries))
            PUSH(&asked, {module, *name});
        EACH (query, asked) {
            struct slice_slice_pair_list packages = {};
            if (!exported(walked, index, query->first, query->second, &packages)) {
                EACH (key, packages) {
                    struct imported_names *names = slice_slice_pair_imported_names_map_entry(out, *key, nullptr);
                    slice_set_add(&names->members, query->second);
                }
            }
        }
    }
    return true;
}
#endif
