// android/tool/src/native_views/libraries.rs
#include "apk-stage-libraries.h"
#include "apk-stage-approvals.h"
#include "apk-stage.h"
#include "apk.h"
#include "../base/command.h"
#include <string.h>

struct class_info {
    bool valid, constructor;
    uint16_t flags;
};
struct owner {
    struct slice via, member;
    struct class_info info;
};
MAP(class_owners, struct slice, struct owner, slice_order);

struct reader {
    struct slice bytes;
    uint32_t at;
};

static bool take(struct reader *r, uint32_t length) {
    if (length > r->bytes.length - r->at)
        return false;
    r->at += length;
    return true;
}

static bool index16(struct reader *r, uint16_t *value) {
    if (!take(r, 2))
        return false;
    const uint8_t *p = (const uint8_t *)r->bytes.at + r->at - 2;
    *value = (uint16_t)p[0] << 8 | p[1];
    return true;
}

// JVMS 4.1, 4.4, 4.6. A reference to another class's constructor does not count.
static bool read_class(struct reader *r, struct slice name, struct class_info *info) {
    uint16_t count;
    if (!take(r, 8) || memcmp(r->bytes.at, "\xca\xfe\xba\xbe", 4) || !index16(r, &count) || !count)
        return false;
    struct slice *strings = allocate(count * sizeof *strings);
    uint16_t *classes = allocate(count * sizeof *classes);
    for (uint32_t i = 1; i < count; i++) {
        if (!take(r, 1))
            return false;
        uint8_t tag = (uint8_t)r->bytes.at[r->at - 1];
        uint16_t size;
        switch (tag) {
        case 1:
            if (!index16(r, &size) || !take(r, size))
                return false;
            strings[i] = slice_range(r->bytes, r->at - size, r->at);
            continue;
        case 7:
            if (!index16(r, &classes[i]))
                return false;
            continue;
        case 3: case 4: case 9: case 10: case 11: case 12: case 17: case 18:
            size = 4;
            break;
        case 5: case 6:
            i++;
            size = 8;
            break;
        case 8: case 16: case 19: case 20:
            size = 2;
            break;
        case 15:
            size = 3;
            break;
        default:
            return false;
        }
        if (!take(r, size))
            return false;
    }
    uint16_t own, interfaces;
    if (!index16(r, &info->flags) || !index16(r, &own) || own >= count || !classes[own]
        || classes[own] >= count || !slice_equal(strings[classes[own]], name))
        return false;
    if ((info->flags & 0x601) != 1)
        return true;
    if (!take(r, 2) || !index16(r, &interfaces) || !take(r, 2u * interfaces))
        return false;
    for (int methods = 0; methods < 2; methods++) {
        uint16_t members;
        if (!index16(r, &members))
            return false;
        for (uint32_t i = 0; i < members; i++) {
            uint16_t access, member, type, attributes;
            if (!index16(r, &access) || !index16(r, &member) || !index16(r, &type)
                || member >= count || type >= count)
                return false;
            if (methods && (access & 1) && slice_is(strings[member], "<init>") && slice_is(strings[type], "()V")) {
                info->constructor = true;
                return true;
            }
            if (!index16(r, &attributes))
                return false;
            for (uint32_t j = 0; j < attributes; j++) {
                uint16_t hi, lo;
                if (!take(r, 2) || !index16(r, &hi) || !index16(r, &lo) || !take(r, (uint32_t)hi << 16 | lo))
                    return false;
            }
        }
    }
    return true;
}

static struct class_info class_info(const struct apk_archive *jar, struct slice name) {
    struct slice internal = slice_replace(name, TEXT("."), TEXT("/"));
    struct slice file = format("{}.class", internal);
    uint32_t index = sorted_find(jar->at, jar->count, sizeof *jar->at, &file, slice_order);
    struct slice error, bytes;
    struct class_info info = {};
    if (index != NONE && apk_extract(&jar->at[index], &bytes, &error)) {
        struct reader r = {.bytes = bytes};
        info.valid = read_class(&r, internal, &info);
    }
    return info;
}

