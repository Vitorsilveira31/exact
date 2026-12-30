// web/src/output.rs and build_record.rs
#include "publish.h"
#include "assets.h"
#include "../base/command.h"
#include "build-record.h"
#include "../location/location.h"

static bool check_names(struct slice_slice_map files, struct slice *error) {
    struct slice_set names = {};
    EACH (file, files) {
        struct path_component_list parts = path_components(file->key);
        if (!parts.count || !slice_equal(file->key, path_of(parts))) {
            *error = format("invalid output path '{}'", file->key);
            return false;
        }
        EACH (part, parts) {
            if (part->kind != PATH_NORMAL) {
                *error = format("invalid output path '{}'", file->key);
                return false;
            }
        }
        if (!slice_set_add(&names, route_pages_folded(file->key))) {
            *error = format("two output names overlap at '{}'", file->key);
            return false;
        }
    }
    EACH (file, files) {
        struct slice key = route_pages_folded(file->key);
        for (uint32_t i = 0; i < key.length; i++) {
            if (key.at[i] == '/' && slice_set_has(names, slice_to(key, i))) {
                *error = format("file '{}' is also a directory", slice_to(key, i));
                return false;
            }
        }
    }
    return true;
}

static bool write_artifact(struct slice root, struct slice name, struct slice bytes, struct file_error *error) {
    struct slice path = path_join(root, name);
    struct slice_option parent = path_parent(path);
    if (parent.some && !directory_make_all(parent.value, error))
        return false;
    struct file_options options = {.write = true, .create_new = true};
    int32_t fd;
    TRY(file_open(path, options, &fd, error));
    bool ok = file_write_to(fd, bytes, error);
    file_close(fd);
    return ok;
}

bool web_publish_new(struct slice directory, struct slice_slice_map files, struct slice *error) {
    TRY(check_names(files, error));
    struct slice_option parent = path_parent(directory);
    struct slice base = parent.some && parent.value.length ? parent.value : TEXT(".");
    if (!directory.length || path_exists(directory) || path_is_link(directory)) {
        *error = TEXT("choose a new output directory");
        return false;
    }
    struct temporary_options options = {.directory = base, .prefix = TEXT(".exact-site-")};
    struct file_error io = {};
    struct slice stage;
    if (!directory_make_all(base, &io) || !temporary_directory_new(options, &stage, &io)) {
        *error = io.text;
        return false;
    }
    EACH (file, files) {
        if (!write_artifact(stage, file->key, file->value, &io)) {
            *error = format("cannot write '{}': {}", file->key, io.text);
            directory_remove_all(stage, nullptr);
            return false;
        }
    }
    // A competing build can create the destination while the files are being written.
    if (!temporary_persist_new(stage, directory, &io)) {
        *error = io.text;
        directory_remove_all(stage, nullptr);
        return false;
    }
    return true;
}

// web/src/build_record.rs. The receipt is named for the staged directory's identity.
// Renaming the directory makes its record discoverable without serving the record.
struct site_record {
    struct slice path;
    struct file_information file;
    struct web_asset_stamp site;
    struct json files, receipt;
};

struct verified_file {
    struct slice path;
    struct file_information info;
};
LIST(verified_files, struct verified_file);

static struct slice web_digest(struct slice bytes) {
    struct u8_x32 digest = sha256(bytes);
    return hex_text(digest.at, sizeof digest.at);
}

static void add_input(struct sha256 *hash, struct slice bytes) {
    uint64_t length = bytes.length;
    char little[8];
    for (uint32_t i = 0; i < 8; ++i)
        little[i] = (char)(length >> (8 * i));
    sha256_add(hash, (struct slice){little, sizeof little});
    sha256_add(hash, bytes);
}

