// contract/lower/src/bundled.rs
#include "lower.h"

static const struct slice BUNDLED_1[] = {TEXT("assets"), TEXT("deck")};
static const struct slice_list BUNDLED = {(void *)BUNDLED_1, 2, 0};

static struct lower_error_option bundled_marker_refusal(struct slice root, struct slice source,
                                                        struct syntax_span span);
static struct slice_option bundled_svg_path(struct slice source);
static bool bundled_image_svg(struct slice root, struct slice path, struct lower_reads *reads,
                              struct slice_list *out, struct slice *error);
static bool bundled_utf8_error(struct slice text, struct slice *why);
static bool bundled_image_file(struct slice source);

// What reading one SVG under a bundled folder gave, kept for each path.
struct bundled_image {
    bool ok;
    struct slice_list warnings;
    struct slice error;
};
MAP(bundled_image_map, struct slice, struct bundled_image, slice_order);

// A literal source at one place of the view.
struct bundled_seen {
    struct slice what;
    struct slice source;
    struct syntax_span span;
};

static int bundled_compare(uint32_t a, uint32_t b) {
    return (a > b) - (a < b);
}

static int bundled_seen_order(const void *a, const void *b) {
    const struct bundled_seen *x = a;
    const struct bundled_seen *y = b;
    int order = slice_order(&x->what, &y->what);
    if (!order)
        order = slice_order(&x->source, &y->source);
    if (!order)
        order = bundled_compare(x->span.line, y->span.line);
    if (!order)
        order = bundled_compare(x->span.col, y->span.col);
    if (!order)
        order = bundled_compare(x->span.end_col, y->span.end_col);
    if (!order)
        order = bundled_compare(x->span.source_id, y->span.source_id);
    if (!order)
        order = bundled_compare(x->span.expression.some, y->span.expression.some);
    if (!order && x->span.expression.some)
        order = bundled_compare(x->span.expression.value, y->span.expression.value);
    return order;
}
SET(bundled_seen_set, struct bundled_seen, bundled_seen_order);

// The state of one check while it walks the view.
struct bundled_check_state {
    struct slice root;
    bool native;
    struct lower_reads *reads;
    struct lower_error_list out, warnings;
    struct bundled_seen_set seen;
    struct bundled_image_map images;
};

static void bundled_push(struct lower_error_list *list, struct lower_error_option error) {
    if (error.some)
        PUSH(list, error.value);
}

// The diagnostic for an SVG source on a native host, with one reason and its fix.
static struct lower_error bundled_svg_diagnostic(struct slice source, struct syntax_span span,
                                                 struct slice reason, struct slice fix) {
    return (struct lower_error){
        TEXT("lower-image-svg"),
        format("image source `{}` on native hosts: {}. To fix it, {}", source, reason, fix), span};
}

// One literal source of the view, checked as bundled.rs checks it.
static void bundled_check_visit(void *context, struct slice what, struct slice source,
                                struct syntax_span span) {
    struct bundled_check_state *state = context;
    // Inlined components can repeat a literal at the same source location.
    struct bundled_seen seen = {what, source, span};
    if (!bundled_seen_set_add(&state->seen, seen))
        return;
    if (slice_equal(what, BUNDLED_MARKER)) {
        bundled_push(&state->out, bundled_marker_refusal(state->root, source, span));
        return;
    }
    if (slice_equal(what, POINTS_SOURCE) || slice_equal(what, COLOR)) {
        bundled_push(&state->out, points_refusal(what, state->root, source, span));
        return;
    }
    bundled_push(&state->out, bundled_refusal(what, source, span));
    if (!slice_equal(what, TEXT("image source")))
        return;
    struct slice_option path = bundled_svg_path(source);
    if (!path.some)
        return;
    bool fresh = false;
    struct bundled_image *image = bundled_image_map_entry(&state->images, path.value, &fresh);
    if (fresh)
        image->ok = bundled_image_svg(state->root, path.value, state->reads, &image->warnings, &image->error);
    if (image->ok) {
        EACH (reason, image->warnings) {
            PUSH(&state->warnings,
                 bundled_svg_diagnostic(
                     source, span, *reason,
                     TEXT("rewrite the named construct as static SVG shapes or use a raster image; "
                          "use inline SVG for animation")));
        }
        return;
    }
    struct lower_error_list *target = state->native ? &state->out : &state->warnings;
    struct slice reason = format("the SVG parser refuses this file: {}", image->error);
    PUSH(target, bundled_svg_diagnostic(source, span, reason, TEXT("correct the SVG or use a raster image")));
}

