// contract/cli/src/grants.rs
#include "driver.h"

static const struct slice GRANTS_DEVICES_1[] = {TEXT("exactMIDI")};
static const struct slice GRANTS_DEVICES_2[] = {TEXT("requestMIDIAccess"), TEXT("sendMIDI")};
static const struct grants_device GRANTS_DEVICES_3[] = {
    {.name = TEXT("midi"),
     .without = TEXT("reads `denied` on every host"),
     .sources = {(void *)GRANTS_DEVICES_1, 1, 0},
     .commands = {(void *)GRANTS_DEVICES_2, 2, 0},
     .purpose = TEXT("Plays the pattern on your instruments.")},
};
const struct grants_device_list GRANTS_DEVICES = {(void *)GRANTS_DEVICES_3, 1, 0};
static const struct slice SKIP_1[] = {TEXT("node_modules"), TEXT("target"), TEXT("dist"), TEXT("assets"),
                                      TEXT("strings")};
static const struct slice_list SKIP = {(void *)SKIP_1, 5, 0};
static const struct slice CHILD_CALLS[] = {TEXT("spawn"), TEXT("execFile"), TEXT("execPath")};

// A device use: the first place a file reaches the device, with its span and what it is called.
struct grant_use {
    const struct grants_device *device;
    struct syntax_span span;
    struct slice call;
};
LIST(grant_use_list, struct grant_use);

// A native module's set of grant lines, with the extension it is written under, once it is warned about.
struct grant_seen {
    struct slice extension;
    struct slice_list grants;
};
LIST(grant_seen_list, struct grant_seen);

static bool grants_midi_silent(const struct ast_file *file,
                               struct slice_expr_list_syntax_span_triple_list commands);
static struct lit_list_option grants_read_literals(struct slice path);
static bool grants_depends_on(struct slice root, struct slice package);
static struct slice_u32_slice_triple_option grants_child_process_use(struct slice_list files);

static struct compile_error grants_warning(struct slice id, struct syntax_span span, struct slice_option file,
                                           struct slice message) {
    return (struct compile_error){
        .pass = TEXT("warning"), .id = id, .message = message, .span = span, .file = file};
}

static int grants_path_order(const void *a, const void *b) {
    return path_order(*(const struct slice *)a, *(const struct slice *)b);
}

// Whether a native module's required lines include `line` or `net.fetch`.
static bool grants_module_requires(struct slice_list_syntax_span_slice_triple_list modules,
                                   struct slice line) {
    EACH (m, modules) {
        EACH (required, m->first) {
            if (slice_is(*required, "net.fetch") || slice_equal(*required, line))
                return true;
        }
    }
    return false;
}

// Whether the Contract `sent` shape of an `exactMIDI()` resource is the only one it reads.
static bool grants_reads_sent_only(const struct ast_file *file, const struct resource_decl *resource) {
    if (resource->shape.kind != TYPE_EXPR_NAMED)
        return false;
    EACH (shape, file->shapes) {
        if (!slice_equal(shape->name, resource->shape.named.name))
            continue;
        EACH (field, shape->fields) {
            if (!slice_is(field->name, "sent"))
                return false;
        }
        return true;
    }
    return false;
}

// The commands of a statement list, through `if`, `match` and calls, in order.
static void grants_walk(struct stmt_list stmts, struct slice_expr_list_syntax_span_triple_list *out) {
    EACH (s, stmts) {
        switch (s->kind) {
        case STMT_COMMAND:
            PUSH(out, {s->command.name, s->command.args, s->command.span});
            break;
        case STMT_IF:
            grants_walk(s->if_.then, out);
            grants_walk(s->if_.otherwise, out);
            break;
        case STMT_MATCH:
            grants_walk(s->match.some.second, out);
            grants_walk(s->match.none, out);
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, s->match_arms.arms) {
                grants_walk(arm->body, out);
            }
            break;
        case STMT_CALL:
            grants_walk(s->call.body, out);
            break;
        case STMT_LET:
        case STMT_ASSIGN:
        case STMT_SEND:
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        }
    }
}

