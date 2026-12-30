// web/src/sdui/publish.rs and stream.rs (LLP 1210.000 D5)
#include "sdui.h"
#include "../base/command.h"

bool web_sdui_used(const struct plan *plan) {
    EACH (fetch, plan->fetches) {
        EACH (header, plan_fetch_parts(plan, fetch->headers)) {
            if (slice_is_ignore_case(header->first, "Accept")
                && slice_is(header->second, "application/vnd.exact.x3rs+bin"))
                return true;
        }
    }
    EACH (node, plan->nodes) {
        struct slice_option tag = sites_literal_text(plan, node, GENERATED_PROP_ID_SEMANTIC_TAG);
        if (tag.some && slice_in(tag.value, "remote-surface", "widget-surface"))
            return true;
    }
    return false;
}

bool web_custom_properties(const struct plan *plan) {
    EACH (binding, plan->bindings) {
        if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_DATASET))
            continue;
        EACH (step, bytecode_instructions_of(plan_code(plan, binding->expr))) {
            if (step->ok && step->value.op == OPCODE_STR) {
                struct str_id id = {(uint32_t)step->value.args.at[0]};
                if (slice_starts(plan_str(plan, id), TEXT("--")))
                    return true;
            }
            break;
        }
    }
    return false;
}

static struct slice digest(struct slice bytes) {
    struct u8_x32 hash = sha256(bytes);
    return base64_text((struct slice){(const char *)hash.at, sizeof hash.at}, BASE64_STANDARD);
}

static bool identifier(char c) {
    return is_ascii_alphanumeric(c) || c == '_' || c == '$';
}

static bool regex_start(char c) {
    return c == '(' || c == ',' || c == '=' || c == ':' || c == '?' || c == '!'
           || c == '&' || c == '|' || c == ';' || c == '{';
}

// web/sdui/src/lib.rs. Only ASCII punctuation delimits literals, so UTF-8 can pass through bytewise.
static struct slice emit_module(struct slice source) {
    struct builder out = {};
    EACH (line, slice_lines(source)) {
        struct slice s = slice_trim(*line);
        if (!s.length || slice_starts(s, TEXT("//")))
            continue;
        for (uint32_t i = 0; i < s.length; i++) {
            char c = s.at[i];
            if (c == ' ') {
                if (out.length && identifier(out.at[out.length - 1]) && i + 1 < s.length
                    && identifier(s.at[i + 1]))
                    put_byte(&out, c);
                continue;
            }
            bool regex = c == '/' && (!out.length || regex_start(out.at[out.length - 1]));
            put_byte(&out, c);
            if (regex || c == '"' || c == '\'' || c == '`') {
                while (++i < s.length) {
                    char next = s.at[i];
                    put_byte(&out, next);
                    if (next == '\\' && i + 1 < s.length)
                        put_byte(&out, s.at[++i]);
                    else if (next == c)
                        break;
                }
            }
        }
        put_byte(&out, '\n');
    }
    return built(&out);
}

static bool entity(struct slice name, uint32_t *code) {
    if (slice_is(name, "quot"))
        *code = '"';
    else if (slice_is(name, "apos"))
        *code = '\'';
    else if (slice_is(name, "amp"))
        *code = '&';
    else if (slice_is(name, "lt"))
        *code = '<';
    else if (slice_is(name, "gt"))
        *code = '>';
    else if (slice_starts(name, TEXT("#x")) || slice_starts(name, TEXT("#X")))
        TRY(slice_u32_radix(slice_from(name, 2), 16, code));
    else if (slice_starts(name, TEXT("#")))
        TRY(slice_u32(slice_from(name, 1), code));
    else
        return false;
    return *code <= 0x10ffff && (*code < 0xd800 || *code > 0xdfff);
}

static struct slice unescape_attr(struct slice raw) {
    if (!slice_contains(raw, TEXT("&")))
        return raw;
    struct builder out = {};
    for (uint32_t i = 0; i < raw.length; i++) {
        if (raw.at[i] == '&') {
            uint32_t end = slice_find(raw, TEXT(";"), i + 1);
            uint32_t code;
            if (end != NONE && entity(slice_range(raw, i + 1, end), &code)) {
                put_code_point(&out, code);
                i = end;
                continue;
            }
        }
        put_byte(&out, raw.at[i]);
    }
    return built(&out);
}

