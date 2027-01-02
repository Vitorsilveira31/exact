// Source-to-source port of session/verify/src/walk.rs (LLP 1196 D1a).
static bool verify_action_matches(struct slice action, struct slice name) {
    uint32_t start = 0;
    for (uint32_t i = 0; i + 1 < action.length; i++)
        if (action.at[i] == ':' && action.at[i + 1] == ':') {
            start = i + 2;
            i++;
        }
    uint32_t end = start;
    while (end < action.length && action.at[end] != '#')
        end++;
    return slice_equal(slice_range(action, start, end), name);
}
static bool verify_arrival_ran(const struct verify_arrival *arrival, struct slice name) {
    return (arrival->actions.handler.some
            && verify_action_matches(arrival->actions.handler.value, name))
           || (arrival->actions.change_handler.some
               && verify_action_matches(arrival->actions.change_handler.value, name));
}

static bool verify_arrival_triggers_after(const struct verify_arrival *arrival,
                                          struct slice action_name) {
    return verify_arrival_ran(arrival, action_name);
}

static bool verify_arrival_triggers_clock(const struct verify_arrival *arrival) {
    return arrival->input.kind == VINPUT_TIMER;
}

static struct verify_arrival verify_arrival_from_observation(
    uint32_t parent, uint32_t target, const struct verify_input *input,
    const struct verify_observed *observed) {
    return (struct verify_arrival){
        .parent = parent,
        .target = target,
        .input = *input,
        .key = observed->key,
        .actions = observed->actions,
    };
}

static struct slice verify_input_text(const struct verify_input *input) {
    switch (input->kind) {
    case VINPUT_OPEN: return format("open {}", input->url);
    case VINPUT_PRESS: return format("press node {}", (uint64_t)input->node);
    case VINPUT_SCROLL: return format("scroll node {} to its end", (uint64_t)input->node);
    case VINPUT_BACK: return TEXT("back");
    case VINPUT_TIMER: return format("clock +{}", input->by_ms);
    }
    return TEXT("");
}

static bool verify_input_equal(struct verify_input a, struct verify_input b) {
    if (a.kind != b.kind)
        return false;
    switch (a.kind) {
    case VINPUT_OPEN: return slice_equal(a.url, b.url);
    case VINPUT_PRESS:
    case VINPUT_SCROLL: return a.node == b.node;
    case VINPUT_BACK: return true;
    case VINPUT_TIMER: return a.by_ms == b.by_ms;
    }
    return false;
}

static struct slice verify_path_text(const struct verify_input_list *path) {
    struct builder out = {};
    for (uint32_t i = 0; i < path->count; i++) {
        if (i)
            put(&out, TEXT("; "));
        put(&out, verify_input_text(&path->at[i]));
    }
    return built(&out);
}
