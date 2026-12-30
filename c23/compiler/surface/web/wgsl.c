// gpu/device/src/types.rs and game/fixtures/{vector-swarm,plant-life}/src
#include "../bake/plant.h"
#include "../plant-life/shader-words.h"
#include <stdlib.h>
#include <string.h>

// WebGPU receives WGSL. Retain the full selection key so a different permutation
// of the same shader cannot silently bind the wrong program.
static void shader(struct writer *out, const char *name, char *source, const uint32_t *words, size_t count) {
    if (!source || !*source || strlen(source) > UINT32_MAX)
        stop("Missing or oversized WebGPU shader");
    u32(out, strlen(name));
    u32(out, count);
    u32(out, strlen(source));
    raw(out, name, strlen(name));
    raw(out, words, count * sizeof *words);
    raw(out, source, strlen(source));
    free(source);
}

static char *painter(const char *root) {
    char *file = plant_file(root, "../gpu/painter/src/shaders.rs");
    char *declaration = strstr(file, "macro_rules! painter_wgsl");
    char *begin = declaration ? strstr(declaration, "r#\"") : nullptr;
    char *end = begin ? strstr(begin + 3, "\"#") : nullptr;
    if (!end)
        stop("Missing painter WGSL literal");
    *end = 0;
    memmove(file, begin + 3, strlen(begin + 3) + 1);
    return file;
}

#define SHADER(name, source, ...) do { \
    const uint32_t key[] = {__VA_ARGS__}; \
    shader(&out, name, source, key, sizeof key / sizeof *key); \
} while (0)

int main(int argc, char **argv) {
    if (argc != 4)
        stop("Usage: wgsl <world> <repository> <output>");
    const char *root = argv[2];
    struct writer out = {};
    raw(&out, "EWG1", 4);
    if (!strcmp(argv[1], "vector-swarm")) {
        SHADER("sprites", backdrop_wgsl(root), 1, 1, 0);
        SHADER("vector-swarm.painter", painter(root), 1);
        SHADER("vector-swarm.glyph", plant_file(root, "../gpu/painter/src/glyph.wgsl"), 1);
        SHADER("vector-swarm.blur", plant_file(root, "../gpu/painter/src/blur.wgsl"), 1);
        SHADER("vector-swarm.cull", plant_file(root, "fixtures/vector-swarm/src/cull_swarm.wgsl"), 64);
        SHADER("vector-swarm.mesh", plant_file(root, "fixtures/vector-swarm/src/swarm_mesh.wgsl"), 18);
    } else if (!strcmp(argv[1], "plant-life")) {
        SHADER("solids", plant_solids(root), PLANT_SOLIDS_WORDS);
        SHADER("post", plant_post(root), PLANT_POST_WORDS);
        SHADER("particles3d", plant_particles(root), PLANT_PARTICLES_WORDS);
    } else {
        stop("Unknown WebGPU world");
    }
    publish(argv[3], out);
    free(out.data);
    return 0;
}
