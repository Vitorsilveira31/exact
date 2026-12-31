// Both the 36-card deck and the 1,200-card wall place the same deterministic
// text in the shortest column. Only the wall's visible window needs strings.
enum { RF_COUNT = 1200, RF_WINDOW = 80, RF_DECK = 36 };
typedef struct {
    int x, y, column, h, title_lines, body_lines;
} RfPlacement;
typedef unsigned long long RfSeed;
static int rf_pick(RfSeed *s) {
    *s = *s * 6364136223846793005ULL + 1442695040888963407ULL;
    return (int)(*s >> 33);
}
static const char *rf_card(RfSeed seed, int index, char *body) {
    RfSeed s = seed * 0x9e3779b97f4a7c15ULL ^ (index + 1) * 0xd1b54a32d192ed03ULL;
    const char *title = rf_TITLES[rf_pick(&s) % 24];
    int count = 1 + rf_pick(&s) % 5, n = 0;
    for (int i = 0; i < count; ++i) {
        if (i) n = append_text(body, 768, n, " ");
        n = append_text(body, 768, n, rf_SENTENCES[rf_pick(&s) % 40]);
    }
    return title;
}
static struct {
    RfSeed seed;
    int cols, width, deck, total;
    RfPlacement placements[RF_COUNT];
} rf_grid;
static void rf_layout(int width, RfSeed seed) {
    int cols = (width + 16) / 256;
    if (cols < 1) cols = 1;
    if (cols > 4) cols = 4;
    int col = (width - 16 * (cols - 1)) / cols;
    if (col < 120) col = 120;
    if (cols == rf_grid.cols && col == rf_grid.width && seed == rf_grid.seed) return;
    rf_grid.cols = cols;
    rf_grid.width = col;
    rf_grid.seed = seed;
    int heights[4] = {0};
    rf_grid.total = 0;
    char body[768];
    for (int i = 0; i < RF_COUNT; ++i) {
        const char *title = rf_card(seed, i, body);
        int a = rf_lines(title, &rf_Bold, 18, col - 32);
        int b = rf_lines(body, &rf_Regular, 15, col - 32);
        int h = 66 + a * 24 + b * 22;
        int c = 0;
        for (int j = 1; j < cols; ++j)
            if (heights[j] < heights[c]) c = j;
        rf_grid.placements[i] = (RfPlacement){c * (col + 16), heights[c], c, h, a, b};
        heights[c] += h + 16;
        if (heights[c] - 16 > rf_grid.total) rf_grid.total = heights[c] - 16;
        if (i == RF_DECK - 1) rf_grid.deck = rf_grid.total;
    }
}
[[maybe_unused]] static const Json *reflow_masonry(int width, RfSeed seed) {
    static ObjectStorage root, cols[4], cards[RF_DECK];
    static Json out[4], items[4][RF_DECK];
    static char labels[4][24], keys[RF_DECK][24], bodies[RF_DECK][768];
    static int old;
    static RfSeed last;
    if (old == width && last == seed) return &root.root;
    old = width;
    last = seed;
    rf_layout(width, seed);
    int count[4] = {0};
    for (int i = 0; i < RF_DECK; ++i) {
        RfPlacement p = rf_grid.placements[i];
        const char *title = rf_card(seed, i, bodies[i]);
        items[p.column][count[p.column]++] = *RF_FIELDS(
            cards[i], rf_str("id", rf_id(keys[i], "card-", i)), rf_num("index", i + 1),
            rf_str("title", title), rf_str("body", bodies[i]), rf_num("titleLines", p.title_lines),
            rf_num("bodyLines", p.body_lines), rf_num("height", p.h));
    }
    for (int i = 0; i < rf_grid.cols; ++i)
        out[i] = *RF_FIELDS(cols[i], rf_str("id", rf_id(labels[i], "col-", i)),
                            rf_array("cards", items[i], count[i]));
    return RF_FIELDS(root, rf_num("cols", rf_grid.cols), rf_num("colWidth", rf_grid.width),
                     rf_num("tallest", rf_grid.deck), rf_array("columns", out, rf_grid.cols));
}
[[maybe_unused]] static const Json *reflow_wall(int width, float scroll, float viewport, RfSeed seed) {
    static ObjectStorage root, cards[RF_WINDOW];
    static Json items[RF_WINDOW];
    static char keys[RF_WINDOW][24], bodies[RF_WINDOW][768];
    static int old;
    static float top, height;
    static RfSeed last;
    if (old == width && last == seed && top == scroll && height == viewport) return &root.root;
    old = width;
    last = seed;
    top = scroll;
    height = viewport;
    rf_layout(width, seed);
    int n = 0;
    for (int i = 0; i < RF_COUNT && n < RF_WINDOW; ++i) {
        RfPlacement p = rf_grid.placements[i];
        if (p.y >= scroll + 2 * viewport || p.y + p.h <= scroll - viewport) continue;
        const char *title = rf_card(seed, i, bodies[n]);
        items[n] =
            *RF_FIELDS(cards[n], rf_str("id", rf_id(keys[n], "wall-", i)), rf_num("index", i + 1),
                       rf_num("x", p.x), rf_num("y", p.y), rf_num("h", p.h), rf_str("title", title),
                       rf_str("body", bodies[n]), rf_num("lines", p.body_lines));
        ++n;
    }
    return RF_FIELDS(root, rf_num("cols", rf_grid.cols), rf_num("colWidth", rf_grid.width),
                     rf_num("total", rf_grid.total), rf_num("count", RF_COUNT), rf_num("visible", n),
                     rf_array("cards", items, n));
}
