// Shared by the compiler and the WebAssembly Markdown reader.
#include "reader-layout.h"

void web_escape(struct builder *out, struct slice value) {
    uint32_t from = 0;
    for (uint32_t i = 0; i < value.length; i++) {
        struct slice replacement;
        switch (value.at[i]) {
        case '&':
            replacement = TEXT("&amp;");
            break;
        case '<':
            replacement = TEXT("&lt;");
            break;
        case '>':
            replacement = TEXT("&gt;");
            break;
        case '"':
            replacement = TEXT("&quot;");
            break;
        case '\'':
            replacement = TEXT("&#39;");
            break;
        default:
            continue;
        }
        put(out, slice_range(value, from, i));
        put(out, replacement);
        from = i + 1;
    }
    if (from < value.length)
        put(out, slice_from(value, from));
}

void web_attribute(struct builder *out, struct slice name, struct slice value) {
    put_byte(out, ' ');
    put(out, name);
    put(out, TEXT("=\""));
    web_escape(out, value);
    put_byte(out, '"');
}

// A face supplied by data can only set a self-contained colour.
static bool face_color(struct slice value) {
    if (!value.length || slice_contains(value, TEXT("--")))
        return false;
    uint32_t start = 0;
    for (uint32_t i = 0; i <= value.length; i++) {
        if (i < value.length) {
            uint8_t c = value.at[i];
            if (is_ascii_alphanumeric(c) || c == '-')
                continue;
            if (!slice_contains(TEXT("#(),.%/ +_"), slice_range(value, i, i + 1)))
                return false;
        }
        struct slice word = slice_ascii_lower(slice_range(value, start, i));
        if (i < value.length && value.at[i] == '(') {
            if (!slice_in(word, "light-dark", "color", "rgb", "rgba", "hsl", "hsla", "hwb", "lab", "lch",
                          "oklab", "oklch"))
                return false;
        } else if (slice_in(word, "currentcolor", "inherit", "initial", "unset", "revert", "revert-layer",
                            "from"))
            return false;
        start = i + 1;
    }
    return true;
}

static void atom_paint(struct builder *css, const struct atom_piece *atom) {
    if (face_color(atom->color))
        put_format(css, "color:{};", atom->color);
    if (face_color(atom->background_color))
        put_format(css, "background-color:{};", atom->background_color);
}

static struct slice atom_payload(const struct atom_piece *atom, struct range range, uint32_t base) {
    struct builder payload = {};
    put_byte(&payload, '[');
    EACH (field, TEXTS(atom->kind, atom->source, atom->href)) {
        wire_json_string(&payload, *field);
        put_byte(&payload, ',');
    }
    put_format(&payload, "{},{}]", range.start + base, range.end + base);
    return built(&payload);
}

static struct slice run_style(const struct markdown_pieces_piece *p) {
    struct builder css = {};
    if (p->scale != 1)
        put_format(&css, "font-size:{}em;", p->scale);
    if (p->weight)
        put_format(&css, "font-weight:{};", p->weight);
    if (p->italic)
        put(&css, TEXT("font-style:italic;"));
    if (p->mono)
        put(&css, TEXT("font-family:ui-monospace,monospace;"));
    if (p->strike)
        put(&css, TEXT("text-decoration:line-through;"));
    if (p->role == PIECES_ROLE_MARKER || p->role == PIECES_ROLE_QUOTE)
        put(&css, TEXT("opacity:0.62;"));
    if (p->hang)
        put(&css, TEXT("display:inline-flex;justify-content:flex-end;width:40px;"
                       "white-space:pre;text-indent:0;"));
    if (p->atom)
        atom_paint(&css, p->atom);
    return built(&css);
}

static void optional(struct builder *out, struct slice key, struct slice value) {
    if (value.length)
        web_attribute(out, key, value);
}

static void decoration(struct builder *out, struct slice bars, struct slice style) {
    put(out, TEXT("<span aria-hidden=\"true\""));
    optional(out, TEXT("style"), style);
    put_byte(out, '>');
    web_escape(out, bars);
    put(out, TEXT("</span>"));
}