// Whether `text` has `word` as one of its words, where a word is a run of letters, digits and `_`.
static bool grants_has_word(struct slice text, struct slice word) {
    uint32_t start = 0, offset = 0;
    while (offset < text.length) {
        uint32_t at = offset;
        uint32_t c = next_code_point(text, &offset);
        if (!is_alphanumeric(c) && c != '_') {
            if (slice_equal(slice_range(text, start, at), word))
                return true;
            start = offset;
        }
    }
    return slice_equal(slice_range(text, start, text.length), word);
}

static bool grants_has_key(const struct strings_strings *strings, struct slice key) {
    return strings && slice_slice_map_has(strings_strings_base_table(strings), key);
}

static bool grants_named_device(struct slice name) {
    EACH (row, DEVICE_DEVICES) {
        if (slice_equal(row->name, name) && row->purpose)
            return true;
    }
    return false;
}

// grants.rs:46-86
struct compile_error_option fetch_grants_warning(const struct fetch_grants *self, const struct ast_file *file,
                                                 const struct plan *plan, struct slice root) {
    if (!queries_has_app_sources(plan))
        return (struct compile_error_option){};
    struct slice entry = path_join(root, TEXT("app.ts"));
    if (path_is_link(entry)) {
        struct slice canonical_entry, canonical_root;
        if (!path_canonical(entry, &canonical_entry, nullptr))
            return (struct compile_error_option){};
        if (!path_canonical(root, &canonical_root, nullptr))
            return (struct compile_error_option){};
        if (!path_starts_with(canonical_entry, canonical_root))
            return (struct compile_error_option){};
    }
    struct slice_list_syntax_span_slice_triple_list modules = grants_module_uses(file);
    struct slice grant = {};
    bool found = false;
    EACH (line, self->lines) {
        if (grants_module_requires(modules, *line))
            continue;
        bool admitted = false;
        EACH (row, plan->fetches) {
            if (grants_admitting(*line, (struct slice_option){}, plan_str(plan, row->origin)).some) {
                admitted = true;
                break;
            }
        }
        if (!admitted) {
            grant = *line;
            found = true;
            break;
        }
    }
    if (!found)
        return (struct compile_error_option){};
    struct grant_set parsed = {};
    struct slice parse_error = {};
    struct slice name = grant_set_parse(grant, &parsed, &parse_error) ? grant : TEXT("net.fetch");
    return (struct compile_error_option){
        true, grants_warning(
                  TEXT("grant-stateless-fetch"), self->span, (struct slice_option){true, entry},
                  format("`{}` has no effect on a stateless TypeScript source. It cannot enable `fetch`. "
                         "For network reads, declare a `source` with a `url` in Contract.",
                         name))};
}

// grants.rs:116-135
void grants_sources(struct slice dir, size_t depth, struct slice_list *out) {
    struct directory_entry_list entries = {};
    if (!directory_entries(dir, &entries, nullptr))
        return;
    EACH (entry, entries) {
        struct slice path = entry->path;
        struct slice name = entry->name;
        if (slice_starts(name, TEXT(".")))
            continue;
        if (path_is_directory(path)) {
            if (depth < 6 && !slice_list_has(SKIP, name))
                grants_sources(path, depth + 1, out);
        } else if ((slice_ends(name, TEXT(".ts")) && !slice_ends(name, TEXT(".d.ts")))
                   || slice_ends(name, TEXT(".rs"))) {
            PUSH(out, path);
        }
    }
}

// grants.rs:138-173
struct slice_expr_list_syntax_span_triple_list grants_commands(const struct ast_file *file) {
    struct slice_expr_list_syntax_span_triple_list out = {};
    EACH (component, file->components) {
        EACH (action, component->actions) {
            grants_walk(action->body, &out);
        }
    }
    return out;
}

// grants.rs:180-199
// Whether the file's MIDI provably reaches no device: it never asks for access, so none is
// granted; it sends only to `""`, no output, whose messages `sent` lists with no device (LLP 1125
// D6); and its `exactMIDI()` reads, by shapes this file declares, `sent` alone, not the `state`
// or ports a grant would change. An activity log of that kind needs no grant.
static bool grants_midi_silent(const struct ast_file *file,
                               struct slice_expr_list_syntax_span_triple_list commands) {
    EACH (command, commands) {
        if (slice_is(command->first, "requestMIDIAccess"))
            return false;
        if (slice_is(command->first, "sendMIDI")) {
            struct expr_list args = command->second;
            if (!args.count || args.at[0].kind != EXPR_STR || args.at[0].str.text.length)
                return false;
        }
    }
    EACH (component, file->components) {
        EACH (resource, component->resources) {
            if (slice_is(resource->source, "exactMIDI") && !grants_reads_sent_only(file, resource))
                return false;
        }
    }
    return true;
}

