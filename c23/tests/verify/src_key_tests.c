#include "../../compiler/selection/session-startup.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct src_key_reads {
    uint32_t entries;
    uint32_t nodes;
    uint32_t image_boxes;
};

static bool src_key_write_fixture(const char *contents, char **root, struct slice *app) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/private/var/folders/lv/yb0mhhc97tscxysvkpf58r580000gn/T/opencode";
    struct slice pattern = format("{}/exact-verify-key-XXXXXX", slice_of(tmp));
    *root = mkdtemp((char *)pattern.at);
    if (!*root)
        return false;

    *app = slice_of(*root);
    struct slice path = path_join(*app, TEXT("app.contract"));
    FILE *file = fopen(slice_c(path), "wb");
    if (!file) {
        rmdir(*root);
        return false;
    }
    size_t length = strlen(contents);
    bool ok = fwrite(contents, 1, length, file) == length;
    ok = fclose(file) == 0 && ok;
    if (!ok) {
        unlink(slice_c(path));
        rmdir(*root);
        return false;
    }
    return true;
}

static void src_key_close_fixture(char *root) {
    struct slice path = path_join(slice_of(root), TEXT("app.contract"));
    unlink(slice_c(path));
    rmdir(root);
}

static bool src_key_open(struct slice app, const char *url,
                         struct core_engine_core_engine **engine) {
    struct slice error = {};
    if (!session_startup_create(&app, engine, &error))
        return false;
    struct slice opened = {};
    struct model_refusal refusal = {};
    return core_engine_core_engine_open(*engine, slice_of(url), &opened, &refusal);
}

static bool src_key_observe(struct core_engine_core_engine *engine,
                            struct verify_observed *observed) {
    struct verify_world world = {};
    struct verify_release released = {};
    return verify_key_observe(engine, engine->plan, engine->url, &world, &released, observed);
}

static bool src_key_control(const struct verify_observed *observed, uint32_t index,
                            const char *role, const char *name) {
    return index < observed->controls.count
           && slice_is(observed->controls.at[index].role, role)
           && slice_is(observed->controls.at[index].name, name);
}

static bool src_key_image_fixture(void) {
    static const char source[] =
        "routes nav:\n"
        "  home \"/\"\n"
        "  details \"/details\"\n"
        "\n"
        "component App:\n"
        "  state count = 0\n"
        "  action increment:\n"
        "    count = count + 1\n"
        "  view:\n"
        "    column:\n"
        "      image \"symbol:home\" width=24 height=16 aria-label=\"Station\"\n"
        "      button press=increment testId=\"increment\":\n"
        "        text \"Increment\"\n"
        "      input type=\"file\" aria-label=\"Photo\" testId=\"photo\"\n"
        "      input type=\"file\" aria-label=\"Album\" role=\"link\" testId=\"album\"\n"
        "      text `${count}`\n"
        "      if count > 0:\n"
        "        view width=40 height=20 background-color=\"-exact-fill\"\n";
    char *root = nullptr;
    struct slice app = {};
    struct core_engine_core_engine *engine = nullptr;
    if (!src_key_write_fixture(source, &root, &app))
        return false;
    bool ok = src_key_open(app, "/", &engine);
    if (ok) {
        struct verify_observed observed = {};
        ok = src_key_observe(engine, &observed) && observed.controls.count == 3
             && src_key_control(&observed, 0, "button", "Increment")
             && src_key_control(&observed, 1, "button", "Photo")
             && src_key_control(&observed, 2, "link", "Album")
             && observed.presses.count == observed.controls.count
             && slice_contains(observed.key_text, TEXT("Some(\"Station\")"))
             && slice_contains(observed.key_text, TEXT("image box "));
        if (ok) {
            bool box = false;
            for (uint32_t i = 0; i < observed.key_text.length;) {
                uint32_t end = i;
                while (end < observed.key_text.length && observed.key_text.at[end] != '\n')
                    end++;
                struct slice line = slice_range(observed.key_text, i, end);
                if (slice_starts(line, TEXT("image box ")) && slice_ends(line, TEXT(" 24 16"))) {
                    box = true;
                    break;
                }
                i = end + (end < observed.key_text.length);
            }
            ok = box;
        }
    }
    src_key_close_fixture(root);
    return ok;
}

static bool src_key_date_fixture(void) {
    static const char source[] =
        "component App:\n"
        "  state label = \"\"\n"
        "  view:\n"
        "    column:\n"
        "      input type=\"date\" aria-label=\"Birthday\" aria-busy=true\n"
        "      input type=\"time\" aria-label=\"Alarm\"\n"
        "      input type=\"datetime-local\" aria-label=\"Meeting\"\n"
        "      input type=\"date\" aria-label=\"Start\" role=\"button\"\n"
        "      input type=\"time\" aria-label=label\n"
        "      input type=\"file\" aria-label=\"Photo\" role=\"none\"\n";
    static const char *const roles[] = {"date", "time", "datetimelocal",
                                        "button", "time", "none"};
    static const char *const names[] = {"Birthday", "Alarm", "Meeting", "Start", "", "Photo"};
    char *root = nullptr;
    struct slice app = {};
    struct core_engine_core_engine *engine = nullptr;
    if (!src_key_write_fixture(source, &root, &app))
        return false;
    bool ok = src_key_open(app, "/", &engine);
    if (ok) {
        struct verify_observed observed = {};
        ok = src_key_observe(engine, &observed) && observed.controls.count == 6;
        for (uint32_t i = 0; ok && i < 6; i++)
            ok = src_key_control(&observed, i, roles[i], names[i]);
    }
    src_key_close_fixture(root);
    return ok;
}