static void run_open(struct reader_layout *layout, const struct markdown_pieces_piece *piece,
                     struct slice style, struct slice href, bool external) {
    struct builder *out = layout->out;
    const struct atom_piece *atom = piece->atom;
    put(out, href.length ? TEXT("<a") : TEXT("<span"));
    bool press = layout->atom_press && piece->source.some && atom && atom->role != ATOM_ROLE_NONE;
    bool named = atom && atom->role != ATOM_ROLE_NONE && atom->aria_label.length;
    if (named)
        web_attribute(out, TEXT("aria-label"), atom->aria_label);
    if (atom) {
        web_attribute(out, TEXT("data-exact-atom"), atom->kind);
        if (press)
            web_attribute(out, TEXT("data-exact-atom-press"), atom_payload(atom, piece->source.value, 0));
        optional(out, TEXT("dir"), atom->direction);
    }
    optional(out, TEXT("href"), href);
    if (external)
        web_attribute(out, TEXT("rel"), TEXT("external noopener"));
    if (press)
        web_attribute(out, TEXT("role"), atom->role == ATOM_ROLE_BUTTON ? TEXT("button") : TEXT("link"));
    else if (named)
        web_attribute(out, TEXT("role"), TEXT("img"));
    optional(out, TEXT("style"), style);
    if (press)
        web_attribute(out, TEXT("tabindex"), TEXT("0"));
    if (external)
        web_attribute(out, TEXT("target"), TEXT("_blank"));
    if (atom)
        optional(out, TEXT("title"), atom->title);
    put_byte(out, '>');
}

struct reader_runs {
    const struct markdown_pieces_piece *at;
    uint32_t count;
};

static bool inlines(struct reader_layout *layout, struct reader_runs runs, struct slice bars, bool flat,
                    struct slice *error) {
    struct builder *out = layout->out;
    bool paragraph = false;
    EACH (p, runs) {
        struct slice style = run_style(p), href = slice_trim(p->href);
        bool external = false;
        if (p->role != PIECES_ROLE_LINK || !layout->link)
            href = (struct slice){};
        else
            TRY(layout->link(layout->context, p->href, &href, &external, error));
        bool bare = p->atom && !p->text.length;
        struct slice rest = p->text;
        bool quote_prefix = p == runs.at;
        while (rest.length || bare) {
            struct slice line = rest;
            bool newline = slice_split_once(rest, TEXT("\n"), &line, &rest);
            if (!href.length && bars.length && quote_prefix && slice_strip_prefix(line, bars, &line)) {
                decoration(out, bars, style);
                if (!line.length && !newline)
                    break;
            }
            if (flat && p->indent > 0 && !paragraph) {
                put_format(out, "<span style=\"display:block;padding-left:{}px;{}\">", p->indent,
                           p->hang ? TEXT("text-indent:-40px;") : TEXT(""));
                paragraph = true;
            }
            run_open(layout, p, style, href, external);
            if ((!line.length && !bare) || (flat && newline)) {
                if (line.length) {
                    put(out, TEXT("<span>"));
                    web_escape(out, line);
                    put(out, TEXT("</span>"));
                }
                put(out, TEXT("<br>"));
            } else {
                web_escape(out, line);
            }
            put(out, href.length ? TEXT("</a>") : TEXT("</span>"));
            if (!newline)
                break;
            if (paragraph)
                put(out, TEXT("</span>"));
            paragraph = false;
            if (!flat && line.length)
                put(out, TEXT("<br>"));
            quote_prefix = true;
        }
    }
    if (paragraph)
        put(out, TEXT("</span>"));
    return true;
}

// A list's first outside marker supplies its style. Delay emission until all rows have
// contributed their markers and the block ranges agree with the reader's runs.
struct reader_node {
    struct reader_node *first, *last, *next;
    uint32_t children;
    struct slice tag, layout, style, value;
    struct reader_runs runs;
    struct slice bars;
    float marker_scale;
    bool closed;
};

static struct reader_node *append_node(struct reader_node *parent, struct slice tag) {
    struct reader_node *node = NEW(struct reader_node);
    node->tag = tag;
    if (parent->last)
        parent->last->next = node;
    else
        parent->first = node;
    parent->last = node;
    parent->children++;
    return node;
}

static bool synthetic(const struct markdown_pieces_piece *p);

