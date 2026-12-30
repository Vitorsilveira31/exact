// grants/src/app_file.rs
#include "grants.h"

// Whether `text` holds a NUL byte.
static bool app_file_has_nul(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++)
        if (text.at[i] == '\0')
            return true;
    return false;
}

// app_file.rs:7-18
struct slice_option app_file_app_path_refusal(struct slice option, struct slice path) {
    if (!slice_starts(path, TEXT("app:/")))
        return (struct slice_option){true, format("{} must be an app:/ path", option)};
    if (path.length > MAX_APP_FILE_PATH)
        return (struct slice_option){true, format("{}: a path is at most 4096 bytes", option)};
    bool dotted = false;
    struct slice_list segments = slice_split(slice_from(path, 5), TEXT("/"));
    EACH (segment, segments)
        dotted = dotted || slice_in(*segment, ".", "..");
    if (app_file_has_nul(path) || dotted)
        return (struct slice_option){true, format("{}: an app:/ path has no . or .. segment", option)};
    return (struct slice_option){};
}

// app_file.rs:31-37
struct app_file_part app_file_part_whole(struct slice path) {
    return (struct app_file_part){path, 0, {}};
}

// app_file.rs:40-46
struct slice_option app_file_part_refusal(const struct app_file_part *self) {
    struct slice_option refusal = app_file_app_path_refusal(TEXT("exactBodyFrom"), self->path);
    if (refusal.some)
        return refusal;
    if (self->end.some && self->end.value < self->start)
        return (struct slice_option){
            true, format("exactBodyFrom: start {} is after end {}", self->start, self->end.value)};
    return (struct slice_option){};
}

// app_file.rs:49-59
bool app_file_part_length(const struct app_file_part *self, uint64_t size, uint64_t *out,
                          struct slice *error) {
    uint64_t end = self->end.some ? self->end.value : size;
    if (self->start <= end && end <= size) {
        *out = end - self->start;
        return true;
    }
    struct slice end_text = self->end.some ? format("{}", self->end.value) : TEXT("the end");
    *error = format("exactBodyFrom: {} has {} bytes, not the bytes from {} to {}", self->path, size,
                    self->start, end_text);
    return false;
}
