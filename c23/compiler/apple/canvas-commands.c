// apple/canvas/commands.rs
#include "canvas-commands.h"

#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
#include "../canvas/list.h"

// ExactCanvasCommand in apple/include/Canvas.h.
static_assert(offsetof(struct command, operands) == 8);
static_assert(sizeof(struct command) == 56);

static bool replayable(enum canvas_op op) {
    switch (op) {
    case OP_SetTransform:
    case OP_FillColor:
    case OP_StrokeColor:
    case OP_LineWidth:
    case OP_BeginPath:
    case OP_MoveTo:
    case OP_LineTo:
    case OP_QuadTo:
    case OP_CubicTo:
    case OP_ClosePath:
    case OP_Fill:
    case OP_Stroke:
    case OP_FillRect:
    case OP_StrokeRect:
    case OP_ClearRect:
        return true;
    default:
        return false;
    }
}

static bool invertible(const double *matrix) {
    double a = matrix[0], b = matrix[1], c = matrix[2], d = matrix[3];
    double x = matrix[4], y = matrix[5];
    double det = a * d - b * c;
    if (!isfinite(det) || det == 0)
        return false;
    double adjugate[] = {d, -b, -c, a, c * y - d * x, b * x - a * y};
    for (unsigned i = 0; i < 6; ++i)
        if (!isfinite(adjugate[i] / det))
            return false;
    return true;
}

static const char *operands(struct canvas_record record, double *args) {
    if (!replayable(record.op) || record.count > 6)
        return "record only supported Canvas 2D commands";
    for (uint32_t i = 0; i < record.count; ++i) {
        args[i] = canvas_operand(record, i);
        if (!isfinite(args[i]))
            return "record finite operands";
    }
    switch (record.op) {
    case OP_SetTransform:
        if (!invertible(args))
            return "record an invertible matrix";
        break;
    case OP_FillColor:
    case OP_StrokeColor:
        for (unsigned i = 0; i < 4; ++i)
            if (args[i] < 0 || args[i] > (i == 3 ? 1 : 255))
                return "record an sRGB color with channels in 0–255 and alpha in 0–1";
        break;
    case OP_LineWidth:
        if (args[0] <= 0)
            return "record a positive line width";
        break;
    case OP_Fill:
        if (args[0] != 0 && args[0] != 1)
            return "record a nonzero or evenodd fill rule";
        break;
    default:
        break;
    }
    return nullptr;
}

struct replay {
    struct command_list *commands;
    struct slice refusal;
};

static bool visit(void *context, struct canvas_record record, struct slice *) {
    struct replay *replay = context;
    // The decoder must finish checking the structure even after a refusal.
    if (replay->refusal.length)
        return true;
    struct command command = {.op = record.op};
    const char *why = operands(record, command.operands.at);
    if (why)
        replay->refusal = format("UIKit Canvas refuses {}: {}", canvas_op_name(record.op), why);
    else if (replay->commands)
        PUSH(replay->commands, command);
    return true;
}

static bool for_each_validated(struct u8_list bytes, struct command_list *commands, struct slice *error) {
    if (bytes.count > CANVAS_SEAL_BYTES) {
        *error = TEXT("UIKit Canvas list exceeds one recording; supply a sealed list");
        return false;
    }
    struct replay replay = {.commands = commands};
    TRY(canvas_list_each(bytes, visit, &replay, nullptr, error));
    if (replay.refusal.length) {
        *error = replay.refusal;
        return false;
    }
    return true;
}

bool canvas_commands_validate_list(struct u8_list bytes, struct slice *error) {
    return for_each_validated(bytes, nullptr, error);
}

bool canvas_commands_lower(struct u8_list_list lists, struct command_list *out, struct slice *error) {
    // One line segment occupies an eight-byte record header and two coordinates.
    enum { SEGMENT = 24, LIMIT = CANVAS_SEAL_BYTES / SEGMENT };
    uint32_t capacity = 0;
    EACH (bytes, lists) {
        capacity += bytes->count / SEGMENT;
        if (capacity >= LIMIT) {
            capacity = LIMIT;
            break;
        }
    }
    struct command_list commands = {.at = allocate(capacity * sizeof(struct command)), .room = capacity};
    EACH (bytes, lists)
        TRY(for_each_validated(*bytes, &commands, error));
    *out = commands;
    return true;
}
#endif
