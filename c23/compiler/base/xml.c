// The XML reader of the roxmltree crate (0.21), as `Document::parse_with_options` runs it: the same tree, the
// same refusals and the same text of each refusal, with its line and column. The reader resolves no entity, so an
// external entity is declared nowhere. Its limits are the crate's: loops of references, the nesting of references,
// the nodes limit, and the numbers of attributes and namespaces.
#include "command.h"

#define XML_NS_URI "http://www.w3.org/XML/1998/namespace"
#define XMLNS_NS_URI "http://www.w3.org/2000/xmlns/"

struct xml_namespace {
    bool named; // false for the default namespace
    struct slice name, uri;
};
struct xml_entity {
    struct slice name;
    size_t start, end; // the value is the document's text from start to end
};
struct xml_temporary {
    struct slice prefix, local, value;
    size_t start;
};
struct xml_tag {
    struct slice prefix, name;
    size_t pos, prefix_pos;
};
struct xml_build;
LIST(xml_namespace_list, struct xml_namespace);
LIST(xml_index_list, uint32_t);
LIST(xml_byte_list, uint8_t);
LIST(xml_entity_list, struct xml_entity);
LIST(xml_temporary_list, struct xml_temporary);
LIST(xml_build_list, struct xml_build *);

// A node while the document is read: its children are pointers, so they keep their place until the tree is copied.
struct xml_build {
    enum xml_kind kind;
    struct xml_name name;
    struct xml_attribute_list attributes;
    struct slice text;
    size_t start, end;
    struct xml_build_list children;
    struct xml_build *parent;
    uint32_t namespaces_start, namespaces_end; // the in-scope namespaces, as a range of `tree_order`
};

struct parser {
    struct slice text;
    bool allow_dtd;
    uint32_t nodes_limit;
    struct slice error;
    struct xml_build *parent, *last;
    uint32_t nodes;
    uint32_t namespace_start;
    struct xml_namespace_list namespaces;
    struct xml_index_list tree_order;
    struct hash_index namespace_index; // each of `namespaces`, by prefix and URI
    struct hash_index own_index;       // the namespaces that the element being read declares, by prefix
    struct hash_index attribute_index; // the attributes of the element being read, by name
    struct xml_temporary_list temporaries;
    struct slice_list prefixes;
    struct xml_entity_list entities;
    struct hash_index entity_index; // each name of `entities` once, for its first declaration
    struct slice_list after_text;
    struct xml_tag tag;
    uint8_t depth, references;
};

// A place in the text that a read advances through. Entities are read through their own cursors on the same text.
struct cursor {
    struct parser *p;
    size_t pos, end;
};

enum reference_kind : uint8_t { REFERENCE_CHAR, REFERENCE_ENTITY };
struct reference {
    enum reference_kind kind;
    uint32_t code;
    struct slice name;
};

enum element_end : uint8_t { END_OPEN, END_EMPTY, END_CLOSE };

// ---- characters and text positions -----------------------------------------------------------------------------

static uint32_t decode(const char *at, size_t left, uint32_t *length) {
    uint8_t b = (uint8_t)at[0];
    uint32_t n = b < 0x80 ? 1 : b < 0xE0 ? 2 : b < 0xF0 ? 3 : 4;
    if (n > left) n = (uint32_t)left;
    uint32_t code = n == 1 ? b : n == 2 ? (b & 0x1F) : n == 3 ? (b & 0x0F) : (b & 0x07);
    for (uint32_t k = 1; k < n; k++)
        code = code << 6 | ((uint8_t)at[k] & 0x3F);
    *length = n;
    return code;
}

static uint32_t decode_at(const struct cursor *c, uint32_t *length) {
    return decode(c->p->text.at + c->pos, c->end - c->pos, length);
}

static bool is_xml_space(uint32_t code) {
    return code == ' ' || code == '\t' || code == '\n' || code == '\r';
}

static bool is_xml_char(uint32_t code) {
    if (code < 0x20) return is_xml_space(code);
    return code != 0xFFFE && code != 0xFFFF;
}

static bool is_name_start(uint32_t code) {
    if (code <= 128)
        return (code >= 'A' && code <= 'Z') || (code >= 'a' && code <= 'z') || code == ':' || code == '_';
    return (code >= 0xC0 && code <= 0xD6) || (code >= 0xD8 && code <= 0xF6) || (code >= 0xF8 && code <= 0x2FF)
           || (code >= 0x370 && code <= 0x37D) || (code >= 0x37F && code <= 0x1FFF)
           || (code >= 0x200C && code <= 0x200D) || (code >= 0x2070 && code <= 0x218F)
           || (code >= 0x2C00 && code <= 0x2FEF) || (code >= 0x3001 && code <= 0xD7FF)
           || (code >= 0xF900 && code <= 0xFDCF) || (code >= 0xFDF0 && code <= 0xFFFD)
           || (code >= 0x10000 && code <= 0xEFFFF);
}

static bool is_name_char(uint32_t code) {
    if (code <= 128) {
        return (code >= 'A' && code <= 'Z') || (code >= 'a' && code <= 'z') || (code >= '0' && code <= '9')
               || code == ':' || code == '_' || code == '-' || code == '.';
    }
    return code == 0xB7 || (code >= 0xC0 && code <= 0xD6) || (code >= 0xD8 && code <= 0xF6)
           || (code >= 0xF8 && code <= 0x2FF) || (code >= 0x300 && code <= 0x36F)
           || (code >= 0x370 && code <= 0x37D) || (code >= 0x37F && code <= 0x1FFF)
           || (code >= 0x200C && code <= 0x200D) || (code >= 0x203F && code <= 0x2040)
           || (code >= 0x2070 && code <= 0x218F) || (code >= 0x2C00 && code <= 0x2FEF)
           || (code >= 0x3001 && code <= 0xD7FF) || (code >= 0xF900 && code <= 0xFDCF)
           || (code >= 0xFDF0 && code <= 0xFFFD) || (code >= 0x10000 && code <= 0xEFFFF);
}

// The text of a position as TextPos shows it: the row, then the column in characters.
static struct slice position(const struct parser *p, size_t offset) {
    if (offset > p->text.length) offset = p->text.length;
    uint32_t row = 1, col = 1;
    size_t line = 0;
    for (size_t i = 0; i < offset; i++) {
        if (p->text.at[i] == '\n') {
            row++;
            line = i + 1;
        }
    }
    for (size_t i = line; i < offset; i++) {
        if (((uint8_t)p->text.at[i] & 0xC0) != 0x80) col++;
    }
    return format("{}:{}", row, col);
}