static struct slice host_jar(const struct apk_stage_libraries *libs) {
    EACH (a, libs->artifacts.array) {
        struct json module = json_member(a, TEXT("module"));
        if (module.kind == JSON_STRING && slice_is(module.string, "org.jetbrains.kotlin:kotlin-stdlib"))
            return json_member(a, TEXT("digest")).string;
    }
    return (struct slice){};
}

static bool read_jar(struct slice dir, struct slice digest, struct slice host, struct apk_archive *jar,
                     struct slice *error) {
    struct slice path = path_join(dir, format("{}.jar", digest));
    if (!path_exists(path))
        path = path_join(dir, TEXT("resources.jar"));
    if (slice_equal(host, digest)) {
        struct slice_option kotlin = environment(TEXT("KOTLIN_STDLIB"));
        if (!kotlin.some) {
            *error = TEXT("Supply the host Kotlin runtime.");
            return false;
        }
        path = kotlin.value;
    }
    struct u8_list bytes;
    struct file_error io;
    if (!file_read(path, &bytes, &io)) {
        *error = io.text;
        return false;
    }
    TRY(apk_library_entries(text_of_bytes(bytes), jar, error));
    // The name is the first member of apk_entry.
    SORT(jar, slice_order);
    return true;
}

struct validation {
    struct class_owners owners;
    struct builder keep;
    struct slice_list *refusals;
};

static void validate(struct validation *v, struct apk_stage_libraries *libs, struct slice dir) {
    struct slice_set seen = {};
    struct arena scratch = {};
    struct slice host = host_jar(libs);
    EACH (artifact, libs->artifacts.array) {
        struct slice via = json_member(artifact, TEXT("via")).string;
        EACH (member, json_member(artifact, TEXT("jars")).object) {
            struct slice digest = member->value.string;
            if (!slice_set_add(&seen, digest))
                continue;
            struct apk_archive jar = {};
            struct slice error;
            if (!read_jar(dir, digest, host, &jar, &error))
                jar = (struct apk_archive){};
            EACH (item, json_member(&libs->classes, digest).array) {
                struct slice name = item->string;
                // Only the flags and constructor outlive each class file and its constant pool.
                arena_open(&scratch);
                struct class_info info = class_info(&jar, name);
                arena_close(&scratch);
                if (!info.valid && !slice_equal(digest, host))
                    PUSH(v->refusals, format("{} ({}): the file of {} does not define that class. Supply a valid JAR.",
                                            via, member->key, name));
                const struct owner *first = class_owners_get(v->owners, name);
                if (first)
                    PUSH(v->refusals, format("duplicate Android class {} in {} ({}) and {} ({}). "
                                            "Use one shared JAR or mark the host runtime compileOnly.",
                                            name, first->via, first->member, via, member->key));
                class_owners_put(&v->owners, name, (struct owner){via, member->key, info});
            }
        }
    }
    arena_free(&scratch);
}

static void retain(struct validation *v, struct slice kind, struct slice name) {
    const struct owner *owner = class_owners_get(v->owners, name);
    if (owner) {
        if (slice_in(kind, "provider", "receiver", "service", "component factory", "initializer", "service provider")
            && !(owner->info.valid && owner->info.constructor))
            PUSH(v->refusals, format("{} ({}): supply a valid class with a public no-argument constructor for {}.",
                                    owner->via, owner->member, name));
    } else if (!slice_in(kind, "service interface", "service provider", "module service")) {
        PUSH(v->refusals, format("Missing Android {} {}. Supply its class in a selected library or remove its declaration.",
                                kind, name));
    }
    put(&v->keep, format("-keep class {} {{ public <init>(); }}\n", name));
}

