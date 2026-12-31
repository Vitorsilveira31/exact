// cli/src/ops/lsp.rs: Contract language server over LSP 3.17 full-document sync
#include "cli-lsp.h"
#include "check.h"
#include "cli-fix.h"
#include "cli-table.h"
#include "../base/file.h"
#include "../base/outside.h"
#include <stdio.h>

#define LSP_MAX_MESSAGE (16u * 1024u * 1024u)
#define LSP_HEADER_BUDGET 8192

struct lsp_fix {
    struct json range;
    struct json fix;
};
LIST(lsp_fix_list, struct lsp_fix);

struct lsp_doc {
    struct slice text;
    int64_t version;
    struct slice uri;
    struct lsp_fix_list fixes;
};
MAP(lsp_docs, struct slice, struct lsp_doc, slice_order);

struct lsp_group {
    struct slice file;
    struct json_list diagnostics;
};
LIST(lsp_group_list, struct lsp_group);

struct lsp_server {
    struct lsp_docs docs;
    struct slice_list dirty;
    struct slice_slice_list_map published;
    struct slice_slice_map aliases;
    struct slice_list hosts;
    bool utf8, shutdown;
    struct slice cwd;
};

// ---- Framing ------------------------------------------------------------------

static bool read_message(struct json *out, bool *eof, struct slice *error) {
    *eof = false;
    int64_t length = -1;
    size_t budget = LSP_HEADER_BUDGET;
    for (;;) {
        if (!budget) {
            *error = TEXT("failed to fill whole buffer");
            return false;
        }
        char *line = nullptr;
        size_t room = 0;
        ssize_t got = getline(&line, &room, stdin);
        if (got < 0) {
            if (length >= 0) {
                *error = TEXT("failed to fill whole buffer");
                return false;
            }
            *eof = true;
            return false;
        }
        budget -= (size_t)got < budget ? (size_t)got : budget;
        struct slice text = {line, (uint32_t)got};
        while (text.length && (text.at[text.length - 1] == '\n' || text.at[text.length - 1] == '\r'))
            text.length--;
        if (!text.length)
            break;
        struct slice key = text, value = {};
        uint32_t colon = slice_find(text, TEXT(":"), 0);
        if (colon != NONE) {
            key.length = colon;
            value = slice_trim(slice_from(text, colon + 1));
            if (key.length == 14 && slice_equal(slice_ascii_lower(key), TEXT("content-length"))) {
                uint64_t parsed = 0;
                length = slice_u64(value, &parsed) && parsed <= LSP_MAX_MESSAGE ? (int64_t)parsed : -1;
            }
        }
    }
    if (length < 0) {
        *error = TEXT("invalid data");
        return false;
    }
    struct u8_list bytes = {};
    while (bytes.count < (uint32_t)length) {
        uint8_t block[8192];
        size_t want = (size_t)length - bytes.count;
        size_t got = fread(block, 1, want < sizeof block ? want : sizeof block, stdin);
        if (!got) {
            *error = TEXT("failed to fill whole buffer");
            return false;
        }
        struct u8_list chunk = {block, (uint32_t)got, (uint32_t)got};
        EXTEND(&bytes, chunk);
    }
    struct slice parse_error = {};
    if (!json_parse(text_of_bytes(bytes), out, &parse_error)) {
        *error = parse_error;
        return false;
    }
    return true;
}

static void send_json(struct json message) {
    struct slice body = json_print(message);
    fprintf(stdout, "Content-Length: %u\r\n\r\n%.*s", body.length, (int)body.length, body.at);
    fflush(stdout);
}

// ---- Paths and URIs -------------------------------------------------------------

static bool hex2(unsigned char c, uint32_t *out) {
    if (c >= '0' && c <= '9') { *out = c - '0'; return true; }
    if (c >= 'a' && c <= 'f') { *out = c - 'a' + 10; return true; }
    if (c >= 'A' && c <= 'F') { *out = c - 'A' + 10; return true; }
    return false;
}

