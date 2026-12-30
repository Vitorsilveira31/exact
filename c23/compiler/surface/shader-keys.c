// game/render-core/src/keys.rs
#include "shader-keys.h"
#include "shader-reader.h"

static int compare_row(const struct shader_selection *row, struct slice name, const uint32_t *words,
                       uint32_t count) {
    int order = slice_compare(row->name, name);
    if (order)
        return order;
    for (uint32_t i = 0; i < count && i < row->word_count; i++)
        if (row->words[i] != words[i])
            return row->words[i] < words[i] ? -1 : 1;
    return (row->word_count > count) - (row->word_count < count);
}

const struct shader_selection *shader_select(const struct shader_selection *rows, uint32_t row_count,
                                             struct slice name, const uint32_t *words, uint32_t count) {
    uint32_t lo = 0, hi = row_count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        int order = compare_row(&rows[mid], name, words, count);
        if (!order)
            return &rows[mid];
        if (order < 0)
            lo = mid + 1;
        else
            hi = mid;
    }
    return nullptr;
}

static bool selections(struct bundle_reader *r, struct shader_selection **rows, uint32_t *count) {
    if (!slice_is(take_bytes(r, 8), "EXGSKEY1"))
        return false;
    *rows = array_for(r, 4, 48, sizeof **rows, count);
    for (uint32_t i = 0; i < *count; i++) {
        struct shader_selection *row = &(*rows)[i];
        row->name = take_text(r, 4);
        row->words = take_words(r, 4, &row->word_count);
        row->key = take_bytes(r, 32);
        row->text_digest = take_number(r, 8);
        if (r->failed || (i && compare_row(row - 1, row->name, row->words, row->word_count) >= 0))
            return false;
    }
    return !r->failed;
}

void shader_keys_close(struct shader_selection *rows, uint32_t count) {
    for (uint32_t i = 0; i < count; i++)
        free(rows[i].words);
    free(rows);
}

bool shader_keys(const uint8_t **bytes, size_t *length, struct shader_selection **out, uint32_t *count) {
    *out = nullptr;
    *count = 0;
    if (*length > UINT32_MAX)
        return false;
    struct bundle_reader reader = {.rest = {(const char *)*bytes, (uint32_t)*length}};
    if (!selections(&reader, out, count)) {
        shader_keys_close(*out, *count);
        *out = nullptr;
        *count = 0;
        return false;
    }
    *bytes = (const uint8_t *)reader.rest.at;
    *length = reader.rest.length;
    return true;
}
