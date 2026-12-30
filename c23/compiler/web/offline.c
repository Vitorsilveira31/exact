// web/src/offline.rs and modules.rs (LLP 1172.011 E13)
#include "offline.h"
#include "../driver/sources/ts-source.h"

static const struct slice WORKER = TEXT("exact-offline.js");

static bool within(struct slice name, struct slice entry) {
    struct slice rest;
    return slice_strip_prefix(name, entry, &rest) && (!rest.length || rest.at[0] == '/');
}

static bool valid_entry(struct slice entry) {
    if (!within(entry, TEXT("assets")) && !within(entry, TEXT("modules/web")))
        return false;
    EACH (part, slice_split(entry, TEXT("/")))
        if (!part->length || part->at[0] == '.' || slice_contains(*part, TEXT("\\")))
            return false;
    return true;
}

bool web_offline_prepare(const struct json *setting, struct web_offline *out, struct slice *error) {
    *out = (struct web_offline){};
    if (!setting || (setting->kind == JSON_BOOL && !setting->boolean))
        return true;
    if (setting->kind != JSON_BOOL) {
        const struct json *except = json_get(setting, TEXT("except"));
        if (!except || setting->object.count != 1 || except->kind != JSON_ARRAY || !except->array.count) {
            *error = TEXT("Set host.web.offline to a boolean or an object with a nonempty except list");
            return false;
        }
        EACH (item, except->array) {
            if (item->kind != JSON_STRING || !valid_entry(item->string)) {
                *error = TEXT("Name a file or folder of the app under modules/web or assets, "
                              "such as \"modules/web/words\".");
                return false;
            }
            PUSH(&out->except, item->string);
        }
    }
    static const char start[] = {
#embed "../../../web/src/offline-start.js"
    };
    struct slice script = {start, sizeof start};
    out->start = format("<script>{}</script>", script);
    return true;
}

// The publisher may put all app modules under one content-addressed directory.
static struct slice module_name(struct slice path) {
    struct slice name;
    if (!slice_strip_prefix(path, TEXT("exact-app-modules/"), &name))
        return (struct slice){};
    struct slice digest, rest;
    if (!slice_split_once(name, TEXT("/"), &digest, &rest) || digest.length != 12)
        return name;
    for (uint32_t i = 0; i < digest.length; i++)
        if (!is_ascii_hex(digest.at[i]))
            return name;
    return rest;
}

static struct slice source_name(struct slice directory, struct slice name) {
    if (!directory.length)
        return (struct slice){};
    struct slice own = format("modules/web/{}", name);
    if (path_is_file(path_join(directory, own)))
        return own;
    if (path_is_file(path_join(directory, name)))
        return name;
    return (struct slice){};
}

#if CONTRACT_TS_IMPORTS
static struct slice resolve_import(struct slice path, struct slice spec) {
    uint32_t end = 0;
    while (end < spec.length && spec.at[end] != '?' && spec.at[end] != '#')
        end++;
    struct slice_list at = slice_split(path, TEXT("/"));
    at.count--;
    EACH (part, slice_split(slice_to(spec, end), TEXT("/"))) {
        if (slice_is(*part, "."))
            continue;
        if (slice_is(*part, "..")) {
            if (at.count)
                at.count--;
        } else
            PUSH(&at, *part);
    }
    return slice_join(at, TEXT("/"));
}
#endif

// Dynamic imports can wait. Static imports and re-exports belong to the first load.
static bool opening_scripts(struct slice_slice_map files, struct slice entry, struct slice_set *scripts,
                            struct slice *error) {
    struct slice_list pending = {};
    if (entry.length)
        PUSH(&pending, entry);
    while (pending.count) {
        struct slice path = pending.at[--pending.count];
        const struct slice *source = slice_slice_map_get(files, path);
        if (!source || !slice_set_add(scripts, path))
            continue;
#if CONTRACT_TS_IMPORTS
        struct ts_module file = {.file = path, .text = *source};
        if (!ts_lex(file.text, &file.tokens)) {
            *error = format("Cannot read the module imports of {}", path);
            return false;
        }
        struct ts_imports imports = {};
        ts_collect_imports(&file, &imports);
        EACH (import, imports)
            if (!import->dynamic)
                PUSH(&pending, resolve_import(path, import->spec));
#else
        *error = TEXT("Offline module exclusions require the module import reader");
        return false;
#endif
    }
    return true;
}

