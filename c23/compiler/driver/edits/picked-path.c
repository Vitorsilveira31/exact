// contract/cli/src/edits/picked_path.rs
#include "../driver.h"

static bool picked_path_name_char(uint32_t c) {
    return is_alphanumeric(c) || c == '_' || c == '.';
}

// picked_path.rs:7-37
struct diagnostic_fix_option picked_path_fix(const struct compile_error *error, struct slice file_display,
                                             struct slice text, struct size_size_pair arg3,
                                             struct slice revision) {
    struct slice before, read;
    if (!slice_rsplit_once(error->message, TEXT("file's path, add `"), &before, &read))
        return (struct diagnostic_fix_option){};
    if (!slice_strip_suffix(read, TEXT("`"), &read))
        return (struct diagnostic_fix_option){};
    size_t start = arg3.first, end = arg3.second;
    // An assignment is reported at its target.
    if (slice_is(error->id, "type-assign")) {
        uint32_t equals = slice_find(text, TEXT("="), end);
        if (equals == NONE)
            return (struct diagnostic_fix_option){};
        size_t value = equals + 1;
        struct slice_list line = slice_lines(slice_from(text, value));
        if (!line.count)
            return (struct diagnostic_fix_option){};
        start = value;
        end = value + line.at[0].length;
    }
    struct slice written = slice_trim_end(slice_range(text, start, end));
    end = start + written.length;
    struct slice name = slice_trim_start(written);
    for (uint32_t i = 0; i < name.length;) {
        if (!picked_path_name_char(next_code_point(name, &i)))
            return (struct diagnostic_fix_option){};
    }
    struct slice after = slice_from(text, end);
    if (slice_starts(after, TEXT(".")) || slice_starts(after, TEXT("(")))
        return (struct diagnostic_fix_option){};
    struct slice title = format("Add `{}`", read);
    struct diagnostic_fix fix =
        edits_single_edit_fix(title, FIX_APPLICABILITY_MACHINE_APPLICABLE, file_display, revision,
                              (struct size_size_pair){end, end}, read);
    return (struct diagnostic_fix_option){true, fix};
}