// The Debug text of a character: quoted, with the escapes of `char::escape_debug`.
static struct slice char_debug(uint32_t code) {
    struct builder b = {};
    put_byte(&b, '\'');
    if (code == 0) {
        put(&b, TEXT("\\0"));
    } else if (code == '\t') {
        put(&b, TEXT("\\t"));
    } else if (code == '\n') {
        put(&b, TEXT("\\n"));
    } else if (code == '\r') {
        put(&b, TEXT("\\r"));
    } else {
        put_format(&b, "\\u{{{:x}}}", code);
    }
    put_byte(&b, '\'');
    return built(&b);
}

// The Display text of a byte as a character, as the crate writes `*byte as char`.
static struct character as_char(uint8_t byte) {
    return CHAR(byte);
}

static bool fail(struct parser *p, struct slice message) {
    p->error = message;
    return false;
}

static bool fail_eos(struct parser *p) {
    return fail(p, TEXT("unexpected end of stream"));
}

// ---- cursor reads ------------------------------------------------------------------------------------------------

static bool at_end(const struct cursor *c) {
    return c->pos >= c->end;
}

static uint8_t byte_now(const struct cursor *c) {
    return c->p->text.at[c->pos];
}

static bool curr_byte(struct cursor *c, uint8_t *out) {
    if (at_end(c)) return fail_eos(c->p);
    *out = byte_now(c);
    return true;
}

static bool starts_with(const struct cursor *c, const char *literal) {
    size_t n = 0;
    while (literal[n])
        n++;
    if (c->end - c->pos < n) return false;
    for (size_t i = 0; i < n; i++) {
        if ((uint8_t)c->p->text.at[c->pos + i] != (uint8_t)literal[i]) return false;
    }
    return true;
}

static bool starts_with_space(const struct cursor *c) {
    return !at_end(c) && is_xml_space(byte_now(c));
}

static void skip_spaces(struct cursor *c) {
    while (starts_with_space(c))
        c->pos++;
}

static bool consume_spaces(struct cursor *c) {
    if (at_end(c)) return fail_eos(c->p);
    if (!starts_with_space(c)) {
        return fail(c->p, format("expected {} not '{}' at {}", "a whitespace", as_char(byte_now(c)),
                                 position(c->p, c->pos)));
    }
    skip_spaces(c);
    return true;
}

static bool consume_byte(struct cursor *c, uint8_t expected) {
    uint8_t actual;
    if (!curr_byte(c, &actual)) return false;
    if (actual != expected) {
        return fail(c->p, format("expected '{}' not '{}' at {}", as_char(expected), as_char(actual),
                                 position(c->p, c->pos)));
    }
    c->pos++;
    return true;
}

static bool try_byte(struct cursor *c, uint8_t expected) {
    if (!at_end(c) && byte_now(c) == expected) {
        c->pos++;
        return true;
    }
    return false;
}

static bool skip_string(struct cursor *c, const char *literal) {
    if (!starts_with(c, literal)) {
        return fail(c->p, format("expected '{}' at {}", literal, position(c->p, c->pos)));
    }
    size_t n = 0;
    while (literal[n])
        n++;
    c->pos += n;
    return true;
}

static bool consume_quote(struct cursor *c, uint8_t *quote) {
    uint8_t b;
    if (!curr_byte(c, &b)) return false;
    if (b == '\'' || b == '"') {
        c->pos++;
        *quote = b;
        return true;
    }
    return fail(c->p, format("expected {} not '{}' at {}", "a quote", as_char(b), position(c->p, c->pos)));
}

static bool consume_eq(struct cursor *c) {
    skip_spaces(c);
    if (!consume_byte(c, '=')) return false;
    skip_spaces(c);
    return true;
}

// Reads characters up to `stop`, each of which must be an XML character. The stop is not read.
static bool consume_chars_until(struct cursor *c, const char *stop, struct slice *out) {
    size_t start = c->pos;
    while (!at_end(c)) {
        uint32_t n;
        uint32_t code = decode_at(c, &n);
        if (!is_xml_char(code)) {
            return fail(
                c->p, format("a non-XML character {} found at {}", char_debug(code), position(c->p, c->pos)));
        }
        if (starts_with(c, stop)) break;
        c->pos += n;
    }
    *out = (struct slice){c->p->text.at + start, c->pos - start};
    return true;
}

static bool is_name_start_text(struct slice name) {
    if (name.length == 0) return false;
    uint32_t n;
    return is_name_start(decode(name.at, name.length, &n));
}

static bool skip_name(struct cursor *c) {
    size_t start = c->pos;
    if (at_end(c)) return true;
    uint32_t n;
    uint32_t code = decode_at(c, &n);
    if (!is_name_start(code)) return fail(c->p, format("invalid name token at {}", position(c->p, start)));
    c->pos += n;
    while (!at_end(c)) {
        code = decode_at(c, &n);
        if (!is_name_char(code)) break;
        c->pos += n;
    }
    return true;
}

static bool consume_name(struct cursor *c, struct slice *name) {
    size_t start = c->pos;
    if (!skip_name(c)) return false;
    *name = (struct slice){c->p->text.at + start, c->pos - start};
    if (name->length == 0) return fail(c->p, format("invalid name token at {}", position(c->p, start)));
    return true;
}

// A name with an optional prefix, as the crate reads a qualified name.
static bool consume_qname(struct cursor *c, struct slice *prefix, struct slice *local) {
    size_t start = c->pos, splitter = SIZE_MAX;
    while (!at_end(c)) {
        uint8_t b = byte_now(c);
        if (b < 128) {
            if (b == ':') {
                if (splitter != SIZE_MAX)
                    return fail(c->p, format("invalid name token at {}", position(c->p, start)));
                splitter = c->pos;
                c->pos++;
            } else if (is_name_char(b)) {
                c->pos++;
            } else {
                break;
            }
        } else {
            uint32_t n;
            if (!is_name_char(decode_at(c, &n))) break;
            c->pos += n;
        }
    }
    const char *base = c->p->text.at;
    if (splitter != SIZE_MAX) {
        *prefix = (struct slice){base + start, splitter - start};
        *local = (struct slice){base + splitter + 1, c->pos - splitter - 1};
    } else {
        *prefix = (struct slice){base + start, 0};
        *local = (struct slice){base + start, c->pos - start};
    }
    if (prefix->length && !is_name_start_text(*prefix)) {
        return fail(c->p, format("invalid name token at {}", position(c->p, start)));
    }
    if (!is_name_start_text(*local))
        return fail(c->p, format("invalid name token at {}", position(c->p, start)));
    return true;
}

// Each character of text[start..end] is an XML character, as `is_xml_str` checks a value.
static bool check_xml_text(struct parser *p, size_t start, size_t end) {
    for (size_t i = start; i < end;) {
        struct cursor c = {p, i, end};
        uint32_t n;
        uint32_t code = decode_at(&c, &n);
        if (!is_xml_char(code)) {
            return fail(p, format("a non-XML character {} found at {}", char_debug(code), position(p, i)));
        }
        i += n;
    }
    return true;
}

// ---- declarations and the prolog ------------------------------------------------------------------------------------