static struct slice_option uri_to_path(struct slice uri) {
    if (!slice_starts(uri, TEXT("file://")))
        return (struct slice_option){};
    struct slice rest = slice_from(uri, 7);
    struct slice path = rest;
    if (!slice_starts(rest, TEXT("/"))) {
        uint32_t slash = slice_find(rest, TEXT("/"), 0);
        if (slash == NONE)
            return (struct slice_option){};
        path = slice_from(rest, slash);
    }
    struct builder out = {};
    for (uint32_t i = 0; i < path.length; i++) {
        if (path.at[i] == '%' && i + 2 < path.length) {
            uint32_t hi = 0, lo = 0;
            if (hex2((unsigned char)path.at[i + 1], &hi) && hex2((unsigned char)path.at[i + 2], &lo)) {
                put_byte(&out, (char)(hi * 16 + lo));
                i += 2;
                continue;
            }
        }
        put_byte(&out, path.at[i]);
    }
    return (struct slice_option){true, built(&out)};
}

static struct slice path_to_uri(struct slice path) {
    struct builder out = {};
    put(&out, TEXT("file://"));
    for (uint32_t i = 0; i < path.length; i++) {
        unsigned char c = (unsigned char)path.at[i];
        bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
                     || strchr("/._-~!$&'()*+,;=:@%", (int)c) != nullptr;
        if (plain)
            put_byte(&out, (char)c);
        else
            put_format(&out, "%{:02X}", c);
    }
    return built(&out);
}

static struct slice_option canonical_doc(struct slice file) {
    struct slice_option parent = path_parent(file);
    struct slice_option name = path_file_name(file);
    if (!parent.some || !name.some)
        return (struct slice_option){};
    struct slice canonical_parent = {};
    if (!path_canonical(parent.value, &canonical_parent, nullptr))
        return (struct slice_option){};
    struct slice joined = path_join(canonical_parent, name.value);
    struct slice whole = {};
    if (path_canonical(file, &whole, nullptr))
        return (struct slice_option){true, whole};
    return (struct slice_option){true, joined};
}

static bool is_contract_path(struct slice path) {
    return slice_ends(path, TEXT(".contract"));
}

static bool has_prefix_path(struct slice path, struct slice prefix) {
    if (!slice_starts(path, prefix))
        return false;
    if (path.length == prefix.length)
        return true;
    if (prefix.length && prefix.at[prefix.length - 1] == '/')
        return true;
    return path.at[prefix.length] == '/';
}

static struct slice member_text(const struct json *object, struct slice key) {
    const struct json *value = object ? json_get(object, key) : nullptr;
    return value && value->kind == JSON_STRING ? value->string : (struct slice){};
}

static struct slice_option doc_path(const struct json *params) {
    const struct json *document = json_get(params, TEXT("textDocument"));
    struct slice_option path = uri_to_path(member_text(document, TEXT("uri")));
    if (!path.some || !is_contract_path(path.value))
        return (struct slice_option){};
    return canonical_doc(path.value);
}

// ---- Positions ------------------------------------------------------------------

static uint32_t utf16_count(struct slice text) {
    uint32_t units = 0, at = 0;
    while (at < text.length) {
        uint32_t cp = next_code_point(text, &at);
        units += cp > 0xFFFF ? 2 : 1;
    }
    return units;
}

static struct json position_at(const struct lsp_server *server, struct slice text, uint32_t at) {
    if (at > text.length)
        at = text.length;
    while (at > 0 && at < text.length && ((unsigned char)text.at[at] & 0xC0) == 0x80)
        at--;
    uint32_t line = 0, start = 0;
    for (uint32_t i = 0; i < at; i++)
        if (text.at[i] == '\n') {
            line++;
            start = i + 1;
        }
    struct slice rest = {text.at + start, at - start};
    uint32_t character = server->utf8 ? rest.length : utf16_count(rest);
    struct json position = json_object();
    json_set(&position, TEXT("line"), json_u64(line));
    json_set(&position, TEXT("character"), json_u64(character));
    return position;
}

