// Synthetic data only. Exercise the actual app and its serialized calls.
#include "exact.h"
#include <stdio.h>
#include <string.h>
static int errors;
#define CHECK(c)                                                                                        \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "people line %d: %s\n", __LINE__, #c);                                      \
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
static int service(const char *name) {
    for (int i = 0; i < ex_service_count(); ++i)
        if (!strcmp(ex_service_name(i), name)) return i;
    CHECK(0);
    return -1;
}
static void answer(int i, const char *json) {
    int token = ex_service_token(i);
    CHECK(token > 0);
    CHECK(ex_service_reply(i, token, json, (int)strlen(json)));
    CHECK(!ex_service_token(i));
    CHECK(!ex_service_reply(i, token, "{}", 2));
}
int main(void) {
    ex_init();
    CHECK(ex_ready() && ex_service_count() == 9 && !ex_request_count());
    for (int i = 0; i < 9; ++i)
        CHECK((ex_service_token(i) > 0) == (i < 5));
    CHECK(!ex_service_reply(-1, 1, "{}", 2) && !ex_service_reply(9, 1, "{}", 2));
    int people = service("queryContacts"), events = service("calendarEvents");
    CHECK(!strcmp(ex_service_args(people), "{\"properties\":[\"name\",\"email\"]}"));
    CHECK(!strcmp(ex_service_args(events), "{\"start\":1788220800000,\"end\":1793491200000}"));
    shown("chosen", "none");
    shown("saved", "");
    shown("edited", "");
    answer(service("contactsStatus"), "{\"state\":\"granted\",\"access\":\"limited\"}");
    answer(service("calendarStatus"), "{\"state\":\"denied\",\"access\":\"unknown\"}");
    answer(events, "{\"events\":[{\"title\":\"☀️\"},{\"title\":\"Reunião\"}]}");
    answer(service("calendars"), "{\"calendars\":[{\"title\":\"Casa\"},{\"title\":\"Trabalho\"}]}");
    int old = ex_service_token(people);
    CHECK(ex_service_refresh(people) > old && !ex_service_reply(people, old, "{}", 2));
    answer(people,
           "{\"contacts\":[{\"name\":[\"João\",\"Lima\"]},{\"name\":null},{},{\"name\":[\"李\"]}]}");
    shown("contacts-status", "granted limited");
    shown("calendar-status", "denied unknown");
    shown("contacts", "João Lima, -, -, 李");
    shown("calendars", "Casa, Trabalho");
    shown("events", "☀️, Reunião");
    int pick = service("selectContacts"), save = service("saveEvent"), edit = service("showEventEditor");
    CHECK(!ex_service_refresh(pick));
    CHECK(ex_press(find("pick")));
    CHECK(!strcmp(ex_service_args(pick), "{\"properties\":[\"name\",\"email\"],\"multiple\":true}"));
    answer(pick, "{\"contacts\":[{\"name\":[\"Ana\"]}]}");
    shown("chosen", "Ana");
    CHECK(ex_press(find("save")) && ex_press(find("edit")));
    const char *args = ex_service_args(save);
    CHECK(strstr(args, "\"event\":{\"id\":null"));
    CHECK(strstr(args, "\"title\":\"Fixture event\""));
    CHECK(strstr(args, "\"start\":\"2026-09-16T08:00:00\""));
    CHECK(strstr(args, "\"duration\":\"PT30M\""));
    CHECK(strstr(args, "\"timeZone\":\"UTC\""));
    CHECK(strstr(args, "\"showWithoutTime\":false"));
    CHECK(!strcmp(args, ex_service_args(edit)));
    answer(edit, "{\"action\":\"saved\"}");
    answer(save, "{\"title\":\"Encontro\",\"timeZone\":\"UTC\"}");
    shown("edited", "saved");
    shown("saved", "Encontro UTC");
    CHECK(ex_press(find("save")));
    answer(save, "{\"title\":\"Local\"}");
    shown("saved", "Local floating");
    CHECK(ex_press(find("raise")));
    answer(service("requestFullCalendarAccess"), "{\"error\":\"denied\"}");
    CHECK(ex_press(find("pick")));
    answer(pick, "{");
    shown("chosen", "none");
    char page[8192] = "{\"events\":[";
    for (int i = 0; i < 150; ++i)
        strcat(page, i ? ",{\"title\":\"Some event\"}" : "{\"title\":\"Some event\"}");
    strcat(page, "]}");
    CHECK(ex_service_refresh(events) > 0);
    answer(events, page);
    CHECK(strlen(ex_text(find("events"))) == 150 * 12 - 2);
    shown("contacts", "João Lima, -, -, 李");
    ex_init();
    shown("chosen", "none");
    answer(service("contactsStatus"), "{}");
    answer(people, "{\"contacts\":[]}");
    shown("contacts", "");
    printf("Contacts & calendar, %d failures\n", errors);
    return !!errors;
}