static bool emit_tree(struct reader_layout *layout, const struct reader_node *parent, struct slice *error) {
    struct builder *out = layout->out;
    for (const struct reader_node *node = parent->first; node; node = node->next) {
        if (node->tag.length) {
            put_byte(out, '<');
            put(out, node->tag);
            optional(out, TEXT("data-exact-layout"), node->layout);
            optional(out, TEXT("style"), node->style);
            optional(out, TEXT("value"), node->value);
            put_byte(out, '>');
        }
        if (node->marker_scale) {
            put(out, TEXT("<span"));
            if (node->marker_scale != 1)
                web_attribute(out, TEXT("style"),
                              format("font-size:0.{}em", (uint32_t)(node->marker_scale * 100)));
            put_byte(out, '>');
            if (node->bars.length)
                decoration(out, node->bars, (struct slice){});
            put(out, TEXT("<span role=\"none\"></span></span>"));
        }
        struct reader_runs runs = node->runs;
        if (node->closed && runs.count > 1 && synthetic(&runs.at[runs.count - 1]))
            runs.count--;
        if (runs.count)
            TRY(inlines(layout, runs, node->bars, false, error));
        if (node->first)
            TRY(emit_tree(layout, node, error));
        if (node->tag.length)
            put_format(out, "</{}>", node->tag);
    }
    return true;
}

static bool marker_number(struct slice text, uint32_t *number) {
    uint32_t n = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        uint32_t digit = (uint8_t)text.at[i] - '0';
        if (digit > 9 || n > (UINT32_MAX - digit) / 10)
            return false;
        n = n * 10 + digit;
    }
    *number = n;
    return text.length != 0;
}

static struct reader_node *list_item(struct reader_node *list, const struct markdown_pieces_piece *marker,
                                     struct slice bars, struct slice symbol, bool inline_marker,
                                     struct reader_markers *markers) {
    uint32_t n = 0;
    bool number = marker_number(slice_trim_end_of(symbol, TEXT(".) ")), &n);
    bool decimal = number && slice_equal(symbol, format("{}. ", n));
    bool explicit_number = number && (n != list->children + 1 || (list->last && list->last->value.length));
    struct reader_node *li = append_node(list, TEXT("li"));
    if (explicit_number)
        li->value = format("{}", n);
    bool inside = inline_marker || bars.length || marker->scale != 1;
    if (inside) {
        markers->inside = true;
        li->layout = TEXT("i");
        li->marker_scale = marker->scale;
        li->bars = bars;
    } else if (!list->layout.length) {
        markers->outside = true;
        list->layout = TEXT("m");
        if (slice_is(list->tag, "ul"))
            list->style = format("{};list-style:'{}'", list->style, symbol);
    }
    if (!decimal && (inside || number))
        li->style = format("list-style:'{}'", symbol);
    return li;
}

static bool synthetic(const struct markdown_pieces_piece *p) {
    return !p->source.some && p->role == PIECES_ROLE_INK;
}

static bool ends_row(const struct markdown_pieces_piece *p) {
    return synthetic(p) && p->scale == 1;
}

// The shared parser can join a blank row's newline to the one before it.
static struct reader_runs split_rows(struct markdown_pieces_piece_list pieces) {
    bool joined = false;
    EACH (p, pieces)
        joined |= ends_row(p) && p->text.length != 1;
    if (!joined)
        return (struct reader_runs){pieces.at, pieces.count};
    struct markdown_pieces_piece_list split = {};
    EACH (p, pieces) {
        if (!ends_row(p)) {
            PUSH(&split, *p);
            continue;
        }
        struct markdown_pieces_piece newline = *p;
        newline.text = TEXT("\n");
        for (uint32_t i = 0; i < p->text.length; i++)
            PUSH(&split, newline);
    }
    return (struct reader_runs){split.at, split.count};
}

static struct reader_runs take_row(struct reader_runs *rest) {
    struct reader_runs row = {rest->at, 0};
    while (rest->count) {
        row.count++;
        rest->count--;
        if (ends_row(rest->at++))
            break;
    }
    return row;
}

static void add_line(struct reader_node *parent, struct reader_runs runs, struct slice bars, bool closed) {
    if (runs.count) {
        struct reader_node *line = append_node(parent, (struct slice){});
        line->runs = runs;
        line->closed = closed;
        line->bars = bars;
    }
}

struct list_level {
    uint8_t depth;
    float indent;
    struct reader_node *item;
};