static struct json lsp_range(const struct lsp_server *server, struct slice text, uint32_t start,
                             uint32_t end) {
    struct json range = json_object();
    json_set(&range, TEXT("start"), position_at(server, text, start));
    json_set(&range, TEXT("end"), position_at(server, text, end));
    return range;
}

// ---- Documents --------------------------------------------------------------------

static struct slice doc_text(const struct lsp_server *server, struct slice file) {
    const struct lsp_doc *doc = lsp_docs_get(server->docs, file);
    if (doc)
        return doc->text;
    struct slice text = {};
    struct file_error error = {};
    return file_read_text(file, &text, &error) ? text : (struct slice){};
}

static bool doc_dirty(struct lsp_server *server, struct slice root) {
    for (uint32_t i = 0; i < server->dirty.count; i++)
        if (slice_equal(server->dirty.at[i], root))
            return true;
    return false;
}

static void dirty_add(struct lsp_server *server, struct slice root) {
    if (!doc_dirty(server, root))
        PUSH(&server->dirty, root);
}

static void dirty_remove(struct lsp_server *server, struct slice root) {
    for (uint32_t i = 0; i < server->dirty.count; i++)
        if (slice_equal(server->dirty.at[i], root)) {
            memmove(server->dirty.at + i, server->dirty.at + i + 1,
                    (server->dirty.count - i - 1) * sizeof *server->dirty.at);
            server->dirty.count--;
            return;
        }
}

static struct slice root_of(const struct lsp_server *server, struct slice file) {
    struct slice_option dir = path_parent(file);
    while (dir.some) {
        struct slice candidate = path_join(dir.value, TEXT("app.contract"));
        // The file's own directory is the first ancestor tried after the file itself
        // appears as dir/app.contract for an app.contract file: ancestors are the
        // file, then its parents, so start from the parent chain of the file.
        if (lsp_docs_get(server->docs, candidate) || path_is_file(candidate))
            return candidate;
        if (!dir.value.length)
            break;
        dir = path_parent(dir.value);
    }
    return file;
}

static struct slice uri_of(const struct lsp_server *server, struct slice file) {
    const struct lsp_doc *doc = lsp_docs_get(server->docs, file);
    if (doc)
        return doc->uri;
    EACH (alias, server->aliases) {
        if (!has_prefix_path(file, alias->key))
            continue;
        struct slice rest = slice_from(file, alias->key.length);
        struct slice shown = path_join(alias->value, rest.length && rest.at[0] == '/'
                                                    ? slice_from(rest, 1)
                                                    : rest);
        struct slice_option canon = canonical_doc(shown);
        if (canon.some && slice_equal(canon.value, file))
            return path_to_uri(shown);
    }
    return path_to_uri(file);
}

static void other_roots(struct lsp_server *server, struct slice file) {
    if (!slice_ends(file, TEXT("app.contract")) || path_is_file(file))
        return;
    struct slice_option dir = path_parent(file);
    if (!dir.some)
        return;
    struct slice_list keys = {};
    EACH (entry, server->docs)
        PUSH(&keys, entry->key);
    EACH (path, keys) {
        if (!has_prefix_path(*path, dir.value))
            continue;
        struct slice root = root_of(server, *path);
        if (!slice_ends(root, TEXT("app.contract")) || !has_prefix_path(root, dir.value))
            dirty_add(server, root);
    }
}

static bool json_version(const struct json *value, int64_t *out) {
    if (!value)
        return false;
    if (value->kind == JSON_SIGNED) {
        *out = value->negative;
        return true;
    }
    if (value->kind == JSON_UNSIGNED) {
        *out = (int64_t)value->whole;
        return true;
    }
    return false;
}

