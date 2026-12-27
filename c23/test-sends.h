#include <string.h>
// Only an explicit --test-oracle compilation supplies these sources.
// Keep intent and queue state in Model so an aborted action publishes
// neither an answer nor the continuation that depends on it.
enum { TEST_QUEUE_LIMIT = 64 };
typedef struct {
    unsigned long long key, waiting[TEST_QUEUE_LIMIT];
    unsigned first, count;
    bool version, sending, armed, stalled;
} TestSend;

static void test_send(TestSend *s, unsigned long long key, bool queue) {
    if (queue && (s->sending || s->armed || s->count)) {
        if (s->count == TEST_QUEUE_LIMIT) {
            overflow = 1;
            return;
        }
        s->waiting[(s->first + s->count) % TEST_QUEUE_LIMIT] = key;
        ++s->count;
    } else if (s->sending) {
        overflow = 1;
    } else {
        s->sending = true;
        s->key = key;
    }
}
