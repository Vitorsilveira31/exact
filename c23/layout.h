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
    if (!b) {
        overflow = 1;
        return 0;
    }
    return number(a / b);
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
// Match Contract's UTF-16 indices. Reject a slice through a surrogate
// pair since a native host cannot receive an unpaired UTF-16 unit.
[[maybe_unused]] static const char *text_slice(char *out, const char *s, double start, double stop) {
    int length = units(s);
    int first = offset((int)number(start), length);
    int last = offset((int)number(stop), length);
    int n = 0;
    for (int i = 0; i < last && *s;) {
        int next = i + ((unsigned char)*s >= 240 ? 2 : 1);
        if ((first > i && first < next) || last < next) overflow = 1;
        do {
            if (i >= first) {
                if (n >= CAP - 1) {
                    overflow = 1;
                    break;
                }
                out[n++] = *s;
            }
            ++s;
        } while (((unsigned char)*s & 192) == 128);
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