static bool edit(struct lsp_server *server, const struct json *msg) {
    struct slice method = member_text(msg, TEXT("method"));
    const struct json *params = json_get(msg, TEXT("params"));
    struct slice_option file = doc_path(params);
    if (!file.some)
        return false;
    const struct json *document = json_get(params, TEXT("textDocument"));
    struct slice text = {};
    bool closing = slice_is(method, "textDocument/didClose");
    if (slice_is(method, "textDocument/didOpen")) {
        text = member_text(document, TEXT("text"));
        other_roots(server, file.value);
    } else if (slice_is(method, "textDocument/didChange")) {
        const struct json *changes = json_get(params, TEXT("contentChanges"));
        if (!changes || changes->kind != JSON_ARRAY || !changes->array.count)
            return false;
        const struct json *change = &changes->array.at[changes->array.count - 1];
        const struct json *range = json_get(change, TEXT("range"));
        const struct lsp_doc *stored = lsp_docs_get(server->docs, file.value);
        if ((range && range->kind != JSON_NULL) || !stored)
            return false;
        int64_t version_number = 0;
        if (!json_version(json_get(document, TEXT("version")), &version_number))
            return false;
        if (stored->version >= version_number)
            return false;
        text = member_text(change, TEXT("text"));
    } else if (closing) {
        struct slice root = root_of(server, file.value);
        struct lsp_doc removed = {};
        if (!lsp_docs_remove(&server->docs, file.value, &removed))
            return false;
        dirty_add(server, root);
        other_roots(server, file.value);
        return true;
    } else
        return false;
    int64_t version_number = 0;
    if (!json_version(json_get(document, TEXT("version")), &version_number))
        return false;
    struct slice_option shown = uri_to_path(member_text(document, TEXT("uri")));
    if (shown.some && !slice_equal(shown.value, file.value)) {
        struct slice real = file.value, alias = shown.value;
        for (;;) {
            struct slice_option real_name = path_file_name(real);
            struct slice_option alias_name = path_file_name(alias);
            if (!real_name.some || !alias_name.some || !slice_equal(real_name.value, alias_name.value))
                break;
            struct slice_option real_parent = path_parent(real);
            struct slice_option alias_parent = path_parent(alias);
            if (!real_parent.some || !alias_parent.some)
                break;
            real = real_parent.value;
            alias = alias_parent.value;
            if (slice_equal(real, alias))
                break;
        }
        if (!slice_equal(real, alias))
            slice_slice_map_put(&server->aliases, real, alias);
    }
    struct lsp_doc doc = {.text = text, .version = version_number,
                         .uri = member_text(document, TEXT("uri"))};
    lsp_docs_put(&server->docs, file.value, doc);
    dirty_add(server, root_of(server, file.value));
    return true;
}

// ---- Diagnostics ------------------------------------------------------------------

static bool needs_app(const struct json *diagnostic) {
    struct slice actual = member_text(diagnostic, TEXT("actual"));
    return slice_in(actual, "[analyze-no-component]", "[analyze-root-props]",
                    "[contract-members-unlisted]", "[forma-unknown-token]",
                    "[syntax-missing-provide]");
}

static struct slice_option reported_file(const struct lsp_server *server, struct slice root,
                                         struct slice name) {
    if (!name.length || slice_starts(name, TEXT("exact:")))
        return (struct slice_option){};
    struct slice_option parent = path_parent(root);
    if (!parent.some)
        return (struct slice_option){};
    struct slice joined = path_join(parent.value, name);
    bool absolute_cwd = server->cwd.length && server->cwd.at[0] == '/';
    struct slice chosen = (path_is_file(joined) || lsp_docs_get(server->docs, joined) || !absolute_cwd)
                              ? joined
                              : path_join(server->cwd, name);
    return canonical_doc(chosen);
}

static struct lsp_group *group_for(struct lsp_group_list *groups, struct slice file) {
    EACH (group, *groups)
        if (slice_equal(group->file, file))
            return group;
    PUSH(groups, ((struct lsp_group){.file = file}));
    return &groups->at[groups->count - 1];
}

