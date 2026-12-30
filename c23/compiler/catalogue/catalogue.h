#ifndef EXACT_SCENE_CATALOGUE_H
#define EXACT_SCENE_CATALOGUE_H
#include "../base/library.h"

struct catalogue {
    struct json table, kernel;
    uint32_t version;
    struct builder header, swift, access, records, kotlin;
    uint64_t fingerprint;
};

struct catalogue_field {
    struct slice name, type;
    uint32_t count;
};
LIST(catalogue_fields, struct catalogue_field);
struct catalogue_fields cat_stored(const struct json *field);

struct catalogue_array {
    struct slice field, rust, swift;
    uint32_t id;
    bool sparse;
};
LIST(catalogue_arrays, struct catalogue_array);

struct slice cat_name(const struct json *value);
struct slice cat_camel(struct slice name);
struct slice cat_swift_case(struct slice name);
struct catalogue_arrays cat_arrays(const struct json *table);
bool cat_feature(const char *name);
void cat_select(struct catalogue *cat, bool android, bool vectors);
void cat_enums(struct catalogue *cat);
void cat_kinds(struct catalogue *cat);
void cat_records(struct catalogue *cat);
void cat_revision(struct catalogue *cat);
void cat_access(struct catalogue *cat);
void cat_kotlin(struct catalogue *cat);
#endif
