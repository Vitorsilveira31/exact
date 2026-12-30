// game/fixtures/plant-life/examples/bake_shaders.rs
#ifndef __APPLE__
#define _GNU_SOURCE
#endif
#include "assets.h"
#include <errno.h>
#include <ftw.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static char *join(const char *root, const char *name) {
    char *path;
    if (asprintf(&path, "%s/%s", root, name) < 0)
        stop("Cannot allocate a Plant Life path");
    return path;
}

static bool success(pid_t child) {
    if (child < 0)
        return false;
    int status;
    pid_t done;
    do {
        done = waitpid(child, &status, 0);
    } while (done == -1 && errno == EINTR);
    return done == child && WIFEXITED(status) && !WEXITSTATUS(status);
}

static void generate(const char *fixture, const char *root) {
    char *script = join(fixture, "art/art.mjs");
    char *directory = join(root, "art");
    pid_t child = fork();
    if (!child) {
        execlp("bun", "bun", script, directory, (char *)nullptr);
        _exit(127);
    }
    if (!success(child))
        stop("Cannot generate Plant Life art with Bun");
    free(script);
    free(directory);
}

static int remove_generated(const char *path, const struct stat *st, int type, struct FTW *walk) {
    (void)st;
    (void)type;
    (void)walk;
    return remove(path);
}

static void write_asset(const char *path, struct writer data) {
    char *dir = strdup(path);
    if (!dir)
        stop("Cannot allocate the asset output path");
    for (char *p = dir + 1; *p; ++p) {
        if (*p != '/')
            continue;
        *p = 0;
        if (mkdir(dir, 0777) && errno != EEXIST)
            stop(dir);
        *p = '/';
    }
    free(dir);
    publish(path, data);
}

static void web_file(const char *dir, const char *name, const uint8_t *data, size_t n) {
    char *path = join(dir, name);
    write_asset(path, (struct writer){.data = (uint8_t *)data, .size = n});
    free(path);
}

static void bake(const char *root, const char *path, bool web) {
    struct baked_web site = {};
    struct writer bundle = bake_plant_assets(root, web ? &site : nullptr);
    if (!web) {
        write_asset(path, bundle);
    } else {
        const struct game_asset_family *family = site.family;
        for (size_t i = 0; i < family->record_count; ++i) {
            const struct game_asset_record *r = &family->records[i];
            char name[25];
            snprintf(name, sizeof name, "records/%016" PRIx64, r->digest);
            web_file(path, name, r->bytes, r->len);
        }
        // Plant Life declares only models, so its Facts value encodes an empty sequence.
        const uint8_t facts[4] = {};
        web_file(path, "facts", facts, sizeof facts);
        web_file(path, "catalogue.paths", site.names.data, site.names.size);
        web_file(path, "catalogue", family->catalogue, family->catalogue_len);
        game_assets_drop(site.family);
        free(site.names.data);
    }
    free(bundle.data);
}

int main(int argc, char **argv) {
    bool web = argc == 4 && !strcmp(argv[2], "--web");
    if ((!web && argc != 3) || !*argv[1] || !*argv[argc - 1])
        stop("Usage: bake-assets <repository> <output.assets> | bake-assets <repository> --web <directory>");
    const char *output = argv[argc - 1];
    char *fixture = join(argv[1], "game/fixtures/plant-life");
    char *assets = join(fixture, "assets");
    char *art = join(assets, "art");
    struct stat st;
    if (!stat(art, &st) && S_ISDIR(st.st_mode)) {
        bake(assets, output, web);
    } else {
        const char *tmp = getenv("TMPDIR");
        char *root = join(tmp && *tmp ? tmp : "/tmp", "exact-plant-life-XXXXXX");
        if (!mkdtemp(root))
            stop("Cannot create a temporary directory for Plant Life");
        // The parent owns the temporary tree even if a reader refuses a file and exits.
        pid_t worker = fork();
        if (!worker) {
            generate(fixture, root);
            bake(root, output, web);
            _exit(0);
        }
        bool written = success(worker);
        if (nftw(root, remove_generated, 8, FTW_DEPTH | FTW_PHYS))
            stop("Cannot remove temporary Plant Life assets");
        free(root);
        if (!written)
            return EXIT_FAILURE;
    }
    free(art);
    free(assets);
    free(fixture);
    return EXIT_SUCCESS;
}