// bundled.rs:16-66
struct lower_error_list_lower_error_list_pair bundled_check(struct ast_node_list view, struct slice root,
                                                            bool native, struct lower_reads *reads) {
    struct bundled_check_state state = {.root = root, .native = native, .reads = reads};
    bundled_sources(view, bundled_check_visit, &state);
    return (struct lower_error_list_lower_error_list_pair){state.out, state.warnings};
}

// Records one literal image source of the file; a direct use keeps its diagnostics.
static void svg_images_visit(void *context, const struct expr *expr, bool direct) {
    struct svg_images *images = context;
    struct slice_option source = bundled_literal(expr);
    if (!source.some)
        return;
    struct slice_option path = bundled_svg_path(source.value);
    if (!path.some)
        return;
    bool fresh = false;
    bool *required = slice_bool_map_entry(&images->direct, path.value, &fresh);
    if (fresh) {
        PUSH(&images->paths, path.value);
        *required = direct;
    } else {
        *required = *required || direct;
    }
}

// bundled.rs:83-105
struct svg_images svg_images_collect(const struct ast_file *file) {
    struct expanded expanded = {};
    struct syntax_error error = {};
    if (!inline_expand(file, &expanded, &error))
        expanded = (struct expanded){};
    struct lower_bundled_scope scope = {.component = &expanded.root};
    struct svg_images images = {};
    lower_bundled_scope_nodes(&scope, expanded.root.view, svg_images_visit, &images);
    return images;
}

// bundled.rs:139-145
struct slice_option bundled_literal(const struct expr *expr) {
    switch (expr->kind) {
    case EXPR_STR:
        return (struct slice_option){true, expr->str.text};
    case EXPR_TEMPLATE:
        return symbols_constant(expr->template.parts);
    default:
        return (struct slice_option){};
    }
}

// Whether a name is bound by an arrow, a `let` or a `match` arm inside the scope.
static bool bundled_bound(const struct lower_bundled_scope *self, struct slice name) {
    EACH (item, self->items)
        if (slice_equal(item->first, name))
            return true;
    return false;
}

// The initializer of the state or derive named `name`; states come first.
static const struct expr *bundled_binding(const struct lower_bundled_scope *self, struct slice name) {
    EACH (binding, self->component->states)
        if (slice_equal(binding->name, name))
            return &binding->expr;
    EACH (binding, self->component->derives)
        if (slice_equal(binding->name, name))
            return &binding->expr;
    return nullptr;
}

// bundled.rs:155-170
struct expr_list lower_bundled_scope_list(const struct lower_bundled_scope *self, const struct expr *value) {
    const struct expr *target = value;
    if (value->kind == EXPR_IDENT && !bundled_bound(self, value->ident.name))
        target = bundled_binding(self, value->ident.name);
    if (target && target->kind == EXPR_LIST)
        return target->list.items;
    return (struct expr_list){};
}

// bundled.rs:172-177
struct expr_list lower_bundled_scope_at(const struct lower_bundled_scope *self, const struct expr *subject) {
    if (subject->kind == EXPR_CALL && slice_is(subject->call.name, "at") && subject->call.args.count == 2)
        return lower_bundled_scope_list(self, &subject->call.args.at[0]);
    return (struct expr_list){};
}

struct bundled_scope_visit {
    struct lower_bundled_scope *self;
    void (*visit)(void *context, const struct expr *, bool);
    void *context;
};

static void bundled_scope_media(void *context, struct slice what, const struct expr *value) {
    struct bundled_scope_visit *call = context;
    if (slice_is(what, "image source"))
        lower_bundled_scope_results(call->self, value, true, call->visit, call->context);
}

