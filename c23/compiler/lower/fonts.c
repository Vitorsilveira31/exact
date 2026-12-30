// contract/lower/src/fonts.rs
#include "lower.h"

// A face as the duplicate check of `declare_fonts` compares it.
struct font_face_key {
    struct u16_x2_option weight;
    bool italic;
};
LIST(font_face_key_list, struct font_face_key);

static bool font_face_key_equal(struct font_face_key a, struct font_face_key b) {
    if (a.italic != b.italic || a.weight.some != b.weight.some)
        return false;
    return !a.weight.some
           || (a.weight.value.at[0] == b.weight.value.at[0] && a.weight.value.at[1] == b.weight.value.at[1]);
}

// Whether `key` is in `seen`; otherwise it is added.
static bool font_face_key_add(struct font_face_key_list *seen, struct font_face_key key) {
    EACH (earlier, *seen)
        if (font_face_key_equal(*earlier, key))
            return true;
    PUSH(seen, key);
    return false;
}

// A CSS weight or width: `value` rounded and clamped to 1 through `high`. A NaN gives 0, as Rust's cast does.
static uint16_t font_clamp_round(float value, uint16_t high) {
    float rounded = roundf(value);
    if (isnan(rounded))
        return 0;
    return rounded < 1 ? 1 : rounded > high ? high : (uint16_t)rounded;
}

// Whether a source leaves the app directory: an absolute path, or one with a root, a prefix or `..`.
static bool font_source_escapes(struct slice source) {
    if (path_is_absolute(source))
        return true;
    struct path_component_list parts = path_components(source);
    EACH (part, parts)
        if (part->kind == PATH_ROOT || part->kind == PATH_PREFIX || part->kind == PATH_PARENT)
            return true;
    return false;
}

// Whether the first component of a source is `assets`, the app's asset directory.
static bool font_source_in_assets(struct slice source) {
    struct path_component_list parts = path_components(source);
    return parts.count && parts.at[0].kind == PATH_NORMAL && slice_is(parts.at[0].text, "assets");
}

static bool font_name_taken(struct slice_u32_map stacks, struct slice name) {
    EACH (stack, stacks)
        if (slice_equal_ignore_case(stack->key, name))
            return true;
    return false;
}

