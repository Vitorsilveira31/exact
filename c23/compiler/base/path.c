// Walk components as std::path does. Keeping a slice of the original path lets parent and
// strip_prefix return the original spelling, even when two paths compare equal.
#include "file.h"

enum walk_state : uint8_t { WALK_PREFIX, WALK_START, WALK_BODY, WALK_DONE };
struct walk {
    struct slice path;
    uint32_t prefix;
    bool physical_root, implicit_root, verbatim;
    enum walk_state front, back;
};

#if EXACT_WINDOWS
#define ROOT_TEXT TEXT("\\")
#else
#define ROOT_TEXT TEXT("/")
#endif

static bool is_separator(char c) {
    return c == '/' || (EXACT_WINDOWS && c == '\\');
}

static bool separates(char c, bool verbatim) {
    return verbatim ? c == '\\' : is_separator(c);
}

#if EXACT_WINDOWS
// The order is the declaration order of std::path::Prefix.
enum prefix_kind : uint8_t {
    NO_PREFIX,
    VERBATIM,
    VERBATIM_UNC,
    VERBATIM_DISK,
    DEVICE_NS,
    UNC,
    DISK,
};

struct prefix {
    enum prefix_kind kind;
    uint32_t length;
    char drive;
    struct slice name, share;
};

static struct slice prefix_name(struct slice path, bool verbatim) {
    uint32_t n = 0;
    while (n < path.length && !separates(path.at[n], verbatim))
        n++;
    return slice_to(path, n);
}

static struct prefix network_prefix(struct slice path, bool verbatim) {
    uint32_t offset = verbatim ? 8 : 2;
    struct slice server = prefix_name(slice_from(path, offset), verbatim);
    offset += server.length;
    struct slice share = {};
    if (offset < path.length)
        share = prefix_name(slice_from(path, offset + 1), verbatim);
    if (!verbatim && (!server.length || !share.length))
        return (struct prefix){};
    return (struct prefix){
        .kind = verbatim ? VERBATIM_UNC : UNC,
        .length = offset + (share.length ? 1 + share.length : 0),
        .name = server,
        .share = share,
    };
}

static bool drive_prefix(struct slice path) {
    return path.length >= 2 && path.at[1] == ':' && is_ascii_letter(path.at[0]);
}

static struct prefix parse_prefix(struct slice path) {
    if (drive_prefix(path))
        return (struct prefix){.kind = DISK, .length = 2, .drive = ascii_upper(path.at[0])};
    if (path.length < 2 || !is_separator(path.at[0]) || !is_separator(path.at[1]))
        return (struct prefix){};
    // The verbatim marker itself requires backslashes. A slash in a verbatim name is data.
    if (slice_starts(path, TEXT("\\\\?\\"))) {
        struct slice rest = slice_from(path, 4);
        if (rest.length >= 4 && slice_starts(rest, TEXT("UNC")) && is_separator(rest.at[3]))
            return network_prefix(path, true);
        if (drive_prefix(rest) && (rest.length == 2 || rest.at[2] == '\\'))
            return (struct prefix){.kind = VERBATIM_DISK, .length = 6, .drive = ascii_upper(rest.at[0])};
        struct slice name = prefix_name(rest, true);
        return (struct prefix){.kind = VERBATIM, .length = 4 + name.length, .name = name};
    }
    if (path.length >= 4 && path.at[2] == '.' && is_separator(path.at[3])) {
        struct slice name = prefix_name(slice_from(path, 4), false);
        return (struct prefix){.kind = DEVICE_NS, .length = 4 + name.length, .name = name};
    }
    return network_prefix(path, false);
}

static int prefix_order(struct slice a, struct slice b) {
    struct prefix x = parse_prefix(a), y = parse_prefix(b);
    if (x.kind != y.kind)
        return x.kind < y.kind ? -1 : 1;
    if (x.drive != y.drive)
        return x.drive < y.drive ? -1 : 1;
    int order = slice_compare(x.name, y.name);
    return order ? order : slice_compare(x.share, y.share);
}
#endif

static struct walk walk_new(struct slice path) {
    struct walk w = {.path = path, .front = WALK_START, .back = WALK_BODY};
#if EXACT_WINDOWS
    struct prefix p = parse_prefix(path);
    if (p.length) {
        w.front = WALK_PREFIX;
        w.prefix = p.length;
        w.implicit_root = p.kind != DISK;
        w.verbatim = p.kind == VERBATIM || p.kind == VERBATIM_DISK || p.kind == VERBATIM_UNC;
    }
#endif
    w.physical_root = path.length > w.prefix && is_separator(path.at[w.prefix]);
    return w;
}

static bool emits_root(const struct walk *w) {
    return w->physical_root || (w->implicit_root && !w->verbatim);
}

