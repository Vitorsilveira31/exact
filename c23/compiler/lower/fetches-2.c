// contract/lower/src/fetches.rs
#include "lower.h"

static struct slice_syntax_span_pair_option fetches_not_live(const struct ast_file *file, struct slice name);

// The first line of `decl` with this key.
static const struct source_line *fetches_line(const struct source_decl *decl, struct slice key) {
    EACH (line, decl->lines) {
        if (slice_equal(line->key, key))
            return line;
    }
    return nullptr;
}

static bool fetches_refuse(struct lower_error *error, struct slice id, struct slice message,
                           struct syntax_span span) {
    *error = fetches_fail(id, message, span);
    return false;
}

// Digits that make a `max-pages` count, from 1 to 1000.
static bool fetches_page_count(struct slice text, uint32_t *out) {
    uint32_t pages = 0;
    if (!text.length)
        return false;
    for (uint32_t i = 0; i < text.length; i++) {
        if (!is_ascii_digit(text.at[i]))
            return false;
        pages = pages * 10 + (uint32_t)(text.at[i] - '0');
        if (pages > 1000)
            return false;
    }
    if (!pages)
        return false;
    *out = pages;
    return true;
}

static bool fetches_starts_with(struct slice_list list, struct slice_list prefix) {
    if (prefix.count > list.count)
        return false;
    for (uint32_t i = 0; i < prefix.count; i++) {
        if (!slice_equal(list.at[i], prefix.at[i]))
            return false;
    }
    return true;
}

// Whether a value of type `used` can stand where `declared` is written.
static bool fetches_fits(const struct types_ty *used, const struct types_ty *declared) {
    struct types_ty_option unified = types_ty_unify(used, declared);
    if (unified.some && types_ty_equal(&unified.value, declared))
        return true;
    return declared->kind == TYPES_TY_STRING && used->kind == TYPES_TY_ENUM;
}

// The types of a list as a diagnostic writes them: `a, b`.
static struct slice fetches_type_list(struct types_ty_list types) {
    struct builder b = {};
    for (uint32_t i = 0; i < types.count; i++) {
        if (i)
            put(&b, TEXT(", "));
        put(&b, types_ty_text(&types.at[i]));
    }
    return built(&b);
}

static bool fetches_resolve(const struct lower_lowerer *self, const struct type_expr *t, struct types_ty *out,
                            struct lower_error *error) {
    struct type_error failure = {};
    if (types_shapes_resolve(&self->types->shapes, t, out, &failure))
        return true;
    *error = fetches_fail(failure.id, failure.message, failure.span);
    return false;
}

// fetches.rs:459-538
bool fetches_paging(const struct source_decl *decl, const struct fetch *fetch, struct slice_option method,
                    struct paging_option *out, struct lower_error *error) {
    const struct source_line *cap = fetches_line(decl, TEXT("max-pages"));
    const struct source_line *next = fetches_line(decl, source_form_word(SOURCE_FORM_PAGED));
    if (!next) {
        if (cap) {
            *error = fetches_fail(TEXT("lower-collection-max-pages"),
                                  TEXT("declare `next` before setting `max-pages`"), cap->span);
            return false;
        }
        *out = (struct paging_option){};
        return true;
    }
    if ((method.some && !slice_is(method.value, "GET")) || fetch->body.length)
        return fetches_refuse(error, TEXT("lower-collection-next-method"),
                              TEXT("use `GET` without `body json` or `graphql` for `next`"), next->span);
    uint16_t max_pages = 50;
    if (cap) {
        uint32_t pages = 0;
        bool valid = cap->words.count == 1 && cap->words.at[0].kind == SOURCE_WORD_NUMBER
                     && fetches_page_count(cap->words.at[0].number, &pages);
        if (!valid)
            return fetches_refuse(error, TEXT("lower-collection-max-pages"),
                                  TEXT("write `max-pages` with an unquoted integer from 1 to 1000"),
                                  cap->span);
        max_pages = (uint16_t)pages;
    }
    const struct source_word *words = next->words.at;
    uint32_t count = next->words.count;
    struct paging next_paging = {};
    if (count == 1 && words[0].kind == SOURCE_WORD_BARE && slice_is(words[0].bare, "link")) {
        next_paging = paging_new(max_pages, (struct slice_slice_pair_option){});
    } else if (count == 4 && words[0].kind == SOURCE_WORD_BARE && slice_is(words[0].bare, "from")
               && words[1].kind == SOURCE_WORD_QUOTED && words[2].kind == SOURCE_WORD_BARE
               && slice_is(words[2].bare, "query") && words[3].kind == SOURCE_WORD_QUOTED) {
        struct slice pointer = words[1].quoted;
        struct slice param = words[3].quoted;
        struct slice_list_option parsed = collection_parse_field_pointer(pointer);
        if (!parsed.some)
            return fetches_refuse(
                error, TEXT("lower-collection-next-pointer"),
                TEXT("give `next from` a nonempty RFC 6901 JSON Pointer with at most 127 tokens"),
                next->span);
        struct slice_list cursor = parsed.value;
        struct slice_list_option items_parsed = collection_parse_field_pointer(fetch->pointer);
        struct slice_list items = items_parsed.some ? items_parsed.value : (struct slice_list){};
        if (fetches_starts_with(items, cursor) || fetches_starts_with(cursor, items))
            return fetches_refuse(error, TEXT("lower-collection-next-overlap"),
                                  TEXT("give the items and cursor disjoint JSON Pointers"), next->span);
        if (!paging_query_param_ok(param))
            return fetches_refuse(
                error, TEXT("lower-collection-next-query"),
                TEXT("use a query parameter name of 1 to 256 bytes without whitespace, control "
                     "characters, or `?&=#`"),
                next->span);
        if (paging_query_collision(fetch->url, param)) {
            *error = fetches_fail(
                TEXT("lower-collection-next-query"),
                format("remove the `{}` parameter from `url` or choose a different name for `next`", param),
                next->span);
            return false;
        }
        next_paging = paging_new(max_pages, (struct slice_slice_pair_option){true, {pointer, param}});
    } else if (count >= 1 && words[0].kind == SOURCE_WORD_BARE
               && (slice_is(words[0].bare, "offset") || slice_is(words[0].bare, "page"))) {
        return fetches_refuse(error, TEXT("lower-collection-next-offset"),
                              TEXT("use `next from \"/cursor\" query \"cursor\"` or `next link`"),
                              next->span);
    } else {
        return fetches_refuse(error, TEXT("lower-collection-next"),
                              TEXT("write `next from \"/cursor\" query \"cursor\"` or `next link`"),
                              next->span);
    }
    *out = (struct paging_option){true, next_paging};
    return true;
}