static void publish(struct lsp_server *server, struct slice root, struct lsp_group_list groups) {
    struct slice_list previous = {};
    struct slice_list *slot = slice_slice_list_map_get(server->published, root);
    if (slot) {
        previous = *slot;
        slice_slice_list_map_remove(&server->published, root, &previous);
    }
    if (groups.count) {
        struct slice_list keys = {};
        EACH (group, groups)
            PUSH(&keys, group->file);
        slice_slice_list_map_put(&server->published, root, keys);
    }
    EACH (file, previous) {
        bool kept = lsp_docs_get(server->docs, *file) != nullptr;
        if (!kept)
            EACH (owned, server->published)
                EACH (candidate, owned->value)
                    kept |= slice_equal(*candidate, *file);
        if (!kept)
            group_for(&groups, *file);
    }
    EACH (group, groups) {
        struct json params = json_object();
        json_set(&params, TEXT("uri"), json_text(uri_of(server, group->file)));
        json_set(&params, TEXT("diagnostics"), json_array(group->diagnostics));
        const struct lsp_doc *doc = lsp_docs_get(server->docs, group->file);
        if (doc)
            json_set(&params, TEXT("version"), json_i64(doc->version));
        struct json message = json_object();
        json_set(&message, TEXT("jsonrpc"), json_text(TEXT("2.0")));
        json_set(&message, TEXT("method"), json_text(TEXT("textDocument/publishDiagnostics")));
        json_set(&message, TEXT("params"), params);
        send_json(message);
    }
}

static void recheck(struct lsp_server *server, struct slice root) {
    struct lsp_group_list groups = {};
    struct slice_list members = {};
    EACH (entry, server->docs)
        if (slice_equal(root_of(server, entry->key), root))
            PUSH(&members, entry->key);
    if (!members.count)
        return;
    group_for(&groups, root);
    EACH (member, members)
        group_for(&groups, *member);

    struct slice_slice_map overlays = {};
    EACH (entry, server->docs) {
        slice_slice_map_put(&overlays, entry->key, entry->value.text);
        struct slice_option canon = canonical_doc(entry->key);
        if (canon.some)
            slice_slice_map_put(&overlays, canon.value, entry->value.text);
    }
    struct slice root_source = doc_text(server, root);
    struct json_list findings = {};
    struct slice_list read = {};
    check_lsp_hosts(server->hosts, root, root_source, &overlays, &findings, &read);
    EACH (member, members) {
        if (slice_equal(*member, root) || slice_list_has(read, *member))
            continue;
        struct json_list own = {};
        struct slice_list own_read = {};
        check_lsp_hosts((struct slice_list){}, *member, doc_text(server, *member), &overlays, &own,
                        &own_read);
        EACH (item, own) {
            if (needs_app(item))
                continue;
            bool known = false;
            EACH (existing, findings)
                known |= json_equal(*existing, *item);
            if (!known)
                PUSH(&findings, *item);
        }
    }
    EACH (diagnostic, findings) {
        struct slice file = root;
        struct json range = lsp_range(server, (struct slice){}, 0, 0);
        const struct json *original = json_get(diagnostic, TEXT("range"));
        if (original && original->kind == JSON_OBJECT) {
            struct slice_option reported =
                reported_file(server, root, member_text(original, TEXT("file")));
            if (reported.some) {
                file = reported.value;
                struct slice text = doc_text(server, file);
                uint64_t start = 0, end = 0;
                const struct json *s = json_get(original, TEXT("start"));
                const struct json *e = json_get(original, TEXT("end"));
                if (s && s->kind == JSON_UNSIGNED)
                    start = s->whole;
                if (e && e->kind == JSON_UNSIGNED)
                    end = e->whole;
                range = lsp_range(server, text, (uint32_t)start, (uint32_t)end);
            }
        }
        struct lsp_doc *doc = lsp_docs_get(server->docs, file);
        if (doc) {
            const struct json *fixes = json_get(diagnostic, TEXT("fixes"));
            if (fixes && fixes->kind == JSON_ARRAY)
                EACH (fix, fixes->array)
                    PUSH(&doc->fixes, ((struct lsp_fix){range, *fix}));
        }
        struct slice severity = member_text(diagnostic, TEXT("severity"));
        struct json entry = json_object();
        json_set(&entry, TEXT("range"), range);
        json_set(&entry, TEXT("severity"), json_u64(slice_is(severity, "error") ? 1 : 2));
        json_set(&entry, TEXT("code"), json_text(member_text(diagnostic, TEXT("id"))));
        json_set(&entry, TEXT("source"), json_text(TEXT("exact")));
        json_set(&entry, TEXT("message"), json_text(member_text(diagnostic, TEXT("message"))));
        json_set(&entry, TEXT("data"), original ? *original : json_null());
        struct lsp_group *group = group_for(&groups, file);
        PUSH(&group->diagnostics, entry);
    }
    publish(server, root, groups);
}