// The leading "." that a walk reads as the current directory: the path is "." or starts with "./".
static bool includes_current_directory(const struct walk *w) {
    if (w->physical_root || w->implicit_root)
        return false;
    uint32_t start = w->front == WALK_PREFIX ? w->prefix : 0;
    if (start >= w->path.length || w->path.at[start] != '.')
        return false;
    return w->path.length == start + 1 || is_separator(w->path.at[start + 1]);
}

static uint32_t length_before_body(const struct walk *w) {
    if (w->front > WALK_START) return 0;
    uint32_t prefix = w->front == WALK_PREFIX ? w->prefix : 0;
    return prefix + (w->physical_root || includes_current_directory(w));
}

static bool single_component(struct slice text, bool verbatim, struct path_component *out) {
    if (!text.length)
        return false;
    if (slice_is(text, ".")) {
        *out = (struct path_component){PATH_CURRENT, text};
        return verbatim;
    }
    out->text = text;
    out->kind = slice_is(text, "..") ? PATH_PARENT : PATH_NORMAL;
    return true;
}

// The piece at the front: how many bytes it takes, and the component it makes, if any.
static uint32_t front_piece(const struct walk *w, struct path_component *out, bool *some) {
    struct slice path = w->path;
    uint32_t end = 0;
    while (end < path.length && !separates(path.at[end], w->verbatim))
        end++;
    uint32_t size = end < path.length ? end + 1 : end;
    *some = single_component(slice_to(path, end), w->verbatim, out);
    return size;
}

// The piece at the back, after the bytes before the body that the walk keeps for the start.
static uint32_t back_piece(const struct walk *w, struct path_component *out, bool *some) {
    uint32_t start = length_before_body(w);
    uint32_t cut = w->path.length;
    while (cut > start && !separates(w->path.at[cut - 1], w->verbatim))
        cut--;
    uint32_t size = w->path.length - cut + (cut > start ? 1 : 0);
    *some = single_component(slice_from(w->path, cut), w->verbatim, out);
    return size;
}

static bool walk_finished(const struct walk *w) {
    return w->front == WALK_DONE || w->back == WALK_DONE || w->front > w->back;
}

static bool walk_next(struct walk *w, struct path_component *out) {
    while (!walk_finished(w)) {
        if (w->front == WALK_BODY && w->path.length) {
            bool some;
            uint32_t size = front_piece(w, out, &some);
            w->path = slice_from(w->path, size);
            if (some) return true;
        } else if (w->front == WALK_BODY) {
            w->front = WALK_DONE;
        } else if (w->front == WALK_START) {
            w->front = WALK_BODY;
            if (emits_root(w)) {
                if (w->physical_root)
                    w->path = slice_from(w->path, 1);
                *out = (struct path_component){PATH_ROOT, ROOT_TEXT};
                return true;
            }
            if (!w->prefix && includes_current_directory(w)) {
                w->path = slice_from(w->path, 1);
                *out = (struct path_component){PATH_CURRENT, TEXT(".")};
                return true;
            }
        } else if (w->front == WALK_PREFIX) {
            w->front = WALK_START;
            *out = (struct path_component){PATH_PREFIX, slice_to(w->path, w->prefix)};
            w->path = slice_from(w->path, w->prefix);
            return true;
        }
    }
    return false;
}

static bool walk_next_back(struct walk *w, struct path_component *out) {
    while (!walk_finished(w)) {
        if (w->back == WALK_BODY && w->path.length > length_before_body(w)) {
            bool some;
            uint32_t size = back_piece(w, out, &some);
            w->path = slice_to(w->path, w->path.length - size);
            if (some) return true;
        } else if (w->back == WALK_BODY) {
            w->back = WALK_START;
        } else if (w->back == WALK_START) {
            w->back = w->prefix ? WALK_PREFIX : WALK_DONE;
            if (emits_root(w)) {
                if (w->physical_root)
                    w->path = slice_to(w->path, w->path.length - 1);
                *out = (struct path_component){PATH_ROOT, ROOT_TEXT};
                return true;
            }
            if (!w->prefix && includes_current_directory(w)) {
                w->path = slice_to(w->path, w->path.length - 1);
                *out = (struct path_component){PATH_CURRENT, TEXT(".")};
                return true;
            }
        } else if (w->back == WALK_PREFIX) {
            w->back = WALK_DONE;
            *out = (struct path_component){PATH_PREFIX, slice_to(w->path, w->prefix)};
            return true;
        }
    }
    return false;
}

