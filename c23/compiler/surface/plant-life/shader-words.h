// game/fixtures/plant-life/src/{host,art,indirect_ambient}.rs
#ifndef EXACT_PLANT_LIFE_SHADER_WORDS_H
#define EXACT_PLANT_LIFE_SHADER_WORDS_H

// The lit post stack selects vignette, grade, tone mapping, outline, AO and bloom.
// Each pair is the low and high word of the effect's WGSL digest.
#define PLANT_POST_WORDS \
    1, 2, 1, 0, 2, 2, 3521946756u, 2034865111u, 2, 2, 2609299576u, 1443570238u, \
    2, 2, 3441070081u, 980532531u, 4, 2, 253126066u, 2935386119u, \
    5, 2, 1318023712u, 2082310686u, 3, 2, 4233767834u, 787217948u

// Two sun cascades, panes, lamps, models and the atmosphere at payload 236.
#define PLANT_SOLIDS_WORDS 1, 3, 2, 1, 1, 2, 0, 12, 2, 1, 236, 22, 1, 0, 4294967295u, 0
#define PLANT_PARTICLES_WORDS 1, 1, 1, 4294967295u, 0
#define PLANT_CULL_WORDS 96
#define PLANT_MOTE_WORDS 6

#endif