static uint32_t tag_end(struct slice html) {
    char quote = 0;
    for (uint32_t i = 0; i < html.length; i++) {
        char c = html.at[i];
        if (quote) {
            if (c == quote)
                quote = 0;
        } else if (c == '"' || c == '\'')
            quote = c;
        else if (c == '>')
            return i;
    }
    return NONE;
}

struct attribute {
    uint32_t start, value, end;
};

static bool boundary(char c) {
    return is_ascii_space(c) || c == '>' || c == '/';
}

static bool find_attr(struct slice tag, const char *name, struct attribute *out) {
    uint32_t i = 1;
    while (i < tag.length && !boundary(tag.at[i]))
        i++;
    while (i < tag.length) {
        uint32_t start = i;
        while (i < tag.length && is_ascii_space(tag.at[i]))
            i++;
        if (i == tag.length || tag.at[i] == '>' || tag.at[i] == '/')
            break;
        uint32_t key = i;
        while (i < tag.length && !boundary(tag.at[i]) && tag.at[i] != '=')
            i++;
        struct slice attr = slice_range(tag, key, i);
        while (i < tag.length && is_ascii_space(tag.at[i]))
            i++;
        if (i == tag.length || tag.at[i] != '=')
            continue;
        i++;
        while (i < tag.length && is_ascii_space(tag.at[i]))
            i++;
        if (i == tag.length)
            break;
        char quote = tag.at[i];
        if (quote != '"' && quote != '\'') {
            while (i < tag.length && !is_ascii_space(tag.at[i]) && tag.at[i] != '>')
                i++;
            continue;
        }
        uint32_t value = ++i;
        while (i < tag.length && tag.at[i] != quote)
            i++;
        if (i == tag.length)
            break;
        i++;
        if (slice_is_ignore_case(attr, name)) {
            *out = (struct attribute){start, value, i};
            return true;
        }
    }
    return false;
}

void web_escape_style(struct builder *out, struct slice css) {
    for (uint32_t i = 0; i < css.length;) {
        if (css.at[i] == '<') {
            struct slice rest = slice_from(css, i);
            if (rest.length >= 7 && slice_is_ignore_case(slice_to(rest, 7), "</style")) {
                put(out, TEXT("<\\2f style"));
                i += 7;
                continue;
            }
            if (slice_starts(rest, TEXT("<!--"))) {
                put(out, TEXT("\\3c !--"));
                i += 4;
                continue;
            }
        }
        put_byte(out, css.at[i++]);
    }
}

struct stylesheet {
    struct builder css;
    struct slice_slice_map rules;
    bool custom;
};

static void rewrite_style(struct stylesheet *sheet, struct builder *out, struct slice tag) {
    struct attribute attr;
    if (slice_starts(tag, TEXT("</")) || slice_starts(tag, TEXT("<!")) || !find_attr(tag, "style", &attr)) {
        put(out, tag);
        return;
    }
    struct slice decl = unescape_attr(slice_trim(slice_range(tag, attr.value, attr.end - 1)));
    if (sheet->custom) {
        struct slice marker = format("data-exact-style=\"{}\"", sheet->css.length);
        put_format(&sheet->css, "[{}]{{{}}}", marker, decl);
        put_format(out, "{} {}{}", slice_to(tag, attr.start), marker, slice_from(tag, attr.end));
        return;
    }
    const struct slice *existing = slice_slice_map_get(sheet->rules, decl);
    struct slice class = existing ? *existing : format("x3s-{}", sheet->rules.count);
    if (!existing) {
        slice_slice_map_put(&sheet->rules, decl, class);
        put_format(&sheet->css, ".{}{{{}}}", class, decl);
    }
    struct slice bare = format("{}{}", slice_to(tag, attr.start), slice_from(tag, attr.end));
    struct attribute classes;
    if (find_attr(bare, "class", &classes)) {
        put_format(out, "{}{} {}", slice_to(bare, classes.value), class, slice_from(bare, classes.value));
    } else {
        uint32_t close = bare.length - (slice_ends(bare, TEXT("/>")) ? 2 : 1);
        put_format(out, "{} class=\"{}\"{}", slice_to(bare, close), class, slice_from(bare, close));
    }
}