// web/src/lib.rs. Hash source and asset bytes before the plan and publication options.
struct slice web_publication_key(const struct web_recording *recording) {
    if (recording->key.length)
        return recording->key;
    struct sha256 hash = sha256_start();
    sha256_add(&hash, TEXT("exact-static-web-v1\0"));
    EACH (input, recording->inputs) {
        add_input(&hash, input->key);
        add_input(&hash, input->value);
    }
    if (recording->assets)
        web_assets_fingerprint(&hash, recording->assets, &recording->inputs);
    if (recording->app_data_wasm_sha256.length) {
        sha256_add(&hash, TEXT("exact-app-data-wasm\0"));
        sha256_add(&hash, recording->app_data_wasm_sha256);
    }
    if (recording->encoded_plan.length)
        sha256_add(&hash, recording->encoded_plan);
    sha256_add(&hash, recording->development ? TEXT("\x01") : TEXT("\0"));
    if (recording->session_selection)
        sha256_add(&hash, TEXT("exact-session-selection\0"));
    if (!recording->fragment.length) {
        if (recording->delivery_canonical.length) {
            sha256_add(&hash, TEXT("exact-delivery.json\0"));
            add_input(&hash, recording->delivery_canonical);
        }
        if (recording->agent_manifest)
            sha256_add(&hash, TEXT("exact-agent-manifest\0"));
    }
    if (recording->fragment.length)
        sha256_add(&hash, recording->fragment);
    struct u8_x32 digest = sha256_finish(&hash);
    return hex_text(digest.at, sizeof digest.at);
}

// web/src/build_entry.rs. The operation names the caller's paths, even on refusal.
struct json web_build_receipt(struct slice contract, struct slice out, const struct web_recording *recording,
                              int64_t started) {
    struct slice_option parent = path_parent(contract);
    struct slice app = parent.some && parent.value.length ? parent.value : TEXT(".");
    struct json input = OBJECT({TEXT("app"), json_text(app)}, {TEXT("out"), json_text(out)},
                               {TEXT("dev"), json_bool(recording && recording->development)},
                               {TEXT("fragment"), recording && recording->fragment.length
                                                       ? json_text(recording->fragment) : json_null()},
                               {TEXT("inputs_sha256"), recording ? json_text(web_publication_key(recording))
                                                                : json_null()});
    if (recording && recording->app_data_wasm_sha256.length)
        json_set(&input, TEXT("app_data_wasm_sha256"), json_text(recording->app_data_wasm_sha256));
    struct slice_list argv = TEXTS(TEXT("build"), app, TEXT("--out"), out, TEXT("--json"));
    return OBJECT({TEXT("tool"), json_text(TEXT("exact-static-web"))},
                  {TEXT("version"), json_text(TEXT("0.1.0"))}, {TEXT("argv"), json_texts(argv)},
                  {TEXT("input"), input}, {TEXT("elapsed_ms"), json_i64((clock_monotonic() - started) / 1000000)});
}

static struct slice record_name(struct web_asset_stamp stamp) {
    return format(".exact-build-{:x}-{:x}-{:x}-{:x}.json", stamp.device, stamp.node,
                  (uint64_t)stamp.seconds, (uint64_t)stamp.nanos);
}

static bool same_file(struct file_information a, struct file_information b) {
    return a.kind == b.kind && a.device == b.device && a.node == b.node
           && a.modified == b.modified && a.changed == b.changed && a.size == b.size;
}

static bool same_site(struct web_asset_stamp a, struct web_asset_stamp b) {
    return a.is_dir && b.is_dir && a.device == b.device && a.node == b.node
           && a.seconds == b.seconds && a.nanos == b.nanos;
}

static bool read_regular(struct slice path, struct slice *bytes, struct file_information *info,
                         struct file_error *io) {
    TRY(file_link_status(path, info, io));
    if (info->kind != FILE_REGULAR) {
        *io = file_error_other(TEXT("expected a regular file"));
        return false;
    }
    if (info->size > UINT32_MAX) {
        *io = file_error_other(TEXT("file is larger than a web artifact"));
        return false;
    }
    int32_t fd;
    TRY(file_open(path, (struct file_options){.read = true, .no_follow = true}, &fd, io));
    struct u8_list data;
    struct file_information opened, after;
    bool ok = file_status_of(fd, &opened, io) && same_file(*info, opened)
              && file_read_from(fd, &data, io) && file_status_of(fd, &after, io)
              && same_file(*info, after);
    file_close(fd);
    if (!ok) {
        if (!io->text.length)
            *io = file_error_other(TEXT("file changed while reading"));
        return false;
    }
    *bytes = text_of_bytes(data);
    return true;
}

static bool digest_matches(struct slice path, struct slice digest, struct file_information *info) {
    // Release each old artifact before reading the next one, even in the compiler arena.
    struct arena scratch = {};
    arena_open(&scratch);
    struct slice bytes;
    struct file_error io = {};
    bool same = read_regular(path, &bytes, info, &io) && slice_equal(digest, web_digest(bytes));
    arena_close(&scratch);
    arena_free(&scratch);
    return same;
}

