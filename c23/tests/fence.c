// Synthetic host replies only. No OS alert, position or notification.
#include "exact.h"
#include <stdio.h>
#include <string.h>
static int errors;
#define CHECK(c)                                                                                        \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "fence line %d: %s\n", __LINE__, #c);                                       \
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
int main(void) {
    ex_init();
    CHECK(ex_ready() && !ex_fence_token());
    shown("absent", "Geofencing is not available here");
    shown("status", "status: false unknown");
    CHECK(find("add-one") == -1 && ex_fence_status(1, EX_GEO_PROMPT));
    CHECK(ex_press(find("arrive-switch")));
    int token = ex_fence_token();
    CHECK(token > 0 && !strcmp(ex_fence_name(), "station:pa"));
    CHECK(ex_fence_latitude() == 37.4434 && ex_fence_longitude() == -122.1649 &&
          ex_fence_radius() == 200);
    CHECK(ex_fence_status(1, EX_GEO_DENIED) && ex_fence_ack(token, 0));
    shown("status", "status: true denied");
    CHECK(find("explain") >= 0 && !ex_checked(find("arrive-switch")));
    CHECK(ex_fence_status(1, EX_GEO_GRANTED) && ex_press(find("arrive-switch")));
    CHECK(!ex_fence_ack(token, 1) && ex_fence_ack(ex_fence_token(), 1));
    shown("count", "fences: 1");
    CHECK(ex_checked(find("arrive-switch")));
    CHECK(!ex_fence_event("unknown", 1, 0));
    CHECK(ex_fence_event("station:pa", 1, 1788220800000.));
    shown("heard", "entered station:pa at 1788220800000");
    shown("arrivals", "arrivals: 1");
    CHECK(!strcmp(ex_notification_title(), "Arrived"));
    CHECK(!strcmp(ex_notification_body(), "You are near station:pa"));
    ex_notification_done();
    CHECK(ex_fence_event("station:pa", 0, 1788220800010.));
    shown("heard", "left station:pa");
    CHECK(!*ex_notification_title() && !*ex_notification_body());
    CHECK(ex_press(find("arrive-switch")) && ex_fence_remove() && ex_fence_ack(ex_fence_token(), 1));
    CHECK(!ex_fence_event("station:pa", 1, 0));
    shown("count", "fences: 0");
    for (int j = 0; j < 20; ++j) {
        CHECK(ex_press(find("add-one")));
        CHECK(ex_fence_radius() == 150 && ex_fence_latitude() == 37. + j / 100.);
        CHECK(ex_fence_ack(ex_fence_token(), 1));
    }
    CHECK(ex_press(find("add-one")) && !ex_fence_token());
    shown("count", "fences: 20");
    CHECK(!ex_fence_restore("extra", 0, 0, 150));
    ex_init();
    CHECK(!ex_fence_restore("", 0, 0, 150) && !ex_fence_restore("bad", -91, 0, 100));
    CHECK(ex_fence_status(1, EX_GEO_GRANTED));
    CHECK(ex_fence_restore("station:pa", 37.4434, -122.1649, 200));
    CHECK(ex_fence_restore("station:pa", 37.4434, -122.1649, 210));
    shown("count", "fences: 1");
    printf("Geofence Fixture, %d failures\n", errors);
    return errors != 0;
}