static bool module_files(struct slice_slice_map files, struct slice directory,
                         struct slice_slice_pair_list *named, struct slice_set *scripts,
                         struct slice *error) {
    struct slice entry = {};
    EACH (file, files) {
        struct slice name = module_name(file->key);
        if (!name.length)
            continue;
        if (slice_is(name, "index.mjs") || (!entry.length && slice_is(name, "index.js")))
            entry = file->key;
        struct slice source = source_name(directory, name);
        if (source.length)
            PUSH(named, {source, file->key});
    }
    return opening_scripts(files, entry, scripts, error);
}

static bool excluded(const struct web_assets *assets, const struct web_offline *config, struct slice_set *later,
                     struct slice *error) {
    if (!config->except.count)
        return true;
    struct slice_slice_pair_list named = {};
    EACH (asset, assets->fingerprints)
        PUSH(&named, {asset->key, asset->value.published_path});
    struct slice_set scripts = {};
    bool modules = false;
    EACH (except, config->except)
        modules |= within(*except, TEXT("modules/web"));
    if (modules)
        TRY(module_files(assets->files, config->directory, &named, &scripts, error));
    EACH (except, config->except) {
        bool found = false;
        EACH (file, named) {
            if (!within(file->first, *except))
                continue;
            found = true;
            struct slice path = file->second;
            bool page = slice_ends(path, TEXT(".woff2")) || slice_ends(path, TEXT(".css"))
                        || slice_ends(path, TEXT(".js")) || slice_ends(path, TEXT(".mjs"));
            struct slice part;
            if (page && web_asset_cache_has(assets->fingerprints, file->first))
                part = TEXT("a font, style sheet or script of its pages");
            else if (slice_set_has(scripts, path))
                part = TEXT("a script that its module starts with");
            else {
                slice_set_add(later, path);
                continue;
            }
            *error = format("host.web.offline.except lists {:?}, but the site cannot open without {}, {}",
                            *except, file->first, part);
            return false;
        }
        if (!found) {
            *error = format("host.web.offline.except lists {:?}, but the build publishes no such "
                            "file or folder of the app", *except);
            return false;
        }
    }
    return true;
}

static bool worker_script(struct builder *out, bool later, struct slice *error) {
    static const char routes[] = {
#embed "../../../web/serve/route-pattern.js"
    };
    static const char script[] = {
#embed "../../../web/src/offline.js"
    };
    put(out, slice_replace((struct slice){routes, sizeof routes}, TEXT("export "), TEXT("")));
    struct slice rest = {script, sizeof script}, before, yes, no;
    while (slice_split_once(rest, TEXT("/*later{*/"), &before, &rest)) {
        if (!slice_split_once(rest, TEXT("/*}else{*/"), &yes, &rest)
            || !slice_split_once(rest, TEXT("/*}later*/"), &no, &rest)) {
            *error = TEXT("Missing alternative in the offline worker");
            return false;
        }
        put(out, before);
        put(out, later ? yes : no);
    }
    put(out, rest);
    return true;
}

// The worker contains the route table and the digest of every other published file.
bool web_offline_finish(struct web_assets *assets, const struct web_offline *config, struct slice *error) {
    if (!config->start.length)
        return true;
    if (slice_slice_map_has(assets->files, WORKER)) {
        *error = TEXT("The offline worker needs the reserved path exact-offline.js");
        return false;
    }
    struct slice_set later = {};
    TRY(excluded(assets, config, &later, error));
    struct json known = json_object();
    EACH (asset, assets->fingerprints)
        json_set(&known, asset->value.published_path, json_text(web_published_digest(&asset->value)));
    struct slice table = TEXT("null");
    EACH (file, assets->files) {
        if (slice_is(file->key, "routes.json")) {
            table = file->value;
        } else if (!json_get(&known, file->key)) {
            struct u8_x32 digest = sha256(file->value);
            json_set(&known, file->key, json_text(hex_text(digest.at, sizeof digest.at)));
        }
    }
    struct builder worker = {};
    put_format(&worker, "const files={},table={}", json_print(known), table);
    if (later.count) {
        struct json_list paths = {};
        EACH (path, later)
            PUSH(&paths, json_text(*path));
        put_format(&worker, ",later={}", json_print(json_array(paths)));
    }
    put(&worker, TEXT(";\n"));
    TRY(worker_script(&worker, later.count != 0, error));
    slice_slice_map_put(&assets->files, WORKER, built(&worker));
    return true;
}
