// plan/src/builder/defaults.rs
#include "../plan.h"

// defaults.rs:6-22
uint32_t plan_builder_record(struct plan_builder *self, struct slice name,
                             struct slice_u32_pair_list fields) {
    uint32_t start = self->plan.fields.count;
    EACH (field, fields) {
        struct str_id field_name = plan_builder_str(self, field->first);
        struct fields_row row = {.name = field_name, .ty = field->second};
        PUSH(&self->plan.fields, row);
    }
    struct str_id record_name = plan_builder_str(self, name);
    return plan_builder_push_type(self, (struct types_row){
                                            .kind = TYPE_KIND_RECORD,
                                            .fields = {.start = start, .len = fields.count},
                                            .name = record_name,
                                        });
}

// defaults.rs:26-33
void plan_builder_field_default(struct plan_builder *self, uint32_t field, enum type_kind kind,
                                struct slice text) {
    struct str_id literal = plan_builder_str(self, text);
    struct field_defaults_row row = {.field = field, .kind = kind, .literal = literal};
    PUSH(&self->plan.field_defaults, row);
}