static struct src_key_reads src_key_projection_double(const struct snapshot_snapshot *scene,
                                                       const struct u32_list *images,
                                                       bool revisit) {
    struct src_key_reads reads = {
        .entries = snapshot_snapshot_entries(scene).count,
    };
    struct u32_list order = snapshot_snapshot_all_reading_order(scene);
    for (uint32_t i = 0; i < order.count; i++) {
        const struct scene_item *item = snapshot_snapshot_item(scene, order.at[i]);
        if (!item)
            continue;
        reads.nodes++;
        if (verify_key_image_node(images, order.at[i]))
            reads.image_boxes++;
    }
    if (revisit && order.count)
        reads.nodes++;
    return reads;
}

static struct src_key_reads src_key_count_observed(const struct verify_observed *observed) {
    struct src_key_reads reads = {};
    uint32_t start = 0;
    while (start < observed->key_text.length) {
        uint32_t end = start;
        while (end < observed->key_text.length && observed->key_text.at[end] != '\n')
            end++;
        struct slice line = slice_range(observed->key_text, start, end);
        reads.entries += slice_starts(line, TEXT("entry "));
        reads.nodes += slice_starts(line, TEXT("node "));
        reads.image_boxes += slice_starts(line, TEXT("image box "));
        start = end + (end < observed->key_text.length);
    }
    return reads;
}

static bool src_key_reads_match(struct src_key_reads expected, struct src_key_reads actual) {
    return expected.entries == actual.entries && expected.nodes == actual.nodes
           && expected.image_boxes == actual.image_boxes;
}

static bool src_key_scene_read_case(const char *row, uint32_t count, const char *url,
                                    bool image, bool *seed_refused) {
    struct builder values = {};
    for (uint32_t i = 0; i < count; i++) {
        if (i)
            put_byte(&values, ',');
        put_format(&values, "{}", (uint64_t)i);
    }
    struct builder source = {};
    put(&source, TEXT("routes nav:\n  home \"/\"\n  details \"/details\"\n\n"
                      "component App:\n  view:\n    column:\n      for i in ["));
    put(&source, built(&values));
    put(&source, TEXT("] key=i:\n        "));
    put(&source, slice_of(row));
    put_byte(&source, '\n');

    char *root = nullptr;
    struct slice app = {};
    struct core_engine_core_engine *engine = nullptr;
    if (!src_key_write_fixture(slice_c(built(&source)), &root, &app))
        return false;

    struct slice error = {};
    bool ok = session_startup_create(&app, &engine, &error);
    if (ok) {
        struct slice opened = {};
        struct model_refusal refusal = {};
        ok = core_engine_core_engine_open(engine, TEXT("/"), &opened, &refusal);
        if (ok && strcmp(url, "/")) {
            opened = (struct slice){};
            refusal = (struct model_refusal){};
            ok = core_engine_core_engine_open(engine, slice_of(url), &opened, &refusal);
        }
    }
    if (ok) {
        struct snapshot_snapshot scene = {};
        struct slice error = {};
        ok = dev_read_scene_raw(engine, &scene, &error);
        if (ok) {
            struct u32_list images = verify_engine_image_nodes(engine);
            struct src_key_reads expected = src_key_projection_double(&scene, &images, false);
            ok = expected.entries == (strcmp(url, "/") ? 2u : 1u)
                 && expected.nodes == count + 1
                 && expected.image_boxes == (image ? count : 0u);
            struct verify_observed observed = {};
            ok = ok && src_key_observe(engine, &observed)
                 && src_key_reads_match(expected, src_key_count_observed(&observed));
            if (ok) {
                struct src_key_reads seeded = src_key_projection_double(&scene, &images, true);
                *seed_refused = !src_key_reads_match(seeded, src_key_count_observed(&observed))
                                && seeded.nodes == expected.nodes + 1;
            }
        }
    }
    src_key_close_fixture(root);
    return ok;
}

bool verify_test_src_key_tests(void) {
    struct arena *arena = arena_begin();
    bool ok = src_key_image_fixture() && src_key_date_fixture();
    uint32_t seeded_refusals = 0;
    static const char *const rows[] = {
        "text `${i}`",
        "image \"symbol:home\" width=24 height=16 aria-label=`Station ${i}`",
    };
    for (uint32_t row = 0; ok && row < 2; row++)
        for (uint32_t count_index = 0; ok && count_index < 2; count_index++)
            for (uint32_t url_index = 0; ok && url_index < 2; url_index++) {
                bool seeded = false;
                uint32_t count = count_index ? 64 : 1;
                const char *url = url_index ? "/details" : "/";
                ok = src_key_scene_read_case(rows[row], count, url, row != 0, &seeded);
                seeded_refusals += seeded;
            }
    ok = ok && seeded_refusals == 8;
    arena_end(arena);
    return ok;
}