static bool real_directory(struct slice path, bool create, bool *present, struct file_error *io) {
    struct file_information info;
    if (!file_link_status(path, &info, io)) {
        if (io->kind != FILE_NOT_FOUND)
            return false;
        if (!create) {
            *present = false;
            return true;
        }
        if (!directory_make(path, io) && io->kind != FILE_ALREADY_EXISTS)
            return false;
        TRY(file_link_status(path, &info, io));
    }
    *present = info.kind == FILE_DIRECTORY;
    if (!*present)
        *io = file_error_other(format("expected a directory without links at {}", path));
    return *present;
}

static bool metadata_directory(struct slice parent, struct slice subdir, bool create, struct slice *out,
                               struct file_error *io) {
    struct slice exact = path_join(parent, TEXT(".exact"));
    struct slice path = path_join(exact, subdir);
    bool present;
    TRY(real_directory(exact, create, &present, io));
    if (present)
        TRY(real_directory(path, create, &present, io));
    *out = present ? path : (struct slice){};
    return true;
}

static bool latest_record(struct slice parent, struct web_asset_stamp site, struct slice *out,
                          struct file_error *io) {
    struct slice records;
    TRY(metadata_directory(parent, TEXT("web-builds"), false, &records, io));
    struct slice prefix = format(".exact-build-{:x}-{:x}-", site.device, site.node);
    struct slice newest = {};
    struct slice roots[] = {records, parent};
    for (size_t i = 0; i < 2; ++i) {
        if (!roots[i].length)
            continue;
        struct directory_entry_list entries;
        TRY(directory_entries(roots[i], &entries, io));
        EACH (entry, entries) {
            if (slice_starts(entry->name, prefix) && slice_order(&entry->name, &newest) > 0) {
                newest = entry->name;
                *out = entry->path;
            }
        }
    }
    return true;
}

static bool read_record(struct slice path, struct slice name, struct slice app, struct site_record *record,
                        const struct slice *toolchain, struct slice *error) {
    struct file_error io = {};
    struct slice bytes;
    if (!read_regular(path, &bytes, &record->file, &io)) {
        *error = io.kind == FILE_NOT_FOUND
                     ? TEXT("The output has no build record, or files were added or removed since the build")
                     : format("Cannot read the build record: {}", io.text);
        return false;
    }
    struct json receipt;
    struct web_asset_stamp stamp = {};
    TRY(web_read_build_record(bytes, &receipt, &stamp, error));
    if (toolchain && !slice_equal(json_member(&receipt, TEXT("toolchain")).string, *toolchain)) {
        *error = TEXT("The build record belongs to a different toolchain revision");
        return false;
    }
    struct slice owner = json_member(&receipt, TEXT("app")).string;
    if (!slice_equal(owner, web_digest(app)) && !path_same(owner, app)) {
        *error = TEXT("The build record belongs to a different app");
        return false;
    }
    struct json build = json_member(&receipt, TEXT("build"));
    struct slice_option target = path_file_name(json_member(&build, TEXT("target")).string);
    struct slice_option filename = path_file_name(path);
    if (!target.some || !slice_equal(target.value, name) || !filename.some
        || !slice_equal(filename.value, record_name(stamp))
        || stamp.device != record->site.device || stamp.node != record->site.node) {
        *error = TEXT("The build record belongs to a different output directory");
        return false;
    }
    record->path = path;
    record->receipt = receipt;
    record->files = json_member(&receipt, TEXT("files"));
    return true;
}

static bool published_contents(struct slice directory, struct slice prefix, const struct site_record *record,
                               struct verified_files *verified, struct slice *error) {
    struct file_error io = {};
    struct directory_entry_list entries;
    struct web_asset_stamp before, after;
    if (!web_asset_stamp_read(directory, false, &before, &io) || !before.is_dir
        || (!prefix.length && !same_site(before, record->site))) {
        *error = TEXT("The output changed during publication");
        return false;
    }
    if (!directory_entries(directory, &entries, &io)) {
        *error = format("Cannot read the output: {}", io.text);
        return false;
    }
    EACH (entry, entries) {
        struct slice name = format("{}{}", prefix, entry->name);
        if (entry->kind == FILE_DIRECTORY) {
            TRY(published_contents(entry->path, format("{}/", name), record, verified, error));
            continue;
        }
        struct json digest = json_member(&record->files, name);
        struct file_information info;
        if (entry->kind != FILE_REGULAR || digest.kind != JSON_STRING
            || !digest_matches(entry->path, digest.string, &info)) {
            *error = record->path.length
                         ? format("The last build did not write {} as it is now. "
                                  "Move that file elsewhere and build again", name)
                         : format("The output holds {} but has no record", name);
            return false;
        }
        if (verified)
            PUSH(verified, {entry->path, info});
    }
    if (!web_asset_stamp_read(directory, false, &after, &io) || !same_site(before, after)) {
        *error = TEXT("The output changed during publication");
        return false;
    }
    if (verified)
        PUSH(verified, {directory, {.kind = FILE_DIRECTORY, .device = after.device, .node = after.node}});
    return true;
}

