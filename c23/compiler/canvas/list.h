#ifndef COMPILER_CANVAS_LIST_H
#define COMPILER_CANVAS_LIST_H
#include "../base/flags.h"

enum { CANVAS_SEAL_BYTES = 1 << 20, CANVAS_VARIABLE = -1 };

#define CANVAS_OPERATIONS(X)              \
    X(Save, 1, 0)                  \
    X(Restore, 2, 0)               \
    X(Reset, 3, 0)                 \
    X(SetTransform, 4, 6)          \
    X(FillColor, 10, 4)            \
    X(FillGradient, 11, 1)         \
    X(StrokeColor, 12, 4)          \
    X(StrokeGradient, 13, 1)       \
    X(LineWidth, 14, 1)            \
    X(LineCap, 15, 1)              \
    X(LineJoin, 16, 1)             \
    X(MiterLimit, 17, 1)           \
    X(LineDash, 18, CANVAS_VARIABLE)      \
    X(LineDashOffset, 19, 1)       \
    X(GlobalAlpha, 20, 1)          \
    X(Composite, 21, 1)            \
    X(ShadowColor, 22, 4)          \
    X(ShadowBlur, 23, 1)           \
    X(ShadowOffset, 24, 2)         \
    X(ImageSmoothing, 25, 2)       \
    X(LinearGradient, 30, 5)       \
    X(RadialGradient, 31, 7)       \
    X(ColorStop, 32, 6)            \
    X(ConicGradient, 33, 4)        \
    X(Pattern, 34, 3)              \
    X(PatternTransform, 35, 7)     \
    X(FillPattern, 36, 1)          \
    X(StrokePattern, 37, 1)        \
    X(BeginPath, 40, 0)            \
    X(MoveTo, 41, 2)               \
    X(LineTo, 42, 2)               \
    X(QuadTo, 43, 4)               \
    X(CubicTo, 44, 6)              \
    X(ClosePath, 45, 0)            \
    X(AxisRectangle, 46, 1)        \
    X(Fill, 50, 1)                 \
    X(Stroke, 51, 0)               \
    X(Clip, 52, 1)                 \
    X(FillRect, 53, 4)             \
    X(StrokeRect, 54, 4)           \
    X(ClearRect, 55, 4)            \
    X(Font, 60, CANVAS_VARIABLE)          \
    X(FillText, 61, CANVAS_VARIABLE)      \
    X(StrokeText, 62, CANVAS_VARIABLE)    \
    X(Image, 70, CANVAS_VARIABLE)         \
    X(DrawImage, 71, 9)            \
    X(PutImageData, 72, CANVAS_VARIABLE)  \
    X(PathMoveTo, 80, 2)           \
    X(PathLineTo, 81, 2)           \
    X(PathQuadTo, 82, 4)           \
    X(PathCubicTo, 83, 6)          \
    X(PathClose, 84, 0)            \
    X(FillPath, 85, 1)             \
    X(StrokePath, 86, 0)           \
    X(ClipPath, 87, 1)

#define CANVAS_OPCODE(name, code, arity) OP_##name = code,
enum canvas_op { CANVAS_OPERATIONS(CANVAS_OPCODE) };
#undef CANVAS_OPCODE

#if EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
#include "canvas.h"

struct canvas_record {
    enum canvas_op op;
    uint32_t count;
    const uint8_t *raw;
};

const char *canvas_op_name(enum canvas_op op);
double canvas_operand(struct canvas_record record, uint32_t index);
bool canvas_list_each(struct u8_list bytes,
                      bool (*visit)(void *context, struct canvas_record record, struct slice *error),
                      void *context, size_t *count, struct slice *error);

// Object ids span all lists recorded for a canvas generation.
bool canvas_list_check(struct u8_list bytes, struct u32_list *ids, struct slice *error);
#endif
#endif
