/* Passes the canvas's arguments: for each its name, its type and its value, each a
   little-endian uint32_t length and that many bytes. The surface hears them once before its
   next draw, and not at all when none has changed. */
void exact_world_set_args(ExactWorldHandle *handle, const uint8_t *args, size_t args_len);

/* Takes the oldest message that the surface sent. Returns false when none waits, or when
   out_cap is under 65536. */
bool exact_world_take_message(
    ExactWorldHandle *handle,
    uint8_t *out_buf,
    size_t out_cap,
    size_t *out_len);

/* The rows of a described text, in points from the canvas's top. A text that is not in rows has
   the height 0. selected and selected_len are UTF-16 units of the text, and a selected_len of 0
   is the cursor. selected is -1 when there is neither. */
typedef struct {
    float top;
    float height;
    ptrdiff_t selected;
    ptrdiff_t selected_len;
} ExactWorldRows;

/* Takes the text that the surface described last, if it is a new one. As above. */
bool exact_world_take_description(
    ExactWorldHandle *handle,
    uint8_t *out_buf,
    size_t out_cap,
    size_t *out_len,
    ExactWorldRows *out_rows);

/* A service such as VoiceOver started or stopped reading the canvas. */
void exact_world_read(ExactWorldHandle *handle, bool active);

/* Passes a finger or the mouse, in points from the canvas's top left corner. phase is 0 for
   down, 1 move, 2 up, 3 cancel, 4 hover and 5 leave. modifiers adds 1 for shift, 2 for
   control, 4 for option and 8 for command. Returns false when the surface will not hear it. */
bool exact_world_point(
    ExactWorldHandle *handle,
    uint8_t phase,
    uint8_t contact,
    uint8_t button,
    uint8_t modifiers,
    float x,
    float y,
    double timestamp_s);

/* Adds a step of the wheel to those that the next frame takes as one. phase is as above, or
   255 for a wheel with steps. dx and dy are points, positive to the right and down. */
void exact_world_wheel(
    ExactWorldHandle *handle,
    uint8_t phase,
    bool momentum,
    bool precise,
    float x,
    float y,
    float dx,
    float dy);

/* Adds a step of a pinch around x and y. scale multiplies the size of the step before. */
void exact_world_pinch(ExactWorldHandle *handle, uint8_t phase, float x, float y, float scale);
