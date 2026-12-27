// The UI thread drains effects after a successful action. A failed action
// rolls the queue back along with the rest of the Contract state.
#ifdef EX_EFFECTS
const char *ex_effect_kind(void) {
    EffectQueue *q = &model.effects;
    return q->count ? q->items[q->start].kind : "";
}
const char *ex_effect_args(void) {
    EffectQueue *q = &model.effects;
    return q->count ? q->items[q->start].args : "";
}
void ex_effect_pop(void) {
    EffectQueue *q = &model.effects;
    if (q->count) {
        q->start = (q->start + 1) % 8;
        --q->count;
    }
}
#else
const char *ex_effect_kind(void) { return ""; }
const char *ex_effect_args(void) { return ""; }
void ex_effect_pop(void) {}
#endif