static struct slice document_styles(struct slice html, bool custom) {
    struct stylesheet sheet = {.custom = custom};
    struct builder out = {};
    uint32_t open;
    while ((open = slice_find(html, TEXT("<"), 0)) != NONE) {
        put(&out, slice_to(html, open));
        html = slice_from(html, open);
        struct slice close = {};
        if (slice_starts(html, TEXT("<script")))
            close = TEXT("</script>");
        else if (slice_starts(html, TEXT("<style")))
            close = TEXT("</style>");
        if (close.length) {
            uint32_t end = slice_find(html, close, 0);
            if (end != NONE) {
                put(&out, slice_to(html, end + close.length));
                html = slice_from(html, end + close.length);
                continue;
            }
        }
        uint32_t end = tag_end(html);
        if (end == NONE)
            break;
        rewrite_style(&sheet, &out, slice_to(html, end + 1));
        html = slice_from(html, end + 1);
    }
    put(&out, html);
    html = built(&out);
    if (!sheet.css.length)
        return html;
    uint32_t at = slice_find(html, TEXT("</style>"), 0);
    bool standalone = at == NONE;
    if (standalone)
        at = slice_find(html, TEXT("</head>"), 0);
    if (at == NONE)
        return html;
    struct builder result = {};
    put(&result, slice_to(html, at));
    if (standalone)
        put(&result, TEXT("<style>"));
    web_escape_style(&result, built(&sheet.css));
    if (standalone)
        put(&result, TEXT("</style>"));
    put(&result, slice_from(html, at));
    return built(&result);
}

static bool append_hash(struct builder *policy, struct slice hash) {
    struct u8_list bytes = {};
    struct slice error = {};
    if (hash.length != 44 || !base64_bytes(hash, BASE64_STANDARD, &bytes, &error) || bytes.count != 32)
        return false;
    put_format(policy, " 'sha256-{}'", hash);
    return true;
}

static bool inline_hashes(struct builder *policy, struct slice html, bool scripts, struct slice map_hash) {
    struct slice open = scripts ? TEXT("<script") : TEXT("<style");
    struct slice close = scripts ? TEXT("</script>") : TEXT("</style>");
    struct slice_set seen = {};
    if (scripts) {
        TRY(append_hash(policy, map_hash));
        slice_set_add(&seen, map_hash);
    }
    while (slice_split_once(html, open, nullptr, &html)) {
        if (!html.length || !(html.at[0] == '>' || (is_ascii_space(html.at[0]) && html.at[0] != '\f')))
            continue;
        uint32_t end = tag_end(html);
        if (end == NONE)
            break;
        struct slice attrs = slice_to(html, end), body;
        if (!slice_split_once(slice_from(html, end + 1), close, &body, &html))
            break;
        if (scripts && (slice_contains(attrs, TEXT("src="))
                        || slice_contains(attrs, TEXT("type=\"application/json\""))))
            continue;
        struct slice hash = digest(body);
        if (!scripts || slice_set_add(&seen, hash))
            TRY(append_hash(policy, hash));
    }
    return true;
}

static bool document_policy(struct slice html, struct slice map_hash, bool workers, struct slice *out) {
    struct builder policy = {};
    put(&policy, TEXT("script-src 'self'"));
    TRY(inline_hashes(&policy, html, true, map_hash));
    put(&policy, TEXT("; style-src 'self'"));
    TRY(inline_hashes(&policy, html, false, (struct slice){}));
    put(&policy, TEXT("; frame-src 'none'; worker-src "));
    put(&policy, workers ? TEXT("'self'") : TEXT("'none'"));
    put(&policy, TEXT("; object-src 'none'; base-uri 'none'; frame-ancestors 'self'"));
    *out = built(&policy);
    return true;
}

// The offline worker itself is emitted after the document and its digests.
static bool owned_worker(const struct web_projection *context) {
    if (context->local_workers)
        return true;
    struct json host = json_member(&context->manifest->json, TEXT("host"));
    struct json web = json_member(&host, TEXT("web"));
    struct json offline = json_member(&web, TEXT("offline"));
    if ((offline.kind == JSON_BOOL && offline.boolean) || offline.kind == JSON_OBJECT)
        return true;
    EACH (file, context->assets.files) {
        if (slice_in(file->key, "exact-offline.js", "exact-pkg/notifications/push-worker.js")
            || slice_starts(file->key, TEXT("exact-pkg/barcode-scanner/")))
            return true;
    }
    return false;
}

