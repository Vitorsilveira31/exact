// engine/core/src/layout_seam/runs.rs
#include "../core.h"

// Only the UIKit and AppKit labels place this room (runs.rs:155-164).
#define PLACES_ROOM (EXACT_HOST_APPKIT || (EXACT_IOS && !EXACT_APPLE_CANVAS && !EXACT_ANDROID_CANVAS))

static bool runs_is_text_slot(enum layout_kind kind);
static bool runs_is_run_image(enum layout_kind kind);
static struct slot_id_option layout_seam_paragraph_root(const struct layout_seam *self, struct slot_id slot);
#if EXACT_MARKDOWN_RUNS
static bool layout_seam_read_markdown(const struct layout_seam *self, const struct layout_row *row,
                                      struct owned_text_run_list *out, struct core_fault *error);
#endif

// runs.rs:15-17
static bool runs_is_text_slot(enum layout_kind kind) {
    return kind == LAYOUT_KIND_TEXT || kind == LAYOUT_KIND_ABSENT_TEXT;
}

// runs.rs:21-23
// Whether a box is an image that a paragraph can keep room for.
static bool runs_is_run_image(enum layout_kind kind) {
    return kind == LAYOUT_KIND_IMAGE;
}

// runs.rs:25-34
uint8_t runs_run_decorations(const struct computed_style *style) {
#if EXACT_TYPOGRAPHY
    return computed_style_effective_decoration(style);
#else
    return computed_style_text_decoration_line(style);
#endif
}

#if EXACT_MARKDOWN_RUNS
struct set_markdown_runs_call {
    struct slot_id id;
    bool enabled;
};

static bool set_markdown_runs_in_session(void *context, struct core_session *s, struct core_fault *error) {
    struct set_markdown_runs_call *call = context;
    const struct layout_row *row = paged_column_layout_row_get(&s->layout.rows, call->id);
    if (!row || !runs_is_text_slot(row->kind) || row->markdown == call->enabled)
        return true;
    struct layout_row *edited = nullptr;
    TRY(layout_seam_edit(&s->layout, call->id, &s->scratch.journal, &edited, error));
    edited->markdown = call->enabled;
    struct layout_driver *driver = s->layout_links.driver;
    if (driver) {
        bool done = false;
        TRY(driver->set_markdown(driver->self, call->id, call->enabled, &done, error));
    }
    struct slot_id_option root = layout_seam_paragraph_root(&s->layout, call->id);
    bool own_root = root.some && slot_id_equal(root.value, call->id);
    if (call->enabled || !own_root) {
        TRY(layout_seam_sync_paragraph_runs(&s->layout, call->id, (struct slot_id_option){},
                                            &s->scratch.journal, driver, error));
    } else if (driver) {
        TRY(driver->set_text_runs(driver->self, call->id, (struct owned_text_run_list_option){}, error));
        s->layout.needs_flush = true;
    }
    return true;
}

// runs.rs:38-63
bool core_turn_set_markdown_runs(struct core_turn *self, struct slot_id id, bool enabled,
                                 struct core_fault *error) {
    struct set_markdown_runs_call call = {id, enabled};
    return core_turn_stage_unit(self, set_markdown_runs_in_session, &call, error);
}
#endif

#if EXACT_MARKDOWN_RUNS && EXACT_INLINE_ATOMS
struct set_atoms_call {
    struct slot_id id;
    bool faces;
    struct slice_option text;
};

static bool set_atoms_in_session(void *context, struct core_session *s, struct core_fault *error) {
    struct set_atoms_call *call = context;
    const struct layout_row *row = paged_column_layout_row_get(&s->layout.rows, call->id);
    if (!row || !runs_is_text_slot(row->kind))
        return true;
    struct atom_source atoms = row->atoms ? *row->atoms : (struct atom_source){};
    struct slice *held = call->faces ? &atoms.faces : &atoms.kinds;
    struct slice text = call->text.some ? call->text.value : (struct slice){};
    if (slice_equal(*held, text))
        return true;
    *held = text;
    bool markdown = row->markdown;
    struct layout_row *edited = nullptr;
    TRY(layout_seam_edit(&s->layout, call->id, &s->scratch.journal, &edited, error));
    edited->atoms = BOX(atoms);
    if (markdown)
        TRY(layout_seam_sync_paragraph_runs(&s->layout, call->id, (struct slot_id_option){},
                                            &s->scratch.journal, s->layout_links.driver, error));
    return true;
}

