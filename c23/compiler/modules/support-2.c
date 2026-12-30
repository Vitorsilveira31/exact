// modules/schema/src/support.rs
#include "modules.h"

LIST(support_provider_ref_list, const struct provider_decl *);
LIST(support_slice_ref_list, const struct slice_decl *);
LIST(support_target_ref_list, const struct target_support *);
LIST(support_inputs_list, struct slice_digest_inputs);

// A comparison of two pointers to values by one text field, as `sort_by(|a, b| a.field.cmp(&b.field))`.
#define SORT_BY_FIELD(name, type, field)                                                                     \
    static int name(const void *a, const void *b) {                                                          \
        return slice_order(&(*(type *const *)a)->field, &(*(type *const *)b)->field);                        \
    }
SORT_BY_FIELD(support_schema_by_package, const struct module_schema, package_id)
SORT_BY_FIELD(support_provider_by_name, const struct provider_decl, name)
SORT_BY_FIELD(support_slice_by_name, const struct slice_decl, name)

static int support_target_by_target(const void *a, const void *b) {
    enum modules_target x = (*(const struct target_support *const *)a)->target;
    enum modules_target y = (*(const struct target_support *const *)b)->target;
    return (x > y) - (x < y);
}

// The error of a digest that cannot be computed for one provider and slice.
static bool support_digest_failed(const struct module_schema *schema, const struct provider_decl *provider,
                                  const struct slice_decl *decl, struct slice message,
                                  struct schema_error_list *error) {
    *error = (struct schema_error_list){};
    PUSH(error,
         ((struct schema_error){TEXT("module.support.digest"),
                                format("{}:{}:{}", schema->package_id, provider->name, decl->name), message,
                                TEXT("ensure schema provider and slice declarations are valid")}));
    return false;
}

// support.rs:39-127
bool host_support_table_generate(struct module_schema_ref_list schemas, struct host_support_table *out,
                                 struct schema_error_list *error) {
    struct schema_error_list errors = {};
    EACH (schema, schemas) {
        struct schema_error_list validation = {};
        if (!module_schema_validate(*schema, &validation))
            EXTEND(&errors, validation);
    }
    if (errors.count) {
        *error = errors;
        return false;
    }

    struct module_schema_ref_list sorted = COPY(schemas);
    SORT(&sorted, support_schema_by_package);
    for (uint32_t i = 0; i + 1 < sorted.count; i++) {
        if (!slice_equal(sorted.at[i]->package_id, sorted.at[i + 1]->package_id))
            continue;
        *error = (struct schema_error_list){};
        PUSH(error, ((struct schema_error){TEXT("module.schema.id"), TEXT("package_id"),
                                           format("multiple schemas declare {}", sorted.at[i]->package_id),
                                           TEXT("supply one schema per package ID")}));
        return false;
    }

    struct support_row_list rows = {};
    struct u8_list tail_buf = {}, prefix_buf = {};
    for (uint32_t s = 0; s < sorted.count; s++) {
        const struct module_schema *schema = sorted.at[s];
        struct support_provider_ref_list providers = {};
        EACH (provider, schema->providers)
            PUSH(&providers, provider);
        SORT(&providers, support_provider_by_name);
        struct support_slice_ref_list slices = {};
        EACH (decl, schema->slices)
            PUSH(&slices, decl);
        SORT(&slices, support_slice_by_name);
        struct support_inputs_list inputs = {};
        for (uint32_t i = 0; i < slices.count; i++)
            PUSH(&inputs, slice_digest_inputs_new(schema, slices.at[i]));

        for (uint32_t p = 0; p < providers.count; p++) {
            const struct provider_decl *provider = providers.at[p];
            struct support_target_ref_list targets = {};
            EACH (target, provider->targets)
                PUSH(&targets, target);
            SORT(&targets, support_target_by_target);
            for (uint32_t i = 0; i < slices.count; i++) {
                const struct slice_decl *decl = slices.at[i];
                const struct slice_digest_inputs *digest_inputs = &inputs.at[i];
                struct slice message = {};
                if (!slice_digest_inputs_write_provider_tail(digest_inputs, provider, &tail_buf, &message))
                    return support_digest_failed(schema, provider, decl, message, error);
                for (uint32_t t = 0; t < targets.count; t++) {
                    const struct target_support *target = targets.at[t];
                    struct slice_option refusal = target_support_refusal_for_slice(target, decl->name);
                    struct declared_support_status status = {};
                    if (refusal.some)
                        status = (struct declared_support_status){
                            .kind = DECLARED_SUPPORT_STATUS_DECLARED_REFUSAL,
                            .declared_refusal = {refusal.value},
                        };
                    else
                        status = (struct declared_support_status){
                            .kind = DECLARED_SUPPORT_STATUS_SUPPORTED,
                            .supported = {target->binding.some ? target->binding.value : (struct slice){}},
                        };
                    struct slice digest = {};
                    if (!slice_digest_inputs_digest_with_tail(digest_inputs, provider, target, tail_buf,
                                                              &prefix_buf, &digest, &message))
                        return support_digest_failed(schema, provider, decl, message, error);
                    struct support_predicate_list predicates = {};
                    EACH (predicate, target->predicates)
                        if (!slice_equal(predicate->field, SLICE_PREDICATE))
                            PUSH(&predicates, support_predicate_clone(predicate));
                    PUSH(&rows, ((struct support_row){
                                    .package_id = schema->package_id,
                                    .provider = provider->name,
                                    .slice = decl->name,
                                    .target = target->target,
                                    .status = status,
                                    .min_os = target->min_os,
                                    .predicates = predicates,
                                    .receipt_class = target->receipt_class,
                                    .target_schema_digest = digest,
                                }));
                }
            }
        }
    }

    *out = (struct host_support_table){rows};
    return true;
}

