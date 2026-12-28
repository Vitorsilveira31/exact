// Run original Contract roots with providers supplied by the embedding host.
#include "exact.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int reads, writes;
static const char *answer;
static char last_args[4096];
static int request(const char *name, const char *args, int write, char *reply, int capacity) {
    if (write) ++writes;
    else ++reads;
    assert(strlen(args) < sizeof last_args);
    strcpy(last_args, args);
    if (!strcmp(name, "stations")) {
        assert(!write);
        if (!strcmp(args, "[\"desc\"]"))
            return snprintf(reply, capacity, "[{\"id\":\"b\",\"name\":\"Porto\"},{\"id\":\"a\",\"name\":\"Lisboa\"}]");
        assert(!strcmp(args, "[\"asc\"]") || !strcmp(args, "[]"));
    }
    if (!strcmp(name, "tick")) assert(write && !strcmp(args, "[]"));
    if (!strcmp(name, "loadQuestions") || !strcmp(name, "loadPeople")) {
        assert(!write && args[0] == '[' && args[1] == '[');
        return snprintf(reply, capacity, "[]");
    }
    if (!strcmp(name, "loadPosts")) {
        if (!strcmp(args, "[[]]")) return snprintf(reply, capacity, "[]");
        assert(!strcmp(args, "[[\"42\"]]"));
    }
    if (!strcmp(name, "departures")) {
        assert(!strcmp(args, "[\"mv\"]") || !strcmp(args, "[\"alt\"]"));
        return snprintf(reply, capacity, "[{\"id\":\"alt\",\"train\":1,\"at\":60000}]");
    }
    if (!strcmp(name, "echo")) {
        assert(!write && args[0] == '[' && args[1] == '{');
        return snprintf(reply, capacity, "%.*s", (int)strlen(args) - 2, args + 1);
    }
    return answer ? snprintf(reply, capacity, "%s", answer) : -1;
}

static int node(const char *id) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && (!strcmp(ex_id(i), id) || !strcmp(ex_label_id(i), id))) return i;
    fprintf(stderr, "Missing visible node %s\n", id);
    assert(false);
    return -1;
}

static void expect(const char *id, const char *text) {
    const char *got = ex_text(node(id));
    if (strcmp(got, text)) fprintf(stderr, "%s expected %s, got %s\n", id, text, got);
    assert(!strcmp(got, text));
}

static void press(const char *id) {
    assert(ex_press(node(id)));
    assert(ex_ready());
}

static int first(const char *prefix) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strncmp(ex_id(i), prefix, strlen(prefix))) return i;
    return -1;
}

int main(int argc, char **argv) {
    assert(argc == 2);
    const char *name = argv[1];
    ex_set_worker(request);
    if (!strcmp(name, "use/app")) {
        answer = "[{\"id\":\"a\",\"name\":\"Estação\"}]";
        ex_init();
        assert(ex_ready() && reads == 1);
        press("station-a");
        expect("picked", "a");
        assert(reads == 1 && !writes);
        // Neither malformed JSON nor a missing or mistyped field can
        // publish a partial row or reuse data from an earlier session.
        const char *invalid[] = {"{", "[{\"id\":\"a\"}]", "[{\"id\":\"a\",\"name\":false}]",
                                 "[{\"id\":\"a\",\"name\":\"first\",\"name\":\"second\"}]", NULL};
        for (size_t i = 0; i < sizeof invalid / sizeof *invalid; ++i) {
            answer = invalid[i];
            ex_init();
            assert(first("station-") == -1);
        }
        ex_set_worker(NULL);
        ex_init();
        assert(first("station-") == -1);
    } else if (!strcmp(name, "instance")) {
        answer = "[{\"id\":\"a\",\"name\":\"Lisboa\"},{\"id\":\"b\",\"name\":\"Porto\"}]";
        ex_init();
        expect("name-a", "Lisboa");
        press("count-a");
        expect("count-text-a", "a 1 2");
        expect("count-text-b", "b 0 0");
        int before = node("name-a");
        press("flip");
        assert(before != node("name-a") && reads == 2);
        expect("name-a", "Lisboa");
        expect("count-text-a", "a 1 2");
    } else if (!strcmp(name, "list-construction")) {
        answer = "[{\"id\":\"a\",\"title\":\"One\"},{\"id\":\"b\",\"title\":\"Two\"}]";
        ex_init();
        expect("shown", "a");
        expect("lengths", "2,0,2");
        press("b");
        expect("picked", "b");
        press("fold-a");
        expect("collapsed", "a");
        press("clear");
        expect("picked", "");
        assert(reads == 1);
    } else if (!strcmp(name, "records")) {
        ex_init();
        expect("echoed", "Groceries pinned");
        press("retitle");
        expect("title", "Errands");
        expect("dirty", "dirty");
        assert(reads == 1);
        press("save");
        expect("echoed", "Errands pinned");
        expect("dirty", "clean");
        assert(reads == 2);
    } else if (!strcmp(name, "routes")) {
        answer = "[{\"id\":\"42\",\"title\":\"News\",\"person\":\"7\"}]";
        ex_init();
        assert(reads == 3 && first("post-title-") == -1);
        assert(ex_press(first("push-post-")));
        assert(reads == 4 && first("post-title-") >= 0);
        assert(!strcmp(ex_text(first("post-title-")), "News"));
    } else if (!strcmp(name, "now-screen")) {
        answer = "[{\"id\":\"alt\",\"name\":\"Alternate\"}]";
        ex_init();
        expect("count", "1 trains");
        press("dep-alt");
        expect("selected", "at alt");
        assert(reads == 3);
    } else if (!strcmp(name, "search")) {
        answer = "[{\"code\":\"12\",\"name\":\"Porto\",\"file\":\"a.md\"}]";
        ex_init();
        expect("kind-12", "markdown");
        assert(ex_input(node("typed"), "1"));
        expect("hit-12", "*");
        expect("named", "0 named");
        assert(reads == 1);
    } else if (!strcmp(name, "lists")) {
        answer = "[{\"id\":\"b\",\"series\":[0,10],\"lo\":0,\"hi\":10,\"flash\":true,\"tags\":[\"x\",\"\",\"y\"]}]";
        ex_init();
        expect("tagged", "1 tagged");
        expect("ids", "1. b");
        expect("tags-b", "x·y");
        expect("flash-b", "*");
        int chart = node("chart-b"), matched = 0;
        for (int i = 0; i < ex_style_count(chart); ++i)
            if (!strcmp(ex_style_key(chart,i), "points"))
                matched = !strcmp(ex_style_value(chart,i), "0,32 96,0");
        assert(matched && reads == 1 && !writes);
    } else if (!strcmp(name, "empty-list")) {
        ex_init();
        expect("count", "0 coins");
        answer = "[{\"id\":\"b\",\"tags\":[]},{\"id\":\"c\",\"tags\":[\"hot\"]}]";
        press("tick");
        expect("count", "2 coins");
        press("toggle");
        expect("shown", "b,c");
        press("pick-b");
        expect("picked", "b");
        assert(writes == 1 && !reads);
        answer = "[{\"id\":42}]";
        press("tick");
        expect("count", "0 coins");
        answer = "[{\"id\":\"a\",\"tags\":[]}]";
        press("tick");
        expect("shown", "a");
        assert(writes == 3);
    } else {
        assert(false);
    }
}