// The old site was under user control. Remove only verified entries in postorder.
// A new file in the backup prevents rmdir and remains there.
static void remove_verified(struct verified_files verified) {
    EACH (entry, verified) {
        struct file_information current;
        if (!file_link_status(entry->path, &current, nullptr))
            continue;
        if (entry->info.kind == FILE_DIRECTORY) {
            if (current.kind == FILE_DIRECTORY && current.device == entry->info.device
                && current.node == entry->info.node)
                directory_remove(entry->path, nullptr);
        } else if (same_file(entry->info, current))
            file_remove(entry->path, nullptr);
    }
}

static bool check_replaceable(struct slice out, struct slice parent, struct slice name, struct slice app,
                              struct site_record *record, struct slice *error) {
    struct file_information info;
    struct file_error io = {};
    if (!file_link_status(out, &info, &io)) {
        if (io.kind == FILE_NOT_FOUND)
            return true;
        *error = io.text;
        return false;
    }
    if (info.kind == FILE_LINK) {
        *error = TEXT("The output is a symbolic link");
        return false;
    }
    if (!web_asset_stamp_read(out, false, &record->site, &io) || !record->site.is_dir) {
        *error = TEXT("The output has no build record");
        return false;
    }
    struct slice path = {};
    if (!latest_record(parent, record->site, &path, &io)) {
        *error = format("Cannot read the build record: {}", io.text);
        return false;
    }
    if (path.length)
        TRY(read_record(path, name, app, record, nullptr, error));
    TRY(published_contents(out, (struct slice){}, record, nullptr, error));
    if (!path.length) {
        *error = TEXT("The output has no build record, or files were added or removed since the build");
        return false;
    }
    return true;
}

static bool ensure_ignore(struct slice directory, struct file_error *io) {
    if (write_artifact(directory, TEXT(".gitignore"), TEXT("*\n"), io))
        return true;
    struct file_information info;
    return io->kind == FILE_ALREADY_EXISTS
           && file_link_status(path_join(directory, TEXT(".gitignore")), &info, io)
           && info.kind == FILE_REGULAR;
}

// A comparison refers to the exact directory stamp. Only replacement may
// recover the latest receipt and then verify the published files individually.
static bool read_baseline(struct slice app, const struct web_recording *recording,
                          struct json *receipt, struct slice *error) {
    struct slice site;
    struct site_record record = {};
    if (!path_canonical(recording->previous.value, &site, nullptr)
        || !web_asset_stamp_read(site, true, &record.site, nullptr) || !record.site.is_dir) {
        *error = TEXT("The output has no build record");
        return false;
    }
    struct slice_option parent = path_parent(site), name = path_file_name(site);
    struct slice folder;
    struct file_error io = {};
    if (!parent.some || !name.some || !metadata_directory(parent.value, TEXT("web-builds"), false, &folder, &io)
        || !folder.length) {
        *error = io.text.length ? format("Cannot read the build record: {}", io.text)
                                : TEXT("The output has no build record, or files were added or removed since the build");
        return false;
    }
    struct slice path = path_join(folder, record_name(record.site));
    TRY(read_record(path, name.value, app, &record, &recording->toolchain, error));
    *receipt = record.receipt;
    return true;
}

