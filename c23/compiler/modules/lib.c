// modules/schema/src/lib.rs
#include "modules.h"

static const enum modules_target MODULES_TARGET_ALL_1[] = {
    MODULES_TARGET_IOS, MODULES_TARGET_MACOS, MODULES_TARGET_TVOS,    MODULES_TARGET_ANDROID,
    MODULES_TARGET_WEB, MODULES_TARGET_LINUX, MODULES_TARGET_WINDOWS,
};
const struct modules_target_list MODULES_TARGET_ALL = {(void *)MODULES_TARGET_ALL_1, 7, 0};

// The number of host targets, for the tables indexed by target.
enum { TARGETS = MODULES_TARGET_WINDOWS + 1 };

// A type name in the messages of its checks: `enums.<name>` or `shapes.<name>`.
struct type_name_path {
    struct slice kind;
    struct slice name;
};

static void module_schema_validate_identity(const struct module_schema *self,
                                            struct schema_error_list *errors);
static struct slice_set module_schema_validate_types(const struct module_schema *self,
                                                     struct schema_error_list *errors);
static struct slice_set module_schema_validate_slices(const struct module_schema *self,
                                                      struct schema_error_list *errors);
static struct slice_set module_schema_validate_coordinators(const struct module_schema *self,
                                                            struct schema_error_list *errors);
static void module_schema_validate_providers(const struct module_schema *self, struct slice_set slice_names,
                                             struct schema_error_list *errors);

// lib.rs:57-67
struct slice modules_target_as_str(enum modules_target self) {
    switch (self) {
    case MODULES_TARGET_IOS:
        return TEXT("ios");
    case MODULES_TARGET_MACOS:
        return TEXT("macos");
    case MODULES_TARGET_TVOS:
        return TEXT("tvos");
    case MODULES_TARGET_ANDROID:
        return TEXT("android");
    case MODULES_TARGET_WEB:
        return TEXT("web");
    case MODULES_TARGET_LINUX:
        return TEXT("linux");
    case MODULES_TARGET_WINDOWS:
        return TEXT("windows");
    }
    UNREACHABLE("every target is named");
}

// lib.rs:69-71
bool modules_target_is_apple(enum modules_target self) {
    return self == MODULES_TARGET_IOS || self == MODULES_TARGET_MACOS || self == MODULES_TARGET_TVOS;
}

// lib.rs:194-199
struct resource_key resource_key_new(struct slice package_id, struct slice resource_name) {
    return (struct resource_key){package_id, resource_name};
}

// lib.rs:349-370
struct operation_decl operation_decl_reading(struct slice name, struct slice slice,
                                             struct field_decl_list args, struct type_ref result) {
    return (struct operation_decl){
        .name = name,
        .slice = slice,
        .args = args,
        .result = result,
        .affinity = EXECUTION_AFFINITY_POOL,
        .read_only = true,
        .contention = CONTENTION_POLICY_BUSY,
    };
}

// lib.rs:156-158
uint32_t modules_default_latest_window_ms(void) {
    return 16;
}

// lib.rs:373-375
enum contention_policy modules_default_contention(void) {
    return CONTENTION_POLICY_QUEUE;
}

// lib.rs:427-429
bool view_command_decl_answers(const struct view_command_decl *self) {
    return !modules_is_unit(&self->result);
}

// lib.rs:432-434
struct type_ref modules_unit(void) {
    return (struct type_ref){.kind = TYPE_REF_UNIT};
}

// lib.rs:436-438
bool modules_is_unit(const struct type_ref *ty) {
    return ty->kind == TYPE_REF_UNIT;
}

// lib.rs:606-612
struct slice_option target_support_refusal_for_slice(const struct target_support *self, struct slice slice) {
    bool excluded = false;
    EACH (p, self->predicates) {
        if (slice_equal(p->field, SLICE_PREDICATE) && !slice_list_has(p->allowed_values, slice)) {
            excluded = true;
            break;
        }
    }
    if (self->supported && !excluded)
        return (struct slice_option){};
    struct slice reason = {};
    if (self->refusal_reason.some)
        reason = self->refusal_reason.value;
    return (struct slice_option){true, reason};
}

// lib.rs:615-617
enum receipt_class modules_default_receipt_class(void) {
    return RECEIPT_CLASS_UNATTENDED;
}

// lib.rs:709-715
void schema_error_put(struct builder *b, const struct schema_error *self) {
    put_format(b, "[{}] {}: {} (fix: {})", self->code, self->path, self->message, self->fix);
}