static const char host_core[] = {
#embed "../../../web/sdui/src/host-core.mjs"
};
static const char cell_graph[] = {
#embed "../../../web/sdui/src/cell-graph.mjs"
};
static const char chart[] = {
#embed "../../../web/src/sdui/chart.mjs"
};
static const char math_js[] = {
#embed "../../../web/sdui/src/math.mjs"
};
static const char diagram[] = {
#embed "../../../web/sdui/src/diagram.mjs"
};
static const char surface_host[] = {
#embed "../../../web/sdui/src/surface-host.mjs"
};
static const char webview_bridge[] = {
#embed "../../../web/sdui/src/webview-bridge.mjs"
};
static const char exact_stream[] = {
#embed "../../../web/sdui/src/exact-stream.mjs"
};

static const struct slice_slice_pair modules[] = {
    {TEXT("host-core"), {host_core, sizeof host_core}},
    {TEXT("cell-graph"), {cell_graph, sizeof cell_graph}},
    {TEXT("chart"), {chart, sizeof chart}},
    {TEXT("math"), {math_js, sizeof math_js}},
    {TEXT("diagram"), {diagram, sizeof diagram}},
    {TEXT("surface-host"), {surface_host, sizeof surface_host}},
    {TEXT("webview-bridge"), {webview_bridge, sizeof webview_bridge}},
};

bool web_sdui_attach(struct web_projection *context, struct slice_slice_pair_list pages, struct slice *error) {
    if (!web_sdui_used(context->plan))
        return true;
    struct slice_slice_map *files = &context->assets.files;
    struct json metadata = json_object(), imports = json_object(), integrity = json_object();
    EACH (module, LIST_AT(struct slice_slice_pair_list, modules)) {
        struct slice spec = format("exact-sdui/{}", module->first);
        struct slice path = format("sdui/{}.mjs", module->first);
        struct slice url = format("/{}", path);
        struct slice emitted = emit_module(module->second);
        struct slice sri = format("sha256-{}", digest(emitted));
        json_set(&imports, spec, json_text(url));
        json_set(&integrity, url, json_text(sri));
        json_set(&metadata, spec, OBJECT({TEXT("url"), json_text(url)}, {TEXT("integrity"), json_text(sri)},
                                         {TEXT("bytes"), json_u64(emitted.length)}));
        slice_slice_map_put(files, path, emitted);
    }
    struct slice stream = emit_module((struct slice){exact_stream, sizeof exact_stream});
    struct slice stream_sri = format("sha256-{}", digest(stream));
    slice_slice_map_put(files, TEXT("sdui/exact-stream.mjs"), stream);
    // All map keys and paths come from the fixed module list above.
    struct slice map = json_print(OBJECT({TEXT("imports"), imports}, {TEXT("integrity"), integrity}));
    struct slice map_hash = digest(map);
    struct slice scripts = format("<script type=\"importmap\">{}</script>"
                                  "<script type=\"module\" async src=\"/sdui/exact-stream.mjs\" "
                                  "integrity=\"{}\"></script>", map, stream_sri);
    bool custom = web_custom_properties(context->plan);
    bool workers = owned_worker(context);
    struct json policies = json_object();
    EACH (route, pages) {
        struct slice *file = slice_slice_map_get(*files, route->second);
        if (!file || json_get(&policies, route->second) || !text_is_utf8(*file))
            continue;
        struct slice html = document_styles(*file, custom);
        uint32_t head = slice_find(html, TEXT("</head>"), 0);
        if (head == NONE)
            continue;
        struct slice updated = format("{}{}{}", slice_to(html, head), scripts, slice_from(html, head));
        struct slice policy;
        if (!document_policy(updated, map_hash, workers, &policy)) {
            *error = format("SDUI CSP policy error on {}: InvalidDigest", route->second);
            return false;
        }
        *file = updated;
        json_set(&policies, route->second, json_text(policy));
    }
    struct json bootstrap = OBJECT({TEXT("url"), json_text(TEXT("/sdui/exact-stream.mjs"))},
                                   {TEXT("integrity"), json_text(stream_sri)});
    struct json manifest = OBJECT({TEXT("streamScript"), bootstrap}, {TEXT("modules"), metadata},
                                  {TEXT("policies"), policies});
    slice_slice_map_put(files, TEXT("sdui-csp.json"), json_print_pretty(manifest));
    return true;
}