static void previous_finding(const struct web_recording *recording, struct slice message, struct slice fix) {
    if (!recording->findings)
        return;
    bool continuity = fix.length != 0;
    struct json host = json_null();
    if (continuity)
        host = OBJECT({TEXT("host"), json_text(TEXT("web"))},
                      {TEXT("fact"), json_text(TEXT("This emitter supports static elements, declared URL/resource "
                                                   "snapshots, document links, scalar action parameters, text "
                                                   "input and declared asynchronous list resources."))});
    else
        fix = TEXT("Bake the original app to a fresh output directory");
    struct json command = OBJECT({TEXT("kind"), json_text(TEXT("command"))},
                                 {TEXT("argv"), json_texts(TEXTS(TEXT("exact"), TEXT("--static-web"),
                                                               TEXT("build"), TEXT("APP"), TEXT("--out"),
                                                               continuity ? TEXT("DIRECTORY") : TEXT("DIR")))});
    struct json hint = OBJECT({TEXT("title"), json_text(fix)}, {TEXT("applicability"), json_text(TEXT("none"))},
                              {TEXT("action"), command});
    struct json empty = json_array((struct json_list){});
    struct json diagnostic = OBJECT(
        {TEXT("id"), json_text(continuity ? TEXT("web.url-continuity") : TEXT("session.why-unanswered"))},
        {TEXT("class"), json_text(TEXT("finding"))}, {TEXT("severity"), json_text(TEXT("error"))},
        {TEXT("message"), json_text(message)}, {TEXT("range"), json_null()},
        {TEXT("lost"), json_text(continuity ? TEXT("No site is published.") : TEXT("No build record was read."))},
        {TEXT("expected"), json_null()}, {TEXT("actual"), json_null()}, {TEXT("related"), empty},
        {TEXT("host_fact"), host}, {TEXT("fixes"), JSON_LIST(hint)}, {TEXT("consequences"), empty},
        {TEXT("doc"), json_text(continuity ? TEXT("web/REFERENCE.md#refusals")
                                            : TEXT("diag/REFERENCE.md#session.why-unanswered"))});
    PUSH(recording->findings, diagnostic);
}

static struct slice_list path_parts(struct slice url) {
    struct slice path, query;
    if (!slice_split_once(url, TEXT("?"), &path, &query))
        path = url;
    if (slice_is(path, "/"))
        return (struct slice_list){};
    return slice_split(slice_trim_start_of(path, TEXT("/")), TEXT("/"));
}

static bool redirected(const struct plan *plan, struct slice url) {
    if (!plan || !plan->redirects.count)
        return false;
    struct slice_list parts = path_parts(url);
    EACH (redirect, plan->redirects) {
        struct slice_list pattern = path_parts(url_canonical(plan_str(plan, redirect->from_pattern)));
        if (parts.count != pattern.count)
            continue;
        bool matches = true;
        for (uint32_t i = 0; i < parts.count; ++i)
            matches &= slice_starts(pattern.at[i], TEXT(":")) ? parts.at[i].length != 0
                                                             : slice_equal(pattern.at[i], parts.at[i]);
        if (matches)
            return true;
    }
    return false;
}

// web/src/static_pages.rs. A declared literal route can take over a formerly enumerated URL.
static bool continuity(const struct web_recording *recording, const struct json *baseline, struct slice *error) {
    struct json urls = json_member(baseline, TEXT("enumerated_urls"));
    if (urls.kind != JSON_ARRAY || !urls.array.count)
        return true;
    struct slice_set current = {};
    EACH (url, recording->enumerated_urls)
        slice_set_add(&current, *url);
    const struct plan *plan = recording->plan;
    struct slice fallback = {};
    if (plan) {
        EACH (route, plan->routes) {
            struct slice pattern = plan_str(plan, route->pattern);
            if (route->notfound || slice_contains(pattern, TEXT(":")))
                continue;
            if (!fallback.length)
                fallback = plan_str(plan, route->name);
            slice_set_add(&current, url_canonical(pattern));
        }
    }
    uint32_t count = 0;
    struct slice first = {};
    EACH (old, urls.array) {
        struct slice url = url_canonical(old->string);
        if (slice_set_has(current, url) || redirected(plan, url))
            continue;
        if (!count)
            first = url;
        ++count;
    }
    if (!count)
        return true;
    struct slice list = count == 1 ? format("`{}`", first) : format("`{}` (and {} more)", first, count - 1);
    *error = format("Previously published static URL {} was removed without a redirect", list);
    struct slice fix = format("Restore the removed entry or declare `redirect \"{}\" -> {}` in `routes`",
                              first, fallback.length ? fallback : TEXT("home"));
    previous_finding(recording, *error, fix);
    return false;
}