// runs.rs:68-104
bool core_turn_set_atoms(struct core_turn *self, struct slot_id id, bool faces, struct slice_option text,
                         struct core_fault *error) {
    struct set_atoms_call call = {id, faces, text};
    return core_turn_stage_unit(self, set_atoms_in_session, &call, error);
}
#endif

// Whether run `i` is shown: it has text.
static bool runs_shown(const struct runs_runs *self, size_t i) {
    return self->list.at[i].text.length != 0;
}

static bool runs_all_space(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++)
        if (!is_ascii_space((unsigned char)text.at[i]))
            return false;
    return true;
}

// Whether run `i` keeps its space: it is shown and has a word, or white space that is kept.
static bool runs_stays(const struct runs_runs *self, size_t i) {
    const struct owned_text_run *run = &self->list.at[i];
    bool kept = run->whitespace == WHITE_SPACE_PRE || run->whitespace == WHITE_SPACE_PRE_WRAP;
    return runs_shown(self, i) && (kept || !runs_all_space(run->text));
}

// The first and the last run from `start` that pass the test, `kept` or shown.
static bool runs_ends(const struct runs_runs *self, size_t start, bool kept, size_t *first, size_t *last) {
    size_t count = self->list.count;
    size_t i = start;
    while (i < count && !(kept ? runs_stays(self, i) : runs_shown(self, i)))
        i++;
    if (i == count)
        return false;
    *first = i;
    size_t j = count - 1;
    while (!(kept ? runs_stays(self, j) : runs_shown(self, j)))
        j--;
    *last = j;
    return true;
}

// A border or padding length in points, as a whole number of 1/64 px; zero when it is not a length.
static int32_t runs_units(struct value_style_value length) {
    struct i32_option units = {};
    struct core_fault ignored = {};
    if (!value_style_value_length(length, 0, &units, &ignored) || !units.some)
        return 0;
    return units.value > 0 ? units.value : 0;
}

// A finite float as Rust's `as i32` gives it: truncated, and saturated at both ends, NaN is 0.
static int32_t runs_i32_of(float n) {
    if (isnan(n))
        return 0;
    if (n >= 2147483648.0f)
        return INT32_MAX;
    if (n <= -2147483648.0f)
        return INT32_MIN;
    return (int32_t)n;
}

static void runs_add_room(struct runs_runs *self, size_t i, size_t side, int32_t units) {
    self->rooms.at[i].second.at[side] += units;
    self->list.at[i].room.at[side] += points(units);
}

// runs.rs:120-152
void runs_runs_pad(struct runs_runs *self, struct slot_id element, size_t start,
                   const struct computed_style *style, enum layout_kind kind) {
    while (self->rooms.count < self->list.count)
        PUSH(&self->rooms, ((struct slot_id_i32_x2_pair){element, {}}));
    size_t first = 0, last = 0;
    if (!runs_ends(self, start, true, &first, &last) && !runs_ends(self, start, false, &first, &last))
        return;
    if (!PLACES_ROOM)
        return;
    // The box that a percentage reads is not known yet, so it counts as nothing.
    struct f32_x4 border = computed_style_layout_border(style);
    int32_t left = runs_units(style->padding.at[3]) + runs_i32_of(border.at[3] * 64.f);
    int32_t right = runs_units(style->padding.at[1]) + runs_i32_of(border.at[1] * 64.f);
    bool rtl = style->direction == VALUE_DIRECTION_RTL;
    int32_t before, after;
    if (kind == LAYOUT_KIND_IMAGE) {
        before = runs_units(style->width);
        after = 0;
    } else if (rtl) {
        before = right;
        after = left;
    } else {
        before = left;
        after = right;
    }
    runs_add_room(self, first, 0, before);
    runs_add_room(self, last, 1, after);
}

// runs.rs:169-171
struct slice runs_with_room(struct f32_x2 arg0, struct slice text) {
    return format("\uFDD0{} {}\uFDD0{}", arg0.at[0], arg0.at[1], text);
}

// runs.rs:174-191
static struct slot_id_option layout_seam_paragraph_root(const struct layout_seam *self, struct slot_id slot) {
    const struct layout_row *row = paged_column_layout_row_get(&self->rows, slot);
    if (!row)
        return (struct slot_id_option){};
    struct slot_id_option root = {};
    if (runs_is_text_slot(row->kind))
        root = (struct slot_id_option){true, slot};
    if (!root.some && !runs_is_run_image(row->kind))
        return (struct slot_id_option){};
    for (;;) {
        row = paged_column_layout_row_get(&self->rows, slot);
        if (!row || !row->parent.some)
            break;
        const struct layout_row *parent = paged_column_layout_row_get(&self->rows, row->parent.value);
        if (!parent || !runs_is_text_slot(parent->kind))
            break;
        root = (struct slot_id_option){true, row->parent.value};
        slot = row->parent.value;
    }
    return root;
}

