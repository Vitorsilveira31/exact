// contract/cli/src/forma_params.rs, forma/src/file.rs
#include "forma-params.h"
#include "../forma/edit.h"
#ifdef _WIN32
#include "../base/windows-text.h"
#include <io.h>
#else
#include <sys/stat.h>
#endif

struct design_edit {
    struct slice entry, name, value;
    struct slice_option target;
    bool verification;
    design_publish publish;
    void *context;
    struct slice_list *changed_lines;
    struct slice *error;
};

static bool read_contract(const struct compile_cx *cx, struct slice entry, struct slice *text,
                          struct file_error *error) {
    struct slice key = entry;
    struct file_error why;
    if (!path_canonical(entry, &key, &why)) {
        key = entry;
        if (why.kind == FILE_NOT_FOUND) {
            struct slice_option missing = cx_missing_file_key(entry);
            if (missing.some)
                key = missing.value;
        }
    }
    struct slice_option held = compile_cx_held_contract_text(cx, key);
    if (!held.some)
        held = compile_cx_held_contract_text(cx, entry);
    if (!held.some)
        return file_read_text(entry, text, error);
    *text = held.value;
    return true;
}

// Keep the same component identities and package designs as a full build.
static bool fold_inputs(struct compile_cx *cx, struct slice entry, struct slice design,
                        struct forma_params_params *out) {
    struct slice source, root;
    struct file_error io;
    if (!read_contract(cx, entry, &source, &io)) {
        *out = PARAMS_NONE;
        return io.kind == FILE_NOT_FOUND;
    }
    struct compile_error_list errors = {};
    TRY(driver_app_root(entry, &root, &errors));
    struct refused_refused refused = {};
    struct ast_file_compile_error_list_result_sources_sources_pair loaded =
        load_partial_with_sources(cx, entry, source, root, &refused);
    struct ast_file file;
    TRY(refused_refused_join_ast_file(&refused, loaded.first, &file, &errors));
    *out = params_folds(params_tokens(&file), params_identities(&file), (struct slice_option){true, design});
    struct design_option joined = packages_merge((struct design_option){}, file.package_designs).first;
    if (joined.some) {
        out->joined = joined.value.tokens;
        out->joined_icons = joined.value.icons;
    }
    return true;
}

static bool set_permissions(int32_t fd, uint32_t mode, struct file_error *error) {
#ifdef _WIN32
    FILE_BASIC_INFO info = {.FileAttributes = mode};
    HANDLE handle = (HANDLE)_get_osfhandle(fd);
    if (!SetFileInformationByHandle(handle, FileBasicInfo, &info, sizeof info))
        return windows_fail(GetLastError(), error);
#else
    if (fchmod(fd, mode & 07777) != 0) {
        *error = file_error_last();
        return false;
    }
#endif
    return true;
}

static bool still_current(struct slice path, struct slice before, struct file_error *error) {
    struct slice text;
    TRY(file_read_text(path, &text, error));
    if (slice_equal(text, before))
        return true;
    *error = file_error_other(TEXT("the design changed while the edit was checked"));
    return false;
}

static bool replace_design(struct slice path, struct slice before, struct slice after, struct file_error *io) {
    struct file_information metadata;
    TRY(file_link_status(path, &metadata, io));
    if (metadata.kind != FILE_REGULAR) {
        *io = file_error_other(TEXT("edit a regular design file"));
        return false;
    }
    if (slice_equal(before, after))
        return still_current(path, before, io);
    struct slice temporary = path_with_extension(path, TEXT("forma.edit"));
    int32_t fd;
    TRY(file_open(temporary, (struct file_options){.write = true, .create_new = true}, &fd, io));
    bool ok = set_permissions(fd, metadata.mode, io) && file_write_to(fd, after, io)
              && file_synchronize(fd, io) && still_current(path, before, io)
              && file_rename(temporary, path, io);
    file_close(fd);
    if (!ok)
        file_remove(temporary, nullptr);
    return ok;
}

static struct slice_list inclusive_lines(struct slice text) {
    struct slice_list lines = {};
    uint32_t start = 0;
    for (uint32_t i = 0; i < text.length; i++)
        if (text.at[i] == '\n') {
            PUSH(&lines, slice_range(text, start, i + 1));
            start = i + 1;
        }
    if (start < text.length)
        PUSH(&lines, slice_from(text, start));
    return lines;
}