// lib.rs:723-740
bool module_schema_validate(const struct module_schema *self, struct schema_error_list *error) {
    struct schema_error_list errors = {};
    module_schema_validate_identity(self, &errors);
    struct slice_set type_names = module_schema_validate_types(self, &errors);
    struct slice_set slice_names = module_schema_validate_slices(self, &errors);
    struct slice_set coord_names = module_schema_validate_coordinators(self, &errors);
    module_schema_validate_providers(self, slice_names, &errors);
    module_schema_validate_operations(self, type_names, slice_names, coord_names, &errors);
    module_schema_validate_published_and_streams(self, type_names, slice_names, &errors);
    module_schema_validate_views(self, type_names, slice_names, &errors);
    module_schema_validate_activation_roots(self, slice_names, &errors);
    names_bindings(self, &errors);
    if (!errors.count)
        return true;
    *error = errors;
    return false;
}

// lib.rs:742-755
static void module_schema_validate_identity(const struct module_schema *self,
                                            struct schema_error_list *errors) {
    struct slice rest = {};
    bool valid_id;
    if (self->kind == MODULES_MODULE_KIND_FIRST_PARTY)
        valid_id = slice_strip_prefix(self->package_id, TEXT("@exact/"), &rest) && modules_is_slug(rest);
    else
        valid_id = slice_strip_prefix(self->package_id, TEXT("local/"), &rest) && modules_is_slug(rest);
    if (!valid_id)
        PUSH(errors,
             {TEXT("module.schema.id"), TEXT("package_id"),
              format("invalid package_id {:?}", self->package_id),
              TEXT("use '@exact/<slug>' for first-party packages or 'local/<slug>' for app-local modules")});
}

// The text of a type's path: `enums.<name>` or `shapes.<name>`.
static struct slice type_name_path_text(void *context) {
    const struct type_name_path *path = context;
    return format("{}s.{}", path->kind, path->name);
}

// The text of a shape field's path: `shapes.<shape>.<field>`.
static struct slice shape_field_path(void *context, struct slice field) {
    return format("shapes.{}.{}", *(const struct slice *)context, field);
}

// The checks of one enum or shape name, in `validate_types`.
static void type_name_check(struct slice name, struct slice kind, struct slice code,
                            struct names_position_list scopes, struct slice_set *names,
                            struct schema_error_list *errors) {
    struct type_name_path path = {kind, name};
    EACH (scope, scopes)
        names_check(name, *scope, type_name_path_text, &path, errors);
    if (!modules_is_ident(name) || !slice_set_add(names, name))
        PUSH(errors, {code, type_name_path_text(&path), format("{} name must be a unique identifier", kind),
                      format("rename the {} to a unique PascalCase identifier", kind)});
}

// lib.rs:757-803
static struct slice_set module_schema_validate_types(const struct module_schema *self,
                                                     struct schema_error_list *errors) {
    struct slice_set names = {};
    struct names_position_list scopes = names_type_scopes(self);
    EACH (e, self->enums)
        type_name_check(e->name, TEXT("enum"), TEXT("module.schema.enum"), scopes, &names, errors);
    EACH (s, self->shapes)
        type_name_check(s->name, TEXT("shape"), TEXT("module.schema.shape"), scopes, &names, errors);
    EACH (e, self->enums) {
        if (!e->members.count)
            PUSH(errors, {TEXT("module.schema.enum-empty"), format("enums.{}", e->name),
                          TEXT("enum must declare at least one member"),
                          TEXT("add at least one variant to members")});
        names_variants(e, errors);
    }
    EACH (s, self->shapes)
        names_fields(s->fields, (struct names_position){.kind = NAMES_POSITION_FIELD}, names,
                     shape_field_path, &s->name, errors);
    return names;
}

// lib.rs:805-826
static struct slice_set module_schema_validate_slices(const struct module_schema *self,
                                                      struct schema_error_list *errors) {
    struct slice_set slices = {};
    if (!self->slices.count)
        PUSH(errors, {TEXT("module.schema.no-slices"), TEXT("slices"),
                      TEXT("module must declare at least one capability slice"),
                      TEXT("add a [[slices]] entry naming the link unit")});
    EACH (s, self->slices) {
        if (!modules_is_slug(s->name) || !slice_set_add(&slices, s->name))
            PUSH(errors, {TEXT("module.schema.slice"), format("slices.{}", s->name),
                          TEXT("slice name must be a unique lowercase slug"),
                          TEXT("use a unique lowercase slug such as 'core' or 'audio'")});
    }
    return slices;
}