// grants.rs:203-219
struct syntax_span_slice_pair_option grants_first_use(const struct ast_file *file,
                                                      const struct grants_device *device) {
    struct slice_expr_list_syntax_span_triple_list commands = grants_commands(file);
    if (slice_is(device->name, "midi") && grants_midi_silent(file, commands))
        return (struct syntax_span_slice_pair_option){};
    EACH (component, file->components) {
        EACH (resource, component->resources) {
            if (slice_list_has(device->sources, resource->source))
                return (struct syntax_span_slice_pair_option){
                    true, {resource->span, format("`{}()`", resource->source)}};
        }
    }
    EACH (command, commands) {
        if (slice_list_has(device->commands, command->first))
            return (struct syntax_span_slice_pair_option){true,
                                                          {command->third, format("`{}`", command->first)}};
    }
    return (struct syntax_span_slice_pair_option){};
}

// grants.rs:221-224
static struct lit_list_option grants_read_literals(struct slice path) {
    struct slice text;
    if (!file_read_text(path, &text, nullptr))
        return (struct lit_list_option){};
    struct slice_option extension = path_extension(path);
    return literals(text, extension.some && slice_is(extension.value, "ts"));
}

// grants.rs:227-250
struct slice_list grants_kept_names(struct slice root) {
    struct slice entry = path_join(root, TEXT("app.ts"));
    bool typescript = true;
    if (!path_is_file(entry)) {
        if (!path_is_file(path_join(root, TEXT("data/Cargo.toml"))))
            return (struct slice_list){};
        entry = path_join(root, TEXT("data/src/lib.rs"));
        typescript = false;
    }
    struct lit_list allowed = {};
    struct lit_list_option lits = grants_read_literals(entry);
    if (lits.some) {
        EACH (lit, lits.value) {
            if (lit->grant && !lit->joined)
                PUSH(&allowed, *lit);
        }
    }
    if (allowed.count != 1)
        return (struct slice_list){};
    struct slice_option text = literals_decode_grant(allowed.at[0].text, typescript);
    if (!text.some)
        return (struct slice_list){};
    struct grants grants = {};
    struct slice_list parse_error = {};
    if (!grants_parse(text.value, &grants, &parse_error))
        return (struct slice_list){};
    return grants_secrets(&grants);
}

