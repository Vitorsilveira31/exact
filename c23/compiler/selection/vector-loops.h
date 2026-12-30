// vector/src/lower/loops.rs
#ifndef COMPILER_SELECTION_VECTOR_LOOPS_H
#define COMPILER_SELECTION_VECTOR_LOOPS_H
#include "../vector/vector.h"

struct vector_lowering;
struct vector_inherited;

struct vector_place {
    struct u32_option arm, parent;
};

struct vector_tree {
    const struct plan *plan;
    struct u32_list roots, nodes, regions;
};

extern const struct slice VECTOR_SERIES_HINT;
struct vector_tree vector_tree_of(const struct plan *plan);
struct u32_list vector_tree_nodes(const struct vector_tree *tree, uint32_t site);
struct vector_place vector_inside(uint32_t site);
void vector_refuse_regions(struct vector_lowering *self, uint32_t site, struct vector_place place, bool loops);
void vector_draw(struct vector_lowering *self, uint32_t site, struct vector_place place,
                 struct u16_option parent, const struct vector_inherited *inherited);
void vector_part(struct vector_lowering *self, uint32_t site, uint16_t node);
#endif
