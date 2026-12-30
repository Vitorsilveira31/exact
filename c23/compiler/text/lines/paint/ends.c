// text/engine/src/lines/paint/ends.rs
#include "../../text.h"

static void paint_job_found_ends(struct paint_job *self, struct prepared_ref p);

// ends.rs:28-113
bool paint_job_find_ends(struct paint_job *self, struct prepared_ref p) {
    const struct prepared_core *core = prepared_ref_deref(&p);
    const struct items_cell_list *cells = &core->flow.cells;
    bool placed = core->flow.has_place;
    for (;;) {
        if (!self->ends.some)
            return false;
        switch (self->ends.value.kind) {
        // The line's content ends before the last run of trailing
        // white space and places, however they alternate.
        case ENDS_CONTENT: {
            bool stepped = self->ends.value.content.stepped;
            bool read = placed && self->fit_end > self->first;
            bool place = read && items_cell_is_place(cells->at[self->fit_end - 1]);
            if (place) {
                self->fit_end -= 1;
                self->ends = (struct ends_option){true, {.kind = ENDS_CONTENT, .content = {true}}};
            } else if (stepped) {
                // Past a place, white space before it trails too.
                size_t trimmed = prepared_core_trim_end_at(core, self->fit_end);
                trimmed = trimmed > self->first ? trimmed : self->first;
                self->space |= trimmed < self->fit_end;
                self->fit_end = trimmed;
                self->ends = (struct ends_option){true, {.kind = ENDS_CONTENT, .content = {false}}};
            } else {
                // White space the line keeps is still its trailing
                // white space when the line is reordered (UAX #9
                // L1), and a place among it does not end it.
                self->places = self->fit_end;
                self->ends = (struct ends_option){true, {.kind = ENDS_PLACES}};
            }
            if (read)
                return true;
            break;
        }
        case ENDS_PLACES: {
            bool read = placed && self->places > self->first;
            bool trails = false;
            if (read) {
                struct items_cell c = cells->at[self->places - 1];
                trails = items_cell_is_place(c) || items_cell_ch(c) == ' ' || items_cell_ch(c) == '\t';
            }
            if (trails)
                self->places -= 1;
            else
                self->ends = (struct ends_option){true, {.kind = ENDS_HYPHEN, .hyphen = {self->end}}};
            if (read)
                return true;
            break;
        }
        // A soft hyphen taken at the line's end shows its hyphen
        // past trailing paint positions, which have no text.
        case ENDS_HYPHEN: {
            size_t last = self->ends.value.hyphen.last;
            bool ends_paragraph = self->b.byte >= shape_paragraph_as_str(&core->flow.text).length;
            bool read = !ends_paragraph && core->flow.has_paint_positions
                        && query_settings_applies(p.settings, PLACE_RULE_SOFT_HYPHEN) && last > self->start;
            if (read && items_cell_is_outside_line_breaking(cells->at[last - 1])) {
                self->ends = (struct ends_option){true, {.kind = ENDS_HYPHEN, .hyphen = {last - 1}}};
            } else {
                if (!ends_paragraph && last > self->start && items_cell_ch(cells->at[last - 1]) == 0xAD)
                    self->hyphen_end = (struct size_option){true, items_flow_byte(&core->flow, last)};
                paint_job_found_ends(self, p);
            }
            if (read)
                return true;
            break;
        }
        }
    }
}

// ends.rs:119-133
// The line's ends are found: the places that end it keep their positions in its content where no
// white space stands before them and no hyphen is drawn there, so an inline box around one has a
// piece there.
static void paint_job_found_ends(struct paint_job *self, struct prepared_ref p) {
    const struct prepared_core *core = prepared_ref_deref(&p);
    self->ends = (struct ends_option){};
    if (!self->space && !self->hyphen_end.some) {
        size_t trimmed = prepared_core_trim_end_at(core, self->end);
        self->fit_end = trimmed > self->first ? trimmed : self->first;
    }
    bool leading_and_trailing = core->styles->at[0].white_space == STYLE_WHITE_SPACE_BREAK_SPACES
                                && self->fit_end > self->first
                                && items_cell_ch(core->flow.cells.at[self->first]) == ' '
                                && items_cell_ch(core->flow.cells.at[self->fit_end - 1]) == ' ';
    self->skipped_space = prepared_core_base_at(core, self->start) == 1 && !leading_and_trailing
                              ? self->first
                              : (self->fit_end > 0 ? self->fit_end - 1 : 0);
}