// The text that the walk spans, without the separators at either end that belong to no component.
static struct slice walk_remaining(struct walk w) {
    if (w.front == WALK_BODY) {
        while (w.path.length) {
            struct path_component piece;
            bool some;
            uint32_t size = front_piece(&w, &piece, &some);
            if (some) break;
            w.path = slice_from(w.path, size);
        }
    }
    if (w.back == WALK_BODY) {
        while (w.path.length > length_before_body(&w)) {
            struct path_component piece;
            bool some;
            uint32_t size = back_piece(&w, &piece, &some);
            if (some) break;
            w.path = slice_to(w.path, w.path.length - size);
        }
    }
    return w.path;
}

static int component_order(struct path_component a, struct path_component b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
#if EXACT_WINDOWS
    if (a.kind == PATH_PREFIX)
        return prefix_order(a.text, b.text);
#endif
    return a.kind == PATH_NORMAL ? slice_compare(a.text, b.text) : 0;
}

// Steps both walks past their common components, from the start or from the end. False when a
// component differs, or when `a` runs out first.
static bool common_walk(struct walk *a, struct walk *b, bool reverse) {
    while (true) {
        struct walk next_a = *a, next_b = *b;
        struct path_component x, y;
        bool has_x = reverse ? walk_next_back(&next_a, &x) : walk_next(&next_a, &x);
        bool has_y = reverse ? walk_next_back(&next_b, &y) : walk_next(&next_b, &y);
        if (!has_y) return true;
        if (!has_x || component_order(x, y)) return false;
        *a = next_a;
        *b = next_b;
    }
}

struct path_component_list path_components(struct slice path) {
    struct path_component_list list = {};
    struct walk w = walk_new(path);
    struct path_component component;
    while (walk_next(&w, &component))
        PUSH(&list, component);
    return list;
}

#if EXACT_WINDOWS
// PathBuf::push resolves incoming dots on verbatim bases before assembling a new path.
static void push_verbatim(struct builder *b, struct walk incoming) {
    struct path_component_list parts = path_components(built(b));
    struct path_component part;
    while (walk_next(&incoming, &part)) {
        if (part.kind == PATH_CURRENT)
            continue;
        if (part.kind == PATH_PARENT) {
            if (parts.at[parts.count - 1].kind == PATH_NORMAL)
                parts.count--;
            continue;
        }
        if (part.kind == PATH_ROOT)
            parts.count = 1;
        PUSH(&parts, part);
    }
    // The parts still borrow the old buffer.
    struct builder joined = {};
    bool need_separator = false;
    EACH (item, parts) {
        if (need_separator && item->kind != PATH_ROOT)
            put_byte(&joined, '\\');
        put(&joined, item->text);
        need_separator = item->kind != PATH_ROOT;
    }
    release(parts.at);
    builder_free(b);
    *b = joined;
}
#endif

static void push_path(struct builder *b, struct slice path) {
    bool need_separator = b->length && !is_separator(b->at[b->length - 1]);
    uint32_t keep = 0;
#if EXACT_WINDOWS
    struct walk base = walk_new(built(b)), incoming = walk_new(path);
    if (incoming.prefix) {
        b->length = 0;
        put(b, path);
        return;
    }
    if (base.verbatim && path.length) {
        push_verbatim(b, incoming);
        return;
    }
    keep = base.prefix;
    // A bare drive names its current directory. Appending a separator would root the path.
    if (keep && keep == b->length && !base.implicit_root)
        need_separator = false;
#endif
    if (path.length && is_separator(path.at[0]))
        b->length = keep;
    else if (need_separator)
        put(b, ROOT_TEXT);
    put(b, path);
}

struct slice path_of(struct path_component_list components) {
    struct builder b = {};
    EACH (component, components)
        push_path(&b, component->text);
    return built(&b);
}

struct slice path_join(struct slice base, struct slice path) {
    struct builder b = {};
    put(&b, base);
    push_path(&b, path);
    return built(&b);
}

// What is left after the last component is taken, when that component is a name, "." or "..".
static bool parent_of(struct slice path, struct slice *out) {
    struct walk w = walk_new(path);
    struct path_component last;
    if (!walk_next_back(&w, &last)) return false;
    if (last.kind != PATH_NORMAL && last.kind != PATH_CURRENT && last.kind != PATH_PARENT) return false;
    *out = walk_remaining(w);
    return true;
}

struct slice_option path_parent(struct slice path) {
    struct slice_option result = {};
    result.some = parent_of(path, &result.value);
    return result;
}

static bool file_name_of(struct slice path, struct slice *out) {
    struct walk w = walk_new(path);
    struct path_component last;
    if (!walk_next_back(&w, &last) || last.kind != PATH_NORMAL) return false;
    *out = last.text;
    return true;
}

struct slice_option path_file_name(struct slice path) {
    struct slice_option result = {};
    result.some = file_name_of(path, &result.value);
    return result;
}