// bundled.rs:179-203
void lower_bundled_scope_nodes(struct lower_bundled_scope *self, struct ast_node_list nodes,
                               void (*visit)(void *context, const struct expr *, bool), void *context) {
    EACH (node, nodes) {
        struct bundled_scope_visit call = {self, visit, context};
        bundled_media(node, bundled_scope_media, &call);
        EACH (pair, ast_node_scoped_child_lists(node)) {
            if (!pair->first.count)
                continue;
            uint32_t depth = self->items.count;
            EACH (name, pair->second.names) {
                struct expr_list entries = {};
                if (node->kind == AST_NODE_EACH && slice_equal(node->each.var, *name))
                    entries = lower_bundled_scope_list(self, &node->each.list);
                else if (node->kind == AST_NODE_MATCH)
                    entries = lower_bundled_scope_at(self, &node->match.subject);
                struct slice_expr_list_pair item = {*name, entries};
                PUSH(&self->items, item);
            }
            lower_bundled_scope_nodes(self, pair->first, visit, context);
            self->items.count = depth;
        }
    }
}

// bundled.rs:206-234
void lower_bundled_scope_results(struct lower_bundled_scope *self, const struct expr *e, bool direct,
                                 void (*visit)(void *context, const struct expr *, bool), void *context) {
    if (e->kind == EXPR_IDENT) {
        for (uint32_t i = self->items.count; i-- > 0;) {
            if (slice_equal(self->items.at[i].first, e->ident.name)) {
                EACH (entry, self->items.at[i].second)
                    visit(context, entry, false);
                return;
            }
        }
        return;
    }
    if (e->kind == EXPR_MATCH || (e->kind == EXPR_ENUM_MATCH && !e->enum_match.outcome))
        direct = false;
    else if (e->kind != EXPR_TERNARY && e->kind != EXPR_LET) {
        visit(context, e, direct);
        return;
    }
    // The first operand is the condition, subject or let initializer.
    struct expr_ref_binds_pair_list operands = expr_scoped_operands(e);
    for (uint32_t k = 1; k < operands.count; k++) {
        const struct expr_ref_binds_pair *operand = &operands.at[k];
        uint32_t depth = self->items.count;
        EACH (name, operand->second.names) {
            struct expr_list entries = {};
            if (e->kind == EXPR_MATCH)
                entries = lower_bundled_scope_at(self, e->match.subject);
            struct slice_expr_list_pair item = {*name, entries};
            PUSH(&self->items, item);
        }
        lower_bundled_scope_results(self, operand->first, direct, visit, context);
        self->items.count = depth;
    }
}

struct bundled_sources_call {
    void (*visit)(void *context, struct slice, struct slice, struct syntax_span);
    void *context;
    struct slice what;
};

static void bundled_sources_literal(void *context, struct slice source, struct syntax_span span) {
    struct bundled_sources_call *call = context;
    call->visit(call->context, call->what, source, span);
}

static void bundled_sources_media(void *context, struct slice what, const struct expr *value) {
    struct bundled_sources_call *call = context;
    call->what = what;
    bundled_literals(value, bundled_sources_literal, call);
}

// bundled.rs:237-261
void bundled_sources(struct ast_node_list view,
                     void (*visit)(void *context, struct slice, struct slice, struct syntax_span),
                     void *context) {
    struct bundled_sources_call call = {visit, context, {}};
    EACH (entry, ast_node_walk(view)) {
        const struct ast_node *node = *entry;
        bundled_media(node, bundled_sources_media, &call);
        if (node->kind != AST_NODE_ELEMENT || !slice_is(node->element.tag, "exact-map"))
            continue;
        EACH (list, node->element.attrs) {
            EACH (part, expr_walk(&list->value)) {
                const struct expr *named = *part;
                if (named->kind != EXPR_NAMED_ARG)
                    continue;
                struct slice what;
                if (slice_is(list->name, "markers") && slice_is(named->named_arg.name, "image"))
                    what = BUNDLED_MARKER;
                else if (slice_is(list->name, "points") && slice_is(named->named_arg.name, "src"))
                    what = POINTS_SOURCE;
                else if (slice_is(list->name, "points") && slice_is(named->named_arg.name, "color"))
                    what = COLOR;
                else
                    continue;
                call.what = what;
                bundled_literals(named->named_arg.value, bundled_sources_literal, &call);
            }
        }
    }
}

