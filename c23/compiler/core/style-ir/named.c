// engine/core/src/style_ir/named.rs
#include "../shared.h"

#define MULTIPLIER 16384.0f

static struct f32_option named_lines_with_room(float line, uint32_t room);
static uint32_t named_multiplier_bits(float multiplier);

// `x as u32` of Rust: it saturates at both ends, and NaN is zero.
static uint32_t named_f32_to_u32(float x) {
    if (!(x > 0.f))
        return 0;
    if (x >= 4294967296.f)
        return UINT32_MAX;
    return (uint32_t)x;
}

// named.rs:25-37
float named_ramp(const struct f32_x13 *sizes, float body) {
    size_t last = BODY_COUNT - 1;
    if (body <= BODIES.at[0])
        return sizes->at[0] * body / BODIES.at[0];
    if (body >= BODIES.at[last])
        return sizes->at[last] * body / BODIES.at[last];
    size_t i = last;
    for (size_t k = 0; k < BODY_COUNT; k++) {
        if (BODIES.at[k] >= body) {
            i = k;
            break;
        }
    }
    float b0 = BODIES.at[i - 1];
    float b1 = BODIES.at[i];
    float t = (body - b0) / (b1 - b0);
    return sizes->at[i - 1] + (sizes->at[i] - sizes->at[i - 1]) * t;
}

// named.rs:52-68
struct u16_option named_id(struct slice text) {
    struct slice name = slice_trim(text);
    if (name.length >= 7 && slice_equal_ignore_case(slice_to(name, 7), TEXT("-exact-"))) {
        struct slice rest = slice_from(name, 7);
        for (uint32_t i = 0; i < NAMED_NAMES.count; i++) {
            if (slice_equal_ignore_case(rest, NAMED_NAMES.at[i].first))
                return (struct u16_option){true, (uint16_t)i};
        }
        return (struct u16_option){};
    }
    for (uint32_t i = 0; i < NAMED_NAMES.count; i++) {
        struct slice alias = NAMED_NAMES.at[i].second;
        if (alias.length && slice_equal_ignore_case(name, alias))
            return (struct u16_option){true, (uint16_t)i};
    }
    return (struct u16_option){};
}

// named.rs:70-77
struct u16_f32_pair_option value_style_value_named_font(struct value_style_value self) {
    uint16_t id;
    float cap;
    if (self.kind == VALUE_STYLE_VALUE_NAMED_FONT) {
        id = self.named_font;
        cap = FLT_MAX;
    } else if (self.kind == VALUE_STYLE_VALUE_CAPPED_FONT) {
        id = self.capped_font.first;
        cap = bits_float(self.capped_font.second);
    } else {
        return (struct u16_f32_pair_option){};
    }
    if (named_valid(id) && isfinite(cap) && cap > 0.f)
        return (struct u16_f32_pair_option){true, {id, cap}};
    return (struct u16_f32_pair_option){};
}

// named.rs:79-81
bool named_valid(uint16_t id) {
    return id < NAMED_NAMES.count;
}

// named.rs:110-119
static bool named_reader_start(struct computed_style *style, struct named_start named,
                               struct core_fault *error);
static struct u16_option named_reader_id(struct slice text);

static const struct named_named NAMED_STYLES_TABLE = {
    .length = nullptr,
    .start = named_start,
    .id = named_id,
    .rem_line_height = literal_rem_line_height,
    .hold = named_hold,
    .mark = named_mark,
    .toggle = named_toggle,
    .restyle = named_restyle,
};
const struct named_named *const NAMED_STYLES = &NAMED_STYLES_TABLE;

// named.rs:122-126
static bool named_reader_start(struct computed_style *style, struct named_start named,
                               struct core_fault *error) {
    (void)style;
    (void)named;
    *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
    return false;
}

static struct u16_option named_reader_id(struct slice text) {
    (void)text;
    return (struct u16_option){};
}

static const struct named_named BODY_READERS_TABLE = {
    .length = nullptr,
    .start = named_reader_start,
    .id = named_reader_id,
    .rem_line_height = literal_rem_line_height,
    .hold = named_hold,
    .mark = named_mark,
    .toggle = named_toggle,
    .restyle = named_restyle,
};
const struct named_named *const BODY_READERS = &BODY_READERS_TABLE;

// named.rs:129-132
static struct f32_option named_length_of(uint8_t id, float body) {
    if (id >= LENGTHS.count)
        return (struct f32_option){};
    return (struct f32_option){true, named_ramp(&LENGTHS.at[id], body)};
}

const struct named_named WITH_LENGTHS_TABLE = {
    .length = named_length_of,
    .start = named_start,
    .id = named_id,
    .rem_line_height = literal_rem_line_height,
    .hold = named_hold,
    .mark = named_mark,
    .toggle = named_toggle,
    .restyle = named_restyle,
};
const struct named_named *const WITH_LENGTHS = &WITH_LENGTHS_TABLE;

