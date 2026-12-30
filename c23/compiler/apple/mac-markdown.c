// apple/src/mac_markdown.rs
#include "apple.h"
#include "../base/host.h"

#if EXACT_HOST_APPKIT || EXACT_IOS
#include "../../../apple/include/Markdown.h"

static bool mac_markdown_source(const char *source, size_t len, struct slice *out) {
    if (!source || len > UINT32_MAX)
        return false;
    *out = (struct slice){source, (uint32_t)len};
    return text_is_utf8(*out);
}

// The text as the host's C string, or null when it holds a zero byte (`CString::new` fails).
static char *mac_markdown_c_string(struct slice text) {
    if (text.length && memchr(text.at, '\0', text.length))
        return nullptr;
    return hold(slice_c(text));
}

// mac_markdown.rs:14-47
char *exact_mac_markdown(const char *source, size_t len, const uint32_t *ranges, size_t count,
                         const char *command, const char *argument) {
    HOST_CALL;
    struct slice source_text, command_text, argument_text;
    if (!command || !argument || (count && !ranges) || count > UINT32_MAX
        || !mac_markdown_source(source, len, &source_text)
        || !mac_markdown_source(command, strlen(command), &command_text)
        || !mac_markdown_source(argument, strlen(argument), &argument_text))
        return nullptr;
#if EXACT_INLINE_ATOMS
    if (slice_in(command_text, "atoms", "tokens")) {
        struct slice kinds = {}, faces = {};
        slice_split_once(argument_text, TEXT("\n"), &kinds, &faces);
        return mac_markdown_c_string(wire_atoms(source_text, kinds, faces, slice_is(command_text, "tokens")));
    }
#endif
    struct range_list selections = {};
    for (size_t n = 0; n < count; n++)
        PUSH(&selections, range_new(ranges[2 * n], ranges[2 * n + 1]));
    struct slice json;
    if (!command_text.length) {
        struct range_option reveal = {};
        if (selections.count)
            reveal = (struct range_option){true, selections.at[0]};
        json = wire_style(source_text, reveal);
    } else if (slice_is(command_text, "selection")) {
        json = wire_selection_ranges(source_text, selections);
    } else {
        json = wire_edit_ranges(source_text, selections, command_text, argument_text);
    }
    return mac_markdown_c_string(json);
}

char *exact_mac_block_move(const char *source, size_t len, uint32_t start, uint32_t end, uint32_t target) {
    HOST_CALL;
    struct slice text;
    if (!mac_markdown_source(source, len, &text))
        return nullptr;
    struct range selection = range_new(start, end);
    struct block_move move = {.kind = target == 0 ? BLOCK_MOVE_UP : BLOCK_MOVE_DOWN};
    if (target >= 2)
        move = (struct block_move){.kind = BLOCK_MOVE_TO_GAP, .to_gap = target - 2};
    struct builder json = {};
    put(&json, TEXT("{\"announcement\":"));
    wire_json_string(&json, block_move_announcement(move, text, selection));
    struct edit_edit_option edit = block_move_edit(move, text, selection);
    if (edit.some) {
        put_byte(&json, ',');
        put(&json, slice_from(wire_changes(&edit.value), 1));
    } else {
        put_byte(&json, '}');
    }
    return mac_markdown_c_string(built(&json));
}

char *exact_mac_markdown_blocks(const char *source, size_t len) {
    HOST_CALL;
    struct slice text;
    if (!mac_markdown_source(source, len, &text))
        return nullptr;
    struct builder json = {};
    put(&json, TEXT("{\"blocks\":"));
    put(&json, wire_blocks(text));
    put_byte(&json, '}');
    return mac_markdown_c_string(built(&json));
}

void exact_mac_markdown_free(char *json) {
    HOST_CALL;
    let_go(json);
}
#endif
