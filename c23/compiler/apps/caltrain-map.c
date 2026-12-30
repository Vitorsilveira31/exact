// apps/caltrain/data/src/map.rs
#include "../base/flags.h"
#if EXACT_RUST_SOURCES && EXACT_CALTRAIN
#include "caltrain-map.h"
#include "../canvas/list.h"

static const struct plan_value_list *fields(const struct plan_value *value) {
    if (value->kind == PLAN_VALUE_LIST)
        return &value->list;
    if (value->kind == PLAN_VALUE_RECORD)
        return &value->record;
    return nullptr;
}

static struct f64_option train_progress(const struct plan_value *board, double now) {
    const struct plan_value_list *rows = fields(board);
    if (rows) {
        EACH (departure, *rows) {
            const struct plan_value_list *row = fields(departure);
            if (!row || row->count < 5)
                continue;
            struct f64_option at = plan_value_as_number(&row->at[4]);
            if (at.some && at.value >= now) {
                double minutes = fmax((at.value - now) / 60000.0, 0.0);
                return (struct f64_option){true, 1.0 - fmin(minutes / 20.0, 1.0)};
            }
        }
    }
    return (struct f64_option){};
}

static void record(struct list_writer *list, enum canvas_op op, double a, double b, double c, double d) {
    if (!isfinite(a) || !isfinite(b) || !isfinite(c) || !isfinite(d))
        return;
    struct bytes_writer writer = {.buf = list->bytes};
    bytes_writer_u32(&writer, op);
    bytes_writer_u32(&writer, 4);
    bytes_writer_f64(&writer, a);
    bytes_writer_f64(&writer, b);
    bytes_writer_f64(&writer, c);
    bytes_writer_f64(&writer, d);
    list->bytes = bytes_writer_into_vec(writer);
    ++list->ops;
}

static bool refused(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

static void set_fill(struct caltrain_recorder *recorder, struct list_writer *list, enum caltrain_fill fill,
                     bool p3) {
    if (recorder->fill == fill)
        return;
    recorder->fill = fill;
    struct f64_x3 color = fill == CALTRAIN_LINE ? (struct f64_x3){{191, 191, 191}}
                                                 : (struct f64_x3){{41, 128, 230}};
    if (p3) {
        for (unsigned i = 0; i < 3; i++)
            color.at[i] = color_srgb_to_linear(color.at[i] / 255.0);
        color = color_mul_srgb_to_p3(color);
        for (unsigned i = 0; i < 3; i++)
            color.at[i] = round(color_linear_to_srgb(color.at[i]) * 255.0);
    }
    record(list, OP_FillColor, color.at[0], color.at[1], color.at[2], 1);
}

bool caltrain_record_2d(struct caltrain_recorder *recorder, bool p3, struct slice surface,
                        struct plan_value_list args, double width, double height, struct list_writer *out,
                        struct slice *error) {
    if (!slice_is(surface, "map"))
        return refused(error, format("no 2D surface `{}`", surface));
    if (args.count != 5)
        return refused(error, format("map: expected 5 arguments, got {}", args.count));
    const struct plan_value_list *line = fields(&args.at[0]);
    if (!line)
        return refused(error, TEXT("map: line is not a list"));
    struct slice_option selected = plan_value_as_str(&args.at[1]);
    if (!selected.some)
        return refused(error, TEXT("map: selectedId is not a string"));
    if (args.at[3].kind != PLAN_VALUE_NUMBER)
        return refused(error, TEXT("map: nowMs is not a number"));
    if (args.at[4].kind != PLAN_VALUE_NUMBER)
        return refused(error, TEXT("map: em is not a number"));

    uint32_t count = 0, index = UINT32_MAX;
    EACH (station, *line) {
        const struct plan_value_list *row = fields(station);
        if (!row || !row->count)
            continue;
        struct slice_option id = plan_value_as_str(&row->at[0]);
        if (!id.some)
            continue;
        if (index == UINT32_MAX && slice_equal(id.value, selected.value))
            index = count;
        ++count;
    }

    struct bytes_writer writer = bytes_writer_with_capacity(HEADER + 5 * 40);
    bytes_writer_u32(&writer, 0x44324345); // EC2D
    bytes_writer_u32(&writer, 1);
    *out = (struct list_writer){.bytes = bytes_writer_into_vec(writer)};
    record(out, OP_ClearRect, 0, 0, width, height);
    if (!count)
        return true;

    // Match the centre of each 1.25em station row inside the padded column.
    double em = args.at[4].number, k = em / 16.0, x = 0.5 * width;
    double top = 16.0 + 0.625 * em, bottom = height - 16.0 - 0.625 * em;
    set_fill(recorder, out, CALTRAIN_LINE, p3);
    record(out, OP_FillRect, x - 1.5 * k, top, 3.0 * k, bottom - top);
    struct f64_option progress = train_progress(&args.at[2], args.at[3].number);
    if (index < count && progress.some) {
        uint32_t from = index + 1 < count ? index + 1 : index;
        double intervals = count > 1 ? count - 1 : 1;
        double start = top + (bottom - top) * (from / intervals);
        double end = top + (bottom - top) * (index / intervals);
        double y = start + (end - start) * progress.value;
        set_fill(recorder, out, CALTRAIN_TRAIN, p3);
        record(out, OP_FillRect, x - 23.0 * k, y - 5.0 * k, 10.0 * k, 10.0 * k);
    }
    return true;
}

bool caltrain_draw_2d(struct slice surface, struct plan_value_list args, double width, double height,
                      struct list_writer *out, struct slice *error) {
    struct caltrain_recorder recorder = {};
    return caltrain_record_2d(&recorder, false, surface, args, width, height, out, error);
}
#endif
