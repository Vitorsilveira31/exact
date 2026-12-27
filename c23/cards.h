// C port of apps/carousel/data/src/lib.rs. Keep only one record per row
// template, including for the two large, independent top-level strips.
typedef struct {
    int node, period, row, measured;
    int prefix[WORD_LIMIT+1];
    const Json *list, *item;
    Json record, cells[5], indices;
    char id[16], label[24];
#ifdef EX_HISTORY
    char body[CAP],meta[64];
#endif
} RecordWindow;
#include "history.h"
[[maybe_unused]] static const Json *card_sequence(int index, int posts, double count) {
    static Json lists[32];
    int limit = posts ? 10000 : 100000;
    lists[index] = (Json){.kind = J_ARRAY,
                          .count = count > limit ? limit
                                   : count > 0   ? (int)count
                                                 : 0,
                          .key = posts ? "posts" : "cards"};
    return &lists[index];
}
[[maybe_unused]] static const Json *window_indices(RecordWindow *w,double count) {
    if (!(count>=0 && count<=65536 && (int)count==count)) {
        overflow=1;
        return NULL;
    }
    w->indices=(Json){.kind=J_ARRAY,.count=(int)count,.key="indices"};
    return &w->indices;
}
[[maybe_unused]] static void reset_window(RecordWindow *w, int node, int period, const Json *list) {
    w->node = node;
    w->period = period;
    w->list = list;
    w->row = -1;
    w->item = NULL;
    w->measured = 0;
}
[[maybe_unused]] static void card_at(RecordWindow *w, int n) {
    // Consecutive projected rows need only follow the next link.
    if (w->period == -4 && n > 0 && w->row == n - 1 && w->item) {
        w->row = n;
        w->item = w->item->next;
        return;
    }
    w->row = n;
    if (n < 0) {
        w->item = NULL;
        return;
    }
#ifdef EX_HISTORY
    if(w->period==-1){history_row(w,n);return;}
#endif
#ifdef EX_LIVE_LIST
    if(w->period==-2){w->item=&live_page.rows[n];return;}
#endif
#ifdef EX_SHARED
    if(w->period==-3){w->item=&album[n].item;return;}
#endif
    if (w->period == -4) {
        w->item = json_item(w->list,n);
        return;
    }
    if(equal(w->list->key,"indices")) {
        w->record=(Json){.kind=J_NUMBER,.number=n};
        w->item=&w->record;
        return;
    }
    static const char *colors[] = {"#b45309", "#4338ca", "#047857", "#b91c1c", "#0369a1", "#7e22ce"};
    static const int widths[] = {96, 120, 160, 120, 200};
    Json *v = w->cells;
    bool post = equal(w->list->key, "posts");
    w->id[0] = post ? 'p' : 'c';
    integer_text(w->id + 1, n);
    v[0] = (Json){.kind = J_STRING, .key = "id", .text = w->id};
    v[1] = (Json){.kind = J_NUMBER, .key = "n", .number = n};
    if (post) {
        int count = n % 5 == 0 ? 200 : n % 7 == 0 ? 120 : 0;
        v[2] = (Json){.kind = J_STRING,
                      .key = "kind",
                      .text = count == 200 ? "strip"
                              : count      ? "inbox"
                                           : "text"};
        v[3] = (Json){.kind = J_ARRAY, .key = "cards", .count = count};
    } else {
        char *label = w->label;
        const char *prefix = "Card ";
        while (*prefix)
            *label++ = *prefix++;
        integer_text(label, n);
        v[2] = (Json){.kind = J_STRING, .key = "label", .text = w->label};
        v[3] = (Json){.kind = J_NUMBER, .key = "width", .number = widths[n % 5]};
        v[4] = (Json){.kind = J_STRING, .key = "color", .text = colors[n % 6]};
    }
    int size = post ? 4 : 5;
    for (int j = 0; j < size - 1; ++j)
        v[j].next = &v[j + 1];
    w->record = (Json){.kind = J_OBJECT, .count = size, .first = v};
    w->item = &w->record;
}
