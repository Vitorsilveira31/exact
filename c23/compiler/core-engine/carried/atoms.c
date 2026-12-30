// engine/core-engine/src/carried/atoms.rs
#include "../core-engine.h"

// The text of a property, empty when the node does not carry it.
static struct slice props_text(const struct properties_properties *props, enum generated_prop_id key) {
    struct slice_option text = carried_owned_text(props, key);
    return text.some ? text.value : (struct slice){};
}

// A length of a room, in points plus `em` times the font size.
static float room_length(struct f32_x2 length, float size) {
    return length.at[0] + length.at[1] * size;
}

// A face's colour over the kind's, when the face names one.
static struct u32_x2_option paint_colour(struct core_engine_atoms_reader *self, const struct plan *plan,
                                         struct slice face, struct u32_x2_option own) {
    if (!face.length)
        return own;
    struct u32_x2_option colour = self->link.colour(plan, face);
    return colour.some ? colour : own;
}

// The last space or line break of `text`, or 0 when it has none.
static uint32_t last_space_or_newline(struct slice text) {
    for (uint32_t i = text.length; i-- > 0;)
        if (text.at[i] == ' ' || text.at[i] == '\n')
            return i;
    return 0;
}

static struct plan_value number_value(double n) {
    return (struct plan_value){PLAN_VALUE_NUMBER, .number = n};
}

static struct plan_value flag_value(uint32_t keys, uint32_t bit) {
    return (struct plan_value){PLAN_VALUE_BOOL, .bool_ = (keys & bit) != 0};
}

#if EXACT_INLINE_ATOMS
// The side that holds Markdown runs, which `publication_insert` takes with the row.
static const struct side *markdown_runs_side(void) {
    EACH_SIDE(side) {
        if (side->table == SCENE_TABLE_MARKDOWN_RUNS)
            return side;
    }
    UNREACHABLE("no side table holds Markdown runs");
}

// One atom's row of a field's paint table, for a kind or a face.
static void field_row(struct core_engine_atoms_reader *self, const struct plan *plan, struct slice kinds,
                      struct slice styles, const struct atom_piece *atom, bool press, uint32_t *at,
                      struct builder *out) {
    put(out, *at == 0 ? TEXT("[0,0,") : TEXT(",[0,0,"));
    (*at)++;
    core_engine_atoms_reader_paint(self, plan, (struct slice_x2){{kinds, styles}}, atom, 0.0f, out);
    put_byte(out, ',');
    value_quote_json(core_engine_atoms_reader_room(self, kinds, atom, 1.0f), out);
#if EXACT_ATOM_PRESS
    if (press)
        atoms_target(atom, (struct u32_x2){{0, 0}}, out);
#endif
    put_byte(out, ']');
}

// atoms.rs:27-32
struct core_engine_atoms_reader *core_engine_atoms_reader_new(const struct column_link *columns) {
    return BOX((struct core_engine_atoms_reader){.link = columns ? columns->atoms : ATOM_LINK_NONE});
}

// atoms.rs:36-66
struct markdown_pieces_piece_list core_engine_atoms_reader_pieces(struct core_engine_atoms_reader *self,
                                                                  struct slice text, uint8_t transform,
                                                                  const struct atom_source *source) {
    if (!source->kinds.length || !source->faces.length)
        return pieces(typography_apply_text_transform(text, transform));
    struct atoms *atoms;
    if (self->held.some && atom_source_equal(&self->held.value.first, source)) {
        atoms = SHARE(self->held.value.second);
    } else {
        atoms = BOX(atoms_parse(source->kinds, source->faces));
        self->held =
            (struct atom_source_atoms_shared_pair_option){true, {atom_source_clone(source), SHARE(atoms)}};
    }
    struct markdown_pieces_piece_list result = pieces_with(text, atoms);
    // A word can go on in the next piece, so each is read after the word before it. A pill
    // is no part of the words beside it.
    if (transform) {
        struct slice word = {};
        EACH (piece, result) {
            if (piece->atom) {
                word = (struct slice){};
                piece->text = typography_apply_text_transform(piece->text, transform);
                continue;
            }
            uint32_t start = typography_apply_text_transform(word, transform).length;
            word = format("{}{}", word, piece->text);
            piece->text = slice_from(typography_apply_text_transform(word, transform), start);
            word = slice_from(word, last_space_or_newline(word));
        }
    }
    return result;
}

