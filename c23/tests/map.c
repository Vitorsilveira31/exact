// Interact with the compiled original map. No network requests required.
#include "exact.h"
#include <stdio.h>
#include <string.h>
static int errors;
#define CHECK(c)                                                                                        \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "map line %d: %s\n", __LINE__, #c);                                         \
            ++errors;                                                                                   \
        }                                                                                               \
    } while (0)
static int find(const char *id) {
    int at = -1;
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(ex_id(i), id)) {
            CHECK(at < 0);
            at = i;
        }
    return at;
}
static void shown(const char *id, const char *text) { CHECK(!strcmp(ex_text(find(id)), text)); }
static const char *property(int i, const char *key) {
    for (int j = 0; j < ex_style_count(i); ++j)
        if (!strcmp(ex_style_key(i, j), key)) return ex_style_value(i, j);
    CHECK(0);
    return "";
}
int main(void) {
    ex_init();
    CHECK(ex_ready());
    int map = find("map");
    CHECK(map > 0 && ex_event_mask(map) == (EX_CHANGE | EX_MOVEEND));
    CHECK(strstr(ex_map_config(), "tile.openstreetmap.org/{z}/{x}/{y}.png"));
    CHECK(strstr(ex_map_config(), "© OpenStreetMap contributors"));
    CHECK(!strstr(ex_map_config(), "apiKey"));
    CHECK(!strcmp(property(map, "latitude"), "37.7946"));
    CHECK(!strcmp(property(map, "longitude"), "-122.404"));
    CHECK(!strcmp(property(map, "zoomLevel"), "15"));
    const char *pins = property(map, "markers");
    CHECK(strstr(pins, "\"title\":\"Ferry Building\",\"badge\":null"));
    CHECK(strstr(pins, "\"title\":\"Coit Tower\""));
    CHECK(strstr(pins, "\"title\":\"Dragon Gate\""));
    CHECK(strstr(pins, "\"title\":\"Union Square\""));
    CHECK(find("zoom-out") == -1);
    CHECK(ex_press(find("pick-coit")));
    shown("selected", "Selected: coit");
    shown("picks", "Pins selected on the map: 0");
    CHECK(ex_event(map, EX_CHANGE, "ferry"));
    shown("selected", "Selected: ferry");
    shown("picks", "Pins selected on the map: 1");
    CHECK(!strcmp(property(map, "selected"), "ferry"));
    CHECK(ex_press(find("toggle-badges")));
    shown("toggle-badges", "Pins");
    const char *badges = property(map, "markers");
    CHECK(strstr(badges, "\"label\":\"$24\""));
    CHECK(strstr(badges, "\"label\":\"4.9 ★\""));
    CHECK(strstr(badges, "\"selected\":{\"backgroundColor\":\"light-dark(#4338ca, #6366f1)\""));
    CHECK(ex_viewport(920, 650, 0, EX_NO_POINTER));
    CHECK(!ex_event(map, EX_MOVEEND, "{\"zoom\":null}"));
    CHECK(!ex_event(map, EX_MOVEEND, "{\"zoom\":-1}"));
    CHECK(!ex_event(find("picks"), EX_CHANGE, "coit"));
    CHECK(ex_event(map, EX_MOVEEND, "{\"zoom\":17.8,\"latitude\":37,\"longitude\":-122}"));
    shown("zoom", "Zoom: 17.8");
    CHECK(ex_press(find("zoom-in")));
    shown("zoom", "Zoom: 19");
    CHECK(ex_disabled(find("zoom-in")));
    CHECK(ex_event(map, EX_MOVEEND, "{\"zoom\":4}"));
    CHECK(ex_press(find("zoom-out")));
    shown("zoom", "Zoom: 3");
    CHECK(ex_disabled(find("zoom-out")));
    printf("Map Demo, %d failures\n", errors);
    return !!errors;
}