// named.rs:138-140
bool named_valid_length(uint8_t id) {
    return id < LENGTHS.count;
}

// named.rs:143-145
bool named_named_has_length(const struct named_named *self, uint8_t id) {
    return self->length != nullptr && named_valid_length(id);
}

// named.rs:162-164
struct named_held *named_named_hold(const struct named_named *self) {
    return self->hold(self);
}

// named.rs:166-168
struct u16_option named_named_id(const struct named_named *self, struct slice text) {
    return self->id(text);
}

// named.rs:172-174
const struct named_named *named_held_link(const struct named_held *self) {
    return self->link;
}

// named.rs:177-184
bool named_held_mark(struct named_held *self, uint32_t slot, bool is, struct txn_journal *j,
                     struct core_fault *error) {
    return self->link->mark(self, slot, is, j, error);
}

// named.rs:187-189
void named_held_toggle(struct named_held *self, uint32_t slot) {
    self->link->toggle(self, slot);
}

// named.rs:191-193
bool named_held_restyle(const struct named_held *self, struct layout_seam *arg1, struct slot_id_list arg2,
                        struct txn_journal *arg3, struct layout_driver *arg4, struct core_fault *error) {
    return self->link->restyle(arg1, arg2, arg3, arg4, error);
}

// named.rs:200-207
struct named_held *named_hold(const struct named_named *link) {
    return BOX((struct named_held){.link = link});
}

// named.rs:208-216
bool named_cover(struct named_held *held, uint32_t slot, struct core_fault *error) {
    (void)error;
    size_t pages = (size_t)(slot / 64) + 1;
    while (held->marks.count < pages)
        PUSH(&held->marks, 0);
    return true;
}

// named.rs:217-224
bool named_mark(struct named_held *held, uint32_t slot, bool is, struct txn_journal *j,
                struct core_fault *error) {
    if (is && !named_cover(held, slot, error))
        return false;
    if (!txn_journal_before_named(j, slot, error))
        return false;
    named_toggle(held, slot);
    return true;
}

// named.rs:225-241
void named_toggle(struct named_held *held, uint32_t slot) {
    uint32_t page = slot / 64;
    if (page >= held->marks.count)
        return;
    uint64_t *word = &held->marks.at[page];
    uint64_t was = *word;
    *word ^= UINT64_C(1) << (slot % 64);
    if ((was == 0) == (*word == 0))
        return;
    // The first listed page that is not less than `page`.
    uint32_t low = 0;
    uint32_t high = held->pages.count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        if (held->pages.at[mid] < page)
            low = mid + 1;
        else
            high = mid;
    }
    if (was == 0)
        INSERT(&held->pages, low, page);
    else
        REMOVE(&held->pages, low, 1);
}

// named.rs:248-306
bool named_restyle(struct layout_seam *seam, struct slot_id_list roots, struct txn_journal *j,
                   struct layout_driver *driver, struct core_fault *error) {
    if (!seam->named || !seam->named->pages.count)
        return true;
    bool multi = roots.count > 1;
    struct directory_directory_u64 root_masks = directory_directory_u64_default();
    if (multi) {
        EACH (root, roots) {
            uint64_t page = root->slot / 64;
            uint64_t bit = UINT64_C(1) << (root->slot % 64);
            uint64_t *word = directory_directory_u64_get_mut(&root_masks, page);
            if (word)
                *word |= bit;
            else
                directory_directory_u64_put(&root_masks, page, bit);
        }
    }
    bool single = roots.count == 1;
    uint32_t single_page = single ? roots.at[0].slot / 64 : 0;
    uint64_t single_bit = single ? UINT64_C(1) << (roots.at[0].slot % 64) : 0;
    for (size_t at = 0; seam->named && at < seam->named->pages.count; at++) {
        uint32_t page = seam->named->pages.at[at];
        uint64_t marked = seam->named->marks.at[page];
        layout_seam_count_named_read(seam);
        if (single) {
            layout_seam_count_named_root_check(seam);
            if (single_page == page)
                marked &= ~single_bit;
        } else if (multi) {
            layout_seam_count_named_root_check(seam);
            struct u64_option mask = directory_directory_u64_get(&root_masks, page);
            if (mask.some)
                marked &= ~mask.value;
        }
        while (marked != 0) {
            uint32_t slot = page * 64 + (uint32_t)__builtin_ctzll(marked);
            marked &= marked - 1;
            struct u32_layout_row_pair_option_option slot_row =
                core_slot_pages_u32_layout_row_pair_option_get(&seam->rows.rows, slot);
            if (!slot_row.some || !slot_row.value.some) {
                *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
                return false;
            }
            struct slot_id id = {slot, slot_row.value.value.first};
            if (!layout_seam_restyle(seam, id, j, driver, error))
                return false;
        }
    }
    return true;
}

