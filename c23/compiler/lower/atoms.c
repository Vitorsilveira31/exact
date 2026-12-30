// contract/lower/src/atoms.rs
#include "lower.h"

static const struct slice ATOM_FORMS_1[] = {TEXT("link"), TEXT("prefix")};
static const struct slice_list ATOM_FORMS = {(void *)ATOM_FORMS_1, 2, 0};

// Whether `text` is a prefix the token form takes: not empty, and no white space or `"`.
static bool atoms_prefix_ok(struct slice text) {
    if (!text.length)
        return false;
    for (uint32_t i = 0; i < text.length;) {
        uint32_t c = next_code_point(text, &i);
        if (is_whitespace(c) || c == '"')
            return false;
    }
    return true;
}

// Whether `text` has a character that `other` contains.
static bool atoms_shares_char(struct slice text, struct slice other) {
    for (uint32_t i = 0; i < text.length;) {
        struct builder b = {};
        put_code_point(&b, next_code_point(text, &i));
        if (slice_contains(other, built(&b)))
            return true;
    }
    return false;
}

// A face's record is `AtomFace`, and an untyped item of `[]` is one too.
static bool atoms_is_face(const struct types_ty *item) {
    if (item->kind == TYPES_TY_RECORD)
        return slice_is(item->record, "AtomFace");
    return item->kind == TYPES_TY_UNKNOWN;
}

// Binds a literal text value as the prop `prop`.
static bool atoms_bind_text(struct lower_lowerer *self, enum generated_prop_id prop, struct slice text,
                            const struct ast_attr *attr, const struct types_scope *scope, uint16_t locals,
                            struct bindings_row_list *bindings, struct lower_error *error) {
    struct expr value = {.kind = EXPR_STR, .str = {text, attr->span}};
    struct plan_code_types_ty_pair typed;
    TRY(lower_lowerer_typed_code(self, &value, scope, locals, &typed, error));
    PUSH(bindings, lower_prop_row(prop, typed.first, false));
    return true;
}

// atoms.rs:19-55
bool atoms_check_field(struct slice tag, struct ast_attr_list attrs, struct syntax_span_option *out,
                       struct lower_error *error) {
    const struct ast_attr *atom = nullptr;
    EACH (a, attrs)
        if (slice_in(a->name, "atoms", "atomFaces", "atompress")) {
            atom = a;
            break;
        }
    if (!atom) {
        *out = (struct syntax_span_option){};
        return true;
    }
    const struct ast_attr *atoms = nullptr;
    EACH (a, attrs)
        if (slice_is(a->name, "atoms")) {
            atoms = a;
            break;
        }
    if (!atoms) {
        struct slice place = slice_is(tag, "text") ? TEXT("text") : TEXT("field");
        return error_err(TEXT("lower-atom-field"),
                         format("`{}` needs `atoms` on the same {}. Name the declared kinds in `atoms`.",
                                atom->name, place),
                         atom->span, error);
    }
    bool markdown = false, plain = true;
    EACH (a, attrs)
        if (slice_is(a->name, "markup")) {
            markdown |= a->value.kind == EXPR_STR && slice_is(a->value.str.text, "markdown");
            plain &= a->value.kind == EXPR_STR && slice_is(a->value.str.text, "none");
        }
    if (!((markdown && slice_in(tag, "text", "textarea")) || (plain && slice_is(tag, "textarea"))))
        return error_err(
            TEXT("lower-atom-field"),
            format("`{}` needs a plain `textarea` or a `text` or `textarea` with `markup=\"markdown\"`",
                   atom->name),
            atom->span, error);
    *out = (struct syntax_span_option){true, atoms->span};
    return true;
}

// atoms.rs:58-65
bool atoms_scheme(struct slice text) {
    if (!text.length || text.at[text.length - 1] != ':')
        return false;
    struct slice name = slice_to(text, text.length - 1);
    if (!name.length || !is_ascii_letter((unsigned char)name.at[0]))
        return false;
    for (uint32_t i = 1; i < name.length; i++) {
        uint32_t c = (unsigned char)name.at[i];
        if (!is_ascii_alphanumeric(c) && c != '+' && c != '-' && c != '.')
            return false;
    }
    return true;
}