// bundled.rs:265-267
struct slice_option bundled_extension(struct slice source) {
    return path_extension(source);
}

// Whether the file's extension is one of the raster formats a map takes.
static bool bundled_image_file(struct slice source) {
    struct slice_option extension = bundled_extension(source);
    return extension.some && slice_in(extension.value, "png", "jpg", "jpeg", "webp");
}

// A map finds a marker's picture among the app's own files, or by its name in SF Symbols.
// bundled.rs:270-295
static struct lower_error_option bundled_marker_refusal(struct slice root, struct slice source,
                                                        struct syntax_span span) {
    struct slice message;
    struct slice symbol;
    if (slice_strip_prefix(source, TEXT("symbol:"), &symbol)) {
        if (slice_starts(symbol, TEXT("sf/")))
            return (struct lower_error_option){};
        struct slice sf = symbols_apple_symbol_name(symbol);
        if (!sf.length)
            message = format("{} `{}` is no SF Symbol. Write `symbol:sf/<name>`.", BUNDLED_MARKER, source);
        else
            message = format("{} `{}` is a role. On a map, write its SF Symbol, `symbol:sf/{}`.",
                             BUNDLED_MARKER, source, sf);
    } else if (slice_starts(source, TEXT("assets/")) && !bundled_is_outside(source)
               && bundled_image_file(source) && path_is_file(path_join(root, source))) {
        return (struct lower_error_option){};
    } else {
        message = format("{} `{}` is not a file of the app. Add a PNG or JPEG file under assets/ and write "
                         "\"assets/<name>\".",
                         BUNDLED_MARKER, source);
    }
    return (struct lower_error_option){true, {TEXT("lower-asset-path"), message, span}};
}

// bundled.rs:297-326
void bundled_media(const struct ast_node *node,
                   void (*source)(void *context, struct slice, const struct expr *), void *context) {
    if (node->kind != AST_NODE_ELEMENT)
        return;
    struct slice tag = node->element.tag;
    struct slice what;
    if (slice_is(tag, "image"))
        what = TEXT("image source");
    else if (slice_is(tag, "video"))
        what = TEXT("video source");
    else if (slice_is(tag, "audio"))
        what = TEXT("audio source");
    else if (slice_is(tag, "source"))
        what = TEXT("media source");
    else
        return;
    const struct expr *value = FIRST(node->element.positional);
    if (value)
        source(context, what, value);
    if (slice_is(tag, "video") || slice_is(tag, "audio") || slice_is(tag, "source")) {
        EACH (a, node->element.attrs) {
            if (slice_is(a->name, "src"))
                source(context, what, &a->value);
            else if (slice_is(a->name, "poster"))
                source(context, TEXT("video poster"), &a->value);
        }
    }
}

// bundled.rs:328-336
static struct slice_option bundled_svg_path(struct slice source) {
    struct slice path = source;
    while (slice_starts(path, TEXT("./")))
        path = slice_from(path, 2);
    struct slice folder = {};
    bool has_folder = slice_split_once(path, TEXT("/"), &folder, nullptr);
    bool svg = slice_ends(slice_ascii_lower(path), TEXT(".svg"));
    if (plan_is_portable_asset_path(path) && svg && has_folder && slice_list_has(BUNDLED, folder))
        return (struct slice_option){true, path};
    return (struct slice_option){};
}

