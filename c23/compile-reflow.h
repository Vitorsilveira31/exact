// Offline measured type and geometry providers of the Reflow example.
static const char *reflow_names[] = {"balls",    "dragon", "masonry", "wall",
                                     "magazine", "spread", "ascii"};
static int reflow_source(const char *id) {
    for (int i = 0; i < 7; ++i)
        if (eq(id, reflow_names[i])) return i;
    return -1;
}
static Type reflow_provider(int scene, int index) {
    const char *names[] = {"Balls", "Dragon", "Masonry", "Wall", "Magazine", "Spread", "Ascii"};
    const int fields[] = {2, 11, 4, 6, 5, 24, 3};
    const int argc[] = {3, 4, 2, 4, 1, 2, 3};
    char *args = "";
    for (int j = 0; j < argc[scene]; ++j) {
        if (j) need(",");
        char *value = as(expression(0), scene == 6 && j == 1 ? BOOL : NUMBER);
        args = format("%s%s%s", args, j ? "," : "", value);
    }
    Type result = provider_result();
    provider_shape(result, names[scene], fields[scene]);
    reflow_used = true;
    const char *rows[] = {"Ball", "Column", "Card", "Placed", "Chunk", "SpreadColumn", "Row"};
    const int counts[] = {3, 4, 36, 80, 5, 3, 32};
    for (int i = 0; i < shape_count; ++i)
        for (int j = 0; j < 7; ++j)
            if (eq(shapes[i].name, rows[j])) shapes[i].rows = counts[j];
    provider_reads[index] = format("reflow_%s(%s)", reflow_names[scene], args);
    return result;
}