static bool structure(struct reader_node *root, struct reader_markers *markers,
                      struct style_paragraph_list blocks, struct reader_runs rest, bool align) {
    struct list_level levels[UINT8_MAX + 1];
    struct reader_node *quotes[UINT8_MAX + 1] = {root};
    uint32_t count = 0, quote = 0, remaining = 0;
    EACH (block, blocks)
        if (block->kind.kind != PARAGRAPH_KIND_FENCE)
            remaining++;
    EACH (block, blocks) {
        enum paragraph_kind_kind kind = block->kind.kind;
        if (kind == PARAGRAPH_KIND_FENCE)
            continue;
        remaining--;
        if (!rest.count && remaining)
            return false;
        struct reader_runs row = take_row(&rest);
        struct reader_runs gap = {row.at, 0};
        while (row.count && synthetic(row.at) && row.at->scale != 1) {
            row.at++;
            row.count--;
            gap.count++;
        }
        const struct markdown_pieces_piece *marker =
            row.count && !row.at->source.some && row.at->role == PIECES_ROLE_MARKER ? row.at : nullptr;
        struct slice prefix = marker ? marker->text : TEXT("");
        struct slice symbol = prefix;
        while (slice_starts(symbol, TEXT("▎ ")))
            symbol = slice_from(symbol, TEXT("▎ ").length);
        struct slice bars = slice_to(prefix, prefix.length - symbol.length);
        bool item = marker && marker->hang;
        bool task = kind == PARAGRAPH_KIND_TASK;
        if (bars.length != block->quote * TEXT("▎ ").length
            || item != (kind == PARAGRAPH_KIND_BULLET || kind == PARAGRAPH_KIND_ORDERED || task))
            return false;
        EACH (run, row)
            if (run->source.some
                && (run->source.value.start < block->range.start || run->source.value.end > block->range.end))
                return false;

        struct reader_node *parent = quotes[quote < block->quote ? quote : block->quote];
        if (quote != block->quote || !item)
            count = 0;
        uint32_t depth = 0;
        while (depth < count && levels[depth].depth < block->depth)
            depth++;
        if (depth)
            parent = levels[depth - 1].item;
        struct slice tag = kind == PARAGRAPH_KIND_ORDERED ? TEXT("ol") : TEXT("ul");
        bool continues = depth < count && levels[depth].depth == block->depth && parent->last
                         && slice_equal(parent->last->tag, tag);
        count = depth;
        if (gap.count) {
            struct reader_node *target = parent;
            if (continues || depth)
                target = append_node(continues ? levels[depth].item : parent, TEXT("div"));
            add_line(target, gap, (struct slice){}, false);
        }
        while (quote < block->quote) {
            parent = append_node(parent, TEXT("blockquote"));
            parent->style = TEXT("margin:0");
            quotes[++quote] = parent;
        }
        quote = block->quote;
        if (item) {
            struct reader_node *list = parent->last;
            if (!continues) {
                float indent = marker->indent - (depth ? levels[depth - 1].indent : 0);
                list = append_node(parent, tag);
                list->style = format("margin:0;padding:0 0 0 {}px{}", (uint32_t)indent,
                                     depth ? TEXT(";text-indent:0") : TEXT(""));
            }
            parent = list_item(list, marker, bars, symbol, align || task, markers);
            levels[count++] = (struct list_level){block->depth, marker->indent, parent};
            row.at++;
            row.count--;
            bars = (struct slice){};
        }
        if (kind == PARAGRAPH_KIND_HEADING) {
            parent = append_node(parent, format("h{}", block->kind.heading));
            parent->style = TEXT("margin:0;font:inherit");
        }
        add_line(parent, row, bars, item || kind == PARAGRAPH_KIND_HEADING);
    }
    return !rest.count;
}

bool web_reader_layout(struct reader_layout *layout, struct markdown_pieces_piece_list runs,
                       struct style_paragraph_list blocks, bool align, struct slice *error) {
    struct reader_node root = {};
    if (!structure(&root, &layout->markers, blocks, split_rows(runs), align))
        return inlines(layout, (struct reader_runs){runs.at, runs.count}, (struct slice){}, true, error);
    layout->structured = true;
    return emit_tree(layout, &root, error);
}

// The browser patches these keyed elements in place. It reads UTF-16 endpoints
// only for source selections and the editor.
static void binary_field(struct builder *out, struct slice value) {
    uint32_t n = value.length;
    put(out, (struct slice){(const char *)&n, sizeof n});
    put(out, value);
}

static void json_attr(struct builder *json, struct slice name, struct slice value) {
    if (!value.length)
        return;
    if (built(json).at[json->length - 1] != '{')
        put_byte(json, ',');
    wire_json_string(json, name);
    put_byte(json, ':');
    wire_json_string(json, value);
}

