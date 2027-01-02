// engine/carrier/src/build/lock.rs, using C23's TOML-to-JSON representation.
#include "verify_process_carrier_toml.h"

#include "../../base/outside.h"

#include <string.h>

struct lock_id {
    struct slice name, version, source;
    bool has_source;
};

struct lock_package {
    struct lock_id id;
    struct json package;
};

struct lock_package_list {
    struct lock_package *at;
    uint32_t count, room;
};

struct replaced_id {
    struct lock_id from, to;
};
struct replaced_id_list {
    struct replaced_id *at;
    uint32_t count, room;
};

static bool text_at(const struct json *object, struct slice key, struct slice *out) {
    struct json *value = json_get(object, key);
    return value != NULL && json_is_text(value, out);
}

static int id_order(struct lock_id a, struct lock_id b) {
    int order = slice_order(&a.name, &b.name);
    if (!order) order = slice_order(&a.version, &b.version);
    if (!order && a.has_source != b.has_source) return a.has_source ? 1 : -1;
    if (!order && a.has_source) order = slice_order(&a.source, &b.source);
    return order;
}

static bool id_equal(struct lock_id a, struct lock_id b) {
    return id_order(a, b) == 0;
}

static struct size_option find_id(const struct lock_package_list *packages, struct lock_id id) {
    for (uint32_t i = 0; i < packages->count; ++i)
        if (id_equal(packages->at[i].id, id)) return (struct size_option){true, i};
    return (struct size_option){};
}

static bool lock_id_of(const struct json *package, struct lock_id *out, struct slice *error) {
    struct slice name, version, source;
    if (!text_at(package, TEXT("name"), &name)) {
        *error = TEXT("Cargo.lock has a package without a name");
        return false;
    }
    if (!text_at(package, TEXT("version"), &version)) {
        *error = TEXT("Cargo.lock has a package without a version");
        return false;
    }
    struct json *source_value = json_get(package, TEXT("source"));
    bool has_source = source_value != NULL && source_value->kind != JSON_NULL;
    if (has_source && !json_is_text(source_value, &source)) {
        *error = TEXT("Cargo.lock package source is not a string");
        return false;
    }
    *out = (struct lock_id){name, version, has_source ? source : TEXT(""), has_source};
    return true;
}

static bool package_list(const struct json *lock, struct lock_package_list *out,
                         struct slice *error) {
    struct json *rows = json_get(lock, TEXT("package"));
    struct json_list *array = rows == NULL ? NULL : json_is_array(rows);
    if (array == NULL) {
        *error = TEXT("Cargo.lock has no package array");
        return false;
    }
    struct lock_package_list list = {};
    for (uint32_t i = 0; i < array->count; ++i) {
        struct lock_id id;
        if (array->at[i].kind != JSON_OBJECT ||
            !lock_id_of(&array->at[i], &id, error)) return false;
        uint32_t at = 0;
        while (at < list.count && id_order(list.at[at].id, id) < 0) ++at;
        if (at < list.count && id_equal(list.at[at].id, id)) {
            *error = format("Cargo.lock has duplicate package {} {}", id.name, id.version);
            return false;
        }
        struct lock_package package = {id, json_clone(array->at[i])};
        INSERT(&list, at, package);
    }
    *out = list;
    return true;
}

static struct slice compatible_version(struct slice version) {
    uint32_t end = 0;
    while (end < version.length && version.at[end] != '-' && version.at[end] != '+') ++end;
    version = slice_range(version, 0, end);
    uint32_t start = 0;
    while (start < version.length) {
        uint32_t dot = start;
        while (dot < version.length && version.at[dot] != '.') ++dot;
        bool zero = dot == start + 1 && version.at[start] == '0';
        if (!zero) return slice_range(version, 0, dot);
        if (dot == version.length) return version;
        start = dot + 1;
    }
    return version;
}

static struct size_option twin_id(const struct lock_package_list *packages, struct lock_id id) {
    if (!id.has_source) return (struct size_option){};
    struct slice major = compatible_version(id.version);
    for (uint32_t i = 0; i < packages->count; ++i) {
        struct lock_id other = packages->at[i].id;
        if (!other.has_source || !slice_equal(other.name, id.name) ||
            !slice_equal(other.source, id.source) || slice_equal(other.version, id.version))
            continue;
        if (slice_equal(major, compatible_version(other.version)))
            return (struct size_option){true, i};
    }
    return (struct size_option){};
}