// atoms.rs:70-84
struct owned_text_run_list core_engine_atoms_reader_runs(struct core_engine_atoms_reader *self,
                                                         struct slice arg1, const struct computed_style *arg2,
                                                         const struct atom_source *arg3) {
    struct markdown_pieces_piece_list pieces =
        core_engine_atoms_reader_pieces(self, arg1, computed_style_text_transform(arg2), arg3);
    struct atom_piece_box_list atoms = atoms_take(&pieces);
    struct owned_text_run_list runs = markdown_runs(pieces, arg2);
    for (uint32_t i = 0; i < runs.count && i < atoms.count; i++) {
        if (!atoms.at[i])
            continue;
        struct slice room = core_engine_atoms_reader_room(self, arg3->kinds, atoms.at[i], runs.at[i].size);
        runs.at[i].text = format("{}{}{}", INLINE_BOX_TEXT, room, runs.at[i].text);
    }
    return runs;
}

// atoms.rs:88-101
struct slice core_engine_atoms_reader_room(struct core_engine_atoms_reader *self, struct slice kinds,
                                           const struct atom_piece *atom, float size) {
    struct atom_room room = {};
    struct atom_room_option found = self->link.room(kinds, atom->kind);
    if (found.some)
        room = found.value;
    struct f32_x2 padding = room.padding.some ? room.padding.value : (struct f32_x2){{0.0f, 0.3f}};
    float inset = room_length(padding, size) + room.border;
    float icon = 0.0f, gap = 0.0f;
    if (atom->icon.length) {
        icon = room.icon.some ? room_length(room.icon.value, size) : -1.0f;
        struct f32_x2 spacing = room.gap.some ? room.gap.value : (struct f32_x2){{0.0f, 0.25f}};
        gap = room_length(spacing, size);
    }
    return format("{} {} {} ", inset, icon, gap);
}

// atoms.rs:104-143
struct markdown_pieces_piece_list_pills_pair core_engine_atoms_reader_read(
    struct core_engine_atoms_reader *self, const struct plan *plan, const struct properties_properties *props,
    struct slice text, uint8_t transform, bool press) {
    struct atom_source source = {
        .kinds = props_text(props, GENERATED_PROP_ID_ATOMS),
        .faces = props_text(props, GENERATED_PROP_ID_ATOM_FACES),
    };
    struct markdown_pieces_piece_list pieces =
        core_engine_atoms_reader_pieces(self, text, transform, &source);
    bool any_atom = false;
    EACH (piece, pieces)
        any_atom |= piece->atom != nullptr;
    struct slice_option spoken = {};
    if (any_atom)
        spoken = (struct slice_option){true, pieces_spoken(pieces)};
#if EXACT_ATOM_PRESS
    struct u32_x2_option_list places = {};
    EACH (piece, pieces) {
        struct u32_x2_option place = {};
        if (press && piece->source.some)
            place = (struct u32_x2_option){true, {{piece->source.value.start, piece->source.value.end}}};
        PUSH(&places, place);
    }
#endif
    struct atom_piece_box_list atoms = atoms_take(&pieces);
    struct pills pills = {
        .reader = self,
        .plan = plan,
        .kinds = source.kinds,
        .styles = props_text(props, GENERATED_PROP_ID_ATOM_STYLES),
        .spoken = spoken,
        .atoms = atoms,
#if EXACT_ATOM_PRESS
        .places = places,
#endif
        .start = 0,
        .rows = {},
    };
    return (struct markdown_pieces_piece_list_pills_pair){pieces, pills};
}

// atoms.rs:149-166
void core_engine_atoms_reader_publish_field(struct core_engine_atoms_reader *self, const struct plan *plan,
                                            const struct text_node *row, uint32_t node,
                                            struct scene_sides *sides, bool press) {
    struct slice_option wire = core_engine_atoms_reader_field(self, plan, &row->properties, press);
    if (wire.some) {
        struct scene_markdown_runs key = scene_markdown_runs_new(node);
        publication_insert(markdown_runs_side(), sides, &key, wire.value);
    }
}

