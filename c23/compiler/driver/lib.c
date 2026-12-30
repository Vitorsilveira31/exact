// contract/cli/src/lib.rs
#include "driver.h"

// lib.rs:273-278
struct compile_error compile_error_warning(struct lower_error e) {
    struct compile_error warning = compile_error_from_lower_error(e);
    warning.pass = TEXT("warning");
    return warning;
}

// lib.rs:379-379
struct compile_error compile_error_from_syntax_error(struct syntax_error e) {
    return (struct compile_error){.pass = TEXT("syntax"), .id = e.id, .message = e.message, .span = e.span};
}

// lib.rs:380-380
struct compile_error compile_error_from_type_error(struct type_error e) {
    return (struct compile_error){.pass = TEXT("types"), .id = e.id, .message = e.message, .span = e.span};
}

// lib.rs:382-399
struct compile_error compile_error_from_analyze_error(struct analyze_error error) {
    struct compile_error out = {
        .pass = TEXT("analyze"), .id = error.id, .message = error.message, .span = error.span};
    EACH (related, error.related)
        PUSH(&out.related, {.span = related->span, .note = related->note});
    return out;
}

// lib.rs:401-401
struct compile_error compile_error_from_lower_error(struct lower_error e) {
    return (struct compile_error){.pass = TEXT("lower"), .id = e.id, .message = e.message, .span = e.span};
}

// lib.rs:1037-1039
uint8_t driver_warning_rank(const struct compile_error *warning) {
    return warning_rank_rank(warning->id, warning->message);
}

// lib.rs:1074-1089
bool driver_entry_parent(struct slice path, struct slice *out, struct compile_error_list *error) {
    struct slice_option parent = path_parent(path);
    struct slice source_root = TEXT(".");
    if (parent.some && parent.value.length)
        source_root = parent.value;
    struct file_error failure = {};
    if (path_canonical(source_root, out, &failure))
        return true;
    *error = compile_error_list_from_compile_error((struct compile_error){
        .pass = TEXT("use"),
        .id = TEXT("contract-use-unreadable"),
        .message = format("{}: {}", source_root, failure.text),
        .file = {true, path},
    });
    return false;
}

// lib.rs:1091-1094
bool driver_app_root(struct slice path, struct slice *out, struct compile_error_list *error) {
    struct slice own;
    TRY(driver_entry_parent(path, &own, error));
    struct slice_option enclosing = properties_enclosing_app(own);
    *out = enclosing.some ? enclosing.value : own;
    return true;
}

// lib.rs:1153-1155
struct compile_error_list compile_error_list_from_compile_error(struct compile_error e) {
    return LIST_OF(struct compile_error_list, e);
}

// lib.rs:1171-1173
// To translate: `bake` (no instance of D): choose the C signature.
