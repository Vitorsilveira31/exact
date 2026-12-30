// contract/syntax/src/members.rs
#include "syntax.h"

// members.rs:43-54
struct splice splice_after(const struct ast_component *c) {
    return (struct splice){
        .states = c->states.count,
        .persist = c->persist.count,
        .derives = c->derives.count,
        .resources = c->resources.count,
        .mutations = c->mutations.count,
        .actions = c->actions.count,
        .tasks = c->tasks.count,
        .sequences = c->sequences.count,
    };
}

// members.rs:71-76
struct slice_list members_members_outer_names(const struct members_members *self, bool actions) {
    struct slice_list names = {};
    EACH (outer, self->outer)
        if (outer->second == actions)
            PUSH(&names, outer->first);
    return names;
}

// members.rs:101-113
struct slice_bool_syntax_span_triple_list members_declared(const struct ast_component *c) {
    struct slice_bool_syntax_span_triple_list out = {};
    EACH (p, c->props)
        PUSH(&out, {p->name, true, p->span});
    EACH (p, c->injects)
        PUSH(&out, {p->name, true, p->span});
    EACH (b, c->states)
        PUSH(&out, {b->name, false, b->span});
    EACH (b, c->derives)
        PUSH(&out, {b->name, false, b->span});
    EACH (r, c->resources)
        PUSH(&out, {r->name, false, r->span});
    EACH (m, c->mutations)
        PUSH(&out, {m->name, false, m->span});
    EACH (a, c->actions)
        PUSH(&out, {a->name, true, a->span});
    return out;
}

// Inserts the items at `index` in order, so the list ends with them where they stood.
#define SPLICE(list, index, items)                                                                           \
    do {                                                                                                     \
        typeof_unqual(items) items_ = (items);                                                               \
        for (uint32_t i_ = 0; i_ < items_.count; i_++)                                                       \
            INSERT(list, (index) + i_, items_.at[i_]);                                                       \
    } while (0)

// members.rs:117-129
void members_splice(struct ast_component *host, struct splice at, struct ast_component block) {
    SPLICE(&host->states, at.states, block.states);
    SPLICE(&host->persist, at.persist, block.persist);
    SPLICE(&host->derives, at.derives, block.derives);
    SPLICE(&host->resources, at.resources, block.resources);
    SPLICE(&host->mutations, at.mutations, block.mutations);
    SPLICE(&host->actions, at.actions, block.actions);
    SPLICE(&host->tasks, at.tasks, block.tasks);
    SPLICE(&host->sequences, at.sequences, block.sequences);
}