static struct json input_digests(const struct web_recording *recording, struct slice_slice_map *sources) {
    struct json inputs = json_object();
    EACH (input, recording->inputs) {
        struct slice digest = web_digest(input->value);
        json_set(&inputs, input->key, json_text(digest));
        if (text_is_utf8(input->value))
            slice_slice_map_put(sources, digest, input->value);
    }
    if (recording->assets) {
        EACH (asset, *recording->assets)
            if (!json_get(&inputs, asset->key))
                json_set(&inputs, asset->key, json_text(asset->value.digest));
    }
    return inputs;
}

static void keep_sources(struct slice app, struct slice_slice_map sources) {
    struct file_error ignored;
    struct slice folder;
    if (!sources.count || !metadata_directory(app, TEXT("web-sources"), true, &folder, &ignored)
        || !ensure_ignore(folder, &ignored))
        return;
    EACH (source, sources)
        write_artifact(folder, source->key, source->value, &ignored);
}

// session/host/src/build.rs. A splice starts and ends on UTF-8 boundaries,
// measured in one-based lines and byte columns of the previous source.
static bool continuation(struct slice text, uint32_t i) {
    return i < text.length && ((uint8_t)text.at[i] & 0xc0) == 0x80;
}

static struct json splice_range(struct slice before, struct slice after) {
    uint32_t left = 0;
    while (left < before.length && left < after.length && before.at[left] == after.at[left])
        ++left;
    while (left && (continuation(before, left) || continuation(after, left)))
        --left;
    uint32_t right = before.length, end = after.length;
    while (right > left && end > left && before.at[right - 1] == after.at[end - 1]) {
        --right;
        --end;
    }
    while (continuation(before, right))
        ++right;
    uint32_t line = 1, column = 1, i = 0;
    struct json_list range = {};
    for (int side = 0; side < 2; ++side) {
        while (i < (side ? right : left)) {
            if (before.at[i++] == '\n') {
                ++line;
                column = 1;
            } else {
                ++column;
            }
        }
        PUSH(&range, json_u64(line));
        PUSH(&range, json_u64(column));
    }
    return json_array(range);
}

static struct json old_range(struct slice folder, const struct json *old, const struct json *now,
                             struct slice_slice_map sources) {
    if (!folder.length || !old || old->string.length != 64)
        return json_null();
    for (uint32_t i = 0; i < 64; ++i)
        if (!is_ascii_hex((uint8_t)old->string.at[i]))
            return json_null();
    struct slice empty = {};
    const struct slice *after = now ? slice_slice_map_get(sources, now->string) : &empty;
    if (!after)
        return json_null();
    struct file_information info;
    struct file_error ignored = {};
    struct slice before;
    if (!read_regular(path_join(folder, old->string), &before, &info, &ignored) || !text_is_utf8(before)
        || !slice_equal(web_digest(before), old->string) || slice_equal(before, *after))
        return json_null();
    return splice_range(before, *after);
}

static struct json changes(struct slice app, const struct json *baseline, const struct json *inputs,
                           struct slice_slice_map sources, struct slice wasm) {
    struct json_list changed = {};
    if (baseline->kind != JSON_OBJECT)
        return json_array(changed);
    struct json old = json_member(baseline, TEXT("input_digests"));
    struct slice_set files = {};
    if (old.kind == JSON_OBJECT)
        EACH (item, old.object)
            slice_set_add(&files, item->key);
    EACH (item, inputs->object)
        slice_set_add(&files, item->key);
    struct slice folder = {};
    struct file_error ignored;
    metadata_directory(app, TEXT("web-sources"), false, &folder, &ignored);
    EACH (file, files) {
        const struct json *prior = json_get(&old, *file), *next = json_get(inputs, *file);
        if (prior && next && slice_equal(prior->string, next->string))
            continue;
        struct json range = old_range(folder, prior, next, sources);
        PUSH(&changed, OBJECT({TEXT("file"), json_text(*file)}, {TEXT("range"), range}));
    }
    struct json prior = json_member(baseline, TEXT("app_data_wasm_sha256"));
    if ((prior.kind == JSON_STRING) != (wasm.length != 0)
        || (wasm.length && !slice_equal(prior.string, wasm)))
        PUSH(&changed, OBJECT({TEXT("file"), json_text(TEXT("app_data_wasm_sha256"))},
                              {TEXT("range"), json_null()}));
    return json_array(changed);
}