// ---- Requests ---------------------------------------------------------------------

struct json cli_lsp_capabilities(bool utf8) {
    struct json capabilities = json_object();
    json_set(&capabilities, TEXT("positionEncoding"), json_text(utf8 ? TEXT("utf-8") : TEXT("utf-16")));
    json_set(&capabilities, TEXT("textDocumentSync"), json_u64(1));
    json_set(&capabilities, TEXT("completionProvider"),
             OBJECT({TEXT("triggerCharacters"),
                     JSON_LIST(json_text(TEXT(".")), json_text(TEXT("=")), json_text(TEXT("\"")))}));
    json_set(&capabilities, TEXT("hoverProvider"), json_bool(true));
    json_set(&capabilities, TEXT("signatureHelpProvider"),
             OBJECT({TEXT("triggerCharacters"),
                     JSON_LIST(json_text(TEXT("(")), json_text(TEXT(",")), json_text(TEXT("=")))}));
    json_set(&capabilities, TEXT("definitionProvider"), json_bool(true));
    json_set(&capabilities, TEXT("referencesProvider"), json_bool(true));
    json_set(&capabilities, TEXT("documentSymbolProvider"), json_bool(true));
    json_set(&capabilities, TEXT("renameProvider"), json_bool(true));
    json_set(&capabilities, TEXT("documentFormattingProvider"), json_bool(true));
    json_set(&capabilities, TEXT("codeActionProvider"), json_bool(true));
    struct json result = json_object();
    json_set(&result, TEXT("capabilities"), capabilities);
    return result;
}

static bool position_le(const struct json *a, const struct json *b) {
    const struct json *al = json_get(a, TEXT("line"));
    const struct json *bl = json_get(b, TEXT("line"));
    const struct json *ac = json_get(a, TEXT("character"));
    const struct json *bc = json_get(b, TEXT("character"));
    if (!al || !bl || !ac || !bc || al->kind != JSON_UNSIGNED || bl->kind != JSON_UNSIGNED
        || ac->kind != JSON_UNSIGNED || bc->kind != JSON_UNSIGNED)
        return false;
    if (al->whole != bl->whole)
        return al->whole < bl->whole;
    return ac->whole <= bc->whole;
}

