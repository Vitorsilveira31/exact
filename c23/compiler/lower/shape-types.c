#include "lower.h"

// shape_types.rs:5-15
bool shape_types_is_module_call(const struct ast_file *file, struct slice name) {
    EACH (module, file->modules) {
        if (module->kind == MODULE_DECL_MODULE_KIND_EVENT || (!module->options.count && !module->words.count))
            continue;
        if (slice_equal(name, format("{}__options", module->name)))
            return true;
        EACH (words, module->words)
            if (slice_equal(name, format("{}__{}", module->name, words->platform)))
                return true;
    }
    return false;
}

// shape_types.rs:18-30
bool lower_lowerer_declare_shapes(struct lower_lowerer *self, const struct ast_file *file,
                                  struct lower_error *error) {
    // Authored shapes keep declaration order. Call records are lowered
    // only when a source signature or another shape needs them.
    EACH (shape, file->shapes) {
        if (shape_types_is_module_call(file, shape->name))
            continue;
        uint32_t id = 0;
        struct types_ty ty = {TYPES_TY_RECORD, .record = shape->name};
        TRY(lower_lowerer_ty_id(self, &ty, &id, error));
    }
    EACH (decl, file->enums) {
        uint32_t id = 0;
        struct types_ty ty = {TYPES_TY_TAGGED_ENUM, .tagged_enum = decl->name};
        TRY(lower_lowerer_ty_id(self, &ty, &id, error));
    }
    return true;
}
