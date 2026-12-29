#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
// The uniform renderer in a view (LLP 1172.023.007). Call these on one thread.

// Opens a view that draws the page in the sublayers of a CALayer, which nothing else changes. Returns
// null, and says why in the log, where no GPU can draw it. Close it once.
void *exact_uniform_open(void *layer);
void exact_uniform_close(void *view);

// Applies a revision of the scene. `rows` returns the array of a number, as exact_revision_rows
// does, and `header` is what exact_revision_header returns. A revision that does not follow the
// scene that the view holds changes nothing and returns false. The view then takes a whole one.
bool exact_uniform_apply(void *view, const void *header, const void *revision,
                           const void *(*rows)(const void *, uint32_t, size_t *));

// Gives the app's vector drawings, as the build encodes them for this host.
void exact_uniform_drawings(void *view, const uint8_t *catalogue, size_t count);

// Says how to get a font of the platform that the engine shaped text in: `font` returns a CTFont, or
// null, for a face index and the bits of a size in the engine's lines of glyphs. The view calls it
// with `context` during exact_uniform_apply, and keeps what it draws of the font.
void exact_uniform_fonts(void *view, void *context,
                           const void *(*font)(void *, uint32_t, uint32_t));

// Gives the picture that the scene names by `source`, a CGImage, which the view retains. Threads of the
// view decode it for each size that it is shown in. Replaces the last one.
void exact_uniform_picture(void *view, const uint8_t *source, size_t count, void *image);

// Shows a node and what is in it in the sublayers of another CALayer, and no longer in the page. For
// what the platform moves apart from the page: a page of a navigation, a sheet. Null ends it.
void exact_uniform_part(void *view, uint32_t top, void *layer);

// Gives the nodes that the platform moves or animates, the first `most` of them, and returns how many it
// gave. Each is to be a part in the layer of its own view, or it is left out.
size_t exact_uniform_moving(void *view, uint32_t *nodes, size_t most);

// Says where the top left corner of a part's node is in its layer, in points. Until then it is
// where the scene has it.
void exact_uniform_place(void *view, uint32_t top, float x, float y);

// Says how far a scroller has scrolled, in points. Returns whether the parts are to be shown again for
// it. Where the platform moves what is drawn, they are only when other tiles come near.
bool exact_uniform_scroll(void *view, uint32_t node, float x, float y);

// Draws what a scroller holds in the CALayer of the platform's scrolling view, below what is there,
// so that it moves with it. The view goes this many points farther to each side than the scene
// says. Null moves it in the layers of the page, as before the first call.
void exact_uniform_carry(void *view, uint32_t node, void *layer, float left, float top, float right,
                           float bottom);

// Shows a part, or the page for 0, as it is now, in a view of this many pixels, `scale` of them to
// a point. `ground` is the opaque colour behind it, as 0xRRGGBBAA, or 0 where that is not one
// colour. `display` is the CGColorSpace of the window, which its display shows as it is, or null for
// sRGB. Returns when to call it again though nothing else changes: 0 for never, 1 for the next
// refresh, and 2 for never, but exact_uniform_tidy a little later.
uint32_t exact_uniform_refresh(void *view, uint32_t part, uint32_t width, uint32_t height, float scale,
                             bool dark, uint32_t ground, const void *display);

// Lets the system have the memory that nothing on the screen needs. Returns whether to call it again
// a little later.
bool exact_uniform_tidy(void *view);

// Lets the system have the memory of what shows too, while none of it is on a screen. Uses no GPU. The
// next exact_uniform_refresh draws again what the system took.
void exact_uniform_hide(void *view);