// A literal SVG under a bundled folder; remote, mutable and computed sources and files
// unavailable at build are the host's to check at run time.
// bundled.rs:340-362
static bool bundled_image_svg(struct slice root, struct slice path, struct lower_reads *reads,
                              struct slice_list *out, struct slice *error) {
    *out = (struct slice_list){};
    struct slice full = path_join(root, path);
    struct u8_list bytes = {};
    struct file_error read_error = {};
    bool loaded = file_read(full, &bytes, &read_error);
    if (reads) {
        struct u8_x32_option digest = {};
        if (loaded)
            digest = (struct u8_x32_option){true, cx_digest(bytes)};
        struct asset_read svg = {.kind = ASSET_READ_SVG, .svg = {.first = full, .second = digest}};
        PUSH(&reads->assets, svg);
    }
    if (!loaded)
        return true;
    // Native loaders identify raster formats by bytes, regardless of the suffix.
    if (bundled_raster(bytes))
        return true;
    struct slice text = text_of_bytes(bytes);
    struct slice why = {};
    if (bundled_utf8_error(text, &why)) {
        *error = why;
        return false;
    }
    struct document document = {};
    struct svg_file_error svg_error = {};
    if (!svg_file_parse(text, &document, &svg_error)) {
        *error = format("line {}: {}", svg_error.line, svg_error.message);
        return false;
    }
    *out = document.warnings;
    return true;
}

// The text of Rust's `Utf8Error` for `text`, when `text` is not valid UTF-8.
static bool bundled_utf8_error(struct slice text, struct slice *why) {
    uint32_t at = 0;
    while (at < text.length) {
        uint8_t first = text.at[at];
        if (first < 0x80) {
            at++;
            continue;
        }
        uint32_t width = first >= 0xC2 && first <= 0xDF   ? 2
                         : first >= 0xE0 && first <= 0xEF ? 3
                         : first >= 0xF0 && first <= 0xF4 ? 4
                                                          : 0;
        if (!width) {
            *why = format("invalid utf-8 sequence of {} bytes from index {}", 1, at);
            return true;
        }
        for (uint32_t k = 1; k < width; k++) {
            if (at + k >= text.length) {
                *why = format("incomplete utf-8 byte sequence from index {}", at);
                return true;
            }
            uint8_t next = text.at[at + k];
            uint8_t low = 0x80, high = 0xBF;
            if (k == 1) {
                if (first == 0xE0)
                    low = 0xA0;
                else if (first == 0xED)
                    high = 0x9F;
                else if (first == 0xF0)
                    low = 0x90;
                else if (first == 0xF4)
                    high = 0x8F;
            }
            if (next < low || next > high) {
                *why = format("invalid utf-8 sequence of {} bytes from index {}", k, at);
                return true;
            }
        }
        at += width;
    }
    return false;
}

// Whether the bytes at `start` begin with `text`.
static bool bundled_window(struct slice bytes, uint32_t start, struct slice text) {
    return bytes.length >= start + text.length
           && slice_equal(slice_range(bytes, start, start + text.length), text);
}

// bundled.rs:364-379
bool bundled_raster(struct u8_list bytes) {
    struct slice b = text_of_bytes(bytes);
    return slice_starts(b, TEXT("\x89PNG\r\n\x1a\n")) || slice_starts(b, TEXT("\xff\xd8\xff"))
           || slice_starts(b, TEXT("GIF87a")) || slice_starts(b, TEXT("GIF89a"))
           || (slice_starts(b, TEXT("RIFF")) && bundled_window(b, 8, TEXT("WEBP")))
           || slice_starts(b, TEXT("BM")) || slice_starts(b, TEXT("II*\0")) || slice_starts(b, TEXT("MM\0*"))
           || slice_starts(b, TEXT("\0\0\x01\0"))
           || (bundled_window(b, 4, TEXT("ftyp")) && b.length >= 12
               && slice_in(slice_range(b, 8, 12), "avif", "avis", "heic", "heix", "hevc", "hevx", "mif1",
                           "msf1"));
}

// The literal strings `e` can be: a string, a template of literals, either arm of a choice.
// bundled.rs:383-400
void bundled_literals(const struct expr *e, void (*visit)(void *context, struct slice, struct syntax_span),
                      void *context) {
    switch (e->kind) {
    case EXPR_TERNARY:
        bundled_literals(e->ternary.yes, visit, context);
        bundled_literals(e->ternary.no, visit, context);
        return;
    case EXPR_LET:
        bundled_literals(e->let.body, visit, context);
        return;
    case EXPR_SOME:
        bundled_literals(e->some.value, visit, context);
        return;
    case EXPR_CALL:
        if (slice_equal(e->call.name, BUILTIN_SOME)) {
            EACH (arg, e->call.args)
                bundled_literals(arg, visit, context);
            return;
        }
        break;
    default:
        break;
    }
    struct slice_option source = bundled_literal(e);
    if (source.some)
        visit(context, source.value, expr_span(e));
}

