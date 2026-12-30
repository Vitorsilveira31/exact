// contract/types/src/checks/midi.rs
#include "../types.h"

// The data bytes that follow a status byte, or 0 for a status that is SysEx, undefined or a data
// byte, which the caller refuses.
static uint32_t midi_length(uint8_t status) {
    if ((status >= 0x80 && status <= 0xBF) || (status >= 0xE0 && status <= 0xEF) || status == 0xF2)
        return 3;
    if ((status >= 0xC0 && status <= 0xDF) || status == 0xF1 || status == 0xF3)
        return 2;
    if (status == 0xF6 || status == 0xF8 || (status >= 0xFA && status <= 0xFC) || status == 0xFE
        || status == 0xFF)
        return 1;
    return 0;
}

// midi.rs:11-88
bool midi_args(struct slice name, struct expr_list args, const struct types_scope *scope,
               const struct types_shapes *shapes, struct syntax_span span, struct type_error *error) {
    struct types_ty number = {.kind = TYPES_TY_NUMBER};
    if (slice_is(name, "requestMIDIAccess")) {
        if (args.count)
            return sink_err(TEXT("type-request-midi-access"),
                            TEXT("`requestMIDIAccess()` takes no arguments: it asks for the MIDI ports "
                                 "`exactMIDI()` answers"),
                            span, error);
        return true;
    }
    if (args.count < 2 || args.at[0].kind == EXPR_NAMED_ARG || args.at[1].kind == EXPR_NAMED_ARG)
        return sink_err(TEXT("type-send-midi"), SEND, span, error);
    struct expr *output = &args.at[0], *data = &args.at[1];
    struct expr_list named = SUBLIST(args, 2, args.count);

    struct types_ty output_type;
    TRY(inference_infer(output, scope, shapes, &output_type, error));
    if (!types_ty_is_string(&output_type))
        return sink_err_for_type(&output_type, TEXT("type-send-midi"),
                                 format("the output is a string, its `id`: {}", SEND), expr_span(output),
                                 error);
    struct types_ty t;
    TRY(inference_infer(data, scope, shapes, &t, error));
    struct types_ty list_of_numbers = {.kind = TYPES_TY_LIST, .list = BOX(number)};
    if (!types_ty_unify(&list_of_numbers, &t).some)
        return sink_err(TEXT("type-send-midi"),
                        format("the data is a `number[]`, not `{}`: {}", types_ty_text(&t), SEND),
                        expr_span(data), error);
    if (data->kind == EXPR_LIST) {
        struct f64_list bytes = {};
        bool numeric = true;
        EACH (item, data->list.items) {
            struct f64_option n = midi_literal(item);
            if (!n.some) {
                numeric = false;
                break;
            }
            PUSH(&bytes, n.value);
        }
        struct slice_option why = numeric ? midi_malformed(bytes) : (struct slice_option){};
        if (why.some)
            return sink_err(TEXT("type-send-midi"), format("{}: {}", why.value, SEND), expr_span(data),
                            error);
    }
    bool seen = false;
    EACH (arg, named) {
        if (arg->kind != EXPR_NAMED_ARG)
            return sink_err(TEXT("type-send-midi"),
                            format("after the data, each argument is named: {}", SEND), expr_span(arg),
                            error);
        struct slice option = arg->named_arg.name;
        struct syntax_span at = arg->named_arg.span;
        if (!slice_is(option, "at"))
            return sink_err(TEXT("type-send-midi"), format("`sendMIDI` has no option `{}`: {}", option, SEND),
                            at, error);
        if (seen)
            return sink_err(TEXT("type-send-midi"), TEXT("`at=` is given twice"), at, error);
        seen = true;
        struct types_ty value_type;
        TRY(inference_infer(arg->named_arg.value, scope, shapes, &value_type, error));
        if (!types_ty_unify(&number, &value_type).some)
            return sink_err(TEXT("type-send-midi"),
                            format("`at=` is a number, not `{}`: {}", types_ty_text(&value_type), SEND),
                            expr_span(arg->named_arg.value), error);
    }
    return true;
}

// midi.rs:91-97
struct f64_option midi_literal(const struct expr *e) {
    if (e->kind == EXPR_NUMBER)
        return (struct f64_option){true, e->number.value};
    if (e->kind == EXPR_UNARY && e->unary.op == UN_OP_NEG) {
        struct f64_option inner = midi_literal(e->unary.operand);
        return (struct f64_option){inner.some, -inner.value};
    }
    return (struct f64_option){};
}

// midi.rs:103-147
struct slice_option midi_malformed(struct f64_list bytes) {
    if (!bytes.count)
        return (struct slice_option){true, TEXT("the data holds no message")};
    for (uint32_t i = 0; i < bytes.count; i++) {
        double b = bytes.at[i];
        if (!(b - trunc(b) == 0.0 && b >= 0.0 && b <= 255.0))
            return (struct slice_option){true, format("{} is not a byte, a whole number 0–255", b)};
    }
    for (uint32_t i = 0; i < bytes.count;) {
        uint8_t status = (uint8_t)bytes.at[i];
        if (status == 0xF0 || status == 0xF7)
            return (struct slice_option){true, TEXT("SysEx is not sent")};
        if (status == 0xF4 || status == 0xF5 || status == 0xF9 || status == 0xFD)
            return (struct slice_option){true, format("0x{:02X} is an undefined status byte", status)};
        uint32_t length = midi_length(status);
        if (!length)
            return (struct slice_option){
                true, format("byte {} is {}, a data byte where a status byte belongs (no running status)",
                             i + 1, status)};
        if (i + length > bytes.count)
            return (struct slice_option){true,
                                         format("the message at byte {} needs {} bytes", i + 1, length)};
        for (uint32_t k = i + 1; k < i + length; k++) {
            if (bytes.at[k] >= 128.0)
                return (struct slice_option){
                    true, format("byte {} is {}, where a data byte (0–127) belongs", k + 1, bytes.at[k])};
        }
        i += length;
    }
    return (struct slice_option){};
}
