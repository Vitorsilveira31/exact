// markdown/src/atoms.rs
#include "markdown.h"

static bool atoms_space_before(struct slice source, size_t at, bool line_start);
static bool atoms_space_after(struct slice source, size_t at);

LIST(atoms_candidate_list, struct atoms_candidate);

// A candidate atom before the overlaps are resolved: its form's order, then its range and kind.
struct atoms_candidate {
    uint8_t order;
    struct size_range range;
    size_t kind;
    struct slice href;
    struct slice default_;
};

static struct slice atoms_or_empty(struct slice_option text) {
    return text.some ? text.value : (struct slice){};
}

static struct slice atoms_direction(struct slice_option direction) {
    if (direction.some && (slice_is(direction.value, "ltr") || slice_is(direction.value, "rtl")))
        return direction.value;
    return (struct slice){};
}

// The kind rows of `Atoms::parse`: `[name, link, prefix, role]`.
static void atoms_parse_kind(void *context, struct slice_option_x4 row) {
    struct atoms *out = context;
    struct slice_option name = row.at[0], link = row.at[1], prefix = row.at[2], role = row.at[3];
    if (!name.some || !name.value.length)
        return;
    struct atom_form form = {};
    if (link.some && !prefix.some && slice_is(link.value, "relative")) {
        form.kind = ATOM_FORM_RELATIVE;
    } else if (link.some && !prefix.some && link.value.length > 1 && slice_ends(link.value, TEXT(":"))) {
        form.kind = ATOM_FORM_SCHEME;
        form.scheme = slice_ascii_lower(link.value);
    } else if (!link.some && prefix.some && prefix.value.length) {
        form.kind = ATOM_FORM_PREFIX;
        for (uint32_t i = 0; i < prefix.value.length;)
            PUSH(&form.prefix, next_code_point(prefix.value, &i));
    } else {
        return;
    }
    enum atom_role kind_role = ATOM_ROLE_BUTTON;
    if (role.some && slice_is(role.value, "link"))
        kind_role = ATOM_ROLE_LINK;
    else if (role.some && slice_is(role.value, "none"))
        kind_role = ATOM_ROLE_NONE;
    struct atoms_atom_kind kind = {name.value, form, kind_role};
    PUSH(&out->kinds, kind);
}

// The face rows of `Atoms::parse`: `[source, label, icon, title, color, backgroundColor, direction, ariaLabel]`.
static void atoms_parse_face(void *context, struct slice_option_x8 row) {
    struct atoms *out = context;
    struct slice_option source = row.at[0];
    if (!source.some || !source.value.length)
        return;
    struct atom_face face = {
        .label = atoms_or_empty(row.at[1]),
        .icon = atoms_or_empty(row.at[2]),
        .title = atoms_or_empty(row.at[3]),
        .color = atoms_or_empty(row.at[4]),
        .background_color = atoms_or_empty(row.at[5]),
        .direction = atoms_direction(row.at[6]),
        .aria_label = atoms_or_empty(row.at[7]),
    };
    slice_atom_face_map_put(&out->faces, source.value, face);
}

// The kinds the compiler wrote (`atoms`, `[{"name", "link" | "prefix", "role"}, …]`) and the faces the app
// bound (`atomFaces`, `[{"source", "label", "icon", "title", "color", "backgroundColor", "direction",
// "ariaLabel"}, …]`). Malformed input reads as none.
// atoms.rs:106-179
struct atoms atoms_parse(struct slice kinds, struct slice faces) {
    struct atoms out = {};
    struct slice_x4 kind_fields = {{TEXT("name"), TEXT("link"), TEXT("prefix"), TEXT("role")}};
    if (!markdown_atoms_reader_rows_4(kinds, kind_fields, atoms_parse_kind, &out))
        out.kinds = (struct atoms_atom_kind_list){};
    struct slice_x8 face_fields = {{TEXT("source"), TEXT("label"), TEXT("icon"), TEXT("title"), TEXT("color"),
                                    TEXT("backgroundColor"), TEXT("direction"), TEXT("ariaLabel")}};
    if (!markdown_atoms_reader_rows_8(faces, face_fields, atoms_parse_face, &out))
        out.faces = (struct slice_atom_face_map){};
    return out;
}

// atoms.rs:182-184
bool atoms_is_empty(const struct atoms *self) {
    return self->kinds.count == 0;
}

// atoms.rs:187-189
const struct atom_face *atoms_face(const struct atoms *self, struct slice source) {
    return slice_atom_face_map_get(self->faces, source);
}

