// Drive the original activity mappings through an in-memory host.
#include "exact.h"
#include <stdio.h>
#include <string.h>
static int errors;
#define CHECK(c)                                                                                        \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "activity line %d: %s\n", __LINE__, #c);                                    \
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
static int send(const char *key, int op) {
    CHECK(ex_press(find(key)));
    shown("send", "sending");
    CHECK(ex_activity_op() == op);
    return ex_activity_token();
}
static int first(void) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(ex_id(i), "activity")) return i;
    return -1;
}
int main(void) {
    ex_init();
    CHECK(ex_ready() && !ex_activity_token() && find("start-departure") == -1);
    shown("route", "Route home · 0 presses");
    CHECK(ex_go("/detail"));
    shown("route", "Route detail · 0 presses");
    CHECK(!ex_run_tool("unknown") && ex_run_tool("tally"));
    shown("route", "Route detail · 1 press");
    CHECK(ex_go("/") && ex_run_tool("tally"));
    shown("route", "Route home · 2 presses");
    const double epoch = 1788220800000.;
    CHECK(ex_activity_enable(epoch));
    ex_set_time(600);
    shown("send", "ok");
    int token = send("start-departure", 1);
    CHECK(token > 0 && !strcmp(ex_activity_kind(), "departure"));
    CHECK(!strcmp(ex_activity_title(), "Departure 1") && !strcmp(ex_activity_detail(), "Platform 2"));
    CHECK(ex_activity_time() == epoch + 600600 && ex_activity_progress() == .25);
    CHECK(!ex_activity_ack(token + 1, "wrong", 0) && ex_activity_ack(token, "a", 1));
    shown("activity", "departure active promoted");
    token = send("start-elapsed", 1);
    CHECK(ex_activity_time() == epoch - 179400 && ex_activity_progress() == -1);
    CHECK(ex_activity_ack(token, "b", 0));
    token = send("update-first", 2);
    CHECK(!strcmp(ex_activity_id(), "a") && !strcmp(ex_activity_chip(), "+10m"));
    CHECK(!strcmp(ex_activity_alert(), "Delayed by 10 minutes") && ex_activity_progress() == .5);
    CHECK(ex_activity_ack(token, "a", 0));
    token = send("end-first-kept", 4);
    CHECK(ex_activity_ack(token, "a", 0) && !strcmp(ex_text(first()), "departure ended"));
    token = send("end-first", 3);
    CHECK(!strcmp(ex_activity_id(), "b") && ex_activity_ack(token, "b", 0));
    shown("activity", "departure ended");
    token = send("start-alert", 1);
    CHECK(!strcmp(ex_activity_kind(), "alert") && ex_activity_ack(token, "", 0));
    shown("send", "refused");
    CHECK(ex_activity_reset() && first() == -1);
    CHECK(ex_activity_restore("previous", 0, 1));
    shown("activity", "departure active promoted");
    CHECK(ex_run_tool("startDeparture") && ex_activity_ack(ex_activity_token(), "c", 0));
    shown("send", "ok");
    printf("Activity Fixture, %d failures\n", errors);
    return errors != 0;
}
