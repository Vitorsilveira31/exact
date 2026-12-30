// markdown/src/wire.rs
#include "markdown.h"

static void wire_push_comma_u32(struct builder *out, uint32_t n);
void wire_push_range_open(struct builder *out, size_t n, struct range r);

// wire.rs:6-8
struct slice wire_style(struct slice source, struct range_option reveal) {
    struct styled made = style(source, reveal);
    return wire_styled(&made);
}

// wire.rs:13-40
struct slice wire_atoms(struct slice source, struct slice kinds, struct slice faces, bool plain) {
    struct atoms atoms = atoms_parse(kinds, faces);
    struct atoms_atom_list found = {};
    if (plain)
        found = atoms_in_plain_text(&atoms, source);
    else
        found = style_with(source, (struct range_option){}, &atoms).atoms;
    struct builder json = {};
    put_byte(&json, '[');
    for (size_t n = 0; n < found.count; n++) {
        const struct atoms_atom *atom = &found.at[n];
        size_t position = 0;
        while (position < atoms.faces.count && !slice_equal(atoms.faces.at[position].key, atom->source))
            position++;
        size_t look = position < atoms.faces.count ? atoms.kinds.count + position : atom->kind;
        const struct atom_face *face = atoms_face(&atoms, atom->source);
        struct slice label = pieces_one_line(atom->label);
        struct slice name = label;
        if (face && face->aria_label.length)
            name = face->aria_label;
        wire_push_range_open(&json, n, atom->range);
        wire_push_comma_u32(&json, (uint32_t)look);
        put_byte(&json, ',');
        wire_json_string(&json, label);
        put_byte(&json, ',');
        wire_json_string(&json, name);
        put_byte(&json, ']');
    }
    put_byte(&json, ']');
    return built(&json);
}

// wire.rs:43-56
void wire_push_u32(struct builder *out, uint32_t n) {
    put_format(out, "{}", n);
}

// wire.rs:59-67
void wire_push_range_open(struct builder *out, size_t n, struct range r) {
    if (n > 0)
        put_byte(out, ',');
    put_byte(out, '[');
    wire_push_u32(out, r.start);
    put_byte(out, ',');
    wire_push_u32(out, r.end);
}

// wire.rs:70-73
static void wire_push_comma_u32(struct builder *out, uint32_t n) {
    put_byte(out, ',');
    wire_push_u32(out, n);
}

// wire.rs:85-100
static void wire_paragraph_code(const struct paragraph_kind *kind, uint32_t *code, uint32_t *level) {
    *level = 0;
    switch (kind->kind) {
    case PARAGRAPH_KIND_BODY:
        *code = 0;
        break;
    case PARAGRAPH_KIND_HEADING:
        *code = 1;
        *level = kind->heading;
        break;
    case PARAGRAPH_KIND_BULLET:
        *code = 2;
        break;
    case PARAGRAPH_KIND_ORDERED:
        *code = 3;
        break;
    case PARAGRAPH_KIND_TASK:
        *code = 4;
        *level = kind->task;
        break;
    case PARAGRAPH_KIND_RULE:
        *code = 5;
        break;
    case PARAGRAPH_KIND_FENCE:
        *code = 6;
        break;
    case PARAGRAPH_KIND_CODE:
        *code = 7;
        break;
    case PARAGRAPH_KIND_FOOTNOTE:
        *code = 8;
        break;
    case PARAGRAPH_KIND_TABLE:
        *code = 9;
        break;
    case PARAGRAPH_KIND_EMBED:
        *code = 10;
        break;
    case PARAGRAPH_KIND_IMAGE:
        *code = 11;
        break;
    case PARAGRAPH_KIND_VIDEO:
        *code = 12;
        break;
    }
}