// `parse_attribute`: a name, `=` and a quoted value, which is read and not kept.
static bool skip_attribute(struct cursor *c) {
    struct slice prefix, local;
    if (!consume_qname(c, &prefix, &local)) return false;
    if (!consume_eq(c)) return false;
    uint8_t quote;
    if (!consume_quote(c, &quote)) return false;
    while (!at_end(c)) {
        uint32_t n;
        uint32_t code = decode_at(c, &n);
        if (!is_xml_char(code)) {
            return fail(
                c->p, format("a non-XML character {} found at {}", char_debug(code), position(c->p, c->pos)));
        }
        if (code == quote || code == '<') break;
        c->pos += n;
    }
    return consume_byte(c, quote);
}

static bool declaration_spaces(struct cursor *c) {
    if (starts_with_space(c)) {
        skip_spaces(c);
    } else if (!starts_with(c, "?>") && !at_end(c)) {
        return fail(c->p, format("expected {} not '{}' at {}", "a whitespace", as_char(byte_now(c)),
                                 position(c->p, c->pos)));
    }
    return true;
}

static bool parse_declaration(struct cursor *c) {
    if (c->end - c->pos >= 3 && starts_with(c, "\xEF\xBB\xBF")) c->pos += 3;
    if (!starts_with(c, "<?xml ")) return true;
    c->pos += 5;
    if (!declaration_spaces(c)) return false;
    if (!starts_with(c, "version")) return skip_string(c, "version");
    if (!skip_attribute(c)) return false;
    if (!declaration_spaces(c)) return false;
    if (starts_with(c, "encoding")) {
        if (!skip_attribute(c)) return false;
        if (!declaration_spaces(c)) return false;
    }
    if (starts_with(c, "standalone")) {
        if (!skip_attribute(c)) return false;
    }
    skip_spaces(c);
    return skip_string(c, "?>");
}

// ---- events: elements, attributes, text ----------------------------------------------------------------------------

// The hashes of the namespace indexes. A key without a URI (the own index) hashes the URI as empty.
static uint64_t namespace_hash(bool named, struct slice name, struct slice uri) {
    return hash_add(hash_add(hash_add(0, named), slice_hash(name)), slice_hash(uri));
}

struct namespace_probe {
    const struct parser *p;
    bool named, with_uri;
    struct slice name, uri;
};

// Whether the namespace with the number has the probe's prefix and, when `with_uri`, its URI too.
static bool same_namespace(void *context, uint32_t number) {
    const struct namespace_probe *probe = context;
    const struct xml_namespace *ns = &probe->p->namespaces.at[number];
    if (ns->named != probe->named || (probe->named && !slice_equal(ns->name, probe->name))) return false;
    return !probe->with_uri || slice_equal(ns->uri, probe->uri);
}

// The number of the namespace that the own index holds for a prefix, or NONE.
static uint32_t own_namespace(const struct parser *p, bool named, struct slice name) {
    struct namespace_probe probe = {p, named, false, name, {}};
    return hash_index_find(p->own_index, namespace_hash(named, name, (struct slice){}), same_namespace,
                           &probe);
}

// `Namespaces::push_ns`: a namespace is kept once for each name and URI, and every declaration is in the tree order.
static bool push_namespace(struct parser *p, bool named, struct slice name, struct slice uri) {
    struct namespace_probe probe = {p, named, true, name, uri};
    uint64_t hash = namespace_hash(named, name, uri);
    uint32_t index = hash_index_find(p->namespace_index, hash, same_namespace, &probe);
    if (index == NONE) {
        if (p->namespaces.count > UINT16_MAX)
            return fail(p, TEXT("more than 2^16 unique namespaces were parsed"));
        PUSH(&p->namespaces, ((struct xml_namespace){named, name, uri}));
        index = p->namespaces.count - 1;
        hash_index_add(&p->namespace_index, hash, index);
    }
    PUSH(&p->tree_order, index);
    return true;
}

// A declaration of the element being read: it is kept in the tree order and refuses a repeated prefix.
static bool declare_namespace(struct parser *p, bool named, struct slice name, struct slice uri) {
    if (!push_namespace(p, named, name, uri)) return false;
    uint32_t index = p->tree_order.at[p->tree_order.count - 1];
    const struct xml_namespace *ns = &p->namespaces.at[index];
    hash_index_add(&p->own_index, namespace_hash(ns->named, ns->name, (struct slice){}), index);
    return true;
}

static bool normalize_attribute(struct parser *p, size_t start, size_t end, struct slice *out);
static bool parse_content(struct cursor *c);
static bool parse_cdata(struct cursor *c);

static bool process_xmlns(struct parser *p, size_t start, struct slice local, struct slice value) {
    bool is_xml_uri = slice_equal(value, TEXT(XML_NS_URI));
    if (slice_equal(local, TEXT("xml"))) {
        if (!is_xml_uri)
            return fail(p, format("'xml' namespace prefix mapped to wrong URI at {}", position(p, start)));
    } else if (is_xml_uri) {
        return fail(p,
                    format("the 'xml' namespace URI is used for not 'xml' prefix at {}", position(p, start)));
    }
    if (own_namespace(p, true, local) != NONE) {
        return fail(p, format("namespace '{}' at {} is already defined", local, position(p, start)));
    }
    if (is_xml_uri) return true;
    return declare_namespace(p, true, local, value);
}

static bool process_attribute(struct parser *p, size_t start, struct slice prefix, struct slice local,
                              struct slice value) {
    if (slice_equal(prefix, TEXT("xmlns"))) {
        if (slice_equal(value, TEXT(XMLNS_NS_URI))) {
            return fail(
                p, format("the 'xmlns' URI is used at {}, but it must not be declared", position(p, start)));
        }
        return process_xmlns(p, start, local, value);
    }
    if (slice_equal(local, TEXT("xmlns"))) {
        if (slice_equal(value, TEXT(XML_NS_URI))) {
            return fail(
                p, format("the 'xml' namespace URI is used for not 'xml' prefix at {}", position(p, start)));
        }
        if (slice_equal(value, TEXT(XMLNS_NS_URI))) {
            return fail(
                p, format("the 'xmlns' URI is used at {}, but it must not be declared", position(p, start)));
        }
        if (own_namespace(p, false, (struct slice){}) != NONE) {
            return fail(p, format("the default namespace at {} is already defined", position(p, start)));
        }
        return declare_namespace(p, false, (struct slice){}, value);
    }
    PUSH(&p->temporaries, ((struct xml_temporary){prefix, local, value, start}));
    return true;
}

// ---- references and entities ----------------------------------------------------------------------------------------

struct entity_probe {
    const struct parser *p;
    struct slice name;
};

static bool same_entity(void *context, uint32_t number) {
    const struct entity_probe *probe = context;
    return slice_equal(probe->p->entities.at[number].name, probe->name);
}