// named.rs:325-330
bool font_column_length(struct font_column self, uint8_t id, struct body_font body, float *out,
                        struct core_fault *error) {
    if (!self.second || !self.second->length) {
        *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
        return false;
    }
    struct f32_option length = self.second->length(id, body_font_points(body));
    if (!length.some) {
        *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
        return false;
    }
    *out = length.value;
    return true;
}

// named.rs:332-334
bool font_column_tracks_body(struct font_column self) {
    return self.second != nullptr;
}

// named.rs:336-338
size_t font_column_index(struct font_column self) {
    return self.first;
}

// named.rs:341-343
struct font_column_option font_column_from_index(size_t column) {
    if (column < NAMED_HEADING.count)
        return (struct font_column_option){true, {(uint8_t)column, nullptr}};
    return (struct font_column_option){};
}

// named.rs:348-350
uint16_t font_column_heading(struct font_column self) {
    return NAMED_HEADING.at[self.first];
}

// named.rs:353-372
bool font_column_start(struct font_column self, struct computed_style *style, struct u16_f32_pair font,
                       bool shorthand, bool own_leading, struct body_font body, struct core_fault *error) {
    if (!self.second) {
        *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
        return false;
    }
    struct named_start named = {
        .column = self.first,
        .font = font,
        .shorthand = shorthand,
        .own_leading = own_leading,
        .body = body,
    };
    return self.second->start(style, named, error);
}

// named.rs:374-376
struct font_column font_column_held(uint8_t index, const struct named_held *held) {
    return (struct font_column){index, held ? held->link : nullptr};
}

// named.rs:412-419
// Lines of `line` px, or of the height of their face at zero, with `room` 1/64 px between them.
// No declared height is less than zero, so such a number carries both to a host: its bits are the
// sign, 16 for the line and 15 for the room, each in 1/64 px.
static struct f32_option named_lines_with_room(float line, uint32_t room) {
    if (room == 0)
        return (struct f32_option){line > 0.f, line};
    // More than this would not be a finite number.
    uint32_t steps = named_f32_to_u32(line * 64.f + 0.5f);
    if (steps > 0xfeff)
        steps = 0xfeff;
    return (struct f32_option){true, bits_float((UINT32_C(1) << 31) | (steps << 15) | room)};
}

// named.rs:422-430
struct f32_option_f32_pair named_line_and_room(float height) {
    uint32_t bits = float_bits(height);
    if ((bits >> 31) == 0)
        return (struct f32_option_f32_pair){{true, height}, 0.f};
    uint32_t line = (bits >> 15) & 0xffff;
    float room = (float)(bits & (uint32_t)MAX_ROOM) / 64.f;
    return (struct f32_option_f32_pair){{line != 0, (float)line / 64.f}, room};
}

// named.rs:433-445
struct f32_option font_start_line_height(struct font_start self, float font) {
    float value = bits_float(self.leading);
    switch (self.leading_kind) {
    case LEADING_KIND_NUMBER:
        return (struct f32_option){true, value * font};
    case LEADING_KIND_POINTS:
        return (struct f32_option){true, value};
    case LEADING_KIND_NORMAL:
        return (struct f32_option){};
    case LEADING_KIND_FALLBACK_GAP:
    case LEADING_KIND_GAP: {
        float line = (float)(self.leading >> 16) / MULTIPLIER * font;
        return named_lines_with_room(line, self.leading & 0xffff);
    }
    default:
        if (self.leading != 0)
            return (struct f32_option){true, value * font};
        return (struct f32_option){};
    }
}

// named.rs:457-480
bool font_start_set_leading(struct font_start *self, struct value_style_value v, struct core_fault *error) {
    if (v.kind == VALUE_STYLE_VALUE_LENGTH && v.length < 0) {
        // Room between the lines that the text has without it. A declared height gives way.
        uint32_t multiplier = 0;
        switch (self->leading_kind) {
        case LEADING_KIND_FALLBACK:
        case LEADING_KIND_SHORTHAND:
            multiplier = named_multiplier_bits(bits_float(self->leading));
            break;
        case LEADING_KIND_FALLBACK_GAP:
        case LEADING_KIND_GAP:
            multiplier = self->leading & 0xffff0000u;
            break;
        default:
            break;
        }
        bool loose =
            self->leading_kind == LEADING_KIND_FALLBACK || self->leading_kind == LEADING_KIND_FALLBACK_GAP;
        self->leading_kind = loose ? LEADING_KIND_FALLBACK_GAP : LEADING_KIND_GAP;
        self->leading = multiplier | (uint32_t)~v.length;
        return true;
    }
    switch (v.kind) {
    case VALUE_STYLE_VALUE_LENGTH:
        self->leading_kind = LEADING_KIND_POINTS;
        self->leading = float_bits((float)v.length / 64.f);
        return true;
    case VALUE_STYLE_VALUE_POINTS:
        self->leading_kind = LEADING_KIND_POINTS;
        self->leading = v.points;
        return true;
    case VALUE_STYLE_VALUE_FACTOR:
        self->leading_kind = LEADING_KIND_NUMBER;
        self->leading = v.factor;
        return true;
    case VALUE_STYLE_VALUE_AUTO:
        self->leading_kind = LEADING_KIND_NORMAL;
        self->leading = 0;
        return true;
    default:
        *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_STYLE};
        return false;
    }
}

