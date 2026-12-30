// game/hosted/src/lib.rs and game/fixtures/chronobounce/src/overlay.rs
#if EXACT_WORLD_CHRONOBOUNCE
#include "host-private.h"
#include "../painter/painter.h"
#include <stdlib.h>
#ifdef __ANDROID__
#include "../painter/glyph.h"

void chrono_host_android(struct chrono_host *h, const struct world_callbacks *callbacks) {
    h->callbacks = callbacks;
}
#endif

struct chrono_visual {
    struct game_renderer renderer;
    struct game_painter painter;
    uint32_t generation;
    enum game_format format;
};

void chrono_host_reset_gpu(struct chrono_host *h) {
    if (!h->visual) return;
    game_renderer_drop(&h->visual->renderer);
    painter_close(&h->visual->painter);
    free(h->visual);
    h->visual = nullptr;
}

const char *chrono_visual_draw(struct chrono_host *h, struct game_frame *frame, struct game_view view) {
    if (h->visual && (h->visual->generation != view.generation || h->visual->format != view.format))
        chrono_host_reset_gpu(h);
    if (!h->visual) {
        h->visual = calloc(1, sizeof *h->visual);
        if (!h->visual) return "could not allocate the chronobounce renderer";
        h->visual->generation = view.generation;
        h->visual->format = view.format;
    }
    const char *error = game_chronobounce_frame(&h->visual->renderer, frame, view);
    if (error) return error;
    struct game_painter *painter = &h->visual->painter;
    if (!painter_begin(painter, frame)) {
        chrono_host_reset_gpu(h);
        return "could not start the chronobounce overlay";
    }
#ifdef __ANDROID__
    if (!painter_glyph_android(painter, h->callbacks)) {
        chrono_host_reset_gpu(h);
        return "could not attach the glyph renderer";
    }
#endif
    bool drawn = chronobounce_overlay(&h->overlay, &h->simulation, view.width, view.height, painter);
    if (!painter_end(painter) || !drawn) {
        chrono_host_reset_gpu(h);
        return "chronobounce painter encode failed";
    }
    if (!game_present(frame)) return "could not present the chronobounce frame";
    return nullptr;
}
#endif
