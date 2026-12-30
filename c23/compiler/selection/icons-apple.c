// apple/stamp/src/vectors.rs
#include "assets.h"
#include "queries.h"
#include "vector.h"
#include "../core-plan/icons.h"

struct template_icon {
    struct slice name;
    struct symbols_icon shape;
};
MAP(template_icons, struct slice, struct template_icon, slice_order);

static void append_size(struct u8_list *out, uint32_t size) {
    for (unsigned i = 0; i < 32; i += 8)
        PUSH(out, (uint8_t)(size >> i));
}

// The catalogue uses the file name as its key. Different tokens can share
// a file only if they name the same drawing and fill rule.
bool apple_vectors(const struct plan *plan, struct u8_list *out, struct slice *error) {
    struct template_icons templates = {};
    EACH (row, plan->icons) {
        struct symbols_icon_option icon = icons_icon_of(plan, row);
        if (!icon.some || icon.value.sf.length || !icon.value.path.length || !icon.value.svg.length)
            continue;
        struct slice name = plan_str(plan, row->name);
        struct slice file = icon.value.svg;
        const struct template_icon *previous = template_icons_get(templates, file);
        if (previous) {
            if (!symbols_icon_equal(&previous->shape, &icon.value)) {
                *error = format("The icons `{}` and `{}` have different shapes in files named {:?}. "
                                "Rename one of the files, or give one icon a file of another name in the app's own design.",
                                previous->name, name, file);
                return false;
            }
        } else
            template_icons_put(&templates, file, (struct template_icon){name, icon.value});
    }
    if (!templates.count && !select_vectors(plan))
        return true;
    TRY(selected_vectors(plan, true, out, error));
    if (!templates.count)
        return true;
    append_size(out, templates.count);
    EACH (entry, templates) {
        struct symbols_icon icon = entry->value.shape;
        struct record_record record = {};
        struct u8_list bytes = {};
        struct slice why = {};
        if (!vector_template(icon.view_box, icon.path, icon.even_odd, &record, &why)
            || !record_try_encode_into(&record, &bytes, &why)) {
            *error = format("icon {:?}: {}", entry->key, why);
            return false;
        }
        append_size(out, entry->key.length);
        EXTEND(out, bytes_of_text(entry->key));
        append_size(out, bytes.count);
        EXTEND(out, bytes);
    }
    return true;
}