// The refusal for one literal source, when it is a relative file path
// whose first folder is not one the build bundles.
// bundled.rs:404-425
struct lower_error_option bundled_refusal(struct slice what, struct slice source, struct syntax_span span) {
    if (!bundled_is_outside(source))
        return (struct lower_error_option){};
    // The file name: the text after the last `/` or `\`.
    struct slice name = source;
    for (uint32_t i = source.length; i-- > 0;) {
        if (source.at[i] == '/' || source.at[i] == '\\') {
            name = slice_from(source, i + 1);
            break;
        }
    }
    // `Assets/` resolves on a Mac's case-insensitive volume and nowhere
    // case-sensitive (Linux, a web server): the folder's own spelling.
    struct slice_option first = {};
    EACH (piece, slice_split(source, TEXT("/"))) {
        if (piece->length && !slice_is(*piece, ".")) {
            first = (struct slice_option){true, *piece};
            break;
        }
    }
    struct slice_option folder = {};
    if (first.some) {
        EACH (folder_name, BUNDLED) {
            if (slice_equal_ignore_case(*folder_name, first.value)
                && !slice_equal(*folder_name, first.value)) {
                folder = (struct slice_option){true, *folder_name};
                break;
            }
        }
    }
    struct slice message;
    if (folder.some)
        message = format(
            "{} `{}` spells the {}/ folder in another case, which a case-sensitive file system (Linux, "
            "a web server) does not find; write it \"{}/…\" in lowercase",
            what, source, folder.value, folder.value);
    else
        message = format(
            "{} `{}` is outside assets/, the folder every host ships the app's pictures and media from; "
            "move the file under assets/ and write \"assets/{}\"",
            what, source, name);
    return (struct lower_error_option){true, {TEXT("lower-asset-path"), message, span}};
}

// Whether a byte of the text is `c`.
static bool bundled_has(struct slice text, char c) {
    for (uint32_t i = 0; i < text.length; i++) {
        if (text.at[i] == c)
            return true;
    }
    return false;
}

// A relative file path (it has a folder or an extension) that leaves the
// app or starts outside [`BUNDLED`]. A scheme (`https:`, `symbol:`,
// `data:`, a package's), a host path (`/…`) and a bare word are not. Folders
// are `/`-separated on every host, as for fonts and sounds
// (`exact_plan::is_portable_asset_path`), so a backslash is outside.
// bundled.rs:432-449
bool bundled_is_outside(struct slice source) {
    struct slice scheme_name = {};
    bool scheme = slice_split_once(source, TEXT(":"), &scheme_name, nullptr) && scheme_name.length
                  && is_ascii_letter((uint8_t)scheme_name.at[0]);
    for (uint32_t i = 0; scheme && i < scheme_name.length; i++) {
        uint8_t c = scheme_name.at[i];
        if (!is_ascii_alphanumeric(c) && c != '+' && c != '-' && c != '.')
            scheme = false;
    }
    bool separated = bundled_has(source, '/') || bundled_has(source, '.') || bundled_has(source, '\\');
    if (!source.length || scheme || source.at[0] == '/' || !separated)
        return false;
    if (bundled_has(source, '\\'))
        return true;
    struct slice_list pieces = slice_split(source, TEXT("/"));
    EACH (piece, pieces) {
        if (slice_is(*piece, ".."))
            return true;
    }
    // `assets/` itself, with no file under it, names nothing either.
    uint32_t folders = 0;
    bool first_bundled = false;
    EACH (piece, pieces) {
        if (!piece->length || slice_is(*piece, "."))
            continue;
        if (++folders == 1)
            first_bundled = slice_list_has(BUNDLED, *piece);
        else
            break;
    }
    return !(first_bundled && folders >= 2);
}
