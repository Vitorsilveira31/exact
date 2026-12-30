// cli/src/ops/check.rs and contract/cli/src/edits.rs
#include "check-diagnostics.h"
#include "../base/file.h"

struct slice check_display_path(struct slice file) {
    struct slice cwd;
    if (!directory_current(&cwd, nullptr))
        return file;
    struct slice_option local = path_strip_prefix(file, cwd);
    if (!local.some) {
        struct slice path, base;
        if (path_canonical(file, &path, nullptr) && path_canonical(cwd, &base, nullptr))
            local = path_strip_prefix(path, base);
    }
    if (!local.some)
        return file;
#ifdef _WIN32
    return slice_replace(local.value, TEXT("\\"), TEXT("/"));
#else
    return local.value;
#endif
}

static bool specific_id(struct slice id, bool warning) {
    if (warning)
        return slice_in(id, "lower-field-invisible", "lower-termination-bound");
    return slice_in(id, "analyze-read-after-assign", "lower-control-unnamed",
                    "lower-control-image-unnamed", "lower-press-not-control");
}

static struct json explain(struct slice id) {
    struct slice_list argv = TEXTS(TEXT("exact"), TEXT("explain"), id);
    struct json action = OBJECT({TEXT("kind"), json_text(TEXT("command"))},
                                {TEXT("argv"), json_texts(argv)});
    return OBJECT({TEXT("title"), json_text(format("Explain `{}`", id))},
                  {TEXT("applicability"), json_text(TEXT("none"))}, {TEXT("action"), action});
}

static struct json file_edit(const struct file_replacement *file) {
    struct json_list replacements = {};
    EACH (edit, file->replacements) {
        struct json change = OBJECT({TEXT("start"), json_u64(edit->start)},
                                    {TEXT("end"), json_u64(edit->end)},
                                    {TEXT("text"), json_text(edit->text)});
        PUSH(&replacements, change);
    }
    return OBJECT({TEXT("file"), json_text(check_display_path(file->file))},
                  {TEXT("revision"), json_text(file->revision)},
                  {TEXT("replacements"), json_array(replacements)});
}

static struct json edit_fix(const struct diagnostic_fix *fix) {
    struct slice applicability = TEXT("none");
    if (fix->applicability == FIX_APPLICABILITY_MACHINE_APPLICABLE)
        applicability = TEXT("machine-applicable");
    else if (fix->applicability == FIX_APPLICABILITY_POSSIBLY_WRONG)
        applicability = TEXT("possibly-wrong");
    struct json_list files = {};
    EACH (file, fix->files)
        PUSH(&files, file_edit(file));
    struct json action = OBJECT({TEXT("kind"), json_text(TEXT("edit"))}, {TEXT("files"), json_array(files)});
    return OBJECT({TEXT("title"), json_text(fix->title)}, {TEXT("applicability"), json_text(applicability)},
                  {TEXT("action"), action});
}

static struct json hole_details(const struct hole_info *info, struct slice file, struct syntax_span span) {
    struct json_list bindings = {};
    EACH (binding, info->in_scope)
        PUSH(&bindings, OBJECT({TEXT("name"), json_text(binding->first)},
                               {TEXT("type"), json_text(binding->second)}));
    return OBJECT({TEXT("context"), json_text(info->context)}, {TEXT("expected"), json_text(info->expected)},
                  {TEXT("inScope"), json_array(bindings)}, {TEXT("candidates"), json_texts(info->candidates)},
                  {TEXT("file"), json_text(check_display_path(file))}, {TEXT("line"), json_u64(span.line)},
                  {TEXT("col"), json_u64(span.col)}, {TEXT("end_col"), json_u64(span.end_col)});
}

void check_diagnostic_details(const struct check_diagnostic *diagnostic, const struct check_report *report,
                              struct json *finding, struct json_list *holes) {
    const struct compile_error *error = &diagnostic->error;
    struct json id = json_member(finding, TEXT("id"));
    bool warning = id.kind == JSON_STRING && slice_is(id.string, "check.warning");
    bool specific = specific_id(error->id, warning);
    if (specific) {
        json_set(finding, TEXT("id"), json_text(error->id));
        json_set(finding, TEXT("message"), json_text(error->message));
        json_set(finding, TEXT("actual"), json_null());
        json_set(finding, TEXT("doc"), json_text(format("diag/REFERENCE.md#{}", error->id)));
    }
    if (diagnostic->hole.some) {
        const struct hole_info *hole = &diagnostic->hole.value;
        struct slice file = error->file.some ? error->file.value : report->file;
        json_set(finding, TEXT("expected"), json_text(hole->expected));
        json_set(finding, TEXT("actual"), json_text(TEXT("?")));
        PUSH(holes, hole_details(hole, file, error->span));
    }
    struct json_list fixes = {};
    EACH (fix, diagnostic->fixes)
        PUSH(&fixes, edit_fix(fix));
    if (!fixes.count && specific)
        PUSH(&fixes, explain(error->id));
    json_set(finding, TEXT("fixes"), json_array(fixes));
}
