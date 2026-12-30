// engine/core-link/src/bin/exact-core-link.rs
#include "queries.h"
#include "../base/file.h"

static const struct {
    struct slice flag;
    bool (*predicate)(const struct plan *);
} queries[] = {
#define QUERY(flag, name) {TEXT(flag), select_##name},
#include "queries.def"
#undef QUERY
};

static enum query_status answer_query(const struct plan *plan, struct slice flag,
                                      struct slice *answer, struct slice *error) {
    struct slice name, path;
    if (slice_split_once(flag, TEXT("="), &name, &path))
        return select_manifest(plan, name, path, answer, error);
    if (slice_is(flag, "--material-sp")) {
        *answer = select_material_sp(plan);
        return QUERY_OK;
    }
    size_t first = 0, end = sizeof queries / sizeof *queries;
    while (first < end) {
        size_t i = first + (end - first) / 2;
        int order = slice_compare(flag, queries[i].flag);
        if (!order) {
            *answer = queries[i].predicate(plan) ? TEXT("1") : TEXT("0");
            return QUERY_OK;
        }
        if (order < 0)
            end = i;
        else
            first = i + 1;
    }
    return QUERY_UNKNOWN;
}

bool selection_read(struct slice input, struct plan *plan, struct u8_list *bytes, struct slice *error) {
    struct file_error io = {};
    if (!file_read(input, bytes, &io)) {
        *error = format("read {}: {}", input, io.text);
        return false;
    }
    struct plan_error decode = {};
    if (!plan_decode(*bytes, plan, &decode)) {
        *error = format("decode {}: {}", input, plan_error_text(&decode));
        return false;
    }
    return true;
}

int selection_run(int argc, char **argv) {
    bool fonts = argc == 3 && slice_is(slice_of(argv[0]), "--font-stacks");
    struct slice input = slice_of(argv[fonts ? 1 : argc - 1]);
    struct u8_list bytes = {};
    struct plan plan = {};
    struct slice error = {};
    if (!selection_read(input, &plan, &bytes, &error)) {
        print_error(format("{}\n", error));
        return 1;
    }
    if (fonts) {
        struct file_error io = {};
        struct slice_option stacks = select_font_stacks(&plan);
        struct slice output = slice_of(argv[2]);
        if (stacks.some && !file_write_text(output, stacks.value, &io)) {
            print_error(format("write {}: {}\n", output, io.text));
            return 1;
        }
        print(stacks.some ? TEXT("1\n") : TEXT("0\n"));
        return 0;
    }
    struct builder answers = {};
    for (int i = 0; i < argc - 1; i++) {
        struct slice answer = {};
        struct slice flag = slice_of(argv[i]);
        enum query_status status = answer_query(&plan, flag, &answer, &error);
        if (status != QUERY_OK) {
            print_error(status == QUERY_UNKNOWN ? format("unknown plan query: {}\n", flag)
                                                : format("{}\n", error));
            return status == QUERY_UNKNOWN ? 2 : 1;
        }
        if (i)
            put_byte(&answers, ' ');
        put(&answers, answer);
    }
    put_byte(&answers, '\n');
    print(built(&answers));
    return 0;
}