// lib.rs:828-841
static struct slice_set module_schema_validate_coordinators(const struct module_schema *self,
                                                            struct schema_error_list *errors) {
    struct slice_set coords = {};
    EACH (c, self->coordinators) {
        if (!modules_is_slug(c->name) || !slice_set_add(&coords, c->name))
            PUSH(errors, {TEXT("module.schema.coordinator"), format("coordinators.{}", c->name),
                          TEXT("coordinator name must be a unique lowercase slug"),
                          TEXT("rename or deduplicate coordinator entries")});
    }
    return coords;
}

// Whether a list names a slice that `names` does not declare.
static bool any_outside(struct slice_list values, struct slice_set names) {
    EACH (v, values) {
        if (!slice_set_has(names, *v))
            return true;
    }
    return false;
}

// Whether a reason is absent or only spaces.
static bool option_blank(struct slice_option text) {
    return !text.some || slice_trim(text.value).length == 0;
}

// lib.rs:843-951
static void module_schema_validate_providers(const struct module_schema *self, struct slice_set slice_names,
                                             struct schema_error_list *errors) {
    if (!self->providers.count) {
        PUSH(errors, {TEXT("module.schema.no-providers"), TEXT("providers"),
                      TEXT("module must declare at least one provider"),
                      TEXT("add a [[providers]] entry with per-target support declarations")});
        return;
    }
    struct slice_set pnames = {};
    struct slice_option default_by_target[TARGETS] = {};
    EACH (p, self->providers) {
        if (!modules_is_slug(p->name) || !slice_set_add(&pnames, p->name))
            PUSH(errors, {TEXT("module.schema.provider"), format("providers.{}", p->name),
                          TEXT("provider name must be a unique lowercase slug"),
                          TEXT("use a unique slug such as 'default', 'mapkit', or 'maplibre'")});
        EACH (t, p->default_for_targets) {
            struct slice_option prev = default_by_target[*t];
            default_by_target[*t] = (struct slice_option){true, p->name};
            if (prev.some)
                PUSH(errors, {TEXT("module.schema.duplicate-default-provider"),
                              format("providers.{}.default_for_targets", p->name),
                              format("target {} already has default provider {:?}", modules_target_as_str(*t),
                                     prev.value),
                              TEXT("keep at most one default provider per target")});
        }
        bool seen_targets[TARGETS] = {};
        EACH (ts, p->targets) {
            bool seen = seen_targets[ts->target];
            seen_targets[ts->target] = true;
            if (seen)
                PUSH(errors, {TEXT("module.schema.duplicate-target"),
                              format("providers.{}.targets.{}", p->name, modules_target_as_str(ts->target)),
                              TEXT("duplicate target entry in provider"),
                              TEXT("declare each target at most once per provider")});
            EACH (pred, ts->predicates) {
                if (!slice_equal(pred->field, SLICE_PREDICATE))
                    continue;
                bool unknown = any_outside(pred->allowed_values, slice_names);
                bool no_reason = option_blank(ts->refusal_reason);
                if (unknown || no_reason)
                    PUSH(errors,
                         {TEXT("module.schema.slice-predicate"),
                          format("providers.{}.targets.{}", p->name, modules_target_as_str(ts->target)),
                          TEXT("a slice predicate must name declared slices and carry the refusal_reason "
                               "for the slices it excludes"),
                          TEXT("list declared slice names and set refusal_reason")});
            }
            if (ts->supported) {
                if (option_blank(ts->binding))
                    PUSH(errors,
                         {TEXT("module.schema.missing-binding"),
                          format("providers.{}.targets.{}", p->name, modules_target_as_str(ts->target)),
                          TEXT("supported target has no compiled implementation binding "
                               "(LLP 1172.008 E3/E7)"),
                          TEXT("declare a binding symbol or mark supported = false with a refusal_reason")});
            } else if (option_blank(ts->refusal_reason)) {
                PUSH(errors, {TEXT("module.schema.missing-refusal-reason"),
                              format("providers.{}.targets.{}", p->name, modules_target_as_str(ts->target)),
                              TEXT("unsupported target must declare an explicit refusal_reason"),
                              TEXT("set refusal_reason explaining why the target is excluded")});
            }
        }
        EACH (t, MODULES_TARGET_ALL) {
            if (!seen_targets[*t])
                PUSH(errors,
                     {TEXT("module.schema.unhandled-target"),
                      format("providers.{}.targets.{}", p->name, modules_target_as_str(*t)),
                      format("provider {:?} has neither a binding nor a declared refusal for target {} "
                             "(LLP 1172.008 E3)",
                             p->name, modules_target_as_str(*t)),
                      TEXT("declare every target explicitly as supported with a binding or unsupported "
                           "with a refusal_reason")});
        }
    }
}