static struct size_option dependency_id(struct slice written,
                                        const struct lock_package_list *packages) {
    uint32_t first = 0;
    while (first < written.length && written.at[first] != ' ') ++first;
    struct slice name = slice_range(written, 0, first);
    uint32_t at = first;
    while (at < written.length && written.at[at] == ' ') ++at;
    uint32_t version_start = at;
    while (at < written.length && written.at[at] != ' ') ++at;
    struct slice version = slice_range(written, version_start, at);
    while (at < written.length && written.at[at] == ' ') ++at;
    bool has_source = at < written.length;
    struct slice source = slice_range(written, at, written.length);
    if (has_source && source.length >= 2 && source.at[0] == '(' &&
        source.at[source.length - 1] == ')')
        source = slice_range(source, 1, source.length - 1);
    for (uint32_t i = 0; i < packages->count; ++i) {
        struct lock_id id = packages->at[i].id;
        if (!slice_equal(id.name, name)) continue;
        if (version.length && !slice_equal(id.version, version)) continue;
        if (has_source && (!id.has_source || !slice_equal(id.source, source))) continue;
        return (struct size_option){true, i};
    }
    return (struct size_option){};
}

static struct lock_id replace_id(struct lock_id id, const struct replaced_id_list *replaced) {
    for (uint32_t i = 0; i < replaced->count; ++i)
        if (id_equal(replaced->at[i].from, id)) return replaced->at[i].to;
    return id;
}

static struct json spelled_package(const struct lock_package *entry,
                                   const struct lock_package_list *source,
                                   const struct replaced_id_list *replaced) {
    struct json package = json_clone(entry->package);
    struct json *dependencies = json_get(&package, TEXT("dependencies"));
    struct json_list *rows = dependencies == NULL ? NULL : json_is_array(dependencies);
    if (rows == NULL) return package;
    for (uint32_t i = 0; i < rows->count; ++i) {
        struct slice written;
        if (!json_is_text(&rows->at[i], &written)) continue;
        struct size_option found = dependency_id(written, source);
        if (!found.some) continue;
        struct lock_id id = replace_id(source->at[found.value].id, replaced);
        struct slice value = id.has_source
            ? format("{} {} ({})", id.name, id.version, id.source)
            : format("{} {}", id.name, id.version);
        rows->at[i] = json_text(value);
    }
    return package;
}

static void merged_put(struct lock_package_list *list, struct lock_package package) {
    uint32_t at = 0;
    while (at < list->count && id_order(list->at[at].id, package.id) < 0) ++at;
    if (at < list->count && id_equal(list->at[at].id, package.id)) {
        list->at[at] = package;
        return;
    }
    INSERT(list, at, package);
}

static bool parse_lock(struct slice text, struct json *out, struct slice *error) {
    struct slice problem = {};
    if (!toml_parse(text, out, &problem)) {
        *error = format("Cargo.lock: {}", problem);
        return false;
    }
    if (out->kind != JSON_OBJECT) {
        *error = TEXT("Cargo.lock is not a TOML table");
        return false;
    }
    return true;
}

struct absent_lock_package {
    bool indirect;
    struct slice name;
};
struct absent_lock_package_list {
    struct absent_lock_package *at;
    uint32_t count, room;
};

static bool package_depends_on(const struct json *package, struct slice name) {
    struct json *dependencies = json_get(package, TEXT("dependencies"));
    struct json_list *rows = dependencies == NULL ? NULL : json_is_array(dependencies);
    if (rows == NULL) return false;
    for (uint32_t i = 0; i < rows->count; ++i) {
        struct slice row;
        if (!json_is_text(&rows->at[i], &row)) continue;
        uint32_t end = 0;
        while (end < row.length && row.at[end] != ' ') ++end;
        if (slice_equal(slice_range(row, 0, end), name)) return true;
    }
    return false;
}

static bool direct_dependency(const struct lock_package_list *complete, struct slice name) {
    for (uint32_t i = 0; i < complete->count; ++i)
        if (!complete->at[i].id.has_source &&
            package_depends_on(&complete->at[i].package, name)) return true;
    return false;
}

static void absent_add(struct absent_lock_package_list *absent, struct absent_lock_package item) {
    uint32_t at = 0;
    while (at < absent->count &&
           (absent->at[at].indirect < item.indirect ||
            (absent->at[at].indirect == item.indirect &&
             slice_order(&absent->at[at].name, &item.name) < 0))) ++at;
    INSERT(absent, at, item);
}