// named.rs:483-485
static uint32_t named_multiplier_bits(float multiplier) {
    return named_f32_to_u32(multiplier * MULTIPLIER + 0.5f) << 16;
}

#if EXACT_APPLE
// named.rs:498-513
struct f32_option_x2 computed_style_system_lines(const struct computed_style *self) {
    struct font_start start = self->text.start;
    enum leading_kind kind = start.leading_kind;
    if (kind != LEADING_KIND_FALLBACK && kind != LEADING_KIND_SHORTHAND && kind != LEADING_KIND_FALLBACK_GAP
        && kind != LEADING_KIND_GAP)
        return (struct f32_option_x2){};
    float line = bits_float(self->system_line.value);
    float size = text_presentation_size(self->text, self->font_size);
    struct f32_option laid = font_start_line_height(start, size);
    struct f32_option_x2 out = {};
    out.at[0] = (struct f32_option){line != 0.f, line};
    if (laid.some)
        out.at[1] = named_line_and_room(laid.value).first;
    return out;
}
#endif

// named.rs:532-606
bool named_start(struct computed_style *style, struct named_start named, struct core_fault *error) {
    uint16_t id = named.font.first;
    float cap = named.font.second;
    if (id >= NAMED_ROWS.count) {
        *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_STYLE};
        return false;
    }
    const struct named_row *row = &NAMED_ROWS.at[id];
    size_t index = named.column;
    struct f32_f32_pair_option measured = {};
#if EXACT_MATERIAL_TYPE
    if (named.body.material.some) {
        const struct size_size_pair pair = MATERIAL.at[id];
        measured.some = true;
        measured.value.first = bits_float(named.body.material.value.at[pair.first]);
        measured.value.second = bits_float(named.body.material.value.at[pair.second]);
    }
#endif
    float size = measured.some ? measured.value.first : named_ramp(&row->sizes, body_font_points(named.body));
    if (!computed_style_set_font_points(style, fminf(size, cap), error))
        return false;
#if EXACT_APPLE
    float ratio;
    if (EXACT_HOST_APPKIT)
        ratio = bits_float(row->leading.at[MAC_COLUMN]);
    else
        ratio = named_ramp(&row->ios_pitches, body_font_points(named.body)) / size;
    style->system_line.value = float_bits(ratio * fminf(size, cap));
#endif
    style->inherits &= (uint16_t)~2;
    if (named.shorthand)
        style->inherits &= (uint16_t)~(32 | 64);
    if (!text_presentation_own_weight(style->text) && (named.shorthand || !style->text.start.weight_said)) {
        style->text.start.weight = row->weights.at[index];
        style->text.start.weight_said = named.shorthand;
        if (style->text.weight != 0)
            style->text.weight = row->weights.at[index];
    }
    struct font_start *start = &style->text.start;
    bool gap = start->leading_kind == LEADING_KIND_FALLBACK_GAP || start->leading_kind == LEADING_KIND_GAP;
    bool loose =
        start->leading_kind == LEADING_KIND_FALLBACK || start->leading_kind == LEADING_KIND_FALLBACK_GAP;
    if ((named.shorthand || loose) && (gap || !named.own_leading)) {
        // The preferred font's pitch supplies a ratio, so a capped or
        // inherited size scales its line box along with the face.
        uint32_t leading;
        if (measured.some)
            leading = float_bits(measured.value.second / size);
        else if (index == IOS_COLUMN)
            leading = float_bits(named_ramp(&row->ios_pitches, body_font_points(named.body)) / size);
        else
            leading = row->leading.at[index];
        if (gap && (named.own_leading || !named.shorthand)) {
            uint32_t room = start->leading & 0xffff;
            start->leading = named_multiplier_bits(bits_float(leading)) | room;
            if (named.shorthand)
                start->leading_kind = LEADING_KIND_GAP;
        } else {
            start->leading = leading;
            start->leading_kind = named.shorthand ? LEADING_KIND_SHORTHAND : LEADING_KIND_FALLBACK;
        }
    }
    return true;
}