static struct xml_entity *find_entity(struct parser *p, struct slice name) {
    struct entity_probe probe = {p, name};
    uint32_t number = hash_index_find(p->entity_index, slice_hash(name), same_entity, &probe);
    return number == NONE ? nullptr : &p->entities.at[number];
}

// The first declaration of a name is the one that a reference finds.
static void add_entity(struct parser *p, struct slice name, size_t start, size_t end) {
    bool first = !find_entity(p, name);
    PUSH(&p->entities, ((struct xml_entity){name, start, end}));
    if (first) hash_index_add(&p->entity_index, slice_hash(name), p->entities.count - 1);
}

// `Stream::consume_reference`: `&#n;`, `&#xh;`, or `&name;`. False when the reference is malformed.
static bool consume_reference(struct cursor *c, struct reference *out) {
    if (!try_byte(c, '&')) return false;
    if (try_byte(c, '#')) {
        uint32_t radix = try_byte(c, 'x') ? 16 : 10;
        size_t start = c->pos;
        while (!at_end(c)) {
            uint8_t b = byte_now(c);
            bool digit = radix == 16
                             ? (b >= '0' && b <= '9') || (b >= 'a' && b <= 'f') || (b >= 'A' && b <= 'F')
                             : (b >= '0' && b <= '9');
            if (!digit) break;
            c->pos++;
        }
        if (c->pos == start) return false;
        uint64_t value = 0;
        for (size_t i = start; i < c->pos; i++) {
            uint8_t b = c->p->text.at[i];
            uint64_t d = b <= '9' ? b - '0' : (b | 32) - 'a' + 10;
            value = value * radix + d;
            if (value > UINT32_MAX) return false;
        }
        if (value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF)) return false;
        if (!is_xml_char((uint32_t)value)) return false;
        *out = (struct reference){REFERENCE_CHAR, (uint32_t)value, {}};
    } else {
        struct slice name;
        if (!consume_name(c, &name)) return false;
        if (slice_equal(name, TEXT("quot"))) {
            *out = (struct reference){REFERENCE_CHAR, '"', {}};
        } else if (slice_equal(name, TEXT("amp"))) {
            *out = (struct reference){REFERENCE_CHAR, '&', {}};
        } else if (slice_equal(name, TEXT("apos"))) {
            *out = (struct reference){REFERENCE_CHAR, '\'', {}};
        } else if (slice_equal(name, TEXT("lt"))) {
            *out = (struct reference){REFERENCE_CHAR, '<', {}};
        } else if (slice_equal(name, TEXT("gt"))) {
            *out = (struct reference){REFERENCE_CHAR, '>', {}};
        } else {
            *out = (struct reference){REFERENCE_ENTITY, 0, name};
        }
    }
    return try_byte(c, ';');
}

// `LoopDetector::inc_depth` and its siblings: entity values may not nest more than ten deep, and a document may not
// use more than 255 references inside references.
static bool inc_references(struct cursor *c) {
    struct parser *p = c->p;
    if (p->depth == 0) return true;
    if (p->references == UINT8_MAX) {
        return fail(p, format("a possible entity reference loop is detected at {}", position(p, c->pos)));
    }
    p->references++;
    return true;
}

static bool inc_depth(struct cursor *c) {
    struct parser *p = c->p;
    if (p->depth >= 10) {
        return fail(p, format("a possible entity reference loop is detected at {}", position(p, c->pos)));
    }
    p->depth++;
    return true;
}

static void dec_depth(struct parser *p) {
    if (p->depth > 0) p->depth--;
    if (p->depth == 0) p->references = 0;
}

// `push_from_attr`: a line end or a tab in an attribute value becomes a space, and a CR LF pair counts once.
static void push_from_attr(struct xml_byte_list *buffer, uint8_t current, bool has_next, uint8_t next) {
    if (current == '\r' && has_next && next == '\n') return;
    if (current == '\n' || current == '\r' || current == '\t') current = ' ';
    PUSH(buffer, current);
}

// `push_from_text`: a CR is read as a line end, and a CR LF pair counts once.
static void push_from_text(struct xml_byte_list *buffer, uint8_t c, bool at_end) {
    if (buffer->count && buffer->at[buffer->count - 1] == '\r') {
        buffer->at[buffer->count - 1] = '\n';
        if (at_end && c == '\r') {
            PUSH(buffer, '\n');
        } else if (c != '\n') {
            PUSH(buffer, c);
        }
    } else if (at_end && c == '\r') {
        PUSH(buffer, '\n');
    } else {
        PUSH(buffer, c);
    }
}

static struct slice take_text(struct xml_byte_list *buffer) {
    struct slice out = {};
    if (buffer->count) out = (struct slice){copied(buffer->at, buffer->count), buffer->count};
    buffer->count = 0;
    return out;
}

// The attribute value of text[start..end], with its references and entities read and its white space normalized.
static bool normalize_into(struct parser *p, size_t start, size_t end, struct xml_byte_list *buffer) {
    struct cursor c = {p, start, end};
    while (!at_end(&c)) {
        uint8_t b = byte_now(&c);
        if (b != '&') {
            c.pos++;
            bool has_next = !at_end(&c);
            push_from_attr(buffer, b, has_next, has_next ? byte_now(&c) : 0);
            continue;
        }
        size_t ref_start = c.pos;
        struct reference ref;
        if (!consume_reference(&c, &ref)) {
            return fail(p, format("malformed entity reference at {}", position(p, ref_start)));
        }
        if (ref.kind == REFERENCE_CHAR) {
            uint8_t bytes[4];
            struct slice encoded = character_text(ref.code);
            for (uint32_t i = 0; i < encoded.length; i++)
                bytes[i] = (uint8_t)encoded.at[i];
            for (uint32_t i = 0; i < encoded.length; i++) {
                if (p->depth > 0) {
                    if (bytes[i] == '<') {
                        return fail(p, format("unescaped '<' found at {}", position(p, ref_start)));
                    }
                    push_from_attr(buffer, bytes[i], false, 0);
                } else {
                    PUSH(buffer, bytes[i]);
                }
            }
            continue;
        }
        struct xml_entity *entity = find_entity(p, ref.name);
        if (!entity) {
            return fail(p, format("unknown entity reference '{}' at {}", ref.name, position(p, ref_start)));
        }
        if (!inc_references(&c) || !inc_depth(&c)) return false;
        if (!normalize_into(p, entity->start, entity->end, buffer)) return false;
        dec_depth(p);
    }
    return true;
}

static bool normalize_attribute(struct parser *p, size_t start, size_t end, struct slice *out) {
    bool plain = true;
    for (size_t i = start; i < end; i++) {
        uint8_t b = p->text.at[i];
        if (b == '&' || b == '\t' || b == '\n' || b == '\r') plain = false;
    }
    if (plain) {
        *out = (struct slice){p->text.at + start, end - start};
        return true;
    }
    struct xml_byte_list buffer = {};
    if (!normalize_into(p, start, end, &buffer)) return false;
    *out = take_text(&buffer);
    return true;
}