// wire.rs:76-139
struct slice wire_styled(const struct styled *styled) {
    struct builder json = {};
    put(&json, TEXT("{\"p\":["));
    for (size_t n = 0; n < styled->paragraphs.count; n++) {
        const struct style_paragraph *p = &styled->paragraphs.at[n];
        uint32_t kind = 0, level = 0;
        wire_paragraph_code(&p->kind, &kind, &level);
        wire_push_range_open(&json, n, p->range);
        wire_push_comma_u32(&json, kind);
        wire_push_comma_u32(&json, level);
        wire_push_comma_u32(&json, p->depth);
        wire_push_comma_u32(&json, p->quote);
        put_byte(&json, ']');
    }
    put(&json, TEXT("],\"s\":["));
    for (size_t n = 0; n < styled->spans.count; n++) {
        const struct style_span *sp = &styled->spans.at[n];
        wire_push_range_open(&json, n, sp->range);
        wire_push_comma_u32(&json, sp->style);
        put_byte(&json, ',');
        wire_json_string(&json, sp->href);
        put_byte(&json, ']');
    }
    put(&json, TEXT("],\"h\":["));
    for (size_t n = 0; n < styled->hidden.count; n++) {
        wire_push_range_open(&json, n, styled->hidden.at[n]);
        put_byte(&json, ']');
    }
    put(&json, TEXT("],\"r\":["));
    for (size_t n = 0; n < styled->replaced.count; n++) {
        const struct style_replaced *r = &styled->replaced.at[n];
        uint32_t kind = 0;
        struct slice text = {};
        switch (r->with.kind) {
        case REPLACEMENT_BULLET:
            kind = 0;
            break;
        case REPLACEMENT_TASK_BOX:
            kind = r->with.task_box ? 2 : 1;
            break;
        case REPLACEMENT_RULE:
            kind = 3;
            break;
        case REPLACEMENT_FOOTNOTE:
            kind = 4;
            text = r->with.footnote;
            break;
        }
        wire_push_range_open(&json, n, r->range);
        wire_push_comma_u32(&json, kind);
        put_byte(&json, ',');
        wire_json_string(&json, text);
        put_byte(&json, ']');
    }
    put(&json, TEXT("]}"));
    return built(&json);
}

// wire.rs:142-177
void wire_json_string(struct builder *out, struct slice s) {
    static const char HEX[] = "0123456789abcdef";
    put_byte(out, '"');
    uint32_t start = 0;
    for (uint32_t i = 0; i < s.length; i++) {
        uint8_t b = (uint8_t)s.at[i];
        if (b >= 0x20 && b != '"' && b != '\\')
            continue;
        if (start < i)
            put(out, (struct slice){s.at + start, i - start});
        start = i + 1;
        if (b == '"')
            put(out, TEXT("\\\""));
        else if (b == '\\')
            put(out, TEXT("\\\\"));
        else if (b == '\n')
            put(out, TEXT("\\n"));
        else {
            char seq[6] = {'\\', 'u', '0', '0', HEX[b >> 4], HEX[b & 0xf]};
            put(out, (struct slice){seq, 6});
        }
    }
    if (start < s.length)
        put(out, (struct slice){s.at + start, s.length - start});
    put_byte(out, '"');
}

// A command with no argument.
static struct edit_command_option wire_plain_command(enum edit_command_kind kind) {
    return (struct edit_command_option){true, {.kind = kind}};
}

// wire.rs:180-207
struct edit_command_option wire_command(struct slice name, struct slice argument) {
    if (slice_is(name, "bold"))
        return wire_plain_command(EDIT_COMMAND_BOLD);
    if (slice_is(name, "italic"))
        return wire_plain_command(EDIT_COMMAND_ITALIC);
    if (slice_is(name, "code"))
        return wire_plain_command(EDIT_COMMAND_CODE);
    if (slice_is(name, "strike"))
        return wire_plain_command(EDIT_COMMAND_STRIKE);
    if (slice_is(name, "link"))
        return (struct edit_command_option){true, {.kind = EDIT_COMMAND_LINK, .link = argument}};
    if (slice_is(name, "heading")) {
        uint8_t level = 0;
        if (!slice_u8(argument, &level) || level < 1 || level > 6)
            return (struct edit_command_option){};
        return (struct edit_command_option){true, {.kind = EDIT_COMMAND_HEADING, .heading = level}};
    }
    if (slice_is(name, "bullet"))
        return wire_plain_command(EDIT_COMMAND_BULLET);
    if (slice_is(name, "ordered"))
        return wire_plain_command(EDIT_COMMAND_ORDERED);
    if (slice_is(name, "task"))
        return wire_plain_command(EDIT_COMMAND_TASK);
    if (slice_is(name, "quote"))
        return wire_plain_command(EDIT_COMMAND_QUOTE);
    if (slice_is(name, "codeblock"))
        return wire_plain_command(EDIT_COMMAND_CODE_BLOCK);
    if (slice_is(name, "footnote"))
        return wire_plain_command(EDIT_COMMAND_FOOTNOTE);
    if (slice_is(name, "figure"))
        return (struct edit_command_option){true, {.kind = EDIT_COMMAND_FIGURE, .figure = argument}};
    if (slice_is(name, "indent"))
        return wire_plain_command(EDIT_COMMAND_INDENT);
    if (slice_is(name, "outdent"))
        return wire_plain_command(EDIT_COMMAND_OUTDENT);
    if (slice_is(name, "toggleTask"))
        return wire_plain_command(EDIT_COMMAND_TOGGLE_TASK);
    if (slice_is(name, "newline"))
        return wire_plain_command(EDIT_COMMAND_NEWLINE);
    if (slice_is(name, "paragraph"))
        return wire_plain_command(EDIT_COMMAND_PARAGRAPH);
    return (struct edit_command_option){};
}

