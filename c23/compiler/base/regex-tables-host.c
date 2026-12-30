// Writes regex-tables.c from the ranges that the regex crate's oracle prints, one line per range:
// `name first last` in hexadecimal, where name is digit, space or word. Run as
// `regex-tables-host < classes.txt > regex-tables.c`.
#include <stdio.h>
#include <string.h>

struct row {
    char name[16];
    unsigned first, last;
};

static void print_table(const struct row *rows, unsigned count, const char *name) {
    unsigned total = 0;
    for (unsigned i = 0; i < count; i++)
        if (strcmp(rows[i].name, name) == 0) total++;
    printf("const uint32_t regex_%s_count = %u;\n", name, total);
    printf("const uint32_t regex_%s[][2] = {\n", name);
    for (unsigned i = 0; i < count; i++)
        if (strcmp(rows[i].name, name) == 0) printf("    {0x%04X, 0x%04X},\n", rows[i].first, rows[i].last);
    printf("};\n\n");
}

int main(void) {
    static struct row rows[16384];
    unsigned count = 0;
    while (count < sizeof rows / sizeof *rows
           && scanf("%15s %x %x", rows[count].name, &rows[count].first, &rows[count].last) == 3)
        count++;
    printf("// The Unicode ranges of \\d, \\s and \\w in the regex crate (1.13.2): the code points that "
           "match,\n");
    printf("// sorted, without overlap. Derived from the Unicode Character Database (Unicode License v3,\n");
    printf("// https://www.unicode.org/license.txt) through the crate, which is MIT OR Apache-2.0.\n");
    printf("// Written by regex-tables-host from the oracle's output; do not edit.\n");
    printf("#include <stdint.h>\n\n");
    print_table(rows, count, "digit");
    print_table(rows, count, "space");
    print_table(rows, count, "word");
    return 0;
}