// atoms.rs:68-161
bool lower_lowerer_declare_atoms(struct lower_lowerer *self, const struct ast_file *file,
                                 struct lower_error *error) {
    EACH (declaration, file->atoms) {
        struct slice name = declaration->name;
        struct json row = json_object();
        json_set(&row, TEXT("name"), json_text(name));
        struct atom_style style = {};
        const struct ast_attr *form = nullptr;
        EACH (attr, declaration->attrs) {
            struct slice_option text = {};
            if (attr->value.kind == EXPR_STR)
                text = (struct slice_option){true, attr->value.str.text};
            if (slice_in(attr->name, "link", "prefix")) {
                if (form)
                    return error_err(TEXT("lower-atom-style"),
                                     format("`atom {}` takes one form; it has `{}` and `{}`", name,
                                            form->name, attr->name),
                                     attr->span, error);
                form = attr;
                bool valid;
                if (slice_is(attr->name, "link"))
                    valid = text.some && (slice_is(text.value, "relative") || atoms_scheme(text.value));
                else
                    valid = text.some && atoms_prefix_ok(text.value);
                if (!valid) {
                    struct slice choice =
                        slice_is(attr->name, "link")
                            ? TEXT("a scheme with its colon (`link=\"t3-citation:\"`) or `relative`")
                            : TEXT("the characters that begin a token, none of them white space or `\"` "
                                   "(`prefix=\"@\"`)");
                    return error_err(TEXT("lower-atom-style"),
                                     format("`atom {}`'s `{}` takes {}", name, attr->name, choice),
                                     attr->span, error);
                }
                struct slice value = text.value;
                if (slice_is(attr->name, "link") && !slice_is(value, "relative"))
                    value = slice_ascii_lower(value);
                json_set(&row, attr->name, json_text(value));
            } else if (slice_is(attr->name, "role")) {
                if (!text.some || !slice_in(text.value, "button", "link", "none"))
                    return error_err(
                        TEXT("lower-atom-style"),
                        format("Use `button` (the default), `link` or `none` for `atom {}`. For inline "
                               "text use `role=\"none\"`. ARIA has no `text` role.",
                               name),
                        attr->span, error);
                json_set(&row, TEXT("role"), json_text(text.value));
            } else if (!lower_lowerer_atom_style_row(self, name, attr, &style, error)) {
                return false;
            }
        }
        if (!form)
            return error_err(TEXT("lower-atom-style"),
                             format("`atom {}` needs its form: `link=\"scheme:\"`, `link=\"relative\"` or "
                                    "`prefix=\"@\"`",
                                    name),
                             declaration->span, error);
        if (!atom_style_finish(&style, name, &row, error))
            return false;
        struct slice_json_list_pair_list paint = TAKE(&style.paint);
        bool has_own = false;
        EACH (pair, paint)
            has_own |= pair->first.length == 0;
        if (!has_own)
            INSERT(&paint, 0, ((struct slice_json_list_pair){}));
        struct atoms_declared declared = {row, paint};
        bool duplicate = slice_atoms_declared_map_has(self->atoms, name);
        slice_atoms_declared_map_put(&self->atoms, name, declared);
        if (duplicate)
            return error_err(TEXT("lower-atom-duplicate"), format("`atom {}` is declared twice", name),
                             declaration->span, error);
    }
    return true;
}

