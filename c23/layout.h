// Pure numeric and string operations used by responsive layouts.
typedef struct {
    double offsetX, offsetY;
    bool shiftKey, ctrlKey, altKey, metaKey, repeat;
} DeviceEvent;
typedef struct {
    int width, height, reduced, pointer;
} Viewport;
[[maybe_unused]] static const Json *viewport_record(const Viewport *v) {
    static const char *ptr[] = {"fine", "coarse", "none"};
    static Json fields[4], record;
    fields[0] = (Json){.key = "width", .kind = J_NUMBER, .number = v->width};
    fields[1] = (Json){.key = "height", .kind = J_NUMBER, .number = v->height};
    fields[2] = (Json){.key = "prefersReducedMotion", .kind = J_BOOL, .number = v->reduced};
    fields[3] = (Json){.key = "pointer", .kind = J_STRING, .text = ptr[v->pointer]};
    record = provider_object(fields, 4);
    return &record;
}
[[maybe_unused]] static double quotient(double a, double b) {
    if (b != 0) return a / b;
    if (a == 0 || a != a) return (Binary64){.bits = 0x7ff8000000000000ull}.value;
    uint64_t sign = ((Binary64){.value = a}.bits ^ (Binary64){.value = b}.bits) & (1ull << 63);
    return (Binary64){.bits = sign | (0x7ffull << 52)}.value;
}
[[maybe_unused]] static double integral(double x, bool ceiling) {
    int whole = (int)number(x);
    return whole + (ceiling ? (double)(whole < x) : -(double)(whole > x));
}
[[maybe_unused]] static int pixel_size(double n) {
    if (!(n >= 0 && n <= 1048576)) {
        overflow = 1;
        return 0;
    }
    return (int)(n + 0.5);
}
[[maybe_unused]] static int range_size(double n) {
    if (!(n >= 0 && n <= EX_ROWS && (int)n == n)) {
        overflow = 1;
        return 0;
    }
    return (int)n;
}
static int text_offset(double index, int length) {
    if (index != index || index <= -length) return 0;
    if (index >= length) return length;
    return offset((int)index, length);
}

// A UTF-16 slice can keep half of an astral character. Emit one U+FFFD
// for that unit so every host still receives well-formed UTF-8.
[[maybe_unused]] static const char *text_slice(char *out, const char *s, double start, double stop) {
    int length = units(s);
    int first = text_offset(start, length), last = text_offset(stop, length);
    int n = 0;
    for (int i = 0; i < last && first < last && *s;) {
        int next = i + ((unsigned char)*s >= 0xf0 ? 2 : 1);
        const char *bytes = s;
        next_character(&s);
        if (next > first) {
            int size = (int)(s - bytes);
            if (i < first || next > last) {
                bytes = "\xef\xbf\xbd";
                size = 3;
            }
            if (size > CAP - 1 - n) {
                overflow = 1;
                break;
            }
            for (int j = 0; j < size; ++j) out[n++] = bytes[j];
        }
        i = next;
    }
    out[n] = 0;
    return out;
}
[[maybe_unused]] static const char *repeat_join(char *out, double count, const char *value,
                                                const char *sep) {
    if (!(count >= 0 && count < CAP && count == (int)count)) {
        overflow = 1;
        return "";
    }
    int n = 0;
    for (int j = 0; j < (int)count; ++j) {
        if (j)
            for (const char *s = sep; *s; ++s)
                n = nav_write(out, n, *s);
        for (const char *s = value; *s; ++s)
            n = nav_write(out, n, *s);
        if (overflow) break;
    }
    out[n] = 0;
    return out;
}