static bool stage_record(struct slice parent, struct slice name, struct slice app, struct slice stage,
                         const struct web_recording *recording, const struct json *baseline,
                         int64_t started, struct site_record *next,
                         struct file_error *io) {
    struct slice folder;
    TRY(metadata_directory(parent, TEXT("web-builds"), true, &folder, io));
    TRY(ensure_ignore(folder, io));
    TRY(web_asset_stamp_read(stage, false, &next->site, io));
    if (!next->site.is_dir) {
        *io = file_error_other(TEXT("The staging directory was replaced"));
        return false;
    }
    struct web_asset_stamp site = next->site;
    struct slice key = web_publication_key(recording);
    struct slice_slice_map sources = {};
    struct json inputs = input_digests(recording, &sources);
    struct json changed = changes(app, baseline, &inputs, sources, recording->app_data_wasm_sha256);
    struct json prior = json_member(baseline, TEXT("build"));
    keep_sources(app, sources);
    int64_t elapsed = (clock_monotonic() - started) / 1000000;
    struct json step = OBJECT({TEXT("name"), json_text(TEXT("publication"))},
                              {TEXT("status"), json_text(TEXT("rebuilt"))},
                              {TEXT("inputs"), changed},
                              {TEXT("elapsed_ms"), json_i64(elapsed)});
    struct json build = OBJECT({TEXT("target"), json_text(name)}, {TEXT("key"), json_text(key)},
                               {TEXT("previous_key"), json_member(&prior, TEXT("key"))},
                               {TEXT("steps"), JSON_LIST(step)});
    struct json directory = JSON_LIST(json_u64(site.device), json_u64(site.node), json_i64(site.seconds),
                                      json_i64(site.nanos));
    struct json receipt = OBJECT({TEXT("toolchain"), json_text(recording->toolchain)},
                                 {TEXT("app"), json_text(web_digest(app))}, {TEXT("directory"), directory},
                                 {TEXT("build"), build}, {TEXT("input_digests"), inputs},
                                 {TEXT("files"), next->files});
    if (recording->app_data_wasm_sha256.length)
        json_set(&receipt, TEXT("app_data_wasm_sha256"), json_text(recording->app_data_wasm_sha256));
    if (recording->enumerated_urls.count)
        json_set(&receipt, TEXT("enumerated_urls"), json_texts(recording->enumerated_urls));
    struct slice path = path_join(folder, record_name(site));
    struct slice temporary;
    int32_t fd;
    TRY(temporary_file_new((struct temporary_options){.directory = folder}, &temporary, &fd, io));
    struct file_information staged;
    bool ok = file_write_to(fd, json_print(receipt), io) && file_status_of(fd, &staged, io);
    file_close(fd);
    if (!ok || !temporary_persist_new(temporary, path, io)) {
        file_remove(temporary, nullptr);
        return false;
    }
    TRY(file_link_status(path, &next->file, io));
    if (next->file.kind != FILE_REGULAR || staged.node != next->file.node
        || staged.device != next->file.device || staged.size != next->file.size) {
        *io = file_error_other(TEXT("The build record was replaced"));
        return false;
    }
    next->path = path;
    return true;
}

static bool unchanged_record(const struct site_record *record) {
    struct file_information current;
    return record->path.length && file_link_status(record->path, &current, nullptr)
           && same_file(record->file, current);
}

static void discard_record(const struct site_record *record) {
    if (unchanged_record(record))
        file_remove(record->path, nullptr);
}

static bool publish_stage(struct slice stage, struct slice out, struct slice parent,
                          const struct site_record *old, const struct site_record *next, struct slice *error) {
    struct file_error io;
    struct slice backup = {}, kept = {};
    if (old->path.length) {
        struct temporary_options options = {.directory = parent, .prefix = TEXT(".exact-site-")};
        if (!temporary_directory_new(options, &backup, &io)) {
            *error = io.text;
            return false;
        }
        kept = path_join(backup, TEXT("site"));
        if (!temporary_persist_new(out, kept, &io)) {
            directory_remove(backup, nullptr);
            *error = io.text;
            return false;
        }
    }
    // A competing writer can change the output even after the second check.
    // Check the entry we actually moved before committing or removing any of it.
    struct web_asset_stamp now;
    struct verified_files verified = {};
    bool ready = !kept.length || published_contents(kept, (struct slice){}, old, &verified, error);
    if (ready && (!unchanged_record(next) || (kept.length && !unchanged_record(old))
                  || !web_asset_stamp_read(stage, false, &now, &io) || !same_site(now, next->site))) {
        ready = false;
        *error = TEXT("The output changed during publication");
    }
    if (ready && temporary_persist_new(stage, out, &io)) {
        if (kept.length) {
            discard_record(old);
            remove_verified(verified);
            directory_remove(backup, nullptr);
        }
        return true;
    }
    if (ready)
        *error = format("Cannot publish staging directory: {}", io.text);
    if (kept.length) {
        if (temporary_persist_new(kept, out, nullptr))
            directory_remove(backup, nullptr);
        else
            *error = format("{}. The previous site is preserved at {}", *error, kept);
    }
    return false;
}