// fetches.rs:543-567
struct syntax_span_option fetches_send_using(struct stmt_list body, struct slice name, bool commands) {
    EACH (stmt, body) {
        struct syntax_span_option found = {};
        switch (stmt->kind) {
        case STMT_SEND:
            if (slice_equal(stmt->send.source, name))
                found = (struct syntax_span_option){true, stmt->send.span};
            break;
        case STMT_COMMAND:
            if (commands && slice_equal(stmt->command.name, name))
                found = (struct syntax_span_option){true, stmt->command.span};
            break;
        case STMT_IF:
            found = fetches_send_using(stmt->if_.then, name, commands);
            if (!found.some)
                found = fetches_send_using(stmt->if_.otherwise, name, commands);
            break;
        case STMT_MATCH:
            found = fetches_send_using(stmt->match.some.second, name, commands);
            if (!found.some)
                found = fetches_send_using(stmt->match.none, name, commands);
            break;
        case STMT_MATCH_ARMS:
            for (uint32_t i = 0; i < stmt->match_arms.arms.count && !found.some; i++)
                found = fetches_send_using(stmt->match_arms.arms.at[i].body, name, commands);
            break;
        case STMT_CALL:
            found = fetches_send_using(stmt->call.body, name, commands);
            break;
        case STMT_LET:
        case STMT_ASSIGN:
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        }
        if (found.some)
            return found;
    }
    return (struct syntax_span_option){};
}

// The first resource that reads `name` (or its placeholder), else the first action that sends to it.
static struct syntax_span_option fetches_paged_use(const struct ast_file *file, struct slice name) {
    EACH (c, file->components) {
        EACH (r, c->resources) {
            if (slice_equal(r->source, name))
                return (struct syntax_span_option){true, r->span};
            if (r->placeholder.some && slice_equal(r->placeholder.value.source, name))
                return (struct syntax_span_option){true, r->placeholder.value.span};
        }
    }
    EACH (c, file->components) {
        EACH (a, c->actions) {
            struct syntax_span_option at = fetches_send_using(a->body, name, false);
            if (at.some)
                return at;
        }
    }
    return (struct syntax_span_option){};
}