// runs.rs:194-209
// The output of a row. A run shrinks by as much as its paragraph.
struct layout_output layout_seam_row_output(const struct layout_seam *self, const struct layout_row *row,
                                            const struct computed_style *style) {
    struct layout_output output = layout_row_output_with_style(row, style);
    if (!runs_is_text_slot(row->kind) || !row->parent.some)
        return output;
    struct slot_id_option root_id = layout_seam_paragraph_root(self, row->parent.value);
    if (!root_id.some)
        return output;
    const struct layout_row *root = paged_column_layout_row_get(&self->rows, root_id.value);
    if (!root || root->shrunk == 0)
        return output;
    int32_t from = points_font_size(root->kind, layout_seam_shared_get(&root->style)).units;
    int32_t own = points_font_size(row->kind, style).units;
    output.text = text_presentation_resized(output.text);
    output.font_size = points_shrunk_size(own, root->shrunk, from);
    return output;
}

// runs.rs:213-225
bool layout_seam_touch_runs(struct paged_column_layout_row *rows, struct txn_journal *j,
                            struct slot_id paragraph, struct core_fault *error) {
    const struct layout_row *row = paged_column_layout_row_get(rows, paragraph);
    struct slot_id_option next = row ? compact_slot_get(row->first) : (struct slot_id_option){};
    while (next.some) {
        struct slot_id id = next.value;
        TRY(txn_journal_before_layout(j, id, rows, error));
        TRY(layout_seam_touch_runs(rows, j, id, error));
        row = paged_column_layout_row_get(rows, id);
        next = row ? row->next : (struct slot_id_option){};
    }
    return true;
}

#if EXACT_MARKDOWN_RUNS
// runs.rs:228-248
static bool layout_seam_read_markdown(const struct layout_seam *self, const struct layout_row *row,
                                      struct owned_text_run_list *out, struct core_fault *error) {
    if (!self->markdown_runs) {
        *error = (struct core_fault){CORE_FAULT_INVALID_PLAN};
        return false;
    }
#if EXACT_INLINE_ATOMS
    const struct computed_style *style = layout_seam_shared_get(&row->style);
    struct atom_source none = {};
    const struct atom_source *atoms = row->atoms ? row->atoms : &none;
    // The atoms' reader transforms what it reads.
    *out = self->markdown_runs(self->markdown_runs_context, row->text.value, style, atoms);
    return true;
#else
    // The reader of this build takes no atoms, but the header declares one for every build: an empty set stands
    // in for them, as it does for a text without atoms above.
    const struct computed_style *style = layout_seam_shared_get(&row->style);
    struct slice source =
        typography_apply_text_transform(row->text.value, computed_style_text_transform(style));
    struct atom_source none = {};
    *out = self->markdown_runs(self->markdown_runs_context, source, style, &none);
    return true;
#endif
}
#endif