// atoms.rs:168-205
struct slice_option core_engine_atoms_reader_field(struct core_engine_atoms_reader *self,
                                                   const struct plan *plan,
                                                   const struct properties_properties *props, bool press) {
    struct slice kinds = props_text(props, GENERATED_PROP_ID_ATOMS);
    struct slice faces = props_text(props, GENERATED_PROP_ID_ATOM_FACES);
    if (!kinds.length || !faces.length)
        return (struct slice_option){};
    struct slice styles = props_text(props, GENERATED_PROP_ID_ATOM_STYLES);
    struct atoms atoms = atoms_parse(kinds, faces);
    if (atoms_is_empty(&atoms))
        return (struct slice_option){};
    struct builder out = {};
    put(&out, TEXT("["));
    value_quote_json(kinds, &out);
    put_byte(&out, ',');
    value_quote_json(faces, &out);
    put(&out, TEXT(",["));
    uint32_t at = 0;
    EACH (kind, atoms.kinds) {
        struct atom_piece atom = {.kind = kind->name, .role = kind->role};
        field_row(self, plan, kinds, styles, &atom, press, &at, &out);
    }
    EACH (face, atoms.faces) {
        struct atom_piece atom = atoms_alone(&atoms, face->key);
        field_row(self, plan, kinds, styles, &atom, press, &at, &out);
    }
    put(&out, TEXT("]]"));
    return (struct slice_option){true, built(&out)};
}

// atoms.rs:208-250
void core_engine_atoms_reader_paint(struct core_engine_atoms_reader *self, const struct plan *plan,
                                    struct slice_x2 arg2, const struct atom_piece *atom, float size,
                                    struct builder *out) {
    struct slice kinds = arg2.at[0], styles = arg2.at[1];
    struct atom_paint kind = {};
    struct atom_paint_option found = self->link.paint(plan, styles, atom->kind);
    if (found.some)
        kind = found.value;
    struct atom_paint paint = kind;
    paint.ink = paint_colour(self, plan, atom->color, kind.ink);
    paint.fill = paint_colour(self, plan, atom->background_color, kind.fill);
    struct u32_slice_pair icon = atoms_icon(plan, atom->icon);
    value_quote_json(core_engine_atoms_reader_room(self, kinds, atom, size), out);
    put_format(out, ",{},", icon.first);
    value_quote_json(icon.second, out);
    put_byte(out, ',');
    value_quote_json(atom->source, out);
    struct atom_room_option room = self->link.room(kinds, atom->kind);
    float border = room.some ? room.value.border : 0.0f;
    put_format(out, ",{},{}", border, paint.radius.some ? paint.radius.value : -1.0f);
    struct u32_x2_option pairs[3] = {paint.ink, paint.fill, paint.border};
    for (uint32_t i = 0; i < 3; i++) {
        if (pairs[i].some)
            put_format(out, ",[{},{}]", pairs[i].value.at[0], pairs[i].value.at[1]);
        else
            put(out, TEXT(",null"));
    }
    uint32_t direction = 0;
    if (slice_is(atom->direction, "ltr"))
        direction = 1;
    else if (slice_is(atom->direction, "rtl"))
        direction = 2;
    put_format(out, ",{},{}", (uint32_t)paint.underline, direction);
}

// The atom of a source that stands alone. A token stands between spaces, and at the start of a
// line it could open a block. In a plain field it can hold what Markdown reads as code or a link.
// atoms.rs:255-260
struct atom_piece atoms_alone(const struct atoms *atoms, struct slice source) {
    struct markdown_pieces_piece_list pieces = pieces_with(format("a {} ", source), atoms);
    EACH (piece, pieces) {
        if (piece->atom)
            return atom_piece_clone(piece->atom);
    }
    return atoms_own_token(atoms, source);
}
#endif

#if EXACT_INLINE_ATOMS && EXACT_ATOM_PRESS
// atoms.rs:264-271
void atoms_target(const struct atom_piece *atom, struct u32_x2 arg1, struct builder *out) {
    if (atom->role == ATOM_ROLE_NONE)
        return;
    uint32_t role = atom->role == ATOM_ROLE_LINK ? 2 : 1;
    put_format(out, ",[{},{},{}]", role, arg1.at[0], arg1.at[1]);
}