static struct json code_action(const struct lsp_server *server, const struct json *fix_json) {
    const struct json *action = json_get(fix_json, TEXT("action"));
    if (!action || !slice_is(member_text(action, TEXT("kind")), "edit"))
        return json_null();
    if (!slice_is(member_text(fix_json, TEXT("applicability")), "machine-applicable"))
        return json_null();
    const struct json *files = json_get(action, TEXT("files"));
    if (!files || files->kind != JSON_ARRAY)
        return json_null();
    struct json changes = json_object();
    EACH (edit, files->array) {
        struct slice_option canon =
            canonical_doc(path_join(server->cwd, member_text(edit, TEXT("file"))));
        if (!canon.some)
            return json_null();
        struct slice text = doc_text(server, canon.value);
        struct slice revision = cli_fix_revision(text);
        if (!slice_equal(revision, member_text(edit, TEXT("revision"))))
            return json_null();
        struct json_list edits = {};
        const struct json *replacements = json_get(edit, TEXT("replacements"));
        if (replacements && replacements->kind == JSON_ARRAY)
            EACH (replacement, replacements->array) {
                uint64_t start = 0, end = 0;
                const struct json *s = json_get(replacement, TEXT("start"));
                const struct json *e = json_get(replacement, TEXT("end"));
                if (s && s->kind == JSON_UNSIGNED)
                    start = s->whole;
                if (e && e->kind == JSON_UNSIGNED)
                    end = e->whole;
                struct json_list one = {};
                struct json item = json_object();
                json_set(&item, TEXT("range"), lsp_range(server, text, (uint32_t)start, (uint32_t)end));
                json_set(&item, TEXT("newText"), json_text(member_text(replacement, TEXT("text"))));
                PUSH(&edits, item);
                (void)one;
            }
        json_set(&changes, uri_of(server, canon.value), json_array(edits));
    }
    struct json result = json_object();
    json_set(&result, TEXT("title"), json_text(member_text(fix_json, TEXT("title"))));
    json_set(&result, TEXT("kind"), json_text(TEXT("quickfix")));
    json_set(&result, TEXT("edit"), OBJECT({TEXT("changes"), changes}));
    return result;
}

static struct json feature(const struct lsp_server *server, struct slice method,
                           const struct json *params, struct slice file) {
    if (!slice_is(method, "textDocument/codeAction"))
        return json_null();
    const struct lsp_doc *doc = lsp_docs_get(server->docs, file);
    struct json_list actions = {};
    if (!doc)
        return json_array(actions);
    const struct json *requested = json_get(params, TEXT("range"));
    EACH (fix, doc->fixes) {
        const struct json *start = json_get(&fix->range, TEXT("start"));
        const struct json *end = json_get(&fix->range, TEXT("end"));
        const struct json *req_start = requested ? json_get(requested, TEXT("start")) : nullptr;
        const struct json *req_end = requested ? json_get(requested, TEXT("end")) : nullptr;
        if (!req_start || !req_end || !position_le(start, req_end) || !position_le(req_start, end))
            continue;
        struct json action = code_action(server, &fix->fix);
        if (action.kind != JSON_NULL)
            PUSH(&actions, action);
    }
    return json_array(actions);
}

struct lsp_reply {
    bool error;
    int64_t code;
    struct slice message;
    struct json result;
};

static struct lsp_reply request(struct lsp_server *server, struct slice method,
                                const struct json *params) {
    if (server->shutdown)
        return (struct lsp_reply){.error = true, -32600, TEXT("Server has shut down")};
    if (slice_is(method, "initialize")) {
        const struct json *caps = json_get(params, TEXT("capabilities"));
        const struct json *encodings = json_get(json_get(caps, TEXT("general")), TEXT("positionEncodings"));
        server->utf8 = false;
        if (encodings && encodings->kind == JSON_ARRAY)
            EACH (item, encodings->array)
                server->utf8 |= item->kind == JSON_STRING && slice_is(item->string, "utf-8");
        const struct json *options = json_get(params, TEXT("initializationOptions"));
        const struct json *hosts = json_get(options, TEXT("hosts"));
        if (hosts && hosts->kind == JSON_ARRAY) {
            const struct cli_op_spec *check = cli_table_operation(TEXT("check"));
            EACH (item, hosts->array) {
                bool allowed = false;
                if (check && item->kind == JSON_STRING)
                    EACH (host, check->hosts)
                        allowed |= slice_equal(*host, item->string);
                if (!allowed)
                    return (struct lsp_reply){.error = true, -32602, TEXT("Use a host listed by exact help check")};
                if (!slice_list_has(server->hosts, item->string))
                    PUSH(&server->hosts, item->string);
            }
        }
        return (struct lsp_reply){.result = cli_lsp_capabilities(server->utf8)};
    }
    if (slice_is(method, "shutdown")) {
        server->shutdown = true;
        return (struct lsp_reply){.result = json_null()};
    }
    if (slice_in(method, "textDocument/formatting", "textDocument/completion", "textDocument/hover",
                "textDocument/signatureHelp", "textDocument/definition", "textDocument/references",
                "textDocument/documentSymbol", "textDocument/rename", "textDocument/codeAction")) {
        struct slice_option file = doc_path(params);
        if (!file.some)
            return (struct lsp_reply){.error = true, -32602, TEXT("Open a local .contract file")};
        return (struct lsp_reply){.result = feature(server, method, params, file.value)};
    }
    return (struct lsp_reply){.error = true, -32601, TEXT("Method not found")};
}