static void defaults(struct apk_stage_libraries *libs) {
    if (!libs->classes.object.count)
        return;
    static const struct slice_slice_pair rules[] = {
        {TEXT("-keepattributes AnnotationDefault,EnclosingMethod,InnerClasses,Signature,"
              "RuntimeVisibleAnnotations,RuntimeVisibleParameterAnnotations,RuntimeVisibleTypeAnnotations"), TEXT("")},
        {TEXT("-keepclassmembers enum "), TEXT("** { public static **[] values(); public static ** valueOf(java.lang.String); }")},
        {TEXT("-keepclassmembers class "), TEXT("** implements android.os.Parcelable { public static final ** CREATOR; }")},
        {TEXT("-keepclassmembers public class "), TEXT("** extends android.view.View { void set*(***); *** get*(); }")},
        {TEXT("-keepclassmembers class "), TEXT("** extends android.app.Activity { public void *(android.view.View); }")},
        {TEXT("-keepclassmembers class "), TEXT("** { @android.webkit.JavascriptInterface <methods>; }")},
        {TEXT("-keepclasseswithmembernames,includedescriptorclasses class "), TEXT("** { native <methods>; }")},
        {TEXT("-keep @androidx.annotation.Keep class "), TEXT("** { *; }")},
        {TEXT("-keepclasseswithmembers class "), TEXT("** { @androidx.annotation.Keep <methods>; }")},
        {TEXT("-keepclasseswithmembers class "), TEXT("** { @androidx.annotation.Keep <fields>; }")},
        {TEXT("-keepclasseswithmembers class "), TEXT("** { @androidx.annotation.Keep <init>(...); }")},
    };
    struct json_list scope = {}, directives = {};
    EACH (entry, libs->classes.object)
        PUSH(&scope, json_text(entry->key));
    for (uint32_t i = 0; i < sizeof rules / sizeof *rules; i++) {
        const struct slice_slice_pair *rule = &rules[i];
        PUSH(&directives, JSON_LIST(json_text(rule->first), json_text(rule->second), json_null(), json_u64(0)));
    }
    PUSH(&libs->rules.array, OBJECT({TEXT("source"), json_text(TEXT("Android's default shrinker rules"))},
                                   {TEXT("scope"), json_array(scope)}, {TEXT("directives"), json_array(directives)},
                                   {TEXT("omitted"), json_array((struct json_list){})}));
}

struct slice apk_stage_runtime(struct apk_stage_libraries *libs, struct slice dir) {
    struct validation v = {.refusals = &libs->refusals};
    validate(&v, libs, dir);
    EACH (item, libs->selected) {
        if (item->kind == BUNDLE_CONTRIBUTION_ANDROID_APPLICATION
            && slice_is(item->android_application.attribute, "appComponentFactory")) {
            retain(&v, TEXT("component factory"), item->android_application.value);
        } else if (item->kind == BUNDLE_CONTRIBUTION_ANDROID_COMPONENT) {
            struct android_component *c = &item->android_component;
            if (slice_in(c->element, "activity-alias", "permission", "uses-library"))
                continue;
            retain(&v, apk_stage_module_service(c) ? TEXT("module service") : c->element, c->name);
            if (slice_is(c->element, "provider") && slice_is(c->name, "androidx.startup.InitializationProvider"))
                EACH (metadata, c->metadata)
                    if (slice_is(metadata->value, "androidx.startup"))
                        retain(&v, TEXT("initializer"), metadata->key);
        }
    }
    EACH (entry, libs->services.object) {
        retain(&v, TEXT("service interface"), entry->key);
        EACH (provider, entry->value.array)
            retain(&v, TEXT("service provider"), provider->string);
    }
    defaults(libs);
    return built(&v.keep);
}


static int class_order(const void *a, const void *b) {
    return json_compare(*(const struct json *)a, *(const struct json *)b);
}

