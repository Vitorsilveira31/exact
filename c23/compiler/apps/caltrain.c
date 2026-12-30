// apps/caltrain/data/src/lib.rs and widget.rs
#include "../base/flags.h"
#if EXACT_RUST_SOURCES && EXACT_CALTRAIN
#include "source.h"

struct coordinates {
    double lat, lon;
};
struct station {
    struct slice id, name;
    unsigned zone;
    struct coordinates location;
    double offset_min;
};
static const struct station stations[] = {
    {TEXT("sf"), TEXT("San Francisco"), 1, {37.7765, -122.3947}, 0},
    {TEXT("22nd"), TEXT("22nd Street"), 1, {37.7573, -122.3920}, 5},
    {TEXT("millbrae"), TEXT("Millbrae"), 2, {37.6003, -122.3868}, 20},
    {TEXT("sanmateo"), TEXT("San Mateo"), 2, {37.5680, -122.3240}, 27},
    {TEXT("redwood"), TEXT("Redwood City"), 3, {37.4855, -122.2310}, 38},
    {TEXT("paloalto"), TEXT("Palo Alto"), 3, {37.4436, -122.1647}, 45},
    {TEXT("mv"), TEXT("Mountain View"), 4, {37.3947, -122.0763}, 52},
    {TEXT("sunnyvale"), TEXT("Sunnyvale"), 4, {37.3784, -122.0312}, 57},
    {TEXT("sj"), TEXT("San Jose Diridon"), 4, {37.3297, -121.9023}, 70},
};
enum { STATION_COUNT = sizeof stations / sizeof *stations };
static const double day_start_ms = 1787875200000.0;
static const struct {
    struct slice name;
    double every, speed;
} services[] = {{TEXT("Local"), 5, 1}, {TEXT("Limited"), 25, 0.8}, {TEXT("Express"), 45, 0.6}};

static const struct station *station(struct slice id) {
    for (unsigned i = 0; i < STATION_COUNT; ++i)
        if (slice_equal(stations[i].id, id))
            return &stations[i];
    return nullptr;
}

static struct plan_value number(double value) {
    return (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = value};
}

static double distance_m(struct coordinates a, struct coordinates b) {
    const double radians = 3.141592653589793 / 180.0;
    double lat1 = a.lat * radians, lat2 = b.lat * radians;
    double lon1 = a.lon * radians, lon2 = b.lon * radians;
    double lat = sin((lat2 - lat1) / 2), lon = sin((lon2 - lon1) / 2);
    double h = lat * lat + cos(lat1) * cos(lat2) * (lon * lon);
    return 2 * 6371000.0 * asin(sqrt(h));
}

static struct plan_value station_value(const struct station *s, double distance) {
    return plan_value_record(LIST_OF(struct plan_value_list, plan_value_str(s->id), plan_value_str(s->name),
                                     number(s->zone), number(round(distance))));
}

struct nearby {
    const struct station *station;
    double distance;
};
static int by_distance(const void *left, const void *right) {
    const struct nearby *a = left, *b = right;
    return (a->distance > b->distance) - (a->distance < b->distance);
}

static struct plan_value station_list(struct coordinates location, struct slice search, bool nearest,
                                      unsigned count) {
    struct nearby matches[STATION_COUNT];
    unsigned length = 0;
    for (unsigned i = 0; i < STATION_COUNT; ++i) {
        const struct station *s = &stations[i];
        if (!search.length || slice_contains(slice_lower(s->name), search))
            matches[length++] = (struct nearby){s, distance_m(location, s->location)};
    }
    if (nearest)
        sort(matches, length, sizeof *matches, by_distance);
    struct plan_value_list results = {};
    for (unsigned i = 0; i < length && i < count; ++i)
        PUSH(&results, station_value(matches[i].station, matches[i].distance));
    return plan_value_list(results);
}

struct departure {
    double at;
    struct plan_value value;
};
LIST(departures, struct departure);
static int by_time(const void *left, const void *right) {
    const struct departure *a = left, *b = right;
    return (a->at > b->at) - (a->at < b->at);
}

static void departures(struct departures *trains, const struct station *s, bool north, double day,
                       double now) {
    if (s == &stations[north ? 0 : STATION_COUNT - 1])
        return;
    struct slice direction = north ? TEXT("north") : TEXT("south");
    struct slice headsign = north ? TEXT("San Francisco") : TEXT("San Jose");
    double offset = north ? -s->offset_min : s->offset_min;
    for (unsigned i = 0; i < sizeof services / sizeof *services; ++i) {
        unsigned train = 100 + i * 100 + north;
        for (double minute = 5 * 60 + i * 7; minute < 23 * 60; minute += services[i].every * 6, train += 2) {
            double at = minute + offset * services[i].speed;
            if (at < 0 || at >= 24 * 60)
                continue;
            double time = day_start_ms + at * 60000;
            if (day != day_start_ms)
                time = time - day_start_ms + day;
            if (time < now)
                continue;
            struct slice id = format("{}-{}-{}", s->id, direction, train);
            struct plan_value row = plan_value_record(LIST_OF(struct plan_value_list, plan_value_str(id),
                                                              number(train), plan_value_str(services[i].name),
                                                              plan_value_str(headsign), number(time)));
            PUSH(trains, ((struct departure){time, row}));
        }
    }
}

