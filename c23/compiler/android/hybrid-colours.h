// Android's Material 3 palette is per window (LLP 1115.001).
#ifndef EXACT_ANDROID_HYBRID_COLOURS_H
#define EXACT_ANDROID_HYBRID_COLOURS_H
#include "../scene/scene.h"
struct hybrid_session;
struct hybrid_patch;
struct hybrid_colours;
enum hybrid_material_role {
    HYBRID_PRIMARY,
    HYBRID_ON_PRIMARY,
    HYBRID_SECONDARY_CONTAINER,
    HYBRID_SURFACE,
    HYBRID_ON_SURFACE,
    HYBRID_ON_SURFACE_VARIANT,
    HYBRID_SURFACE_CONTAINER_LOW,
    HYBRID_SURFACE_CONTAINER,
    HYBRID_SURFACE_CONTAINER_HIGH,
    HYBRID_SURFACE_CONTAINER_HIGHEST,
    HYBRID_OUTLINE_VARIANT,
    HYBRID_ERROR,
    HYBRID_ROLE_COUNT,
};

bool hybrid_palette(const struct hybrid_session *s, enum hybrid_material_role role, bool dark,
                    uint32_t *argb);
void hybrid_paint_roles(const struct hybrid_session *s, uint32_t node, bool dark, uint32_t *background,
                        uint32_t borders[4]);
bool hybrid_text_roles(const struct hybrid_session *s, uint32_t node, bool dark, bool symbol, uint32_t *argb);
bool hybrid_follows_accent(const struct hybrid_session *s, uint32_t node);
uint32_t hybrid_glass_surface(const struct hybrid_session *s, uint32_t node, bool dark);
bool hybrid_resolve_look(const struct hybrid_session *s, uint32_t node, bool dark, enum colour_role role,
                         uint32_t *argb);
bool hybrid_resolve_ink(const struct hybrid_session *s, uint32_t node, bool dark, enum colour_role role,
                        uint32_t *argb);
void hybrid_colour_changes(struct hybrid_session *s, const struct scene_revision *revision,
                           struct hybrid_patch *patch);
void hybrid_surface_track(struct hybrid_session *s, uint32_t id);
void hybrid_surface_remove(struct hybrid_session *s, uint32_t id);
void hybrid_surface_clear(struct hybrid_session *s);
#endif
