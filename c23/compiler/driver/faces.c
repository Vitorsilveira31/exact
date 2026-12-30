// contract/cli/src/faces.rs
#include "driver.h"

struct slice faces_type_text(const struct plan *plan, uint32_t ty);

// The element type of an option or a list, or `?` when the row has none.
static struct slice faces_elem_text(const struct plan *plan, const struct types_row *row) {
    return row->elem.some ? faces_type_text(plan, row->elem.value) : TEXT("?");
}

// faces.rs:12-32
struct json faces_tool_signature(const struct plan *plan, size_t i) {
    const struct tools_row *t = &plan->tools.at[i];
    const struct actions_row *action = plan_action(plan, t->action);
    struct json_list params = {};
    for (uint32_t k = 0; k < action->params.len; k++) {
        const struct params_row *p = plan_param(plan, action->params.start + k);
        PUSH(&params, JSON_LIST(json_text(plan_str(plan, p->name)), json_text(faces_type_text(plan, p->ty))));
    }
    struct json returns = json_null();
    if (t->returns.some)
        returns = json_text(faces_type_text(plan, plan->derives.at[t->returns.value].ty));
    return OBJECT({TEXT("name"), json_text(plan_str(plan, t->name))},
                  {TEXT("description"), json_text(plan_str(plan, t->description))},
                  {TEXT("consequence"), json_text(plan_str(plan, t->consequence))},
                  {TEXT("modifiers"),
                   JSON_LIST(json_bool(t->additive), json_bool(t->idempotent), json_bool(t->closed))},
                  {TEXT("parameters"), json_array(params)}, {TEXT("returns"), returns});
}

// faces.rs:36-44
struct slice faces_face_digest(const struct plan *plan, size_t i, const struct json *face) {
    struct json without = json_clone(*face);
    struct slice_json_map *members = json_is_object(&without);
    if (members)
        slice_json_map_remove(members, TEXT("digest"), nullptr);
    struct json both = OBJECT({TEXT("signature"), faces_tool_signature(plan, i)}, {TEXT("face"), without});
    struct u8_x32 digest = sha256(faces_canonical(&both));
    return hex_text(digest.at, sizeof digest.at);
}

// faces.rs:47-65
// Type `ty` as text: `number`, `option<string>`, `Book{id:string}[]`.
struct slice faces_type_text(const struct plan *plan, uint32_t ty) {
    const struct types_row *row = &plan->types.at[ty];
    switch (row->kind) {
    case TYPE_KIND_NUMBER:
        return TEXT("number");
    case TYPE_KIND_BOOL:
        return TEXT("bool");
    case TYPE_KIND_STRING:
        return TEXT("string");
    case TYPE_KIND_UNIT:
        return TEXT("unit");
    case TYPE_KIND_OPTION: {
        struct slice elem = faces_elem_text(plan, row);
        return format("option<{}>", elem);
    }
    case TYPE_KIND_LIST: {
        struct slice elem = faces_elem_text(plan, row);
        return format("{}[]", elem);
    }
    case TYPE_KIND_RECORD: {
        struct slice_list fields = {};
        for (uint32_t k = 0; k < row->fields.len; k++) {
            const struct fields_row *f = &plan->fields.at[row->fields.start + k];
            struct slice field = format("{}:{}", plan_str(plan, f->name), faces_type_text(plan, f->ty));
            PUSH(&fields, field);
        }
        return format("{}{{{}}}", plan_str(plan, row->name), slice_join(fields, TEXT(",")));
    }
    }
    UNREACHABLE("unknown type kind");
}

// faces.rs:68-85
// `v` as JSON with every object's keys sorted.
struct slice faces_canonical(const struct json *v) {
    return json_print(*v);
}