// The `AtomEvent` of a press, from "start end modifiers", a newline and the pill's source.
// atoms.rs:275-296
struct plan_value_option atoms_press(const struct properties_properties *props, struct slice value) {
    struct slice place, source;
    if (!slice_split_once(value, TEXT("\n"), &place, &source))
        return (struct plan_value_option){};
    struct slice_list parts = slice_split(place, TEXT(" "));
    if (parts.count < 3)
        return (struct plan_value_option){};
    uint32_t numbers[3];
    for (uint32_t i = 0; i < 3; i++)
        if (!slice_u32(parts.at[i], &numbers[i]))
            return (struct plan_value_option){};
    uint32_t start = numbers[0], end = numbers[1], keys = numbers[2];
    struct atoms atoms = atoms_parse(props_text(props, GENERATED_PROP_ID_ATOMS),
                                     props_text(props, GENERATED_PROP_ID_ATOM_FACES));
    struct atom_piece atom = atoms_alone(&atoms, source);
    if (!slice_equal(atom.source, source) || atom.role == ATOM_ROLE_NONE)
        return (struct plan_value_option){};
    struct plan_value_list fields =
        LIST_OF(struct plan_value_list, plan_value_str(atom.kind), plan_value_str(source),
                plan_value_str(atom.href), number_value(start), number_value(end), flag_value(keys, 1),
                flag_value(keys, 2), flag_value(keys, 4), flag_value(keys, 8));
    return (struct plan_value_option){true, plan_value_record(fields)};
}
#endif

#if EXACT_INLINE_ATOMS
// Take each piece's atom. A pill without a label still needs a place in the text.
// atoms.rs:299-307
struct atom_piece_box_list atoms_take(struct markdown_pieces_piece_list *pieces) {
    struct atom_piece_box_list out = {};
    EACH (piece, *pieces) {
        if (piece->atom && !piece->text.length)
            piece->text = format("{}", CHAR(0x200B));
        struct atom_piece *atom = TAKE(&piece->atom);
        PUSH(&out, atom);
    }
    return out;
}

// Advance past one run's text, and write its row if it is an atom's label.
// atoms.rs:327-347
void pills_run(struct pills *self, float size, struct slice shown) {
    size_t start = self->start;
    uint32_t length = utf16_length(shown);
    self->start += length;
#if EXACT_ATOM_PRESS
    struct u32_x2_option *place_slot = POP_FRONT(&self->places);
    struct u32_x2_option place = place_slot ? *place_slot : (struct u32_x2_option){};
#endif
    struct atom_piece **next = POP_FRONT(&self->atoms);
    if (!next || !*next)
        return;
    struct atom_piece *atom = *next;
    struct builder out = {};
    put(&out, self->rows);
    put(&out, self->rows.length ? TEXT(",[") : TEXT("[["));
    put_format(&out, "{},{},", start, length);
    core_engine_atoms_reader_paint(self->reader, self->plan, (struct slice_x2){{self->kinds, self->styles}},
                                   atom, size, &out);
    put_byte(&out, ',');
    value_quote_json(atom->aria_label, &out);
#if EXACT_ATOM_PRESS
    if (place.some)
        atoms_target(atom, place.value, &out);
#endif
    put_byte(&out, ']');
    self->rows = built(&out);
}

// The text's encoded runs, with the rows in JSON after them.
// atoms.rs:350-356
struct slice pills_finish(struct pills self, struct slice runs) {
    if (!self.rows.length)
        return runs;
    return format("{}\n{}]", runs, self.rows);
}

// An icon's kind (0 a URL, 1 a bundled file, 2 a platform symbol, 3 none) and its source.
// atoms.rs:360-378
struct u32_slice_pair atoms_icon(const struct plan *plan, struct slice source) {
    if (!source.length)
        return (struct u32_slice_pair){3, {}};
    struct slice_option resolved = icons_resolve_source(plan, source);
    if (resolved.some)
        source = resolved.value;
    struct slice symbol;
    if (slice_strip_prefix(source, TEXT("symbol:"), &symbol)) {
#if EXACT_ANDROID_CANVAS
        return (struct u32_slice_pair){2, symbol};
#else
        return (struct u32_slice_pair){2, symbols_apple_symbol_name(symbol)};
#endif
    }
    if (slice_starts(source, TEXT("https://")) || slice_starts(source, TEXT("http://")))
        return (struct u32_slice_pair){0, source};
    return (struct u32_slice_pair){1, source};
}
#endif