// fonts.rs:8-225
bool lower_lowerer_declare_fonts(struct lower_lowerer *self, const struct ast_file *file,
                                 struct slice_option asset_root, struct lower_error *error) {
    // The generic families take the ids of their indexes.
    static const struct slice GENERIC_FAMILIES[] = {
        TEXT("system-ui"), TEXT("ui-sans-serif"), TEXT("sans-serif"), TEXT("ui-serif"),
        TEXT("serif"),     TEXT("ui-monospace"),  TEXT("monospace"),  TEXT("ui-rounded")};
    for (uint32_t i = 0; i < sizeof GENERIC_FAMILIES / sizeof *GENERIC_FAMILIES; i++)
        slice_u32_map_put(&self->font_stacks, GENERIC_FAMILIES[i], i);
    struct slice root = {};
    struct file_error failure = {};
    if (file->fonts.count) {
        if (!asset_root.some)
            return error_err(TEXT("lower-font-path"),
                             TEXT("a font source is relative to its app directory; compile this source with "
                                  "`compile_path`"),
                             file->fonts.at[0].span, error);
        if (!path_canonical(asset_root.value, &root, &failure))
            return error_err(TEXT("lower-font-unreadable"),
                             format("font asset root `{}` is unreadable: {}", asset_root.value, failure.text),
                             file->fonts.at[0].span, error);
    }
    EACH (font, file->fonts) {
        if (font_name_taken(self->font_stacks, font->name))
            return error_err(
                TEXT("lower-font-duplicate"),
                format("font family `{}` is already declared or is a generic family", font->name), font->span,
                error);
        struct font_face_key_list seen = {};
        struct builder_face_list faces = {};
        struct bool_list variable = {};
        EACH (face, font->faces) {
            if (font_face_key_add(&seen, (struct font_face_key){face->weight, face->italic})) {
                struct slice weight;
                if (!face->weight.some)
                    weight = TEXT("its file's weights");
                else if (face->weight.value.at[0] == face->weight.value.at[1])
                    weight = format("weight {}", face->weight.value.at[0]);
                else
                    weight = format("weights {} {}", face->weight.value.at[0], face->weight.value.at[1]);
                return error_err(TEXT("lower-font-face-duplicate"),
                                 format("font `{}` declares {}{} twice", font->name, weight,
                                        face->italic ? TEXT(" italic") : TEXT("")),
                                 face->span, error);
            }
            struct slice source = face->source;
            struct slice lower = slice_ascii_lower(source);
            if (slice_ends(lower, TEXT(".woff2")))
                return error_err(TEXT("lower-font-format"),
                                 format("`{}` is WOFF2. Declare the TTF or OTF file and the web build will "
                                        "encode it as WOFF2",
                                        source),
                                 face->span, error);
            struct slice_option extension = path_extension(source);
            if (!extension.some || !slice_in(slice_ascii_lower(extension.value), "ttf", "otf"))
                return error_err(TEXT("lower-font-format"), format("`{}` is not a TTF or OTF source", source),
                                 face->span, error);
            if (!plan_is_portable_asset_path(source))
                return error_err(TEXT("lower-font-path"),
                                 format("font source `{}` must be a portable local relative path", source),
                                 face->span, error);
            if (font_source_escapes(source))
                return error_err(TEXT("lower-font-path"),
                                 format("font source `{}` must stay under the app directory", source),
                                 face->span, error);
            if (!font_source_in_assets(source))
                return error_err(
                    TEXT("lower-font-path"),
                    format("font source `{}` must be under the app's `assets/` directory", source),
                    face->span, error);
            struct slice full = path_join(root, source);
            struct slice canonical = {};
            if (!path_canonical(full, &canonical, &failure))
                return error_err(TEXT("lower-font-unreadable"),
                                 format("font source `{}` is unreadable: {}", source, failure.text),
                                 face->span, error);
            int32_t opened = 0;
            bool openable = path_starts_with(canonical, root)
                            && file_open(canonical, (struct file_options){.read = true}, &opened, &failure);
            if (openable)
                file_close(opened);
            if (!openable)
                return error_err(TEXT("lower-font-unreadable"),
                                 format("font source `{}` is unreadable under the app directory", source),
                                 face->span, error);
            // `@font-face`'s `auto` descriptors are the file's own
            // ranges: a static face is normal width at 400.
            struct u8_list bytes = {};
            bool has_bytes = file_read(canonical, &bytes, &failure);
            if (self->cx.reads.some) {
                if (has_bytes) {
                    PUSH(&self->cx.reads.value.assets,
                         ((struct asset_read){.kind = ASSET_READ_LOCAL,
                                              .local = {full, canonical, cx_digest(bytes)}}));
                } else {
                    // A failed read after a successful open says nothing about a later open.
                    self->cx.reads = (struct lower_reads_option){};
                }
            }
            struct axes axes = {};
            if (has_bytes)
                axes = font_axes_read(bytes);
            // An unread file is recorded with a length no file can have, so the
            // write check never trusts its faces.
            if (!face->weight.some) {
                struct file_information info = {};
                struct i64_option modified = {};
                uint64_t length = UINT64_MAX;
                if (file_status(canonical, &info, &failure)) {
                    length = info.size;
                    modified = (struct i64_option){true, info.modified};
                }
                PUSH(&self->font_files,
                     ((struct slice_slice_u64_i64_option_tuple){full, canonical, length, modified}));
            }
            struct u16_x2 weight = {.at = {400, 400}};
            if (face->weight.some)
                weight = face->weight.value;
            else if (axes.wght.some)
                weight = (struct u16_x2){.at = {font_clamp_round(axes.wght.value.at[0], 1000),
                                                font_clamp_round(axes.wght.value.at[1], 1000)}};
            struct u16_x2 stretch = {.at = {1000, 1000}};
            if (axes.wdth.some)
                stretch =
                    (struct u16_x2){.at = {font_clamp_round(axes.wdth.value.at[0] * 10.0f, UINT16_MAX),
                                           font_clamp_round(axes.wdth.value.at[1] * 10.0f, UINT16_MAX)}};
            PUSH(&faces,
                 ((struct builder_face){
                     .source = source, .weight = weight, .stretch = stretch, .italic = face->italic}));
            PUSH(&variable, axes.wght.some);
        }
        fonts_join_pinned_weights(&faces, variable);
        uint32_t family = plan_builder_font_family(&self->b, font->name, faces);
        uint32_t stack = plan_builder_font_stack(
            &self->b,
            LIST_OF(struct stack_member_kind_u32_option_pair_list,
                    ((struct stack_member_kind_u32_option_pair){STACK_MEMBER_KIND_FAMILY, {true, family}})));
        slice_u32_map_put(&self->font_stacks, font->name, stack);
        struct declared_font declared = {.stack = stack};
        EACH (face, faces)
            PUSH(&declared.faces, ((struct u16_bool_pair){face->weight.at[1], face->italic}));
        slice_declared_font_map_put(&self->declared_fonts, font->name, declared);
    }
    return true;
}

// The declared families a node's `font-family` can name, for the face checks.
// fonts.rs:229-239
bool lower_lowerer_font_use(struct lower_lowerer *self, struct ast_attr_list attrs, struct font_use_list *out,
                            struct lower_error *error) {
    return fonts_font_use(&self->cx, self->declared_fonts, attrs, out, error);
}

// Literal choices use compiled stack ids. The host resolves runtime strings
// against installed and generic families (LLP 1019 D2).
// fonts.rs:243-270
bool lower_lowerer_family_code(struct lower_lowerer *self, const struct ast_attr *a,
                               const struct types_scope *scope, uint16_t locals, struct plan_code *out,
                               struct lower_error *error) {
    struct expr value = expr_clone(&a->value);
    fonts_fold_constant_families(&value);
    // A choice can mix stack ids, string clears and missing class rows.
    // A bare `none` still needs to fail the string check.
    if (value.kind != EXPR_NONE && lower_lowerer_literal_arms(&value)) {
        TRY(lower_lowerer_replace_arms(self, &value, error));
        return lower_lowerer_expr_code(self, &value, scope, locals, out, error);
    }
    struct plan_code_types_ty_pair typed = {};
    TRY(lower_lowerer_typed_code(self, &value, scope, locals, &typed, error));
    struct types_ty ty = typed.second;
    // The arm of an absent family has no type of its own.
    if (value.kind == EXPR_MATCH || value.kind == EXPR_LET || value.kind == EXPR_TERNARY) {
        struct types_ty styled = {};
        struct type_error ignored = {};
        if (checks_values_style_value(&value, scope, &self->types->shapes, &styled, &ignored))
            ty = styled;
    }
    if (!types_ty_is_string(&ty) && !(ty.kind == TYPES_TY_OPTION && types_ty_is_string(ty.option)))
        return error_err(TEXT("lower-attr-type"), TEXT("`font-family` needs a string"), a->span, error);
    TRY(lower_lowerer_check_runtime_family(self, &value, scope, (struct types_ty_option){true, ty}, error));
    *out = typed.first;
    return true;
}