bool verify_carrier_lock_refusal(struct slice completed_lock, struct slice app_lock,
                                 bool has_app_lock, struct slice exact_lock,
                                 struct slice lock_manifest, struct slice cargo_error,
                                 bool has_cargo_error, struct slice *error) {
    struct json completed_doc = {}, app_doc = {}, exact_doc = {};
    if (!parse_lock(completed_lock, &completed_doc, error) ||
        !parse_lock(exact_lock, &exact_doc, error)) return false;
    if (has_app_lock && !parse_lock(app_lock, &app_doc, error)) return false;
    struct lock_package_list complete = {}, app = {}, exact = {};
    if (!package_list(&completed_doc, &complete, error) ||
        !package_list(&exact_doc, &exact, error) ||
        (has_app_lock && !package_list(&app_doc, &app, error))) return false;

    struct bool_option moved = {};
    struct slice moved_name = {}, moved_old = {}, moved_new = {};
    struct absent_lock_package_list absent = {};
    for (uint32_t i = 0; i < complete.count; ++i) {
        struct lock_id id = complete.at[i].id;
        if (!id.has_source || find_id(&app, id).some) continue;
        struct size_option app_twin = twin_id(&app, id);
        if (app_twin.some) {
            moved = (struct bool_option){true, true};
            moved_name = id.name;
            moved_old = app.at[app_twin.value].id.version;
            moved_new = id.version;
        } else if (!find_id(&exact, id).some) {
            absent_add(&absent, (struct absent_lock_package){
                                    .indirect = !direct_dependency(&complete, id.name),
                                    .name = format("{} {}", id.name, id.version)});
        }
    }
    if (has_cargo_error) {
        if (has_app_lock)
            *error = format("Cargo cannot use {}:\n{}", lock_manifest, cargo_error);
        else
            *error = format("Cargo cannot use {}:\n{}\nA crate that Exact does not use needs a Cargo.lock of the app. Run cargo generate-lockfile --manifest-path {}",
                            lock_manifest, cargo_error, lock_manifest);
        return false;
    }
    if (moved.some)
        *error = format("the lock beside {} holds {} {}, and this build needs {} {}. Run cargo update --manifest-path {} {}@{} --precise {}",
                        lock_manifest, moved_name, moved_old, moved_name, moved_new,
                        lock_manifest, moved_name, moved_old, moved_new);
    else if (absent.count) {
        struct builder names = {};
        put(&names, absent.at[0].name);
        if (absent.count > 1)
            put_format(&names, " and {} more", (uint64_t)(absent.count - 1));
        if (has_app_lock)
            *error = format("the lock beside {} does not have {}. Run cargo update --workspace --manifest-path {}",
                            lock_manifest, built(&names), lock_manifest);
        else
            *error = format("{} needs a lock, because Exact does not use {}. Run cargo generate-lockfile --manifest-path {}",
                            lock_manifest, built(&names), lock_manifest);
    } else {
        return true;
    }
    return false;
}

bool verify_carrier_lock_joined(struct slice app_lock, bool has_app_lock, struct slice exact_lock,
                                struct slice *out, struct slice *error) {
    if (!has_app_lock) {
        *out = exact_lock;
        return true;
    }
    struct json exact = {}, app = {};
    if (!parse_lock(exact_lock, &exact, error) || !parse_lock(app_lock, &app, error)) return false;
    struct lock_package_list ours = {}, theirs = {};
    if (!package_list(&exact, &ours, error) || !package_list(&app, &theirs, error)) return false;

    struct replaced_id_list replaced = {};
    for (uint32_t i = 0; i < ours.count; ++i) {
        struct size_option twin = twin_id(&theirs, ours.at[i].id);
        if (twin.some) PUSH(&replaced, ((struct replaced_id){ours.at[i].id,
                                                             theirs.at[twin.value].id}));
    }

    struct json joined = json_clone(exact);
    struct lock_package_list packages = {};
    for (uint32_t i = 0; i < theirs.count; ++i)
        merged_put(&packages, (struct lock_package){theirs.at[i].id,
                                                    spelled_package(&theirs.at[i], &theirs, &(struct replaced_id_list){})});
    for (uint32_t i = 0; i < ours.count; ++i) {
        bool is_replaced = false;
        for (uint32_t j = 0; j < replaced.count; ++j)
            if (id_equal(replaced.at[j].from, ours.at[i].id)) is_replaced = true;
        if (!is_replaced)
            merged_put(&packages, (struct lock_package){ours.at[i].id,
                                                        spelled_package(&ours.at[i], &ours, &replaced)});
    }
    struct json package_array = json_array((struct json_list){});
    for (uint32_t i = 0; i < packages.count; ++i) PUSH(&package_array.array, packages.at[i].package);
    json_set(&joined, TEXT("package"), package_array);
    return toml_print(&joined, out, error);
}