bool web_publish_recorded(struct slice directory, struct slice_slice_map files,
                          const struct web_recording *recording, struct slice *error) {
    int64_t started = clock_monotonic();
    TRY(check_names(files, error));
    EACH (file, files) {
        if (!text_is_utf8(file->key) || slice_contains(file->key, TEXT("\0"))) {
            *error = TEXT("Invalid output path");
            return false;
        }
    }
    struct slice entry = path_of(path_components(directory));
    struct slice_option name = path_file_name(entry);
    if (!name.some || !text_is_utf8(name.value) || slice_is_ignore_case(name.value, ".exact")) {
        *error = TEXT("Choose a named output directory outside the build metadata");
        return false;
    }
    struct slice app;
    if (!recording || !path_canonical(recording->app, &app, nullptr) || !path_is_directory(app)) {
        *error = TEXT("Cannot resolve the app directory");
        return false;
    }
    struct json baseline = json_null();
    if (recording->previous.some) {
        if (!read_baseline(app, recording, &baseline, error)) {
            previous_finding(recording, *error, (struct slice){});
            return false;
        }
        TRY(continuity(recording, &baseline, error));
    }
    struct slice_option base = path_parent(entry);
    struct slice parent = base.some && base.value.length ? base.value : TEXT(".");
    struct file_error io;
    if (!directory_make_all(parent, &io) || !path_canonical(parent, &parent, &io)) {
        *error = format("Cannot create output parent: {}", io.text);
        return false;
    }
    struct slice out = path_join(parent, name.value);
    struct site_record before = {}, previous = {}, next = {.files = json_object()};
    if (!check_replaceable(out, parent, name.value, app, &before, error)) {
        *error = format("Output already exists; a build cannot erase unrelated files. {}", *error);
        return false;
    }
    struct temporary_options options = {.directory = parent, .prefix = TEXT(".exact-site-")};
    struct slice stage;
    if (!temporary_directory_new(options, &stage, &io)) {
        *error = format("Cannot create staging directory: {}", io.text);
        return false;
    }
    struct web_asset_stamp initial;
    if (!web_asset_stamp_read(stage, false, &initial, &io) || !initial.is_dir) {
        directory_remove(stage, nullptr);
        *error = TEXT("Cannot inspect staging directory");
        return false;
    }
    EACH (file, files) {
        if (!write_artifact(stage, file->key, file->value, &io)) {
            *error = format("Cannot write artifact {}: {}", file->key, io.text);
            goto failed;
        }
        json_set(&next.files, file->key, json_text(web_digest(file->value)));
    }
    if (!check_replaceable(out, parent, name.value, app, &previous, error)) {
        *error = format("Output already exists; a build cannot erase unrelated files. {}", *error);
        goto failed;
    }
    if (!slice_equal(before.path, previous.path)
        || (before.path.length
            && (!same_file(before.file, previous.file) || !same_site(before.site, previous.site)))) {
        *error = TEXT("The output changed during publication");
        goto failed;
    }
    if (!stage_record(parent, name.value, app, stage, recording, &baseline, started, &next, &io)) {
        *error = format("Cannot write the build record: {}", io.text);
        goto failed;
    }
    if (initial.device != next.site.device || initial.node != next.site.node) {
        *error = TEXT("The staging directory was replaced");
        goto failed;
    }
    if (publish_stage(stage, out, parent, &previous, &next, error))
        return true;

failed:
    discard_record(&next);
    struct web_asset_stamp current;
    if (web_asset_stamp_read(stage, false, &current, nullptr) && current.is_dir
        && initial.device == current.device && initial.node == current.node)
        directory_remove_all(stage, nullptr);
    return false;
}