// ---- tree building ---------------------------------------------------------------------------------------

static bool append_node(struct parser *p, enum xml_kind kind, struct xml_name name, struct slice text,
                        size_t start, size_t end, struct xml_build **out) {
    if (p->nodes >= p->nodes_limit) return fail(p, TEXT("nodes limit reached"));
    struct xml_build *node = NEW(struct xml_build);
    node->kind = kind;
    node->name = name;
    node->text = text;
    node->start = start;
    node->end = end;
    node->parent = p->parent;
    PUSH(&p->parent->children, node);
    p->nodes++;
    p->last = node;
    *out = node;
    return true;
}

static bool append_text(struct parser *p, struct slice text, size_t start, size_t end) {
    if (p->after_text.count == 0) {
        struct xml_build *node;
        if (!append_node(p, XML_TEXT, (struct xml_name){}, text, start, end, &node)) return false;
    }
    PUSH(&p->after_text, text);
    return true;
}

// The text pieces that follow each other become one node text.
static void reset_after_text(struct parser *p) {
    if (p->after_text.count == 0) return;
    if (p->after_text.count > 1) p->last->text = slice_join(p->after_text, TEXT(""));
    p->after_text.count = 0;
}

// `resolve_namespaces`: the in-scope namespaces of an element that is starting, or of the one that closes.
static void resolve_namespaces(struct parser *p, uint32_t *start, uint32_t *end) {
    if (p->parent->kind == XML_ELEMENT) {
        uint32_t parent_start = p->parent->namespaces_start, parent_end = p->parent->namespaces_end;
        if (p->namespace_start == p->tree_order.count) {
            *start = parent_start;
            *end = parent_end;
            return;
        }
        for (uint32_t i = parent_start; i < parent_end; i++) {
            uint32_t index = p->tree_order.at[i];
            const struct xml_namespace *ns = &p->namespaces.at[index];
            if (own_namespace(p, ns->named, ns->name) == NONE) PUSH(&p->tree_order, index);
        }
    }
    *start = p->namespace_start;
    *end = p->tree_order.count;
}

// `get_ns_idx_by_prefix`: the first namespace in scope with the prefix, or none for the empty prefix.
static bool namespace_of_prefix(struct parser *p, uint32_t from, uint32_t to, size_t prefix_pos,
                                struct slice prefix, uint32_t *index) {
    *index = NONE;
    for (uint32_t i = from; i < to; i++) {
        const struct xml_namespace *ns = &p->namespaces.at[p->tree_order.at[i]];
        bool same = prefix.length ? ns->named && slice_equal(ns->name, prefix) : !ns->named;
        if (same) {
            *index = p->tree_order.at[i];
            return true;
        }
    }
    if (prefix.length) {
        return fail(p, format("an unknown namespace prefix '{}' at {}", prefix, position(p, prefix_pos)));
    }
    return true;
}

// Once an element is read, the namespaces that it declared no longer count as its own for the next element.
static void forget_own_namespaces(struct parser *p, uint32_t from, uint32_t to) {
    for (uint32_t i = from; i < to; i++) {
        uint32_t index = p->tree_order.at[i];
        const struct xml_namespace *ns = &p->namespaces.at[index];
        hash_index_remove(&p->own_index, namespace_hash(ns->named, ns->name, (struct slice){}), index);
    }
}

struct attribute_probe {
    const struct xml_attribute_list *list;
    struct slice_option space;
    struct slice local;
};

static uint64_t attribute_hash(struct slice_option space, struct slice local) {
    uint64_t space_hash = space.some ? slice_hash(space.value) : 0;
    return hash_add(hash_add(hash_add(0, space.some), space_hash), slice_hash(local));
}

// Whether the attribute with the number has the probe's namespace and local name.
static bool same_attribute(void *context, uint32_t number) {
    const struct attribute_probe *probe = context;
    const struct xml_name *name = &probe->list->at[number].name;
    bool same_space = name->space.some == probe->space.some
                      && (!probe->space.some || slice_equal(name->space.value, probe->space.value));
    return same_space && slice_equal(name->name, probe->local);
}

static bool resolve_attributes(struct parser *p, uint32_t from, uint32_t to, struct xml_attribute_list *out) {
    *out = (struct xml_attribute_list){};
    if (p->temporaries.count == 0) return true;
    if (p->temporaries.count > UINT16_MAX) return fail(p, TEXT("too many attributes were parsed"));
    for (uint32_t i = 0; i < p->temporaries.count; i++) {
        struct xml_temporary *attr = &p->temporaries.at[i];
        struct slice_option space = {};
        if (slice_equal(attr->prefix, TEXT("xml"))) {
            space = (struct slice_option){true, TEXT(XML_NS_URI)};
        } else if (attr->prefix.length) {
            uint32_t index;
            if (!namespace_of_prefix(p, from, to, attr->start, attr->prefix, &index)) return false;
            if (index != NONE) space = (struct slice_option){true, p->namespaces.at[index].uri};
        }
        struct attribute_probe probe = {out, space, attr->local};
        uint64_t hash = attribute_hash(space, attr->local);
        if (hash_index_find(p->attribute_index, hash, same_attribute, &probe) != NONE) {
            return fail(
                p, format("attribute '{}' at {} is already defined", attr->local, position(p, attr->start)));
        }
        hash_index_add(&p->attribute_index, hash, out->count);
        PUSH(out, ((struct xml_attribute){{space, attr->local}, attr->value}));
    }
    for (uint32_t i = 0; i < out->count; i++) {
        const struct xml_name *name = &out->at[i].name;
        hash_index_remove(&p->attribute_index, attribute_hash(name->space, name->name), i);
    }
    p->temporaries.count = 0;
    return true;
}