// wire.rs:225-230
struct slice wire_edit_ranges(struct slice source, struct range_list selections, struct slice name,
                              struct slice argument) {
    struct slice_range_list_pair made = {};
    struct slice refusal = {};
    if (!wire_edited(source, selections, name, argument, &made, &refusal))
        return refusal;
    return wire_close(made.first, made.second);
}

// wire.rs:233-235
struct slice wire_changes(const struct edit_edit *edit) {
    struct range_list after = {};
    PUSH(&after, edit->selection);
    return wire_close(wire_open(edit->replacements), after);
}

// wire.rs:237-245
struct slice wire_close(struct slice json, struct range_list after) {
    struct builder out = {};
    put(&out, json);
    put(&out, TEXT("\"selections\":["));
    for (size_t n = 0; n < after.count; n++) {
        wire_push_range_open(&out, n, after.at[n]);
        put_byte(&out, ']');
    }
    put(&out, TEXT("]}"));
    return built(&out);
}

// wire.rs:248-276
bool wire_edited(struct slice source, struct range_list selections, struct slice name, struct slice argument,
                 struct slice_range_list_pair *out, struct slice *error) {
    struct edit_command_option command = wire_command(name, argument);
    if (!command.some) {
        *error = TEXT("{\"error\":\"unknown command or invalid argument\"}");
        return false;
    }
    struct range_slice_pair_list replacements = {};
    struct range_list after = {};
    if (selections.count == 1) {
        struct edit_edit made = edit(source, selections.at[0], command.value);
        replacements = made.replacements;
        PUSH(&after, made.selection);
    } else {
        struct range_slice_pair_list_range_list_pair_option ranges =
            edit_ranges(source, selections, &command.value);
        if (!ranges.some) {
            *error = TEXT("{\"error\":\"command needs a single selection\"}");
            return false;
        }
        replacements = ranges.value.first;
        after = ranges.value.second;
    }
    if (block_has_fence_marker(source) && slice_list_has(slice_split_whitespace(UNAVAILABLE_IN_CODE), name)
        && slice_list_has(slice_split_whitespace(selection_ranges(source, selections).unavailable), name)) {
        *error = TEXT("{\"error\":\"command unavailable in a code block\"}");
        return false;
    }
    out->first = wire_open(replacements);
    out->second = after;
    return true;
}

// wire.rs:278-294
struct slice wire_open(struct range_slice_pair_list replacements) {
    struct builder json = {};
    put(&json, TEXT("{\"replacements\":["));
    for (size_t n = 0; n < replacements.count; n++) {
        wire_push_range_open(&json, n, replacements.at[n].first);
        put_byte(&json, ',');
        wire_json_string(&json, replacements.at[n].second);
        put_byte(&json, ']');
    }
    put(&json, TEXT("],"));
    return built(&json);
}

// wire.rs:331-333
struct slice wire_selection_ranges(struct slice source, struct range_list ranges) {
    struct selection_selection state = selection_ranges(source, ranges);
    return wire_facts(&state, TEXT(""));
}

// wire.rs:335-351
struct slice wire_facts(const struct selection_selection *state, struct slice atom) {
    struct builder json = {};
    put(&json, TEXT("{\"formats\":"));
    wire_json_string(&json, state->formats);
    put(&json, state->mixed ? TEXT(",\"mixed\":true,\"link\":") : TEXT(",\"mixed\":false,\"link\":"));
    wire_json_string(&json, state->link);
    put(&json, TEXT(",\"unavailable\":"));
    wire_json_string(&json, state->unavailable);
    put(&json, TEXT(",\"atom\":"));
    wire_json_string(&json, atom);
    put_byte(&json, '}');
    return built(&json);
}

// wire.rs:355-364
struct slice wire_blocks(struct slice source) {
    struct offsets offsets = offsets_new(source);
    struct size_range_list_bool_pair top = block_move_top_level(source);
    struct builder json = {};
    put_byte(&json, '[');
    for (size_t n = 0; n < top.first.count; n++) {
        wire_push_range_open(&json, n, offsets_range16(&offsets, top.first.at[n]));
        put_byte(&json, ']');
    }
    put_byte(&json, ']');
    return built(&json);
}