static bool add_resources(struct apk_stage_libraries *libs, struct slice dir, struct slice *error) {
    if (!libs->resources.object.count || !libs->rules.array.count)
        return true;
    struct u8_list bytes;
    struct file_error io;
    if (!file_read(path_join(dir, TEXT("resources.jar")), &bytes, &io)) {
        *error = io.text;
        return false;
    }
    struct apk_archive jar;
    TRY(apk_library_entries(text_of_bytes(bytes), &jar, error));
    EACH (entry, jar) {
        struct slice base, package;
        if (!slice_strip_suffix(entry->name, TEXT(".class"), &base))
            continue;
        struct slice name = slice_replace(base, TEXT("/"), TEXT("."));
        if (!slice_rsplit_once(name, TEXT("."), &package, nullptr))
            continue;
        const struct json *owner = json_get(&libs->resources, package);
        if (owner) {
            struct slice id = json_member(owner, TEXT("digest")).string;
            struct json *classes = json_get(&libs->classes, id);
            if (!classes) {
                json_set(&libs->classes, id, json_array((struct json_list){}));
                classes = json_get(&libs->classes, id);
            }
            PUSH(&classes->array, json_text(name));
        }
    }
    EACH (owner, libs->resources.object) {
        struct slice id = json_member(&owner->value, TEXT("digest")).string;
        struct json *classes = json_get(&libs->classes, id);
        if (classes)
            SORT(&classes->array, class_order);
    }
    return true;
}

// Serde writes struct fields in declaration order and maps in key order.
// ExactKeep hashes these exact bytes, including the order of the rules.
static struct slice stage_rows(struct json list, struct slice_list fields) {
    struct builder out = {};
    put_byte(&out, '[');
    EACH (item, list.array) {
        if (item != list.array.at)
            put_byte(&out, ',');
        put_byte(&out, '{');
        EACH (key, fields) {
            if (key != fields.at)
                put_byte(&out, ',');
            put(&out, json_print(json_text(*key)));
            put_byte(&out, ':');
            put(&out, json_print(json_member(item, *key)));
        }
        put_byte(&out, '}');
    }
    put_byte(&out, ']');
    return built(&out);
}

static bool pop_word(struct slice *head, struct slice *word) {
    struct slice trimmed = slice_trim_end(*head);
    struct slice_list words = slice_split_whitespace(trimmed);
    if (words.count < 2)
        return false;
    *word = words.at[words.count - 1];
    *head = slice_trim_end(slice_to(trimmed, (uint32_t)(word->at - trimmed.at)));
    return true;
}

static bool direct_keep(struct slice head, uint16_t *mask, uint16_t *want) {
    struct slice kind;
    if (!pop_word(&head, &kind) || !slice_in(kind, "class", "interface", "@interface", "enum"))
        return false;
    *mask = slice_is(kind, "interface") ? 0x200 : slice_is(kind, "@interface") ? 0x2000 :
            slice_is(kind, "enum") ? 0x4000 : 0;
    *want = *mask;
    struct slice rest = head, word;
    while (pop_word(&rest, &word)) {
        struct slice flag = slice_trim_start_of(word, TEXT("!"));
        uint16_t bit = slice_is(flag, "public") ? 1 : slice_is(flag, "final") ? 0x10 :
                       slice_is(flag, "abstract") ? 0x400 : slice_is(flag, "synthetic") ? 0x1000 : 0;
        if (!bit)
            break;
        *mask |= bit;
        if (word.at[0] != '!')
            *want |= bit;
        head = rest;
    }
    struct slice_list options = slice_split(head, TEXT(","));
    if (!slice_is(slice_trim(options.at[0]), "-keep"))
        return false;
    for (uint32_t i = 1; i < options.count; i++)
        if (!slice_in(slice_trim(options.at[i]), "allowoptimization", "allowobfuscation",
                      "allowaccessmodification", "includecode", "includedescriptorclasses"))
            return false;
    return true;
}

struct flagged {
    struct slice name;
    uint16_t mask, want;
};
LIST(flagged_list, struct flagged);
MAP(flagged_map, struct slice, struct flagged_list, slice_order);