// atoms.rs:165-257
bool lower_lowerer_bind_atoms(struct lower_lowerer *self, const struct ast_attr *attr,
                              const struct types_scope *scope, uint16_t locals,
                              struct bindings_row_list *bindings, struct lower_error *error) {
    struct prop_syntax syntax = prop_syntax(attr->name, GENERATED_PROP_ID_ATOMS);
    if (syntax.kind != PROP_SYNTAX_ATOMS || attr->value.kind != EXPR_STR)
        return error_err(TEXT("lower-attr-type"),
                         TEXT("`atoms` takes a literal list of `atom` names: `atoms=\"citation mention\"`"),
                         attr->span, error);
    struct slice_list words = slice_split_whitespace(attr->value.str.text);
    struct slice_slice_pair_list *visible =
        u32_slice_slice_pair_list_map_get(self->atom_scopes, attr->span.source_id);
    struct json_list rows = {};
    struct json paint = json_object();
    // (form, value, name) of each kind so far, for the duplicate rule.
    struct slice_slice_slice_triple_list forms = {};
    EACH (word, words) {
        struct slice_option target = {};
        if (visible) {
            EACH (alias, *visible)
                if (slice_equal(alias->first, *word)) {
                    target = (struct slice_option){true, alias->second};
                    break;
                }
        } else if (!self->atom_scopes.count) {
            target = (struct slice_option){true, *word};
        }
        struct atoms_declared *declared =
            target.some ? slice_atoms_declared_map_get(self->atoms, target.value) : nullptr;
        if (!declared) {
            struct slice_list known = {};
            if (visible) {
                EACH (alias, *visible)
                    PUSH(&known, format("`{}`", alias->first));
            } else {
                EACH (kind, self->atoms)
                    PUSH(&known, format("`{}`", kind->key));
            }
            SORT(&known, slice_order);
            struct slice suffix = {};
            if (known.count)
                suffix = format("; visible: {}", slice_join(known, TEXT(", ")));
            return error_err(TEXT("lower-atom-unknown"),
                             format("no `atom {}` is visible here{}", *word, suffix), attr->span, error);
        }
        struct json row = json_clone(declared->row);
        json_set(&row, TEXT("name"), json_text(*word));
        EACH (form, ATOM_FORMS) {
            const struct json *member = json_get(&row, *form);
            struct slice value = {};
            if (!member || !json_is_text(member, &value))
                continue;
            const struct slice_slice_slice_triple *clash = nullptr;
            EACH (kept, forms)
                if (slice_equal(kept->first, *form)
                    && (slice_is(*form, "prefix") ? atoms_shares_char(kept->second, value)
                                                  : slice_equal(kept->second, value))) {
                    clash = kept;
                    break;
                }
            if (clash)
                return error_err(
                    TEXT("lower-atom-duplicate"),
                    format("`{}` and `{}` in one `atoms` list both match `{}=\"{}\"`: every span has "
                           "at most one kind",
                           clash->third, *word, *form, value),
                    attr->span, error);
            PUSH(&forms, ((struct slice_slice_slice_triple){*form, value, *word}));
        }
        EACH (pair, declared->paint) {
            struct slice key = pair->first.length ? format("{}:{}", *word, pair->first) : *word;
            json_set(&paint, key, json_clone(json_array(pair->second)));
        }
        PUSH(&rows, row);
    }
    TRY(atoms_bind_text(self, GENERATED_PROP_ID_ATOMS, json_print(json_array(rows)), attr, scope, locals,
                        bindings, error));
    TRY(atoms_bind_text(self, GENERATED_PROP_ID_ATOM_STYLES, json_print(paint), attr, scope, locals, bindings,
                        error));
    return true;
}

// atoms.rs:260-284
bool lower_lowerer_bind_atom_faces(struct lower_lowerer *self, const struct ast_attr *attr,
                                   const struct types_scope *scope, uint16_t locals,
                                   struct bindings_row_list *bindings, struct lower_error *error) {
    struct plan_code_types_ty_pair typed;
    TRY(lower_lowerer_typed_code(self, &attr->value, scope, locals, &typed, error));
    const struct types_ty *ty = &typed.second;
    bool faces = (ty->kind == TYPES_TY_LIST && atoms_is_face(ty->list))
                 || (ty->kind == TYPES_TY_BOUNDED_LIST && atoms_is_face(ty->bounded_list.item));
    if (!faces)
        return error_err(
            TEXT("lower-attr-type"),
            TEXT("`atomFaces` takes a list of `AtomFace` records: `AtomFace(source, label, icon, "
                 "title, color, backgroundColor, direction, ariaLabel)`"),
            attr->span, error);
    // A face can name any of the app's icons.
    icons_computed(&self->cx);
    PUSH(bindings, lower_prop_row(GENERATED_PROP_ID_ATOM_FACES, typed.first, attr->written));
    return true;
}
