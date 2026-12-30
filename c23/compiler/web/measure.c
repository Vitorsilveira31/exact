// web/src/output_measure.rs and output.rs
#include "measure.h"
#include "../base/outside.h"
#include <stdatomic.h>
#ifndef _WIN32
#include <pthread.h>
#include <unistd.h>
#endif

struct web_blob {
    struct slice bytes;
    struct slice digest;
    size_t compressed;
    bool ok;
};
LIST(web_blobs, struct web_blob);

struct web_batch {
    struct web_blobs blobs;
    atomic_size_t next;
};

static int largest_first(const void *left, const void *right) {
    const struct web_blob *a = left, *b = right;
    return (a->bytes.length < b->bytes.length) - (a->bytes.length > b->bytes.length);
}

static void *measure_batch(void *raw) {
    struct web_batch *batch = raw;
    for (;;) {
        size_t i = atomic_fetch_add_explicit(&batch->next, 1, memory_order_relaxed);
        if (i >= batch->blobs.count)
            return nullptr;
        struct web_blob *blob = &batch->blobs.at[i];
        blob->ok = web_brotli_size(blob->bytes, 11, &blob->compressed);
    }
}

static struct slice digest_of(struct slice bytes) {
    struct u8_x32 digest = sha256(bytes);
    return hex_text(digest.at, sizeof digest.at);
}

static bool compressed_sizes(struct slice_slice_map files, struct slice_u32_map *by_file,
                             struct web_blobs *blobs, struct slice *error) {
    struct slice_u32_map by_digest = {};
    struct slice_list digests = {};
    EACH (file, files) {
        struct slice digest = digest_of(file->value);
        PUSH(&digests, digest);
        if (!slice_u32_map_has(by_digest, digest)) {
            slice_u32_map_put(&by_digest, digest, blobs->count);
            PUSH(blobs, {.bytes = file->value, .digest = digest});
        }
    }
    if (!blobs->count)
        return true;
    sort(blobs->at, blobs->count, sizeof *blobs->at, largest_first);
    struct web_batch batch = {.blobs = *blobs};
    // Workers read immutable slices and count the compressed stream in Brotli's own buffers.
#ifndef _WIN32
    pthread_t workers[7];
    size_t started = 0;
    long cpus = sysconf(_SC_NPROCESSORS_ONLN);
    while (started < 7 && started + 1 < blobs->count && (long)started + 1 < cpus) {
        if (pthread_create(&workers[started], nullptr, measure_batch, &batch) != 0)
            break;
        started++;
    }
#endif
    measure_batch(&batch);
#ifndef _WIN32
    for (size_t i = 0; i < started; i++)
        pthread_join(workers[i], nullptr);
#endif
    EACH (blob, *blobs) {
        if (!blob->ok) {
            *error = TEXT("Cannot measure Brotli output");
            return false;
        }
        slice_u32_map_put(&by_digest, blob->digest, (uint32_t)(blob - blobs->at));
    }
    for (uint32_t i = 0; i < files.count; i++)
        slice_u32_map_put(by_file, files.at[i].key, *slice_u32_map_get(by_digest, digests.at[i]));
    return true;
}

bool web_measure(struct slice_slice_map files, struct slice_u32_map statuses, bool compress,
                 struct json *result, struct slice *error) {
    struct slice_u32_map by_file = {};
    struct web_blobs blobs = {};
    if (compress)
        TRY(compressed_sizes(files, &by_file, &blobs, error));
    struct json_list rows = {};
    const struct slice_slice_map_entry *largest = nullptr;
    EACH (file, files) {
        struct json row = OBJECT({TEXT("file"), json_text(file->key)},
                                 {TEXT("raw"), json_u64(file->value.length)});
        if (compress) {
            uint32_t index = *slice_u32_map_get(by_file, file->key);
            json_set(&row, TEXT("brotli"), json_u64(blobs.at[index].compressed));
        }
        if (slice_ends(file->key, TEXT(".html")) &&
            (!largest || largest->value.length <= file->value.length))
            largest = file;
        PUSH(&rows, row);
    }
    *result = OBJECT({TEXT("files"), json_array(rows)});
    if (statuses.count) {
        struct json codes = json_object();
        EACH (entry, statuses)
            json_set(&codes, entry->key, json_u64(entry->value));
        json_set(result, TEXT("statuses"), codes);
    }
    size_t size;
    if (largest && web_brotli_size(largest->value, 5, &size)) {
        struct json page = OBJECT({TEXT("file"), json_text(largest->key)},
                                  {TEXT("raw"), json_u64(largest->value.length)},
                                  {TEXT("compressed"), json_u64(size)});
        json_set(result, TEXT("largest_page"), page);
    }
    return true;
}