static struct plan_value board(const struct station *s, bool north, double now) {
    struct departures trains = {};
    departures(&trains, s, north, day_start_ms, now);
    SORT(&trains, by_time);
    struct plan_value_list results = {};
    EACH (train, trains)
        PUSH(&results, train->value);
    return plan_value_list(results);
}

// Widget updates use two days of departures so the last train can roll into tomorrow's service.
static struct plan_value timeline(double now) {
    const double day_ms = 86400000;
    double today = (trunc(now / day_ms) - (fmod(now, day_ms) < 0)) * day_ms;
    const struct station *s = station(TEXT("mv"));
    struct departures trains = {};
    for (unsigned i = 0; i < 2; ++i) {
        double day = today + i * day_ms;
        departures(&trains, s, true, day, now);
        departures(&trains, s, false, day, now);
    }
    SORT(&trains, by_time);
    struct plan_value_list rows = {};
    double previous = 0;
    unsigned first = 0;
    for (uint32_t i = 0; i <= trains.count && rows.count < 20; ++i) {
        double date = i ? trains.at[i - 1].at + 1 : now;
        if (i && date == previous)
            continue;
        previous = date;
        while (first < trains.count && trains.at[first].at < date)
            ++first;
        struct plan_value_list next = {};
        for (unsigned j = first; j < trains.count && next.count < 2; ++j)
            PUSH(&next, trains.at[j].value);
        struct plan_value props = plan_value_record(
            LIST_OF(struct plan_value_list, plan_value_str(s->name), plan_value_list(next)));
        PUSH(&rows, plan_value_record(LIST_OF(struct plan_value_list, number(date), props)));
    }
    return plan_value_list(rows);
}

static bool bad(struct data_error *error, struct slice why) {
    *error = (struct data_error){.kind = DATA_ERROR_BAD_ARGUMENTS, .bad_arguments = why};
    return false;
}
static bool location(struct plan_value arg, struct coordinates *out, struct data_error *error) {
    if (arg.kind == PLAN_VALUE_RECORD && arg.record.count == 2) {
        struct plan_value lat = arg.record.at[0], lon = arg.record.at[1];
        if (lat.kind == PLAN_VALUE_NUMBER && lon.kind == PLAN_VALUE_NUMBER && lat.number >= -90
            && lat.number <= 90 && lon.number >= -180 && lon.number <= 180) {
            *out = (struct coordinates){lat.number, lon.number};
            return true;
        }
    }
    return bad(error, TEXT("location"));
}
static bool finite_number(struct plan_value arg) {
    return arg.kind == PLAN_VALUE_NUMBER && isfinite(arg.number);
}

bool caltrain_query(struct slice source, struct plan_value_list args, struct plan_value *out,
                    struct data_error *error) {
    unsigned arity;
    if (slice_is(source, "defaultLocation"))
        arity = 0;
    else if (slice_in(source, "nextTrains", "stations"))
        arity = 1;
    else if (slice_in(source, "station", "nearest", "search"))
        arity = 2;
    else if (slice_is(source, "board"))
        arity = 3;
    else {
        *error = (struct data_error){.kind = DATA_ERROR_UNKNOWN_SOURCE, .unknown_source = source};
        return false;
    }
    if (args.count != arity)
        return bad(error, format("expected {} arguments, got {}", arity, args.count));

    if (slice_is(source, "defaultLocation")) {
        struct coordinates mv = station(TEXT("mv"))->location;
        *out = plan_value_record(LIST_OF(struct plan_value_list, number(mv.lat), number(mv.lon)));
        return true;
    }
    if (slice_is(source, "nextTrains")) {
        if (!finite_number(args.at[0]))
            return bad(error, TEXT("argument 0"));
        *out = timeline(args.at[0].number);
        return true;
    }
    struct coordinates loc;
    if (slice_in(source, "stations", "nearest")) {
        TRY(location(args.at[0], &loc, error));
        unsigned count = STATION_COUNT;
        bool nearest = slice_is(source, "nearest");
        if (nearest) {
            if (!finite_number(args.at[1]))
                return bad(error, TEXT("argument 1"));
            double n = args.at[1].number;
            if (n < 0 || n > STATION_COUNT || n != trunc(n))
                return bad(error, TEXT("count"));
            count = (unsigned)n;
        }
        *out = station_list(loc, TEXT(""), nearest, count);
        return true;
    }
    if (args.at[0].kind != PLAN_VALUE_STR)
        return bad(error, TEXT("argument 0"));
    struct slice id = args.at[0].str;
    bool is_board = slice_is(source, "board");
    bool north = false;
    if (is_board) {
        if (args.at[1].kind != PLAN_VALUE_STR)
            return bad(error, TEXT("argument 1"));
        if (!finite_number(args.at[2]))
            return bad(error, TEXT("argument 2"));
        north = slice_is(args.at[1].str, "north");
        if (!north && !slice_is(args.at[1].str, "south"))
            return bad(error, TEXT("direction"));
    } else {
        TRY(location(args.at[1], &loc, error));
        if (slice_is(source, "search")) {
            *out = station_list(loc, slice_lower(id), false, STATION_COUNT);
            return true;
        }
    }
    const struct station *s = station(id);
    if (!s) {
        *error = (struct data_error){.kind = DATA_ERROR_UNAVAILABLE, .unavailable = format("station {}", id)};
        return false;
    }
    *out = is_board ? board(s, north, args.at[2].number) : station_value(s, distance_m(loc, s->location));
    return true;
}
#endif