// `process_element`: a start tag, an empty element tag or an end tag, once its attributes are read.
static bool process_element(struct parser *p, enum element_end kind, struct slice close_prefix,
                            struct slice close_local, size_t start, size_t end) {
    if (p->tag.name.length == 0) {
        if (kind == END_CLOSE) return fail(p, format("unexpected close tag at {}", position(p, start)));
        UNREACHABLE("should be already checked by the tokenizer");
    }
    uint32_t ns_start, ns_end;
    uint32_t own_start = p->namespace_start, own_end = p->tree_order.count;
    resolve_namespaces(p, &ns_start, &ns_end);
    forget_own_namespaces(p, own_start, own_end);
    p->namespace_start = p->tree_order.count;
    struct xml_attribute_list attributes;
    if (!resolve_attributes(p, ns_start, ns_end, &attributes)) return false;
    if (kind == END_CLOSE) {
        struct xml_build *parent = p->parent;
        struct slice parent_prefix = p->prefixes.at[p->prefixes.count - 1];
        parent->end = end;
        if (parent->kind == XML_ELEMENT) {
            if (!slice_equal(close_prefix, parent_prefix) || !slice_equal(close_local, parent->name.name)) {
                struct slice expected = parent_prefix.length
                                            ? format("{}:{}", parent_prefix, parent->name.name)
                                            : parent->name.name;
                struct slice actual =
                    close_prefix.length ? format("{}:{}", close_prefix, close_local) : close_local;
                return fail(
                    p, format("expected '{}' tag, not '{}' at {}", expected, actual, position(p, start)));
            }
        }
        if (parent->parent) {
            p->parent = parent->parent;
            p->prefixes.count--;
        } else {
            return fail(p, format("unexpected close tag at {}", position(p, start)));
        }
        return true;
    }
    uint32_t tag_ns = NONE;
    if (kind == END_EMPTY || kind == END_OPEN) {
        if (!namespace_of_prefix(p, ns_start, ns_end, p->tag.prefix_pos, p->tag.prefix, &tag_ns))
            return false;
    }
    struct xml_build *node;
    struct slice_option space = {};
    if (tag_ns != NONE) space = (struct slice_option){true, p->namespaces.at[tag_ns].uri};
    struct xml_name name = {space, p->tag.name};
    if (!append_node(p, XML_ELEMENT, name, (struct slice){}, p->tag.pos, end, &node)) return false;
    node->attributes = attributes;
    node->namespaces_start = ns_start;
    node->namespaces_end = ns_end;
    if (kind == END_OPEN) {
        p->parent = node;
        PUSH(&p->prefixes, p->tag.prefix);
    }
    return true;
}

// ---- events ----------------------------------------------------------------------------------------------

static bool emit_element_end(struct parser *p, enum element_end kind, struct slice prefix, struct slice local,
                             size_t start, size_t end) {
    reset_after_text(p);
    return process_element(p, kind, prefix, local, start, end);
}

static bool emit_element_start(struct parser *p, struct slice prefix, struct slice local, size_t start) {
    reset_after_text(p);
    if (slice_equal(prefix, TEXT("xmlns"))) {
        return fail(p,
                    format("the 'xmlns' prefix is used at {}, but it must not be", position(p, start + 1)));
    }
    p->tag = (struct xml_tag){prefix, local, start, start + 1};
    return true;
}

static bool has_byte(struct slice text, char byte) {
    for (uint32_t i = 0; i < text.length; i++) {
        if (text.at[i] == byte) return true;
    }
    return false;
}

// Whether `needle` occurs in the text.
static bool has_text(struct slice text, const char *needle) {
    size_t n = 0;
    while (needle[n])
        n++;
    for (uint32_t i = 0; i + n <= text.length; i++) {
        size_t k = 0;
        while (k < n && text.at[i + k] == needle[k])
            k++;
        if (k == n) return true;
    }
    return false;
}

// `process_text`: the text of the document from start to end, with its references read and its line ends
// normalized; the pieces that the references make are joined in one text.
static bool process_text(struct parser *p, size_t start, size_t end);

// `process_cdata`: a CDATA section's text, with its line ends normalized.
static bool process_cdata(struct parser *p, struct slice text, size_t start, size_t end) {
    if (!has_byte(text, '\r')) return append_text(p, text, start, end);
    struct xml_byte_list buffer = {};
    uint32_t i = 0;
    while (i < text.length) {
        if (text.at[i] == '\r') {
            PUSH(&buffer, '\n');
            i += (i + 1 < text.length && text.at[i + 1] == '\n') ? 2 : 1;
        } else {
            PUSH(&buffer, (uint8_t)text.at[i]);
            i++;
        }
    }
    return append_text(p, take_text(&buffer), start, end);
}

static bool process_text(struct parser *p, size_t start, size_t end) {
    struct slice text = {p->text.at + start, end - start};
    if (!has_byte(text, '&') && !has_byte(text, '\r')) return append_text(p, text, start, end);
    struct xml_byte_list buffer = {};
    bool is_as_is = false;
    struct cursor s = {p, start, end};
    while (!at_end(&s)) {
        uint8_t b = byte_now(&s);
        if (b != '&') {
            s.pos++;
            if (is_as_is) {
                PUSH(&buffer, b);
                is_as_is = false;
            } else {
                push_from_text(&buffer, b, at_end(&s));
            }
            continue;
        }
        size_t ref_start = s.pos;
        struct reference ref;
        if (!consume_reference(&s, &ref)) {
            return fail(p, format("malformed entity reference at {}", position(p, ref_start)));
        }
        if (ref.kind == REFERENCE_CHAR) {
            uint8_t bytes[4];
            struct slice encoded = character_text(ref.code);
            for (uint32_t i = 0; i < encoded.length; i++)
                bytes[i] = (uint8_t)encoded.at[i];
            for (uint32_t i = 0; i < encoded.length; i++) {
                if (p->depth > 0) {
                    push_from_text(&buffer, bytes[i], at_end(&s));
                } else {
                    PUSH(&buffer, bytes[i]);
                    is_as_is = true;
                }
            }
            continue;
        }
        struct xml_entity *entity = find_entity(p, ref.name);
        if (!entity) {
            return fail(p, format("unknown entity reference '{}' at {}", ref.name, position(p, ref_start)));
        }
        is_as_is = false;
        if (buffer.count && !append_text(p, take_text(&buffer), start, end)) return false;
        if (!inc_references(&s) || !inc_depth(&s)) return false;
        struct cursor e = {p, entity->start, entity->end};
        struct xml_tag saved = p->tag;
        p->tag = (struct xml_tag){};
        if (!parse_content(&e)) return false;
        p->tag = saved;
        buffer.count = 0;
        dec_depth(p);
    }
    if (buffer.count) return append_text(p, take_text(&buffer), start, end);
    return true;
}

// ---- the grammar -----------------------------------------------------------------------------------------

static bool parse_comment(struct cursor *c) {
    size_t start = c->pos;
    c->pos += 4;
    struct slice text;
    if (!consume_chars_until(c, "-->", &text)) return false;
    if (!skip_string(c, "-->")) return false;
    bool double_dash = false;
    for (uint32_t i = 0; i + 1 < text.length; i++) {
        if (text.at[i] == '-' && text.at[i + 1] == '-') double_dash = true;
    }
    if (double_dash || (text.length && text.at[text.length - 1] == '-')) {
        return fail(c->p, format("comment at {} contains '--'", position(c->p, start)));
    }
    reset_after_text(c->p);
    struct xml_build *node;
    return append_node(c->p, XML_COMMENT, (struct xml_name){}, text, start, c->pos, &node);
}