// The stem and the extension of a name: the extension follows its last dot, and a dot that starts
// the name is part of the stem, so ".x" has no extension.
static void split_extension(struct slice name, struct slice *stem, bool *has_extension,
                            struct slice *extension) {
    *stem = name;
    *has_extension = false;
    *extension = (struct slice){};
    for (uint32_t i = name.length; i-- > 0;) {
        if (name.at[i] != '.') continue;
        if (i == 0) return;
        *stem = slice_to(name, i);
        *has_extension = true;
        *extension = slice_from(name, i + 1);
        return;
    }
}

struct slice_option path_file_stem(struct slice path) {
    struct slice name, stem, extension;
    bool has_extension;
    struct slice_option result = {};
    if (!file_name_of(path, &name)) return result;
    split_extension(name, &stem, &has_extension, &extension);
    result.some = true;
    result.value = stem;
    return result;
}

struct slice_option path_extension(struct slice path) {
    struct slice name, stem, extension;
    bool has_extension;
    struct slice_option result = {};
    if (!file_name_of(path, &name)) return result;
    split_extension(name, &stem, &has_extension, &extension);
    result.some = has_extension;
    result.value = extension;
    return result;
}

// `PathBuf::set_file_name`: the parent is kept, and the name is pushed onto it. A path that ends in
// `..` has no file name to replace, so the name goes on as it is.
struct slice path_with_file_name(struct slice path, struct slice name) {
    struct slice kept = path, last;
    if (file_name_of(path, &last)) parent_of(path, &kept);
    return path_join(kept, name);
}

// `Path::with_extension`: the path loses its extension, dot included, and then `set_extension` adds
// the new one after the file stem. A path without a file stem, such as "..", stays as it is.
struct slice path_with_extension(struct slice path, struct slice extension) {
    for (uint32_t i = 0; i < extension.length; i++)
        if (is_separator(extension.at[i])) panic(TEXT("extension cannot contain path separators"));
    struct slice_option previous = path_extension(path);
    struct slice kept = previous.some ? slice_to(path, path.length - previous.value.length) : path;
    struct slice_option stem = path_file_stem(kept);
    if (!stem.some) return kept;
    struct builder b = {};
    put(&b, slice_to(kept, (uint32_t)(stem.value.at + stem.value.length - kept.at)));
    if (extension.length) {
        put_byte(&b, '.');
        put(&b, extension);
    }
    return built(&b);
}

struct slice_option path_strip_prefix(struct slice path, struct slice base) {
    struct walk a = walk_new(path), b = walk_new(base);
    struct slice_option result = {};
    if (!common_walk(&a, &b, false)) return result;
    result.some = true;
    result.value = walk_remaining(a);
    return result;
}

bool path_starts_with(struct slice path, struct slice base) {
    struct walk a = walk_new(path), b = walk_new(base);
    return common_walk(&a, &b, false);
}

bool path_ends_with(struct slice path, struct slice child) {
    struct walk a = walk_new(path), b = walk_new(child);
    return common_walk(&a, &b, true);
}

bool path_is_absolute(struct slice path) {
#if EXACT_WINDOWS
    struct walk w = walk_new(path);
    return w.prefix && (w.physical_root || w.implicit_root);
#else
    return path.length && is_separator(path.at[0]);
#endif
}

struct slice_list path_ancestors(struct slice path) {
    struct slice_list list = {};
    struct slice current = path, parent;
    PUSH(&list, current);
    while (parent_of(current, &parent)) {
        current = parent;
        PUSH(&list, current);
    }
    return list;
}

bool path_same(struct slice a, struct slice b) {
    return path_order(a, b) == 0;
}

// `Path::cmp`: the components are compared, after the components that the two paths share are skipped
// as one, so that `a/b` comes before `a-b`.
int path_order(struct slice a, struct slice b) {
    struct walk x = walk_new(a), y = walk_new(b);
    // A shared separator can fall inside a Windows prefix.
    if (!x.prefix && !y.prefix) {
        uint32_t limit = min_u32(a.length, b.length), difference = 0;
        while (difference < limit && a.at[difference] == b.at[difference])
            difference++;
        if (difference == limit && a.length == b.length)
            return 0;
        uint32_t previous = difference;
        while (previous > 0 && !is_separator(a.at[previous - 1]))
            previous--;
        if (previous > 0) {
            x.path = slice_from(a, previous);
            x.front = WALK_BODY;
            y.path = slice_from(b, previous);
            y.front = WALK_BODY;
        }
    }
    while (true) {
        struct path_component p, q;
        bool has_p = walk_next(&x, &p), has_q = walk_next(&y, &q);
        if (!has_p || !has_q) return has_p == has_q ? 0 : has_p ? 1 : -1;
        int order = component_order(p, q);
        if (order) return order < 0 ? -1 : 1;
    }
}