// grants.rs:253-389
struct compile_error_list grants_check(const struct ast_file *file, struct slice root,
                                       const struct strings_strings *strings) {
    struct compile_error_list out = {};
    if (!path_is_file(path_join(root, TEXT("app.json"))))
        return out;
    struct grant_use_list uses = {};
    EACH (device, GRANTS_DEVICES) {
        struct syntax_span_slice_pair_option first = grants_first_use(file, device);
        if (first.some)
            PUSH(&uses, {.device = device, .span = first.value.first, .call = first.value.second});
    }
    struct slice_list_syntax_span_slice_triple_list modules = grants_module_uses(file);
    // Data code imports @exact/child-process only in an app that depends on
    // it: one small read decides whether to look (LLP 1133.007 D12).
    bool processes = grants_depends_on(root, TEXT("@exact/child-process"));
    if (!uses.count && !modules.count && !processes)
        return out;
    struct slice_list files = {};
    grants_sources(root, 0, &files);
    SORT(&files, grants_path_order);
    struct slice_u32_slice_triple_option children = {};
    if (processes)
        children = grants_child_process_use(files);
    if (!uses.count && !modules.count && !children.some)
        return out;
    // Every file's string literals, or none when one cannot be read with
    // certainty: then a grant may be in it, and nothing is said.
    struct lit_list lits = {};
    EACH (path, files) {
        struct lit_list_option read = grants_read_literals(*path);
        if (!read.some)
            return out;
        EXTEND(&lits, read.value);
    }
    bool typescript = path_is_file(path_join(root, TEXT("app.ts")));
    struct slice base = strings ? strings->base : TEXT("en");
    // A program data code starts (LLP 1133.007 D7, D12): a `process.spawn`
    // line names each, and with none every call is refused.
    if (children.some) {
        bool spawns = false;
        EACH (l, lits) {
            if (slice_contains(l->text, TEXT("process.spawn "))) {
                spawns = true;
                break;
            }
        }
        if (!spawns)
            PUSH(&out, grants_warning(
                           TEXT("grant-missing"), syntax_span_at(children.value.second, 0, 0, 0),
                           (struct slice_option){true, children.value.first},
                           format("`{}` from @exact/child-process starts only a program a `process.spawn` "
                                  "line names, and no file of the app's data module has one: add a line for "
                                  "each program, such as `{}` or `process.spawn /usr/bin/tar`, to the app's "
                                  "grants",
                                  children.value.third, TEXT("process.spawn path:<name>"))));
    }
    EACH (u, uses) {
        const struct grants_device *device = u->device;
        struct slice line = format("device.{}", device->name);
        // A grant built otherwise cannot be read, so it is not warned about;
        // granted with its purpose anywhere settles it; else the first key written.
        struct slice_list_option keys = literals_keys(lits, line);
        if (!keys.some)
            continue;
        bool known = false;
        EACH (k, keys.value) {
            if (grants_has_key(strings, *k)) {
                known = true;
                break;
            }
        }
        if (known)
            continue;
        struct slice_option granted =
            keys.value.count ? (struct slice_option){true, keys.value.at[0]} : (struct slice_option){};
        struct slice key = granted.some ? granted.value : format("purpose.{}", device->name);
        struct slice entry = format("\"{}\": \"{}\"", key, device->purpose);
        bool has_key = grants_has_key(strings, key);
        if (!granted.some) {
            struct slice grant = format("{} {}", line, key);
            struct slice where =
                typescript
                    ? format("app.ts's `export const grants` (`export const grants = '{}';`, a line of "
                             "its own beside any others)",
                             grant)
                    : format("the Rust data crate's `fn grants()` (`\"{}\"`, a line of its own beside "
                             "any others)",
                             grant);
            struct slice strings_too =
                has_key ? TEXT("")
                        : format(", and its purpose to strings/{}.json (`{}`), the text the "
                                 "person is shown when asked",
                                 base, entry);
            PUSH(&out, grants_warning(
                           TEXT("grant-device-missing"), u->span, (struct slice_option){},
                           format("{} {} unless the app grants `{}`, and no file of the app's data module "
                                  "names it: add `{}` to {}{}",
                                  u->call, device->without, line, grant, where, strings_too)));
        } else if (!has_key) {
            PUSH(&out, grants_warning(
                           TEXT("grant-device-missing"), u->span, (struct slice_option){},
                           format("{} needs `{} {}`'s purpose, and strings/{}.json has no \"{}\": add `{}`, "
                                  "the text the person is shown when asked (the build refuses the grant "
                                  "without it)",
                                  u->call, line, key, base, key, entry)));
        }
    }
    // A native module that asks permission (LLP 1133.002 D6, D13): the app
    // writes one of its interface's grant lines.
    EACH (m, modules) {
        bool complete = true, any = false;
        EACH (g, m->first) {
            struct slice_list_option keys = literals_keys(lits, *g);
            if (!keys.some) {
                complete = false;
                break;
            }
            if (keys.value.count)
                any = true;
        }
        if (!complete || any)
            continue;
        struct slice_list lines = {};
        EACH (g, m->first) {
            PUSH(&lines, format("`{}`", *g));
        }
        struct slice last = LAST(m->first) ? *LAST(m->first) : (struct slice){};
        struct slice rest = {};
        struct slice add;
        // A device line names its purpose key; any other its target (`auth.passkey <rp id>`).
        if (slice_strip_prefix(last, TEXT("device."), &rest)) {
            if (!grants_named_device(rest))
                add = format("`{}` to the app's grants", last);
            else
                add = format("`{} purpose.{}` to the app's grants, with its purpose in strings/{}.json", last,
                             rest, base);
            // A line that names no target (LLP 1020.002 D9).
        } else if (slice_in(last, "browser.automation", "payment.google-pay")) {
            add = format("`{}` to the app's grants", last);
        } else {
            add = format("`{} <its target>` to the app's grants", last);
        }
        PUSH(&out, grants_warning(
                       TEXT("grant-missing"), m->second, (struct slice_option){},
                       format("{} answers only under one of {}, and no file of the app's data module names "
                              "one: add {}",
                              m->third, slice_join(lines, TEXT(" or ")), add)));
    }
    return out;
}