// The order of a row and a key `(package_id, provider, slice, target)`, as the Rust tuple compare.
static int support_row_key_order(const struct support_row *row, struct slice package_id,
                                 struct slice provider, struct slice slice_name, enum modules_target target) {
    int order = slice_compare(row->package_id, package_id);
    if (!order)
        order = slice_compare(row->provider, provider);
    if (!order)
        order = slice_compare(row->slice, slice_name);
    if (!order)
        order = (row->target > target) - (row->target < target);
    return order;
}

// support.rs:146-166
const struct support_row *host_support_table_lookup_sorted(const struct host_support_table *self,
                                                           struct slice package_id, struct slice provider,
                                                           struct slice slice, enum modules_target target) {
    // The search of Rust's `binary_search_by`, which returns the same row when keys repeat.
    size_t size = self->rows.count;
    if (!size)
        return nullptr;
    size_t base = 0;
    while (size > 1) {
        size_t half = size / 2, mid = base + half;
        if (support_row_key_order(&self->rows.at[mid], package_id, provider, slice, target) <= 0)
            base = mid;
        size -= half;
    }
    if (support_row_key_order(&self->rows.at[base], package_id, provider, slice, target) != 0)
        return nullptr;
    return &self->rows.at[base];
}

// support.rs:169-203
bool host_support_table_evaluate_row(const struct support_row *row, struct slice_slice_map options,
                                     struct slice *error) {
    if (row->status.kind == DECLARED_SUPPORT_STATUS_DECLARED_REFUSAL) {
        *error = format("{} ({}/{}) is a declared refusal on {}: {}", row->package_id, row->provider,
                        row->slice, modules_target_as_str(row->target), row->status.declared_refusal.reason);
        return false;
    }
    if (options.count) {
        EACH (predicate, row->predicates) {
            const struct slice *value = slice_slice_map_get(options, predicate->field);
            if (value && !slice_list_has(predicate->allowed_values, *value)) {
                *error = format("{} ({}/{}) on {} refuses option {}={:?}; allowed: {}", row->package_id,
                                row->provider, row->slice, modules_target_as_str(row->target),
                                predicate->field, *value, slice_join(predicate->allowed_values, TEXT(", ")));
                return false;
            }
        }
    }
    return true;
}
