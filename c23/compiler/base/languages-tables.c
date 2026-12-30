// Writes the tables of languages.c from the dumps that the oracle of icu_locale and icu_casemap
// 2.4.0 prints (`languages tables` and `languages folds`):
//
//     cat tables.txt | languages-tables direction > languages-data.h
//     cat folds.txt | languages-tables fold > languages-fold-data.h
//
// Each dump line is `script S`, `region R`, `language L`, `exception L R 0|1`, or `fold C F…`
// with hexadecimal code points. The lines are sorted here, so the tables do not depend on the order
// of the dump.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const LICENSE[] = {
    "UNICODE LICENSE V3",
    "",
    "COPYRIGHT AND PERMISSION NOTICE",
    "",
    "Copyright © 1991-2025 Unicode, Inc.",
    "",
    "NOTICE TO USER: Carefully read the following legal agreement. BY",
    "DOWNLOADING, INSTALLING, COPYING OR OTHERWISE USING DATA FILES, AND/OR",
    "SOFTWARE, YOU UNEQUIVOCALLY ACCEPT, AND AGREE TO BE BOUND BY, ALL OF THE",
    "TERMS AND CONDITIONS OF THIS AGREEMENT. IF YOU DO NOT AGREE, DO NOT",
    "DOWNLOAD, INSTALL, COPY, DISTRIBUTE OR USE THE DATA FILES OR SOFTWARE.",
    "",
    "Permission is hereby granted, free of charge, to any person obtaining a",
    "copy of data files and any associated documentation (the \"Data Files\") or",
    "software and any associated documentation (the \"Software\") to deal in the",
    "Data Files or Software without restriction, including without limitation",
    "the rights to use, copy, modify, merge, publish, distribute, and/or sell",
    "copies of the Data Files or Software, and to permit persons to whom the",
    "Data Files or Software are furnished to do so, provided that either (a)",
    "this copyright and permission notice appear with all copies of the Data",
    "Files or Software, or (b) this copyright and permission notice appear in",
    "associated Documentation.",
    "",
    "THE DATA FILES AND SOFTWARE ARE PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY",
    "KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF",
    "MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT OF",
    "THIRD PARTY RIGHTS.",
    "",
    "IN NO EVENT SHALL THE COPYRIGHT HOLDER OR HOLDERS INCLUDED IN THIS NOTICE",
    "BE LIABLE FOR ANY CLAIM, OR ANY SPECIAL INDIRECT OR CONSEQUENTIAL DAMAGES,",
    "OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS,",
    "WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION,",
    "ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THE DATA",
    "FILES OR SOFTWARE.",
    "",
    "Except as contained in this notice, the name of a copyright holder shall",
    "not be used in advertising or otherwise to promote the sale, use or other",
    "dealings in these Data Files or Software without prior written",
    "authorization of the copyright holder.",
};

struct line_list {
    char **at;
    size_t count, room;
};

static void fail(const char *message, const char *line) {
    fprintf(stderr, "languages-tables: %s: %s\n", message, line);
    exit(1);
}

// Reads every line of standard input, without the line end.
static struct line_list read_lines(void) {
    struct line_list list = {};
    char *text = nullptr;
    size_t size = 0;
    char buffer[4096];
    while (fgets(buffer, sizeof buffer, stdin)) {
        size_t length = strlen(buffer);
        text = realloc(text, size + length + 1);
        memcpy(text + size, buffer, length + 1);
        size += length;
    }
    for (size_t start = 0, i = 0; i <= size; i++) {
        if (i < size && text[i] != '\n') continue;
        text[i] = '\0';
        if (list.count == list.room) {
            list.room = list.room ? 2 * list.room : 1024;
            list.at = realloc(list.at, list.room * sizeof *list.at);
        }
        list.at[list.count++] = text + start;
        start = i + 1;
    }
    return list;
}

// The lines that begin with `kind` and a space, with the rest of the line after it.
static struct line_list lines_of(struct line_list all, const char *kind) {
    struct line_list list = {};
    size_t length = strlen(kind);
    for (size_t i = 0; i < all.count; i++) {
        char *line = all.at[i];
        if (strncmp(line, kind, length) != 0 || line[length] != ' ') continue;
        if (list.count == list.room) {
            list.room = list.room ? 2 * list.room : 1024;
            list.at = realloc(list.at, list.room * sizeof *list.at);
        }
        list.at[list.count++] = line + length + 1;
    }
    return list;
}

