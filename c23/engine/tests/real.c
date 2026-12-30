// Compares the functions of real.h with recorded results.
//
//     real FILE      each line is `name BITS [BITS] = BITS`
#include "../number.h"
#include "../real.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static const struct {
    const char *name;
    double (*one)(double);
    double (*two)(double, double);
} functions[] = {
    {"sin", real_sin, nullptr},     {"cos", real_cos, nullptr}, {"exp", real_exp, nullptr},
    {"expm1", real_expm1, nullptr}, {"log", real_log, nullptr}, {"cbrt", real_cbrt, nullptr},
    {"sqrt", sqrt, nullptr},        {"round", round, nullptr},  {"trunc", trunc, nullptr},
    {"pow", nullptr, real_pow},     {"fmod", nullptr, fmod},    {"atan2", nullptr, real_atan2},
    {"hypot", nullptr, real_hypot},
};
enum { COUNT = sizeof functions / sizeof *functions };

int main(int argc, char **argv) {
    FILE *file = argc == 2 ? fopen(argv[1], "r") : nullptr;
    if (!file) return 2;
    static uint32_t ran[COUNT], failed[COUNT];
    char line[128];
    while (fgets(line, sizeof line, file)) {
        char *at = strchr(line, ' ');
        *at++ = 0;
        uint32_t f = 0;
        while (f < COUNT && strcmp(functions[f].name, line)) ++f;
        if (f == COUNT) continue;
        double x = bits_double(strtoull(at, &at, 16)), y = 0;
        if (functions[f].two) y = bits_double(strtoull(at, &at, 16));
        uint64_t want = strtoull(strchr(at, '=') + 1, nullptr, 16);
        double got = functions[f].one ? functions[f].one(x) : functions[f].two(x, y);
        ++ran[f];
        if ((got != got ? 0x7ff8000000000000 : double_bits(got)) == want) continue;
        if (failed[f]++ < 6) printf("%s(%a, %a) = %a, not %a\n", line, x, y, bits_double(want), got);
    }
    uint32_t bad = 0, total = 0;
    for (uint32_t f = 0; f < COUNT; ++f) {
        if (failed[f]) printf("%s: %u of %u differ\n", functions[f].name, failed[f], ran[f]);
        bad += failed[f], total += ran[f];
    }
    printf("%u results, %u wrong\n", total, bad);
    return bad != 0;
}