// runs.rs:250-325
bool layout_seam_collect_descendant_runs(const struct layout_seam *self, struct slot_id slot,
                                         uint32_t para_color, struct runs_runs *out,
                                         struct core_fault *error) {
    const struct layout_row *parent = paged_column_layout_row_get(&self->rows, slot);
    struct slot_id_option cur = parent ? compact_slot_get(parent->first) : (struct slot_id_option){};
    while (cur.some) {
        const struct layout_row *row = paged_column_layout_row_get(&self->rows, cur.value);
        if (!row)
            break;
        struct slot_id child = cur.value;
        struct slot_id_option next = row->next;
        const struct computed_style *style = layout_seam_shared_get(&row->style);
        // A `display: none` run makes no run and no width (CSS Display 3 §2.5).
        if ((runs_is_text_slot(row->kind) || runs_is_run_image(row->kind))
            && style->display != VALUE_DISPLAY_NONE) {
            size_t start = out->list.count;
            if (compact_slot_get(row->first).some && !row->formatted_time) {
                TRY(layout_seam_collect_descendant_runs(self, child, para_color, out, error));
            } else if (row->kind != LAYOUT_KIND_ABSENT_TEXT) {
                uint32_t color_rgba = style->color != para_color ? style->color : 0;
#if EXACT_MARKDOWN_RUNS
                if (row->markdown) {
                    struct owned_text_run_list runs = {};
                    TRY(layout_seam_read_markdown(self, row, &runs, error));
                    EACH (run, runs)
                        run->color_rgba = color_rgba;
                    EXTEND(&out->list, runs);
                    runs_runs_pad(out, child, start, style, row->kind);
                    cur = next;
                    continue;
                }
#endif
                struct font_size font = points_font_size(row->kind, style);
                // An image is a word joiner with room for it.
                struct slice text = runs_is_run_image(row->kind) ? TEXT("\u2060") : row->text.value;
                text = typography_apply_text_transform(text, computed_style_text_transform(style));
                struct typography_rows typography = computed_style_typography(style);
                PUSH(&out->list, ((struct owned_text_run){
                                     .whitespace = typography.whitespace,
                                     .overflow_wrap = typography.overflow_wrap,
                                     .text = text,
                                     .size = font_size_points(font),
                                     .weight = font.weight,
                                     .face = font.face,
                                     .leading = font_size_leading(font),
                                     .letter_spacing = bits_float(typography.spacing),
                                     .color_rgba = color_rgba,
                                     .decorations = runs_run_decorations(style),
                                     .language = typography.language,
                                     .own = {font.units, style->text.start},
                                 }));
            }
            runs_runs_pad(out, child, start, style, row->kind);
        }
        cur = next;
    }
    return true;
}

// runs.rs:330-386
// Rebuilds the outermost enclosing text paragraph's `OwnedTextRun` list when
// `slot` participates in a nested multi-run paragraph. O(1) no-op on ordinary
// single-run text nodes and non-text containers.
bool layout_seam_sync_paragraph_runs(struct layout_seam *self, struct slot_id slot,
                                     struct slot_id_option was_child_of, struct txn_journal *_j,
                                     struct layout_driver *driver, struct core_fault *error) {
    // The text root is off: the paragraph is always synced.
    struct slot_id_option para = {};
    if (was_child_of.some)
        para = layout_seam_paragraph_root(self, was_child_of.value);
    if (!para.some)
        para = layout_seam_paragraph_root(self, slot);
    if (!para.some)
        return true;
    const struct layout_row *prow = paged_column_layout_row_get(&self->rows, para.value);
    if (!prow)
        return true;
    bool has_children = compact_slot_get(prow->first).some;
#if EXACT_MARKDOWN_RUNS
    if (prow->markdown && !has_children) {
        if (driver) {
            struct owned_text_run_list runs = {};
            TRY(layout_seam_read_markdown(self, prow, &runs, error));
            TRY(driver->set_text_runs(driver->self, para.value,
                                      (struct owned_text_run_list_option){true, runs}, error));
            self->needs_flush = true;
        }
        return true;
    }
#endif
    // Fast path: plain single-run text with no children and not recovering from child unmount.
    if (!has_children && !was_child_of.some)
        return true;
    uint32_t para_color = layout_seam_shared_get(&prow->style)->color;
    bool formatted_time = prow->formatted_time;
    struct runs_runs runs = {};
    if (has_children && !formatted_time)
        TRY(layout_seam_collect_descendant_runs(self, para.value, para_color, &runs, error));
    // An element can become a paragraph of its own.
    PUSH(&runs.rooms, ((struct slot_id_i32_x2_pair){para.value, {}}));
    for (size_t i = 0; i < runs.rooms.count;) {
        struct slot_id id = runs.rooms.at[i].first;
        struct i32_x2 room = {};
        size_t end = i;
        for (; end < runs.rooms.count && slot_id_equal(runs.rooms.at[end].first, id); end++) {
            room.at[0] += runs.rooms.at[end].second.at[0];
            room.at[1] += runs.rooms.at[end].second.at[1];
        }
        const struct layout_row *row = nullptr;
        TRY(layout_seam_row(self, id, &row, error));
        if (!i32_x2_equal(&row->room, &room)) {
            struct layout_row *edited = nullptr;
            TRY(layout_seam_edit(self, id, _j, &edited, error));
            edited->room = room;
        }
        i = end;
    }
    struct owned_text_run_list_option payload = {};
    if (runs.list.count)
        payload = (struct owned_text_run_list_option){true, runs.list};
    if (driver)
        TRY(driver->set_text_runs(driver->self, para.value, payload, error));
    self->needs_flush = true;
    return true;
}
