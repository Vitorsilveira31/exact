#ifndef COMPILER_SURFACE_PLANT_LIFE_HUD_JSON_H
#define COMPILER_SURFACE_PLANT_LIFE_HUD_JSON_H
#include "plant-life.h"

struct plant_haptic {
    uint8_t kind;
    float intensity, sharpness;
};

struct plant_hud_projector;

struct plant_haptic plant_haptic_for_note(const struct plant_note *note);
bool plant_describe_note(const struct plant_note *note, char *buffer, uint32_t capacity, struct game_text *out);
bool plant_hud_json(const struct plant_world *w, struct game_text note, char *buffer,
                    uint32_t capacity, struct game_text *out);

struct plant_hud_projector *plant_hud_create(struct plant_runtime host);
void plant_hud_drop(struct plant_hud_projector *p);
void plant_hud_reset(struct plant_hud_projector *p);
bool plant_hud_observe(struct plant_hud_projector *p, const struct plant_cue *cue);
struct game_text plant_hud_last_note(const struct plant_hud_projector *p);
uint64_t plant_hud_sort_count(const struct plant_hud_projector *p);
uint32_t plant_hud_take_haptics(struct plant_hud_projector *p, struct plant_haptic *out, uint32_t capacity);

// Results are borrowed until the next projection or reset. An unchanged
// projection returns an empty text when force is false.
bool plant_hud_project_read(struct plant_hud_projector *p, const struct plant_world *w,
                            struct game_text *out);
bool plant_hud_project(struct plant_hud_projector *p, const struct plant_world *w,
                       bool force, struct game_text *out);
#endif