static void process_dirty(struct lsp_server *server) {
    while (!server->shutdown && server->dirty.count) {
        uint32_t smallest = 0;
        for (uint32_t i = 1; i < server->dirty.count; i++)
            if (slice_compare(server->dirty.at[i], server->dirty.at[smallest]) < 0)
                smallest = i;
        struct slice root = server->dirty.at[smallest];
        memmove(server->dirty.at + smallest, server->dirty.at + smallest + 1,
                (server->dirty.count - smallest - 1) * sizeof *server->dirty.at);
        server->dirty.count--;
        recheck(server, root);
    }
}

struct cli_lsp_result cli_lsp_run(struct slice cwd, bool json_flag) {
    struct cli_lsp_result out = {};
    struct lsp_server server = {.cwd = cwd};
    if (json_flag) {
        out.outcome = cli_outcome_new(cli_lsp_capabilities(false), (struct slice){});
        return out;
    }
    struct slice error = {};
    for (;;) {
        struct json msg = {};
        bool eof = false;
        if (!read_message(&msg, &eof, &error)) {
            if (eof)
                out.served = true;
            else {
                struct json diagnostic = cli_diagnostic_new(&CLI_ARGUMENT_MALFORMED,
                                                            format("Restart the LSP connection. {}", error));
                json_set(&diagnostic, TEXT("class"), json_text(TEXT("finding")));
                struct json_list findings = {};
                PUSH(&findings, diagnostic);
                out.outcome = cli_outcome_refused(findings);
            }
            return out;
        }
        struct slice method = member_text(&msg, TEXT("method"));
        if (slice_is(method, "exit")) {
            if (server.shutdown)
                out.served = true;
            else {
                struct json diagnostic =
                    cli_diagnostic_new(&CLI_ARGUMENT_MALFORMED,
                                       TEXT("Restart the LSP connection. The client sent exit before shutdown."));
                json_set(&diagnostic, TEXT("class"), json_text(TEXT("finding")));
                struct json_list findings = {};
                PUSH(&findings, diagnostic);
                out.outcome = cli_outcome_refused(findings);
            }
            return out;
        }
        const struct json *id = json_get(&msg, TEXT("id"));
        const struct json *params = json_get(&msg, TEXT("params"));
        if (id) {
            if (!server.shutdown && slice_is(method, "textDocument/codeAction") && params) {
                struct slice_option file = doc_path(params);
                if (file.some) {
                    struct slice root = root_of(&server, file.value);
                    if (doc_dirty(&server, root)) {
                        dirty_remove(&server, root);
                        recheck(&server, root);
                    }
                }
            }
            struct lsp_reply reply = request(&server, method, params ? params : &msg);
            struct json response = json_object();
            json_set(&response, TEXT("jsonrpc"), json_text(TEXT("2.0")));
            json_set(&response, TEXT("id"), *id);
            if (reply.error) {
                struct json err = json_object();
                json_set(&err, TEXT("code"), json_i64(reply.code));
                json_set(&err, TEXT("message"), json_text(reply.message));
                json_set(&response, TEXT("error"), err);
            } else
                json_set(&response, TEXT("result"), reply.result);
            send_json(response);
        } else if (!server.shutdown)
            edit(&server, &msg);
        process_dirty(&server);
    }
}