static bool parse_pi(struct cursor *c) {
    struct parser *p = c->p;
    if (starts_with(c, "<?xml "))
        return fail(p, format("unexpected XML declaration at {}", position(p, c->pos)));
    size_t start = c->pos;
    c->pos += 2;
    size_t target_start = c->pos;
    struct slice target;
    if (!consume_name(c, &target)) return false;
    if (slice_equal_ignore_case(target, TEXT("xml"))) {
        return fail(p, format("invalid name token at {}", position(p, target_start)));
    }
    skip_spaces(c);
    struct slice content;
    if (!consume_chars_until(c, "?>", &content)) return false;
    if (!skip_string(c, "?>")) return false;
    reset_after_text(p);
    struct xml_build *node;
    return append_node(p, XML_INSTRUCTION, (struct xml_name){{}, target}, content, start, c->pos, &node);
}

static bool parse_misc(struct cursor *c) {
    while (!at_end(c)) {
        skip_spaces(c);
        if (starts_with(c, "<!--")) {
            if (!parse_comment(c)) return false;
        } else if (starts_with(c, "<?")) {
            if (!parse_pi(c)) return false;
        } else {
            break;
        }
    }
    return true;
}

// `parse_external_id`: SYSTEM and PUBLIC identifiers. `found` is false when neither begins here.
static bool parse_external_id(struct cursor *c, bool *found, struct slice *public_id, struct slice *system) {
    *found = false;
    *public_id = (struct slice){};
    *system = (struct slice){};
    if (!starts_with(c, "SYSTEM") && !starts_with(c, "PUBLIC")) return true;
    bool is_system = starts_with(c, "SYSTEM");
    c->pos += 6;
    if (!consume_spaces(c)) return false;
    uint8_t quote;
    if (!consume_quote(c, &quote)) return false;
    size_t first_start = c->pos;
    while (!at_end(c) && byte_now(c) != quote)
        c->pos++;
    struct slice first = {c->p->text.at + first_start, c->pos - first_start};
    if (!consume_byte(c, quote)) return false;
    *found = true;
    if (is_system) {
        *system = first;
        return true;
    }
    if (!consume_spaces(c)) return false;
    if (!consume_quote(c, &quote)) return false;
    size_t second_start = c->pos;
    while (!at_end(c) && byte_now(c) != quote)
        c->pos++;
    *public_id = first;
    *system = (struct slice){c->p->text.at + second_start, c->pos - second_start};
    return consume_byte(c, quote);
}

// `parse_entity_def`: a quoted value is the entity's text; an external entity has none, because nothing resolves it.
static bool parse_entity_def(struct cursor *c, bool is_ge, bool *has_value, size_t *value_start,
                             size_t *value_end) {
    *has_value = false;
    uint8_t b;
    if (!curr_byte(c, &b)) return false;
    if (b == '"' || b == '\'') {
        uint8_t quote;
        if (!consume_quote(c, &quote)) return false;
        *value_start = c->pos;
        while (!at_end(c) && byte_now(c) != quote)
            c->pos++;
        *value_end = c->pos;
        *has_value = true;
        return consume_byte(c, quote);
    }
    if (b == 'S' || b == 'P') {
        bool found;
        struct slice public_id, system;
        if (!parse_external_id(c, &found, &public_id, &system)) return false;
        if (!found) return fail(c->p, format("invalid ExternalID at {}", position(c->p, c->pos)));
        if (is_ge) {
            skip_spaces(c);
            if (starts_with(c, "NDATA")) {
                c->pos += 5;
                if (!consume_spaces(c)) return false;
                if (!skip_name(c)) return false;
            }
        }
        return true;
    }
    return fail(c->p, format("expected {} not '{}' at {}", "a quote, SYSTEM or PUBLIC", as_char(b),
                             position(c->p, c->pos)));
}

static bool parse_entity_decl(struct cursor *c) {
    c->pos += 8;
    if (!consume_spaces(c)) return false;
    bool is_ge = true;
    if (try_byte(c, '%')) {
        if (!consume_spaces(c)) return false;
        is_ge = false;
    }
    struct slice name;
    if (!consume_name(c, &name)) return false;
    if (!consume_spaces(c)) return false;
    bool has_value;
    size_t value_start = 0, value_end = 0;
    if (!parse_entity_def(c, is_ge, &has_value, &value_start, &value_end)) return false;
    if (has_value && is_ge) add_entity(c->p, name, value_start, value_end);
    skip_spaces(c);
    return consume_byte(c, '>');
}

static bool parse_doctype_start(struct cursor *c) {
    c->pos += 9;
    if (!consume_spaces(c)) return false;
    if (!skip_name(c)) return false;
    skip_spaces(c);
    bool found;
    struct slice public_id, system;
    if (!parse_external_id(c, &found, &public_id, &system)) return false;
    skip_spaces(c);
    uint8_t b;
    if (!curr_byte(c, &b)) return false;
    if (b != '[' && b != '>') {
        return fail(c->p,
                    format("expected {} not '{}' at {}", "'[' or '>'", as_char(b), position(c->p, c->pos)));
    }
    return true;
}

static bool consume_decl(struct cursor *c) {
    while (!at_end(c) && byte_now(c) != '>')
        c->pos++;
    return consume_byte(c, '>');
}

static bool parse_doctype(struct cursor *c) {
    struct parser *p = c->p;
    size_t start = c->pos;
    if (!parse_doctype_start(c)) return false;
    skip_spaces(c);
    if (!at_end(c) && byte_now(c) == '>') {
        c->pos++;
        return true;
    }
    c->pos++;
    while (!at_end(c)) {
        skip_spaces(c);
        if (starts_with(c, "<!ENTITY")) {
            if (!parse_entity_decl(c)) return false;
        } else if (starts_with(c, "<!--")) {
            if (!parse_comment(c)) return false;
        } else if (starts_with(c, "<?")) {
            if (!parse_pi(c)) return false;
        } else if (starts_with(c, "]")) {
            c->pos++;
            skip_spaces(c);
            if (at_end(c)) return fail_eos(p);
            uint8_t b = byte_now(c);
            if (b == '>') {
                c->pos++;
                break;
            }
            return fail(p, format("expected {} not '{}' at {}", "'>'", as_char(b), position(p, c->pos)));
        } else if (starts_with(c, "<!ELEMENT") || starts_with(c, "<!ATTLIST")
                   || starts_with(c, "<!NOTATION")) {
            if (!consume_decl(c)) return fail(p, format("unknown token at {}", position(p, start)));
        } else {
            return fail(p, format("unknown token at {}", position(p, c->pos)));
        }
    }
    return true;
}

