// route/src/table.rs
#include "route.h"

static struct size_option table_pattern_node_get_literal(const struct table_pattern_node *self,
                                                         struct slice key);
static size_t table_pattern_node_insert_literal(struct table_pattern_node *self, struct slice key,
                                                uint32_t child);
static struct slice_list table_canonical_allowed_set(struct slice_list allowed);
static bool table_all_combinations_matched(const struct patterns *patterns, struct slice_list *concrete,
                                           struct size_list param_positions, size_t depth,
                                           struct slice_list values);
static bool captured_all_allowed(const struct captured *self, struct slice_list parts,
                                 struct slice_list allowed);
static size_t patterns_walk_or_create(struct patterns *self, struct slice_list parts,
                                      void (*visit)(void *context), void *context);
static void patterns_insert_constrained(struct patterns *self, struct slice_list parts, size_t row,
                                        struct slice_list allowed, void (*visit)(void *context),
                                        void *context);
static struct size_option patterns_first_unconstrained(const struct patterns *self, struct slice_list parts,
                                                       void (*visit)(void *context), void *context);
static struct size_option patterns_first_constrained(const struct patterns *self, struct slice_list parts,
                                                     void (*visit)(void *context), void *context);

// A branch of `patterns_first_constrained` still to visit: its node, the depth of the next part and the
// parameters captured on its way.
struct pending_constrained {
    size_t node, depth;
    struct captured captured;
};

struct pending_constrained_list {
    struct pending_constrained *at;
    uint32_t count, room;
};

// The `visit` of a Rust `|| {}`.
static void visit_nothing(void *context) {
    (void)context;
}

// The index of the first literal that is not before `key`; `found` says whether that literal is `key`.
static size_t literal_lower_bound(struct slice_u32_pair_list literals, struct slice key, bool *found) {
    size_t lo = 0, hi = literals.count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (slice_order(&literals.at[mid].first, &key) < 0)
            lo = mid + 1;
        else
            hi = mid;
    }
    *found = lo < literals.count && slice_equal(literals.at[lo].first, key);
    return lo;
}

static bool captured_contains(struct slice_list allowed, struct slice value) {
    if (allowed.count <= 8) {
        EACH (item, allowed)
            if (slice_equal(*item, value))
                return true;
        return false;
    }
    size_t lo = 0, hi = allowed.count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (slice_order(&allowed.at[mid], &value) < 0)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo < allowed.count && slice_equal(allowed.at[lo], value);
}

struct path_lookup {
    const struct pattern_index *index;
    void (*visit)(void *context);
    void *context;
};

static struct size_option path_lookup_parts(void *context, struct slice_list parts) {
    struct path_lookup *lookup = context;
    return patterns_first(&lookup->index->patterns, parts, lookup->visit, lookup->context);
}

// table.rs:816-821
struct patterns patterns_default(void) {
    struct patterns out = {};
    PUSH(&out.nodes, {});
    return out;
}

// table.rs:836-848
static struct size_option table_pattern_node_get_literal(const struct table_pattern_node *self,
                                                         struct slice key) {
    if (self->literals.count <= 8) {
        EACH (literal, self->literals)
            if (slice_equal(literal->first, key))
                return (struct size_option){true, literal->second};
        return (struct size_option){};
    }
    bool found;
    size_t idx = literal_lower_bound(self->literals, key, &found);
    if (!found)
        return (struct size_option){};
    return (struct size_option){true, self->literals.at[idx].second};
}

// table.rs:850-858
static size_t table_pattern_node_insert_literal(struct table_pattern_node *self, struct slice key,
                                                uint32_t child) {
    bool found;
    size_t idx = literal_lower_bound(self->literals, key, &found);
    if (found)
        return self->literals.at[idx].second;
    INSERT(&self->literals, idx, {key, child});
    return child;
}

// table.rs:862-874
// Canonical encoded segment strings for a closed `allowed_values` set, matching
// `match_pattern_index`.
static struct slice_list table_canonical_allowed_set(struct slice_list allowed) {
    struct slice_list out = {};
    EACH (candidate, allowed) {
        struct slice enc;
        struct path_error error;
        if (!table_encode_route_segment(*candidate, &enc, &error))
            continue;
        struct slice canon = url_canonical(format("/{}", enc));
        struct slice seg = canon;
        slice_strip_prefix(canon, TEXT("/"), &seg);
        if (seg.length && slice_equal(url_decode_url(seg, false), *candidate))
            PUSH(&out, seg);
    }
    SORT(&out, slice_order);
    DEDUP(&out, slice_order);
    return out;
}

// table.rs:876-893
void table_insert_route_pattern(struct patterns *patterns, struct slice_list parts,
                                struct slice_list_option allowed, size_t row, void (*visit)(void *context),
                                void *context) {
    bool has_param = false;
    EACH (part, parts)
        has_param |= slice_starts(*part, TEXT(":"));
    if (allowed.some && has_param) {
        struct slice_list set = table_canonical_allowed_set(allowed.value);
        if (set.count)
            patterns_insert_constrained(patterns, parts, row, set, visit, context);
        return;
    }
    patterns_insert(patterns, parts, row, visit, context);
}

