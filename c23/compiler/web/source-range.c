#include "source-range.h"
#include "../base/file.h"

struct json web_source_range(const struct source_map *map, struct slice directory,
                             struct syntax_span start, struct syntax_span end) {
    const struct sources_sources *sources = map->sources;
    uint32_t id = start.source_id;
    if (!sources || id >= sources->texts.count || id >= sources->paths.count)
        return json_null();
    struct slice path = sources->paths.at[id], text = sources->texts.at[id];
    if (!slice_starts(path, TEXT("exact:"))) {
        struct slice_option parent = path_parent(directory);
        struct slice base = parent.some ? parent.value : directory;
        struct slice_option name = path_strip_prefix(path, base);
        // The entry can keep the caller's relative path while the app root is canonical.
        struct slice canonical;
        if (!name.some && path_canonical(path, &canonical, nullptr))
            name = path_strip_prefix(canonical, base);
        if (!name.some)
            return json_null();
        path = name.value;
    }
    struct size_size_pair_option from = edits_span_byte_range(text, start);
    struct size_size_pair_option to = edits_span_byte_range(text, end);
    if (!from.some || !to.some)
        return json_null();
    uint32_t column = 1;
    for (uint32_t offset = from.value.first; offset && text.at[offset - 1] != '\n'; offset--)
        column += slice_is_boundary(text, offset - 1);
    return OBJECT({TEXT("file"), json_text(path)}, {TEXT("start"), json_u64(from.value.first)},
                  {TEXT("end"), json_u64(to.value.second)}, {TEXT("line"), json_u64(start.line)},
                  {TEXT("column"), json_u64(column)});
}
