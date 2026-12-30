// game/render-core/src/report.rs
#ifndef EXACT_GAME_WEB_REPORT_H
#define EXACT_GAME_WEB_REPORT_H
#include "worker.h"
#include "../render-core/render-3d.h"

struct web_report;
bool web_project(const struct web_report *report, const float world[3], float xyz[3]);
bool web_place(struct web_report *report, const float rect[4], float depth, uint32_t rgba);
bool web_report_particles(struct web_report *report, const struct game_3d_scene *scene, float phase, uint64_t tick);
struct plant_visual;
bool web_report_plant(struct web_report *report, const struct game_3d_scene *scene,
                      const struct plant_visual *visual, float phase);
#endif