// Whether `dest` has a scheme by RFC 3986 §3.1: a letter, then letters, digits, `+`, `-`, `.`, then `:`;
// one letter and `:` before `\` or `/` is a Windows drive.
// atoms.rs:218-233
bool atoms_has_scheme(struct slice dest) {
    if (!dest.length || !is_ascii_letter(dest.at[0]))
        return false;
    uint32_t colon = 1;
    while (colon < dest.length
           && (is_ascii_alphanumeric(dest.at[colon]) || dest.at[colon] == '+' || dest.at[colon] == '-'
               || dest.at[colon] == '.'))
        colon++;
    if (colon == dest.length || dest.at[colon] != ':')
        return false;
    return !(colon == 1 && dest.length > 2 && (dest.at[2] == '\\' || dest.at[2] == '/'));
}

// atoms.rs:235-241
static bool atoms_space_before(struct slice source, size_t at, bool line_start) {
    if (line_start)
        return true;
    uint32_t last = slice_last(slice_to(source, at));
    return last != NONE && is_whitespace(last);
}

// Followed by whitespace: a token at the very end of the source is not one (the reference's
// `composerInlineTokens.ts`, LLP 1045.000 D1).
static bool atoms_space_after(struct slice source, size_t at) {
    uint32_t first = slice_first(slice_from(source, at));
    return first != NONE && is_whitespace(first);
}

// The index of the first kind of the scheme form that `href` begins with, or the number of kinds.
static uint32_t atoms_scheme_kind(const struct atoms *atoms, struct slice href) {
    for (uint32_t k = 0; k < atoms->kinds.count; k++) {
        const struct atom_form *form = &atoms->kinds.at[k].form;
        if (form->kind == ATOM_FORM_SCHEME && href.length >= form->scheme.length
            && slice_equal_ignore_case(slice_to(href, form->scheme.length), form->scheme))
            return k;
    }
    return atoms->kinds.count;
}

// Whether `pos` is the start of a line's content, which `content` lists in order.
static bool atoms_is_line_start(struct size_range_list content, size_t pos) {
    uint32_t low = 0, high = content.count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        if (content.at[middle].start == pos)
            return true;
        if (content.at[middle].start < pos)
            low = middle + 1;
        else
            high = middle;
    }
    return false;
}

// The default label of a link: its text, without the markers that the inline pass hides in it.
static struct slice atoms_label_of(struct slice source, const struct out *out, struct size_range inner) {
    uint32_t low = 0, high = out->hidden.count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        if (out->hidden.at[middle].first.start < inner.start)
            low = middle + 1;
        else
            high = middle;
    }
    struct builder text = {};
    size_t at = inner.start;
    for (uint32_t i = low; i < out->hidden.count; i++) {
        struct size_range marker = out->hidden.at[i].first;
        if (marker.start >= inner.end)
            break;
        if (marker.start >= at && marker.end <= inner.end && marker.start < marker.end) {
            put(&text, slice_range(source, at, marker.start));
            at = marker.end;
        }
    }
    put(&text, slice_range(source, at, inner.end));
    return built(&text);
}

static void atoms_push(struct atoms_candidate_list *candidates, uint8_t order, struct size_range range,
                       size_t kind, struct slice href, struct slice default_) {
    struct atoms_candidate candidate = {order, range, kind, href, default_};
    PUSH(candidates, candidate);
}

static bool atoms_scalars_have(const struct scalar_list *chars, uint32_t c) {
    for (uint32_t i = 0; i < chars->count; i++)
        if (chars->at[i] == c)
            return true;
    return false;
}

static bool atoms_overlaps(const struct size_range_list *excluded, struct size_range r) {
    for (uint32_t i = 0; i < excluded->count; i++)
        if (excluded->at[i].start < r.end && r.start < excluded->at[i].end)
            return true;
    return false;
}

static int atoms_candidate_order(const void *a, const void *b) {
    const struct atoms_candidate *x = a, *y = b;
    if (x->order != y->order)
        return x->order < y->order ? -1 : 1;
    if (x->range.start != y->range.start)
        return x->range.start < y->range.start ? -1 : 1;
    if (x->kind != y->kind)
        return x->kind < y->kind ? -1 : 1;
    return 0;
}

static int atoms_found_order(const void *a, const void *b) {
    const struct atoms_found *x = a, *y = b;
    if (x->range.start != y->range.start)
        return x->range.start < y->range.start ? -1 : 1;
    return 0;
}

