// engine/core-engine/src/development/mounts.rs
#include "development-mounts.h"
#include "development-scene.h"
#include "../core-plan/state/failure-read.h"

#if EXACT_ENGINE_DEVELOPMENT
static int mount_slice_compare(struct slice a, struct slice b) {
    uint32_t n = a.length < b.length ? a.length : b.length;
    int order = n ? memcmp(a.at, b.at, n) : 0;
    if (order)
        return order;
    return (a.length > b.length) - (a.length < b.length);
}

bool development_mount_equal(const struct development_mount *a,
                             const struct development_mount *b) {
    return development_mount_compare(a, b) == 0;
}

int development_mount_compare(const struct development_mount *a,
                              const struct development_mount *b) {
    if (a->site != b->site)
        return a->site < b->site ? -1 : 1;
    if (a->has_use_id != b->has_use_id)
        return a->has_use_id ? 1 : -1;
    if (a->has_use_id && a->use_id != b->use_id)
        return a->use_id < b->use_id ? -1 : 1;
    uint32_t count = a->keys.count < b->keys.count ? a->keys.count : b->keys.count;
    for (uint32_t i = 0; i < count; i++) {
        int order = mount_slice_compare(a->keys.at[i], b->keys.at[i]);
        if (order)
            return order;
    }
    return (a->keys.count > b->keys.count) - (a->keys.count < b->keys.count);
}

static bool ascii_digits(struct slice text) {
    if (!text.length)
        return false;
    for (uint32_t i = 0; i < text.length; i++)
        if (text.at[i] < '0' || text.at[i] > '9')
            return false;
    return true;
}

static struct slice mount_key_text(struct slice identity) {
    struct slice value = identity;
    if (value.length && value.at[0] == 'd') {
        uint32_t colon = 1;
        while (colon < value.length && value.at[colon] >= '0' && value.at[colon] <= '9')
            colon++;
        if (colon > 1 && colon + 1 < value.length && value.at[colon] == ':')
            value = slice_from(value, colon + 1);
    }
    if (value.length >= 2 && value.at[0] == 's' && value.at[1] == ':')
        return json_print(json_text(slice_from(value, 2)));
    if (value.length >= 2 && value.at[0] == 'n' && value.at[1] == ':')
        return slice_copy(slice_from(value, 2));
    if (value.length >= 2 && value.at[0] == 'b' && value.at[1] == ':')
        return slice_copy(slice_from(value, 2));
    return slice_copy(value);
}

static struct slice_list mount_row_keys(const struct core_session *core, struct slot_id id) {
    const struct keyed_row *row = core_session_repeated_row(core, id);
    const struct keyed_scalar *scalar = row ? keyed_row_key(row, 0) : nullptr;
    if (!scalar || scalar->kind != KEYED_SCALAR_UTF8)
        return (struct slice_list){};
    struct slice address = scalar->utf8;
    struct slice_list keys = {};
    while (address.length) {
        if (address.at[0] == '/') {
            uint32_t digits = 0;
            while (digits + 1 < address.length && address.at[digits + 1] >= '0'
                   && address.at[digits + 1] <= '9')
                digits++;
            if (!digits)
                return (struct slice_list){};
            address = slice_from(address, digits + 1);
            continue;
        }
        if (address.at[0] != ':')
            return (struct slice_list){};
        uint32_t colon = 1;
        while (colon < address.length && address.at[colon] >= '0' && address.at[colon] <= '9')
            colon++;
        if (colon == 1 || colon >= address.length || address.at[colon] != ':')
            return (struct slice_list){};
        uint32_t length = 0;
        if (!slice_u32((struct slice){address.at + 1, colon - 1}, &length)
            || length > address.length - colon - 1)
            return (struct slice_list){};
        struct slice identity = {address.at + colon + 1, length};
        address = (struct slice){identity.at + length, address.length - colon - 1 - length};
        uint32_t prefix = 0;
        while (prefix < identity.length && identity.at[prefix] >= '0' && identity.at[prefix] <= '9')
            prefix++;
        bool internal = prefix == identity.length;
        if (!internal && identity.length > 1
            && (identity.at[0] == 'u' || identity.at[0] == 's'))
            internal = ascii_digits(slice_from(identity, 1));
        if (!internal)
            PUSH(&keys, mount_key_text(identity));
    }
    return keys;
}

static int mount_order(void *context, const void *left, const void *right) {
    (void)context;
    return development_mount_compare(left, right);
}

bool development_mounts_read(struct core_engine_core_engine *engine,
                             struct development_mount_list *out, struct slice *error) {
    *out = (struct development_mount_list){};
    if (!engine->session.some)
        return true;
    struct state_session *session = &engine->session.value;
    const struct core_session *core = state_session_core(session);
    struct reader_projection reader = state_session_reader(session);
    struct slot_id_list stack = {};
    for (uint32_t i = engine->view.sites.roots.count; i > 0; i--)
        PUSH(&stack, engine->view.sites.roots.at[i - 1]);
    while (stack.count) {
        struct slot_id id = *POP(&stack);
        if (!reader_projection_get(&reader, id).some)
            continue;
        struct scene_kind_sites_site_pair_option site =
            publication_sites_site(&engine->view.sites, core, id);
        if (site.some && site.value.second.declaration != VIEW) {
            struct u32_list chain = state_session_component_use_chain(session, id);
            struct development_mount mount = {
                .site = site.value.second.declaration,
                .has_use_id = chain.count > 0,
                .use_id = chain.count ? chain.at[chain.count - 1] : 0,
                .keys = mount_row_keys(core, id),
            };
            PUSH(out, mount);
        }
        struct child_order children = reader_projection_child_order(&reader, id);
        for (uint32_t i = child_order_len(&children); i > 0; i--) {
            struct slot_id_option child = child_order_get(&children, i - 1);
            if (child.some)
                PUSH(&stack, child.value);
        }
    }
    SORT_WITH(out, mount_order, nullptr);
    uint32_t unique = 0;
    for (uint32_t i = 0; i < out->count; i++)
        if (!unique || !development_mount_equal(&out->at[unique - 1], &out->at[i]))
            out->at[unique++] = out->at[i];
    out->count = unique;
    (void)error;
    return true;
}
#endif
