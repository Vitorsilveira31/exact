// C port of apps/sparkline/data/src/lib.rs. Cache the last 48 prices per
// series so one tick advances each moving series by exactly one draw.
enum { SAMPLES = 48 };
typedef struct {
    unsigned long long seed;
    double series[SAMPLES];
    int step;
    char id[16], name[32], ticker[4], letter[2], price[32], change[32], points[CAP];
    Json fields[11];
} CoinSeries;

static double series_next(CoinSeries *c) {
    c->seed = c->seed * 6364136223846793005ull + 1442695040888963407ull;
    return (double)(c->seed >> 11) / 9007199254740992.0;
}
static void series_advance(CoinSeries *c, int index, int shift) {
    if (!c->id[0] || shift < c->step) {
        c->seed = ((unsigned long long)index * 0x9e3779b97f4a7c15ull) ^ 49975;
        double price = 100.0 + 50.0 * series_next(c);
        for (int j = 0; j < SAMPLES; ++j) {
            price *= 1.0 + (series_next(c) - 0.5) * 0.06;
            c->series[j] = price;
        }
        c->step = 0;
    }
    while (c->step < shift) {
        for (int j = 0; j < SAMPLES - 1; ++j)
            c->series[j] = c->series[j + 1];
        c->series[SAMPLES - 1] = c->series[SAMPLES - 2] * (1.0 + (series_next(c) - 0.5) * 0.06);
        ++c->step;
    }
}
// Both the chart coordinates and the labels use two decimal places.
// Coordinates omit trailing zeroes. No locale or printf dependency.
static char *hundredths(char *dst, double v, bool trim) {
    if (v < 0) {
        *dst++ = '-';
        v = -v;
    }
    int scaled = (int)number(v * 100.0 + 0.5);
    integer_text(dst, scaled / 100);
    while (*dst)
        ++dst;
    if (!trim || scaled % 100) {
        *dst++ = '.';
        *dst++ = '0' + (scaled / 10) % 10;
        if (!trim || scaled % 10) *dst++ = '0' + scaled % 10;
        *dst = 0;
    }
    return dst;
}
static void series_row(Json *row, CoinSeries *c, int index, int step) {
    static const char *names[] = {"Voltaris", "Nimbex", "Quorra", "Helion",
                                  "Brisk",    "Tessel", "Orvane", "Kalypt"};
    static const char *colors[] = {"#f59e0b", "#6366f1", "#10b981", "#ef4444", "#0ea5e9", "#a855f7"};
    series_advance(c, index, step);
    double low = c->series[0], high = low;
    for (int j = 1; j < SAMPLES; ++j) {
        low = choose(low, c->series[j], 1);
        high = choose(high, c->series[j], 0);
    }
    double span = choose(high - low, 1e-9, 0), y = 0;
    char *p = c->points;
    // A point occupies at most twelve bytes including the separator.
    static_assert(SAMPLES * 12 < CAP);
    for (int j = 0; j < SAMPLES; ++j) {
        if (j) *p++ = ' ';
        y = 32.0 - (c->series[j] - low) / span * 32.0;
        p = hundredths(p, j * 96.0 / (SAMPLES - 1), true);
        *p++ = ',';
        p = hundredths(p, y, true);
    }
    double last = c->series[SAMPLES - 1];
    if (c->series[0] == 0) {
        overflow = 1;
        return;
    }
    double change = (last / c->series[0] - 1.0) * 100.0;
    c->id[0] = 'c';
    integer_text(c->id + 1, index);
    const char *name = names[index % 8];
    int n = 0;
    for (; name[n]; ++n)
        c->name[n] = name[n];
    integer_text(c->name + n, index / 8);
    for (int j = 0; j < 3; ++j)
        c->ticker[j] = name[j] >= 'a' ? name[j] - 32 : name[j];
    c->letter[0] = name[0];
    c->price[0] = '$';
    hundredths(c->price + 1, last, false);
    p = c->change;
    if (change >= 0) *p++ = '+';
    p = hundredths(p, change, false);
    *p++ = '%';
    *p = 0;
    static const char *keys[] = {"id", "name", "ticker", "letter", "color", "price", "change"};
    const char *values[] = {c->id,    c->name,  c->ticker, c->letter, colors[index % 6],
                            c->price, c->change};
    for (int j = 0; j < 7; ++j)
        c->fields[j] = (Json){.key = keys[j], .kind = J_STRING, .text = values[j]};
    c->fields[7] = (Json){.key = "up", .kind = J_BOOL, .number = change >= 0};
    c->fields[8] = (Json){.key = "points", .kind = J_STRING, .text = c->points};
    c->fields[9] = (Json){.key = "lastX", .kind = J_NUMBER, .number = 96};
    c->fields[10] = (Json){.key = "lastY", .kind = J_NUMBER, .number = y};
    *row = provider_object(c->fields, 11);
}
[[maybe_unused]] static const Json *coins_record(double version) {
    static CoinSeries data[EX_COINS];
    static Json rows[EX_COINS], list = {.kind = J_ARRAY, .count = EX_COINS, .first = rows};
    if (!(version >= 0 && version <= 2147483647.0)) {
        overflow = 1;
        return NULL;
    }
    for (int i = 0; i < EX_COINS; ++i) {
        CoinSeries *c = &data[i];
        int step = i % 3 == 0 ? (int)version : 0;
        if (c->id[0] && c->step == step) continue;
        if (step - c->step > 100000) {
            overflow = 1;
            return NULL;
        }
        series_row(&rows[i], c, i, step);
        rows[i].next = i + 1 < EX_COINS ? &rows[i + 1] : NULL;
    }
    return &list;
}