// table.rs:895-925
// Whether earlier routes in `patterns` cover every concrete path matched by `(parts, allowed)`.
//
// For a candidate with unconstrained `:param` segments, an earlier route covers it only if `patterns` has an
// unconstrained matching pattern (finite `allowed_values` cannot cover an infinite parameter domain). For a
// candidate with finite `allowed_values`, check whether an unconstrained earlier pattern covers it or every valid
// combination of allowed values is covered by earlier routes (bounded Cartesian product).
bool table_is_shadowed(const struct patterns *patterns, struct slice_list parts,
                       struct slice_list_option allowed) {
    struct size_list param_positions = {};
    for (uint32_t i = 0; i < parts.count; i++)
        if (slice_starts(parts.at[i], TEXT(":")))
            PUSH(&param_positions, i);
    if (!param_positions.count)
        return patterns_first(patterns, parts, visit_nothing, nullptr).some;
    if (!allowed.some)
        return patterns_first_unconstrained(patterns, parts, visit_nothing, nullptr).some;
    struct slice_list canon_values = table_canonical_allowed_set(allowed.value);
    // Empty closed domain matches zero URLs; it is unreachable, not shadowed by an earlier route.
    if (!canon_values.count)
        return false;
    if (patterns_first_unconstrained(patterns, parts, visit_nothing, nullptr).some)
        return true;
    // Check whether every concrete path in the finite Cartesian product is already matched.
    struct slice_list concrete = slice_list_clone(parts);
    return table_all_combinations_matched(patterns, &concrete, param_positions, 0, canon_values);
}

// table.rs:927-945
static bool table_all_combinations_matched(const struct patterns *patterns, struct slice_list *concrete,
                                           struct size_list param_positions, size_t depth,
                                           struct slice_list values) {
    if (depth == param_positions.count)
        return patterns_first(patterns, *concrete, visit_nothing, nullptr).some;
    size_t pos = param_positions.at[depth];
    EACH (value, values) {
        concrete->at[pos] = *value;
        if (!table_all_combinations_matched(patterns, concrete, param_positions, depth + 1, values))
            return false;
    }
    return true;
}

// table.rs:961-966
struct size_option pattern_index_lookup_path(const struct pattern_index *self, struct slice path,
                                             void (*visit)(void *context), void *context) {
    if (!slice_is(path, "/") && slice_ends(path, TEXT("/")))
        return (struct size_option){};
    struct path_lookup lookup = {self, visit, context};
    return table_with_segments_size_option(path, path_lookup_parts, &lookup);
}

// table.rs:968-971
// The row used when no declared pattern matches.
struct size_option pattern_index_fallback(const struct pattern_index *self) {
    return self->fallback;
}

// table.rs:982-988
void captured_push(struct captured *self, size_t depth) {
    if (depth < 64) {
        self->mask |= (uint64_t)1 << depth;
        return;
    }
    if (!self->extra.some)
        self->extra = (struct size_list_option){true, {}};
    PUSH(&self->extra.value, depth);
}

// table.rs:991-1010
static bool captured_all_allowed(const struct captured *self, struct slice_list parts,
                                 struct slice_list allowed) {
    for (size_t pos = 0; pos < 64; pos++)
        if (((self->mask >> pos) & 1) && !captured_contains(allowed, parts.at[pos]))
            return false;
    if (!self->extra.some)
        return true;
    EACH (pos, self->extra.value)
        if (!captured_contains(allowed, parts.at[*pos]))
            return false;
    return true;
}

// table.rs:1014-1022
void patterns_compact(struct patterns *self) {
    // Arena memory has no spare capacity to release.
    (void)self;
}

// table.rs:1024-1042
static size_t patterns_walk_or_create(struct patterns *self, struct slice_list parts,
                                      void (*visit)(void *context), void *context) {
    size_t current = 0;
    EACH (part, parts) {
        visit(context);
        uint32_t next = self->nodes.count;
        struct table_pattern_node *node = &self->nodes.at[current];
        if (slice_starts(*part, TEXT(":"))) {
            if (!node->parameter.some)
                node->parameter = (struct u32_option){true, next};
            current = node->parameter.value;
        } else {
            current = table_pattern_node_insert_literal(node, *part, next);
        }
        if (current == next)
            PUSH(&self->nodes, {});
    }
    visit(context);
    return current;
}

// table.rs:1044-1047
void patterns_insert(struct patterns *self, struct slice_list parts, size_t row, void (*visit)(void *context),
                     void *context) {
    size_t current = patterns_walk_or_create(self, parts, visit, context);
    struct table_pattern_node *node = &self->nodes.at[current];
    if (!node->row.some)
        node->row = (struct u32_option){true, (uint32_t)row};
}