static void wire_atom(struct reader_wire *wire, const struct markdown_pieces_piece *piece) {
    const struct atom_piece *atom = piece->atom;
    struct builder json = {}, style = {};
    put(&json, TEXT("{\"style\":"));
    atom_paint(&style, atom);
    wire_json_string(&json, built(&style));
    json_attr(&json, TEXT("data-exact-atom"), atom->kind);
    bool press = piece->source.some && wire->press >= 0 && atom->role != ATOM_ROLE_NONE;
    if (atom->role != ATOM_ROLE_NONE) {
        if (press)
            json_attr(&json, TEXT("role"), atom->role == ATOM_ROLE_BUTTON ? TEXT("button") : TEXT("link"));
        else if (atom->aria_label.length)
            json_attr(&json, TEXT("role"), TEXT("img"));
        json_attr(&json, TEXT("aria-label"), atom->aria_label);
        if (press)
            json_attr(&json, TEXT("tabindex"), TEXT("0"));
    }
    json_attr(&json, TEXT("title"), atom->title);
    json_attr(&json, TEXT("dir"), atom->direction);
    if (press)
        json_attr(&json, TEXT("data-exact-atom-press"), atom_payload(atom, piece->source.value, wire->press));
    put_byte(&json, '}');
    binary_field(&wire->out, built(&json));
}

void web_reader_run(struct reader_wire *wire, const struct markdown_pieces_piece *p) {
    struct builder *out = &wire->out;
    bool dim = !wire->field && (p->role == PIECES_ROLE_MARKER || p->role == PIECES_ROLE_QUOTE);
    uint8_t flags = p->italic | p->mono << 1 | p->strike << 2 | dim << 3 | !!p->atom << 4;
    put_byte(out, flags);
    put(out, (struct slice){(const char *)&p->weight, sizeof p->weight});
    put(out, (struct slice){(const char *)&p->scale, sizeof p->scale});
    uint32_t fields[] = {p->text.length, p->source.some ? p->source.value.start : UINT32_MAX,
                         p->source.some ? p->source.value.end : UINT32_MAX};
    put(out, (struct slice){(const char *)fields, wire->mapped ? sizeof fields : sizeof fields[0]});
    if (wire->links)
        binary_field(out, p->role == PIECES_ROLE_LINK ? p->href : TEXT(""));
    if (p->atom)
        wire_atom(wire, p);
    put(out, p->text);
}

static void wire_open_element(struct builder *out, const struct reader_node *node, struct slice name,
                              struct slice value) {
    struct builder json = {};
    put_byte(&json, '[');
    wire_json_string(&json, node->tag);
    put(&json, TEXT(",{"));
    json_attr(&json, TEXT("data-exact-layout"), node->layout);
    json_attr(&json, TEXT("style"), node->style);
    json_attr(&json, TEXT("value"), node->value);
    json_attr(&json, name, value);
    put(&json, TEXT("}]"));
    put_byte(out, (char)128);
    binary_field(out, built(&json));
}

static void wire_tree(struct reader_wire *wire, const struct reader_node *parent) {
    struct builder *out = &wire->out;
    for (const struct reader_node *node = parent->first; node; node = node->next) {
        if (node->tag.length)
            wire_open_element(out, node, TEXT(""), TEXT(""));
        if (node->marker_scale) {
            struct reader_node span = {.tag = TEXT("span")};
            if (node->marker_scale != 1)
                span.style = format("font-size:0.{}em", (uint32_t)(node->marker_scale * 100));
            wire_open_element(out, &span, TEXT(""), TEXT(""));
            span.style = TEXT("");
            if (node->bars.length) {
                wire_open_element(out, &span, TEXT("aria-hidden"), TEXT("true"));
                web_reader_run(wire, &(struct markdown_pieces_piece){.text = node->bars, .scale = 1});
                put_byte(out, (char)129);
            }
            wire_open_element(out, &span, TEXT("role"), TEXT("none"));
            put_byte(out, (char)129);
            put_byte(out, (char)129);
        }
        EACH (piece, node->runs)
            web_reader_run(wire, piece);
        if (node->first)
            wire_tree(wire, node);
        if (node->tag.length)
            put_byte(out, (char)129);
    }
}

struct slice web_reader_stream(struct reader_wire *wire, struct markdown_pieces_piece_list pieces,
                               struct style_paragraph_list blocks, bool nested) {
    struct reader_node root = {};
    struct reader_markers markers = {};
    if (nested && structure(&root, &markers, blocks, split_rows(pieces), true))
        wire_tree(wire, &root);
    else
        EACH (piece, pieces)
            web_reader_run(wire, piece);
    return built(&wire->out);
}