// `parse_start_tag`: the name, the attributes and the end of the tag. `open` is set for a start tag with content.
static bool parse_start_tag(struct cursor *c, bool *open) {
    struct parser *p = c->p;
    size_t start = c->pos;
    c->pos++;
    struct slice prefix, local;
    if (!consume_qname(c, &prefix, &local)) return false;
    if (!emit_element_start(p, prefix, local, start)) return false;
    *open = false;
    while (!at_end(c)) {
        bool has_space = starts_with_space(c);
        skip_spaces(c);
        size_t tag_start = c->pos;
        uint8_t b;
        if (!curr_byte(c, &b)) return false;
        if (b == '/') {
            c->pos++;
            if (!consume_byte(c, '>')) return false;
            return emit_element_end(p, END_EMPTY, (struct slice){}, (struct slice){}, tag_start, c->pos);
        }
        if (b == '>') {
            c->pos++;
            *open = true;
            return emit_element_end(p, END_OPEN, (struct slice){}, (struct slice){}, tag_start, c->pos);
        }
        if (!has_space && !consume_spaces(c)) return false;
        struct slice attr_prefix, attr_local;
        if (!consume_qname(c, &attr_prefix, &attr_local)) return false;
        if (!consume_eq(c)) return false;
        uint8_t quote;
        if (!consume_quote(c, &quote)) return false;
        size_t value_start = c->pos;
        while (!at_end(c) && byte_now(c) != quote && byte_now(c) != '<')
            c->pos++;
        if (at_end(c)) return fail_eos(p);
        size_t value_end = c->pos;
        if (!check_xml_text(p, value_start, value_end)) return false;
        if (!consume_byte(c, quote)) return false;
        struct slice value;
        if (!normalize_attribute(p, value_start, value_end, &value)) return false;
        if (!process_attribute(p, tag_start, attr_prefix, attr_local, value)) return false;
    }
    return true;
}

static bool parse_close_element(struct cursor *c) {
    size_t start = c->pos;
    c->pos += 2;
    struct slice prefix, local;
    if (!consume_qname(c, &prefix, &local)) return false;
    skip_spaces(c);
    if (!consume_byte(c, '>')) return false;
    return emit_element_end(c->p, END_CLOSE, prefix, local, start, c->pos);
}

// `parse_content`: the content of an element, up to its end tag; the whole text when `c` is an entity's value.
static bool parse_content(struct cursor *c) {
    struct parser *p = c->p;
    uint32_t depth = 0;
    while (!at_end(c)) {
        uint8_t b = byte_now(c);
        if (b != '<') {
            size_t start = c->pos;
            struct slice text;
            if (!consume_chars_until(c, "<", &text)) return false;
            if (has_text(text, "]]>")) {
                return fail(
                    p, format("']]>' at {} is not allowed inside a character data", position(p, c->pos)));
            }
            if (!process_text(p, start, c->pos)) return false;
            continue;
        }
        if (c->pos + 1 >= c->end) return fail(p, format("unknown token at {}", position(p, c->pos)));
        uint8_t next = p->text.at[c->pos + 1];
        if (next == '!') {
            if (starts_with(c, "<!--")) {
                if (!parse_comment(c)) return false;
            } else if (starts_with(c, "<![CDATA[")) {
                if (!parse_cdata(c)) return false;
            } else {
                return fail(p, format("unknown token at {}", position(p, c->pos)));
            }
        } else if (next == '?') {
            if (!parse_pi(c)) return false;
        } else if (next == '/') {
            if (!parse_close_element(c)) return false;
            if (depth == 0) break;
            depth--;
        } else {
            bool open;
            if (!parse_start_tag(c, &open)) return false;
            if (open) depth++;
        }
    }
    return true;
}

static bool parse_cdata(struct cursor *c) {
    size_t start = c->pos;
    c->pos += 9;
    struct slice text;
    if (!consume_chars_until(c, "]]>", &text)) return false;
    if (!skip_string(c, "]]>")) return false;
    return process_cdata(c->p, text, start, c->pos);
}

static bool parse_document(struct parser *p) {
    struct cursor s = {p, 0, p->text.length};
    if (!parse_declaration(&s)) return false;
    if (!parse_misc(&s)) return false;
    skip_spaces(&s);
    if (starts_with(&s, "<!DOCTYPE")) {
        if (!p->allow_dtd) return fail(p, TEXT("XML with DTD detected"));
        if (!parse_doctype(&s)) return false;
        if (!parse_misc(&s)) return false;
    }
    skip_spaces(&s);
    if (!at_end(&s) && byte_now(&s) == '<') {
        bool open;
        if (!parse_start_tag(&s, &open)) return false;
        if (open && !parse_content(&s)) return false;
    }
    if (!parse_misc(&s)) return false;
    if (!at_end(&s)) return fail(p, format("unknown token at {}", position(p, s.pos)));
    return true;
}

// ---- the tree the caller reads ---------------------------------------------------------------------------

static void copy_tree(const struct xml_build *from, struct xml_node *to, const struct xml_node *parent,
                      struct slice text) {
    to->kind = from->kind;
    to->name = from->name;
    to->attributes = from->attributes;
    to->text = from->text;
    to->source = (struct slice){text.at + from->start, from->end - from->start};
    to->parent = parent;
    uint32_t count = from->children.count;
    to->children.count = count;
    to->children.room = count;
    to->children.at = count ? allocate(count * sizeof *to->children.at) : nullptr;
    for (uint32_t i = 0; i < count; i++)
        copy_tree(from->children.at[i], &to->children.at[i], to, text);
}

bool xml_parse(struct slice text, struct xml_options options, struct xml_node **out, struct slice *error) {
    struct parser *p = NEW(struct parser);
    p->text = text;
    p->allow_dtd = options.allow_dtd;
    p->nodes_limit = options.nodes_limit;
    struct xml_build *root = NEW(struct xml_build);
    root->kind = XML_ROOT;
    root->end = text.length;
    p->parent = root;
    p->last = root;
    p->nodes = 1;
    p->namespace_start = 1;
    PUSH(&p->prefixes, TEXT(""));
    if (!push_namespace(p, true, TEXT("xml"), TEXT(XML_NS_URI))) {
        *error = p->error;
        return false;
    }
    if (!parse_document(p)) {
        *error = p->error;
        return false;
    }
    bool has_element = false;
    EACH (child, root->children) {
        if ((*child)->kind == XML_ELEMENT) has_element = true;
    }
    if (!has_element) {
        *error = TEXT("the document does not have a root node");
        return false;
    }
    if (p->prefixes.count > 1) {
        *error = TEXT("the root node was opened but never closed");
        return false;
    }
    struct xml_node *tree = NEW(struct xml_node);
    copy_tree(root, tree, nullptr, text);
    *out = tree;
    return true;
}

struct slice_option xml_attribute(const struct xml_node *node, struct slice space, struct slice name) {
    EACH (attribute, node->attributes) {
        bool same_space = space.length
                              ? attribute->name.space.some && slice_equal(attribute->name.space.value, space)
                              : !attribute->name.space.some;
        if (same_space && slice_equal(attribute->name.name, name)) {
            return (struct slice_option){true, attribute->value};
        }
    }
    return (struct slice_option){};
}