static void append_changes(struct slice_list *out, struct slice_list lines, uint32_t start, uint32_t end,
                           struct slice sign) {
    for (uint32_t i = start; i < end; i++) {
        struct slice line = lines.at[i];
        if (line.length && line.at[line.length - 1] == '\n')
            --line.length;
        if (line.length && line.at[line.length - 1] == '\r')
            --line.length;
        if (line.length >= 2 && line.at[0] == sign.at[0] && line.at[1] == sign.at[0])
            continue;
        PUSH(out, format("{}{}", sign, line));
    }
}

// Compare newline-inclusive lines before dropping the unified hunk's headers and terminators.
static struct slice_list changed_lines(struct slice before, struct slice after) {
    struct slice_list old = inclusive_lines(before), next = inclusive_lines(after);
    uint32_t start = 0;
    while (start < old.count && start < next.count && slice_equal(old.at[start], next.at[start]))
        ++start;
    while (old.count > start && next.count > start && slice_equal(*LAST(old), *LAST(next))) {
        --old.count;
        --next.count;
    }
    struct slice_list lines = {};
    append_changes(&lines, old, start, old.count, TEXT("-"));
    append_changes(&lines, next, start, next.count, TEXT("+"));
    return lines;
}

static bool edit_design_token_in(void *context, struct compile_cx *cx, struct port_compiled *compiled,
                                 struct compile_error_list *errors) {
    const struct design_edit *edit = context;
    struct slice entry = edit->entry;
    struct slice *error = edit->error;
    cx->page_target = edit->target;
    if (edit->verification)
        cx->verification_entry = (struct slice_option){true, entry};
    struct slice_option design = sources_design_path_in(cx, entry);
    if (!design.some) {
        *error = TEXT("The app has no design. Add app.forma or select a design in app.json.");
        return false;
    }
    struct slice path = design.value;
    struct forma_params_params inputs;
    if (!fold_inputs(cx, entry, path, &inputs)) {
        *error = TEXT("the app did not load; repair it before editing its design");
        return false;
    }
    struct slice_option overlay = compile_cx_design_text(cx, path);
    struct slice before = overlay.value, after, source;
    struct file_error io;
    if (!overlay.some && !file_read_text(path, &before, &io)) {
        *error = format("{}: {}; read a design file", path, io.text);
        return false;
    }
    TRY(forma_set_token_text(before, edit->name, edit->value, theme_vocab_ref(), &inputs, &after, error));
    if (!read_contract(cx, entry, &source, &io)) {
        *error = io.text;
        return false;
    }
    struct slice_slice_pair_option saved = cx->design_overlay;
    cx->design_overlay = (struct slice_slice_pair_option){true, {cx_design_key(path), after}};
    bool ok = lowered_compile_mapped_in(cx, entry, source, edit->verification, compiled, errors);
    cx->design_overlay = saved;
    if (!ok) {
        *error = errors->count ? errors->at[0].message : TEXT("could not compile the design");
        return false;
    }
    if (!overlay.some && !replace_design(path, before, after, &io)) {
        *error = format("{}: {}; read the file and retry the edit", path, io.text);
        return false;
    }
    if (!edit->publish(edit->context, compiled->ordinary.first, compiled->ordinary.second, error)) {
        if (!overlay.some && !replace_design(path, after, before, &io))
            *error = format("{}; restoring the design failed: {}: {}", *error, path, io.text);
        return false;
    }
    if (overlay.some)
        cx->design_overlay.value.second = after;
    else if (!slice_equal(before, after))
        *edit->changed_lines = changed_lines(before, after);
    return true;
}

bool compile_session_edit_design_token_for_target(
    struct compile_session *session, struct slice entry, struct slice name, struct slice value,
    struct slice_option target, bool verification, design_publish publish, void *context,
    struct slice_list *lines, struct slice *error) {
    *lines = (struct slice_list){};
    struct design_edit edit = {entry, name, value, target, verification, publish, context, lines, error};
    struct port_compiled compiled;
    struct compile_error_list errors = {};
    return compile_session_with_cx_port_compiled_compile_error_list_result(
        session, edit_design_token_in, &edit, &compiled, &errors);
}