// fetches.rs:574-697
bool lower_lowerer_declared_sources(struct lower_lowerer *self, const struct ast_file *file,
                                    struct slice_types_ty_list_types_ty_pair_map *sources,
                                    struct slice_fetch_map *out, struct lower_error_list *error) {
    struct lower_error_list errors = {};
    struct slice_fetch_map found = {};
    EACH (decl, file->sources) {
        struct slice name = decl->name;
        struct types_ty_list params = {};
        struct lower_error failure = {};
        bool resolved = true;
        EACH (p, decl->params) {
            struct types_ty ty = {};
            resolved = fetches_resolve(self, &p->ty.value, &ty, &failure);
            if (!resolved)
                break;
            PUSH(&params, ty);
        }
        struct types_ty shape = {};
        struct lower_error shape_failure = {};
        bool shape_ok = fetches_resolve(self, &decl->shape, &shape, &shape_failure);
        if (!resolved || !shape_ok) {
            PUSH(&errors, resolved ? shape_failure : failure);
            continue;
        }

        struct slice whose = {};
        if (sources_is_account_source(name))
            whose = TEXT("the account host's");
        else if (sources_runner_owned_source(name))
            whose = TEXT("the runner's own");
        else
            EACH (m, file->modules) {
                if (slice_equal(m->name, name))
                    whose = TEXT("a native module's");
            }
        if (whose.at) {
            PUSH(&errors, fetches_fail(TEXT("source-declared-taken"),
                                       format("`{}` is {} source; a declared source takes a name of its own",
                                              name, whose),
                                       decl->span));
            continue;
        }

        struct lower_error_list check_errors = {};
        struct fetch fetch = {};
        if (!fetches_check(decl, params, &fetch, &check_errors)) {
            EXTEND(&errors, check_errors);
            continue;
        }
        if (source_decl_socket_target(decl).some && shape.kind != TYPES_TY_BOOL) {
            PUSH(&errors,
                 fetches_fail(
                     TEXT("source-line"),
                     format("A socket send returns true when accepted. Declare `{}` with `-> bool`.", name),
                     decl->span));
            continue;
        }
        struct types_ty_list_types_ty_pair *signature =
            slice_types_ty_list_types_ty_pair_map_get(*sources, name);
        if (!signature)
            continue;
        struct types_ty_list used = signature->first;
        struct types_ty answers = signature->second;

        struct paging_option paging = TAKE(&fetch.paging);
        if (paging.some) {
            struct origin_state *origin = self->origin;
            struct syntax_span_option used_at = fetches_paged_use(file, name);
            if (origin && !origin_state_serves(origin, name))
                origin = nullptr;
            if (used_at.some || !origin) {
                PUSH(&errors,
                     fetches_fail(TEXT("lower-source-paged-resource"),
                                  format("use `{}` through its served collection or remove `next` for a "
                                         "single reply",
                                         name),
                                  used_at.some ? used_at.value : decl->span));
                continue;
            }
            origin_state_set_paging(origin, paging.value);
        }
        if (fetch.live.some) {
            struct slice_syntax_span_pair_option blocked = fetches_not_live(file, name);
            if (blocked.some) {
                PUSH(&errors,
                     fetches_fail(TEXT("source-live-use"), blocked.value.first, blocked.value.second));
                continue;
            }
        }

        bool same = used.count == params.count;
        for (uint32_t i = 0; same && i < used.count; i++)
            same = fetches_fits(&used.at[i], &params.at[i]);
        same = same
               && (types_ty_equal(&answers, &shape)
                   || ((decl->streamed || source_decl_is_socket(decl)) && answers.kind == TYPES_TY_OPTION
                       && types_ty_equal(answers.option, &shape)));
        if (!same) {
            PUSH(&errors,
                 fetches_fail(TEXT("type-source-declared"),
                              format("`{}` is declared `({}) as shape {}`, and called as `({}) as shape {}`: "
                                     "a call passes the declared parameters and declares the same shape",
                                     name, fetches_type_list(params), types_ty_text(&shape),
                                     fetches_type_list(used), types_ty_text(&answers)),
                              decl->span));
            continue;
        }
        slice_types_ty_list_types_ty_pair_map_put(sources, name,
                                                  (struct types_ty_list_types_ty_pair){params, shape});
        slice_fetch_map_put(&found, name, fetch);
    }
    if (errors.count) {
        *error = errors;
        return false;
    }
    *out = found;
    return true;
}

// fetches.rs:701-733
// The first use of live source `name` that is not a resource with one answer.
static struct slice_syntax_span_pair_option fetches_not_live(const struct ast_file *file, struct slice name) {
    struct slice again = TEXT("Declare a second source without `live` for it");
    EACH (c, file->components) {
        EACH (r, c->resources) {
            if (r->placeholder.some && slice_equal(r->placeholder.value.source, name)) {
                struct slice why =
                    format("`{}` is `live`, and a placeholder is asked once. {}.", name, again);
                return (struct slice_syntax_span_pair_option){true, {why, r->placeholder.value.span}};
            }
            if (!slice_equal(r->source, name))
                continue;
            struct slice form = {};
            struct syntax_span at = {};
            if (r->each.some) {
                form = TEXT("for");
                at = r->each.value.span;
            } else if (r->pages.some) {
                form = TEXT("pages");
                at = r->pages.value.span;
            } else {
                continue;
            }
            struct slice why =
                format("`{}` is `live`, which works on a resource with one answer. Remove `live` from "
                       "`{}`, or `{}` from `{}`.",
                       name, name, form, r->name);
            return (struct slice_syntax_span_pair_option){true, {why, at}};
        }
    }
    EACH (c, file->components) {
        EACH (a, c->actions) {
            struct syntax_span_option at = fetches_send_using(a->body, name, false);
            if (at.some) {
                struct slice why =
                    format("`{}` is `live`, so it is asked again and again, and a `send` must happen "
                           "once. {}.",
                           name, again);
                return (struct slice_syntax_span_pair_option){true, {why, at.value}};
            }
        }
    }
    EACH (c, ast_file_collections(file)) {
        if (c->served.some && slice_equal(c->served.value.source, name)) {
            struct slice why = format("`{}` is `live`, and collection `{}` reads its source once. {}.", name,
                                      c->name, again);
            return (struct slice_syntax_span_pair_option){true, {why, c->served.value.span}};
        }
    }
    return (struct slice_syntax_span_pair_option){};
}