// grants.rs:393-401
// Whether the app at `root` lists `package` among its `package.json`'s dependencies, as an app
// does every `@exact/` package it uses.
static bool grants_depends_on(struct slice root, struct slice package) {
    struct slice text;
    if (!file_read_text(path_join(root, TEXT("package.json")), &text, nullptr))
        return false;
    struct json document = {};
    struct slice parse_error = {};
    if (!json_parse(text, &document, &parse_error))
        document = (struct json){};
    struct json dependencies = json_member(&document, TEXT("dependencies"));
    struct json dev_dependencies = json_member(&document, TEXT("devDependencies"));
    return json_get(&dependencies, package) || json_get(&dev_dependencies, package);
}

// grants.rs:406-424
// The first data-module file that imports a name of `@exact/child-process` that starts a program
// (`spawn`, `execFile`, `execPath`): its path, the line, and the name.
static struct slice_u32_slice_triple_option grants_child_process_use(struct slice_list files) {
    EACH (path, files) {
        struct slice_option extension = path_extension(*path);
        if (!extension.some || !slice_is(extension.value, "ts"))
            continue;
        struct slice text;
        if (!file_read_text(*path, &text, nullptr))
            continue;
        uint32_t at = slice_find(text, TEXT("@exact/child-process"), 0);
        if (at == NONE)
            continue;
        uint32_t start = slice_rfind(slice_to(text, at), TEXT("import"));
        if (start == NONE)
            start = 0;
        struct slice statement = slice_range(text, start, at);
        for (size_t i = 0; i < sizeof CHILD_CALLS / sizeof *CHILD_CALLS; i++) {
            if (!grants_has_word(statement, CHILD_CALLS[i]))
                continue;
            uint32_t line = 1;
            for (uint32_t j = 0; j < at; j++)
                line += text.at[j] == '\n';
            return (struct slice_u32_slice_triple_option){true, {*path, line, CHILD_CALLS[i]}};
        }
    }
    return (struct slice_u32_slice_triple_option){};
}

// grants.rs:430-452
struct slice_list_syntax_span_slice_triple_list grants_module_uses(const struct ast_file *file) {
    struct slice_list_syntax_span_slice_triple_list out = {};
    struct grant_seen_list seen = {};
    EACH (m, file->modules) {
        struct json substitute = {};
        struct slice parse_error = {};
        if (!json_parse(m->substitute, &substitute, &parse_error))
            substitute = (struct json){};
        struct json name_grants = json_member(&substitute, TEXT("nameGrants"));
        struct json_list lines = {};
        struct json_list *own = json_is_array(&name_grants);
        if (own) {
            lines = *own;
        } else {
            struct json grant_values = json_member(&substitute, TEXT("grants"));
            struct json_list *array = json_is_array(&grant_values);
            if (array)
                lines = *array;
        }
        struct slice_list grants = {};
        EACH (line, lines) {
            struct slice text;
            if (json_is_text(line, &text))
                PUSH(&grants, text);
        }
        bool repeated = false;
        EACH (s, seen) {
            if (slice_equal(s->extension, m->extension) && slice_list_equal(s->grants, grants)) {
                repeated = true;
                break;
            }
        }
        if (!grants.count || repeated)
            continue;
        struct syntax_span_option used = grants_source_use(file, m->name, true);
        if (!used.some)
            continue;
        PUSH(&seen, {.extension = m->extension, .grants = grants});
        PUSH(&out, {grants, used.value, format("`{}`", m->declared)});
    }
    return out;
}

// grants.rs:454-466
struct syntax_span_option grants_source_use(const struct ast_file *file, struct slice name, bool commands) {
    EACH (component, file->components) {
        EACH (resource, component->resources) {
            if (slice_equal(resource->source, name))
                return (struct syntax_span_option){true, resource->span};
        }
    }
    EACH (component, file->components) {
        EACH (action, component->actions) {
            struct syntax_span_option used = fetches_send_using(action->body, name, commands);
            if (used.some)
                return used;
        }
    }
    return (struct syntax_span_option){};
}