static int compare_text(const void *a, const void *b) {
    return strcmp(*(char *const *)a, *(char *const *)b);
}

// Prints the first word of each line of `kind`, sorted and as a C array.
static void print_words(struct line_list all, const char *kind, const char *name) {
    struct line_list list = lines_of(all, kind);
    qsort(list.at, list.count, sizeof *list.at, compare_text);
    printf("static const char *const %s[] = {", name);
    for (size_t i = 0; i < list.count; i++) {
        char *word = list.at[i];
        char *end = strchr(word, ' ');
        if (end) *end = '\0';
        printf("%s\"%s\"", i ? ", " : "", word);
    }
    printf("};\n");
}

static void print_exceptions(struct line_list all) {
    struct line_list list = lines_of(all, "exception");
    qsort(list.at, list.count, sizeof *list.at, compare_text);
    printf("static const struct region_exception REGION_EXCEPTIONS[] = {\n");
    for (size_t i = 0; i < list.count; i++) {
        char language[16], region[16];
        int rtl;
        if (sscanf(list.at[i], "%15s %15s %d", language, region, &rtl) != 3) fail("exception", list.at[i]);
        printf("    {\"%s\", \"%s\", %s},\n", language, region, rtl ? "true" : "false");
    }
    printf("};\n");
}

struct fold_line {
    unsigned long code;
    unsigned long to[3];
    unsigned count;
};

static int compare_fold(const void *a, const void *b) {
    const struct fold_line *x = a, *y = b;
    return x->code < y->code ? -1 : x->code > y->code;
}

// Three entries to a line keep the table within the line limit, so clang-format leaves it alone.
static void print_folds(struct line_list all) {
    struct line_list list = lines_of(all, "fold");
    struct fold_line *folds = calloc(list.count ? list.count : 1, sizeof *folds);
    for (size_t i = 0; i < list.count; i++) {
        struct fold_line *fold = &folds[i];
        char *text = list.at[i];
        if (sscanf(text, "%lx", &fold->code) != 1) fail("fold", text);
        char *next = strchr(text, ' ');
        while (next && fold->count < 3 && sscanf(next, "%lx", &fold->to[fold->count]) == 1) {
            fold->count++;
            next = strchr(next + 1, ' ');
        }
        if (fold->count == 0) fail("fold", text);
    }
    qsort(folds, list.count, sizeof *folds, compare_fold);
    printf("// clang-format off\n");
    printf("static const struct fold_entry FOLDS[] = {\n");
    for (size_t i = 0; i < list.count; i++) {
        struct fold_line *fold = &folds[i];
        printf("%s{0x%lx, %u, {", i % 3 == 0 ? "    " : " ", fold->code, fold->count);
        for (unsigned j = 0; j < fold->count; j++)
            printf("%s0x%lx", j ? ", " : "", fold->to[j]);
        printf("}},%s", i % 3 == 2 || i + 1 == list.count ? "\n" : "");
    }
    printf("};\n");
    printf("// clang-format on\n");
}

static void print_license(const char *source) {
    printf("// Generated by compiler/base/languages-tables.c from the %s dump of icu_locale and icu_casemap "
           "2.4.0.\n",
           source);
    printf("/*\n");
    for (size_t i = 0; i < sizeof LICENSE / sizeof *LICENSE; i++)
        printf("%s\n", LICENSE[i]);
    printf("*/\n\n");
}

int main(int argc, char **argv) {
    struct line_list all = read_lines();
    if (argc == 2 && strcmp(argv[1], "direction") == 0) {
        print_license("direction");
        print_words(all, "script", "RTL_SCRIPTS");
        print_words(all, "region", "RTL_REGIONS");
        print_words(all, "language", "RTL_LANGUAGES");
        print_exceptions(all);
        return 0;
    }
    if (argc == 2 && strcmp(argv[1], "fold") == 0) {
        print_license("case folding");
        print_folds(all);
        return 0;
    }
    fprintf(stderr, "usage: languages-tables direction|fold < dump > header\n");
    return 2;
}