// The atoms of one block, from the inline pass's output, best first by the forms' order: scheme links,
// relative links, prefix tokens; within a form the earlier start. None crosses a line break or holds another.
// atoms.rs:252-408
struct atoms_found_list atoms_recognize(struct slice source, struct size_range_list content,
                                        const struct out *out, const struct atoms *atoms) {
    struct atoms_candidate_list candidates = {};
    bool has_scheme_kind = false;
    for (uint32_t k = 0; k < atoms->kinds.count; k++)
        has_scheme_kind |= atoms->kinds.at[k].form.kind == ATOM_FORM_SCHEME;
    struct size_option relative = {};
    bool has_prefix = false;
    if (atoms->faces.count) {
        for (uint32_t k = 0; k < atoms->kinds.count && !relative.some; k++)
            if (atoms->kinds.at[k].form.kind == ATOM_FORM_RELATIVE)
                relative = (struct size_option){true, k};
        for (uint32_t k = 0; k < atoms->kinds.count; k++)
            has_prefix |= atoms->kinds.at[k].form.kind == ATOM_FORM_PREFIX;
    }

    if (has_scheme_kind || relative.some) {
        EACH (c, out->constructs) {
            if (!(c->kind & (MARKDOWN_LINK | MARKDOWN_IMAGE))
                || !slice_starts(slice_from(source, c->inner.end), TEXT("](")))
                continue;
            struct slice whole = slice_range(source, c->outer.start, c->outer.end);
            if (slice_contains(whole, TEXT("\n")))
                continue;
            struct slice href = c->href.some ? c->href.value : (struct slice){};
            if (has_scheme_kind) {
                uint32_t kind = atoms_scheme_kind(atoms, href);
                if (kind < atoms->kinds.count) {
                    atoms_push(&candidates, 0, c->outer, kind, href, atoms_label_of(source, out, c->inner));
                    continue;
                }
            }
            if (relative.some && !atoms_has_scheme(href) && !slice_starts(href, TEXT("//"))
                && atoms_space_before(source, c->outer.start, atoms_is_line_start(content, c->outer.start))
                && atoms_space_after(source, c->outer.end) && slice_atom_face_map_has(atoms->faces, whole))
                atoms_push(&candidates, 1, c->outer, relative.value, href,
                           atoms_label_of(source, out, c->inner));
        }
    }

    if (has_prefix) {
        // Prefix tokens, outside code, links, images, autolinks, bare URLs and footnote references;
        // inside emphasis, strong and strikethrough too, as the reference finds them in its plain text.
        struct size_range_list excluded = {};
        EACH (c, out->constructs)
            if (c->kind & (CODE | MARKDOWN_LINK | MARKDOWN_IMAGE))
                PUSH(&excluded, c->outer);
        EACH (m, out->marks)
            if (m->flags & MARKDOWN_LINK)
                PUSH(&excluded, m->range);
        EACH (f, out->footnotes)
            PUSH(&excluded, f->first);
        RETAIN(x, &excluded, x->start < x->end);
        for (uint32_t kind = 0; kind < atoms->kinds.count; kind++) {
            const struct atom_form *form = &atoms->kinds.at[kind].form;
            if (form->kind != ATOM_FORM_PREFIX)
                continue;
            EACH (range, content) {
                struct slice text = slice_range(source, range->start, range->end);
                for (uint32_t i = 0; i < text.length;) {
                    uint32_t at_text = i;
                    uint32_t c = next_code_point(text, &i);
                    if (!atoms_scalars_have(&form->prefix, c))
                        continue;
                    size_t start = range->start + at_text;
                    if (!atoms_space_before(source, start, at_text == 0))
                        continue;
                    size_t body = range->start + i;
                    struct size_slice_pair_option token =
                        markdown_atoms_token(source, body, range->end, form->prefix);
                    if (!token.some)
                        continue;
                    struct size_range r = {start, token.value.first};
                    if (!atoms_space_after(source, r.end) || atoms_overlaps(&excluded, r)
                        || !slice_atom_face_map_has(atoms->faces, slice_range(source, r.start, r.end)))
                        continue;
                    atoms_push(&candidates, 2, r, kind, (struct slice){}, token.value.second);
                }
            }
        }
    }

    struct atoms_found_list found = {};
    if (!candidates.count)
        return found;
    SORT(&candidates, atoms_candidate_order);
    size_t end = 0;
    EACH (candidate, candidates) {
        struct size_range range = candidate->range;
        if (range.start < end) {
            bool overlap = false;
            EACH (f, found)
                overlap |= f->range.start < range.end && range.start < f->range.end;
            if (overlap)
                continue;
        }
        if (range.end > end)
            end = range.end;
        struct atoms_found item = {range, candidate->kind, candidate->href, candidate->default_};
        PUSH(&found, item);
    }
    SORT(&found, atoms_found_order);
    return found;
}
