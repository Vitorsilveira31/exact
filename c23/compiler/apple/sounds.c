// apple/src/sounds.rs
#include "apple.h"
#include "../base/host.h"

static double sounds_or_nan(struct f64_option value) {
    return value.some ? value.value : NAN;
}

#if EXACT_SOUNDS || !EXACT_CORE_PRODUCT
// sounds.rs:27-73
struct sound_record sound_record_new(const struct core_engine_sounds_op *op, double origin) {
    struct sound_record record = {
        .at = origin,
        .gain = NAN,
        .rate = NAN,
        .pan = NAN,
        .kind = 3,
    };
    struct slice text = TEXT("");
    switch (op->kind) {
    case CORE_ENGINE_SOUNDS_OP_PLAY:
        record.kind = op->play.looped ? 4 : 0;
        record.id = op->play.id;
        text = op->play.src;
        record.at += op->play.at;
        record.gain = op->play.gain;
        record.rate = op->play.rate;
        record.pan = op->play.pan;
        break;
    case CORE_ENGINE_SOUNDS_OP_SET:
        record.kind = 1;
        record.id = op->set.id;
        record.ramp = op->set.ramp;
        record.gain = sounds_or_nan(op->set.gain);
        record.rate = sounds_or_nan(op->set.rate);
        record.pan = sounds_or_nan(op->set.pan);
        break;
    case CORE_ENGINE_SOUNDS_OP_END:
        record.kind = 2;
        record.id = op->end.id;
        record.at += op->end.at;
        break;
    case CORE_ENGINE_SOUNDS_OP_DROPPED:
        text = op->dropped;
        break;
    }
    record.text = (const uint8_t *)text.at;
    record.text_len = text.length;
    return record;
}
#endif

#if (EXACT_SOUNDS || !EXACT_CORE_PRODUCT) && !EXACT_APPLE_CANVAS
// sounds.rs:81-95
void exact_session_take_sounds(struct session_state_core_engine_core_engine *raw, void *context,
                               void (*emit)(void *, const struct sound_record *)) {
    HOST_CALL;
    if (!raw || !emit)
        return;
    double origin = session_state_core_engine_core_engine_uptime_at_zero(raw);
    if (raw->engine.some) {
        struct core_engine_sounds_op_list ops =
            core_engine_core_engine_take_sounds(&raw->engine.value.engine, &raw->sounds);
        EACH (op, ops) {
            struct sound_record record = sound_record_new(op, origin);
            emit(context, &record);
        }
    }
}
#endif