static bool contains_class(struct json classes, struct slice name) {
    uint32_t low = 0, high = classes.array.count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        int cmp = slice_order(&classes.array.at[mid].string, &name);
        if (cmp == 0)
            return true;
        if (cmp < 0)
            low = mid + 1;
        else
            high = mid;
    }
    return false;
}

static void keep_names(const struct apk_stage_libraries *libs, struct json directive, struct json scope,
                       struct slice_set *required, struct flagged_map *flagged) {
    if (directive.array.count != 4 || directive.array.at[2].kind != JSON_NULL)
        return;
    uint16_t mask, want;
    if (!direct_keep(directive.array.at[0].string, &mask, &want))
        return;
    struct slice names = directive.array.at[1].string;
    slice_split_once(names, TEXT("{"), &names, nullptr);
    if (slice_contains(names, TEXT("!")))
        return;
    EACH (word, slice_split_whitespace(names))
        if (slice_in(*word, "extends", "implements"))
            return;
    EACH (part, slice_split(names, TEXT(","))) {
        struct slice name = slice_trim(*part);
        EACH (digest, scope.array) {
            if (!contains_class(json_member(&libs->classes, digest->string), name))
                continue;
            if (!mask)
                slice_set_add(required, name);
            else
                PUSH(flagged_map_entry(flagged, digest->string, nullptr), {name, mask, want});
            break;
        }
    }
}

bool apk_stage_receipt(struct apk_stage_libraries *libs, struct slice dir, struct slice_option *receipt,
                       struct slice *error) {
    *receipt = (struct slice_option){};
    TRY(add_resources(libs, dir, error));
    if (!libs->artifacts.array.count)
        return true;
    struct slice artifacts = stage_rows(libs->artifacts, TEXTS(TEXT("path"), TEXT("module"), TEXT("version"),
                                                       TEXT("digest"), TEXT("via"), TEXT("jars")));
    struct slice rules = stage_rows(libs->rules, TEXTS(TEXT("source"), TEXT("scope"), TEXT("directives"), TEXT("omitted")));
    struct slice runtime = format("{{\"artifacts\":{},\"classes\":{},\"rules\":{},\"services\":{}}}",
                                  artifacts, json_print(libs->classes), rules, json_print(libs->services));
    TRY(apk_stage_write(dir, TEXT("ExactLibraries.json"), runtime, error));
    if (!libs->rules.array.count && !libs->files.object.count)
        return true;
    struct slice_set required = {};
    struct json_list omitted = {};
    struct flagged_map flagged = {};
    EACH (group, libs->rules.array) {
        struct json scope = json_member(group, TEXT("scope"));
        EACH (directive, json_member(group, TEXT("directives")).array)
            keep_names(libs, *directive, scope, &required, &flagged);
        EXTEND(&omitted, json_member(group, TEXT("omitted")).array);
    }
    EACH (request, flagged) {
        struct apk_archive jar;
        TRY(read_jar(dir, request->key, host_jar(libs), &jar, error));
        EACH (flag, request->value) {
            struct class_info info = class_info(&jar, flag->name);
            if (!info.valid) {
                *error = format("Cannot check access flags on {}. Supply a valid class file.", flag->name);
                return false;
            }
            if ((info.flags & flag->mask) == flag->want)
                slice_set_add(&required, flag->name);
        }
    }
    struct u8_x32 hash = sha256(rules);
    struct slice_list names = {required.at, required.count, 0};
    struct json result = JSON_LIST(json_text(hex_text(hash.at, sizeof hash.at)), json_texts(names), json_array(omitted));
    if (libs->files.object.count)
        PUSH(&result.array, libs->files);
    struct slice encoded = json_print(result);
    TRY(apk_stage_write(dir, TEXT("ExactKeep.json"), encoded, error));
    *receipt = (struct slice_option){true, encoded};
    return true;
}