// table.rs:1049-1062
static void patterns_insert_constrained(struct patterns *self, struct slice_list parts, size_t row,
                                        struct slice_list allowed, void (*visit)(void *context),
                                        void *context) {
    self->has_constrained = true;
    size_t current = patterns_walk_or_create(self, parts, visit, context);
    struct table_pattern_node *node = &self->nodes.at[current];
    if (!node->constrained)
        node->constrained = NEW(struct u32_slice_list_pair_list);
    PUSH(node->constrained, {(uint32_t)row, allowed});
}

// table.rs:1064-1069
struct size_option patterns_first(const struct patterns *self, struct slice_list parts,
                                  void (*visit)(void *context), void *context) {
    if (self->has_constrained)
        return patterns_first_constrained(self, parts, visit, context);
    return patterns_first_unconstrained(self, parts, visit, context);
}

// table.rs:1072-1125
// A pattern's :name cannot be a literal edge, so this also checks shadowing.
static struct size_option patterns_first_unconstrained(const struct patterns *self, struct slice_list parts,
                                                       void (*visit)(void *context), void *context) {
    struct u32_u32_pair stack[8];
    size_t sp = 0;
    struct size_size_pair_list overflow = {};
    struct size_option first = {};
    size_t current = 0, depth = 0;
    for (;;) {
        visit(context);
        const struct table_pattern_node *node = &self->nodes.at[current];
        if (depth < parts.count) {
            struct slice head = parts.at[depth];
            struct u32_option param = head.length ? node->parameter : (struct u32_option){};
            struct size_option lit = table_pattern_node_get_literal(node, head);
            if (lit.some && param.some) {
                size_t next_depth = depth + 1;
                if (sp < 8 && next_depth <= UINT32_MAX)
                    stack[sp++] = (struct u32_u32_pair){param.value, (uint32_t)next_depth};
                else
                    PUSH(&overflow, {param.value, next_depth});
                current = lit.value;
                depth = next_depth;
                continue;
            }
            if (lit.some) {
                current = lit.value;
                depth++;
                continue;
            }
            if (param.some) {
                current = param.value;
                depth++;
                continue;
            }
        } else if (node->row.some) {
            if (!first.some || node->row.value < first.value)
                first = (struct size_option){true, node->row.value};
        }
        if (overflow.count) {
            struct size_size_pair next = *POP(&overflow);
            current = next.first;
            depth = next.second;
        } else if (sp > 0) {
            struct u32_u32_pair next = stack[--sp];
            current = next.first;
            depth = next.second;
        } else {
            return first;
        }
    }
}

// table.rs:1127-1201
static struct size_option patterns_first_constrained(const struct patterns *self, struct slice_list parts,
                                                     void (*visit)(void *context), void *context) {
    struct pending_constrained stack[8];
    size_t stack_len = 0;
    struct pending_constrained_list overflow = {};
    struct size_option first = {};
    size_t current = 0, depth = 0;
    struct captured captured = {};
    for (;;) {
        visit(context);
        const struct table_pattern_node *node = &self->nodes.at[current];
        if (depth < parts.count) {
            struct slice head = parts.at[depth];
            struct u32_option param = head.length ? node->parameter : (struct u32_option){};
            struct size_option lit = table_pattern_node_get_literal(node, head);
            if (lit.some && param.some) {
                struct pending_constrained item = {param.value, depth + 1, captured_clone(&captured)};
                captured_push(&item.captured, depth);
                if (stack_len < 8)
                    stack[stack_len++] = item;
                else
                    PUSH(&overflow, item);
                current = lit.value;
                depth++;
                continue;
            }
            if (lit.some) {
                current = lit.value;
                depth++;
                continue;
            }
            if (param.some) {
                captured_push(&captured, depth);
                current = param.value;
                depth++;
                continue;
            }
        } else {
            if (node->row.some && (!first.some || node->row.value < first.value))
                first = (struct size_option){true, node->row.value};
            if (node->constrained)
                EACH (pair, *node->constrained) {
                    size_t row = pair->first;
                    if (first.some && row >= first.value)
                        continue;
                    if (captured_all_allowed(&captured, parts, pair->second))
                        first = (struct size_option){true, row};
                }
        }
        struct pending_constrained next;
        if (overflow.count)
            next = *POP(&overflow);
        else if (stack_len > 0)
            next = stack[--stack_len];
        else
            break;
        current = next.node;
        depth = next.depth;
        captured = next.captured;
    }
    return first;
}

// table.rs:1204-1212
// Empty and dot-only segments have no representable parameter location: even percent-encoded dots are
// removed by WHATWG URL parsing.
bool table_encode_route_segment(struct slice value, struct slice *out, struct path_error *error) {
    struct model_refusal refusal = {};
    if (url_encode_route_segment(value, out, &refusal))
        return true;
    *error =
        (struct path_error){TEXT("route-unknown"), TEXT("a path parameter cannot be empty, `.` or `..`")};
    return false;
}
