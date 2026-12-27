// Drive the original apps/weather-now/app.contract without contacting a service.
#include "exact.h"
#include <stdio.h>
#include <string.h>

static int errors;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "Weather line %d: %s\n", __LINE__, #c); ++errors; } } while (0)

static int find(const char *id) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(ex_id(i), id)) return i;
    return -1;
}
static int contains_text(const char *text) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(ex_text(i), text)) return 1;
    return 0;
}
static int answer(int slot, const char *json) {
    return ex_respond(slot, ex_request_token(slot), json, json ? (int)strlen(json) : 0);
}
int main(void) {
    ex_init();
    CHECK(ex_ready() && ex_request_count() == 2);
    CHECK(find("loading") >= 0 && find("retry") < 0);
    CHECK(!strcmp(ex_text(find("city")), "Berlin"));
    CHECK(strstr(ex_request_url(0), "latitude=52.52&longitude=13.41") != NULL);
    CHECK(!ex_request_token(1));
    int token = ex_request_token(0);
    CHECK(answer(0, NULL));
    CHECK(!strcmp(ex_text(find("error")), "The weather couldn't be reached."));
    CHECK(ex_press(find("retry")));
    CHECK(!ex_respond(0, token, "{}", 2));
    CHECK(answer(0, NULL));
    CHECK(find("error") >= 0);
    const char *bad[] = { "{}", "{\"current\":{}}", "{", "{\"current\":null}",
        "{\"current\":false}", "[1,2,]", "\"\\ud800\"", "\"\\uDC00\"", "\"\xc0\x80\"" };
    for (unsigned i = 0; i < sizeof bad / sizeof *bad; ++i) {
        CHECK(ex_press(find("retry")));
        CHECK(answer(0, bad[i]));
        CHECK(find("error") >= 0 && find("temp") < 0);
    }
    CHECK(ex_press(find("retry")));
    CHECK(answer(0, "{\"current\":{\"temperature_2m\":-2.5,\"wind_speed_10m\":1.55e1,"
                    "\"relative_humidity_2m\":75,\"apparent_temperature\":-4.7}}"));
    CHECK(!strcmp(ex_text(find("temp")), "-2°"));
    CHECK(!strcmp(ex_text(find("feels")), "Feels like -5°"));
    CHECK(!strcmp(ex_text(find("wind")), "Wind 16 km/h · Humidity 75%"));
    CHECK(ex_input(find("query"), "  R  "));
    CHECK(!ex_request_token(1));
    CHECK(ex_input(find("query"), "Rio"));
    token = ex_request_token(1);
    CHECK(token > 0);
    CHECK(ex_input(find("query"), " São & + "));
    CHECK(strstr(ex_request_url(1), "?name=S%C3%A3o%20%26%20%2B&") != NULL);
    CHECK(!ex_respond(1, token, "{}", 2));
    CHECK(find("none") < 0);
    CHECK(answer(1, "{}"));
    CHECK(find("none") >= 0);
    CHECK(ex_input(find("query"), "Sao"));
    CHECK(answer(1, "{\"results\":[{\"name\":\"S\\u00e3o Paulo\",\"id\":41,\"latitude\":-23.55,"
                    "\"longitude\":-46.63,\"country\":\"Brasil\",\"admin1\":\"SP\"},"
                    "{\"name\":\"\\ud83d\\ude00\",\"id\":57,\"latitude\":1,\"longitude\":-1}]}"));
    CHECK(contains_text("SP, Brasil") && contains_text("😀"));
    CHECK(ex_rich_button(find("place-41")) && find("place-57") >= 0);
    CHECK(ex_press(find("place-41")));
    CHECK(!strcmp(ex_text(find("city")), "São Paulo"));
    CHECK(strstr(ex_request_url(0), "latitude=-23.55&longitude=-46.63") != NULL);
    CHECK(find("place-41") < 0 && find("temp") < 0 && find("loading") >= 0);
    CHECK(!ex_request_token(1) && !ex_respond(-1, 1, NULL, 0));
    CHECK(ex_respond(0, ex_request_token(0), "x", 65536));
    CHECK(find("error") >= 0);
    printf("Weather Now, %d failures\n", errors);
    return errors != 0;
}
