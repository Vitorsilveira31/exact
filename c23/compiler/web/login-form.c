// web/src/control/submit.rs
#include "login-form.h"
#include "action-body.h"
#include "choices.h"
#include "publish.h"
#include <string.h>

static bool password_type(const struct plan *plan, const struct nodes_row *node) {
    EACH (binding, sites_node_bindings(plan, node)) {
        if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_TYPE))
            continue;
        struct plan_value_list values = {};
        if (web_finite_choices(plan, binding->expr, &values))
            EACH (value, values)
                if (value->kind == PLAN_VALUE_STR && slice_is(value->str, "password"))
                    return true;
    }
    return false;
}

// The projection visits each component instance in document order. Keep the
// last username in the current arm until a password consumes it.
struct slice web_login_field(struct web_projection *context, uint32_t site, bool area, bool submit) {
    const struct plan *plan = context->plan;
    const struct nodes_row *node = &plan->nodes.at[site];
    struct web_page *page = &context->page;
    struct slice empty = {};
    struct slice autocomplete = sites_literal_text(plan, node, GENERATED_PROP_ID_AUTOCOMPLETE).value;
    struct slice_list parts = slice_split_whitespace(slice_ascii_lower(autocomplete));
    while (parts.count && slice_is(parts.at[parts.count - 1], "webauthn"))
        parts.count--;
    struct slice role = parts.count ? parts.at[--parts.count] : empty;
    bool password = password_type(plan, node);
    bool current = slice_is(role, "current-password");
    if (!password && !current && !slice_is(role, "new-password")) {
        if (!area && slice_in(role, "username", "email"))
            page->login_user = (struct web_login_user){NONE, slice_join(parts, TEXT(" "))};
        return empty;
    }
    struct web_login_user user = TAKE(&page->login_user);
    if (!user.position || !password || !current || !submit ||
        !slice_equal(user.section, slice_join(parts, TEXT(" "))))
        return empty;

    struct slice fragment = context->recording ? context->recording->fragment : empty;
    struct slice id = format("_exact_login_{}@{}", fragment, site);
    if (context->scope)
        id = format("{}-{}", id, page->login_count);
    page->login_count++;
    struct builder attribute = {};
    web_attribute(&attribute, TEXT("form"), id);
    struct builder *html = &page->markup;
    uint32_t tail = html->length - user.position;
    put_bytes(html, ' ', attribute.length);
    memmove(html->at + user.position + attribute.length, html->at + user.position, tail);
    memcpy(html->at + user.position, attribute.at, attribute.length);

    // Every clone of a row template needs its own native form owner.
    struct web_actions *live = context->actions;
    if (live && live->template) {
        page->login_rows = true;
        put_format(&live->nodes,
                   "{{const key={},form={}.querySelector('form[id=\"'+key+'\"]'),"
                   "user={}.querySelector('input[form=\"'+key+'\"]');"
                   "form.id=key+'-'+ ++$loginRow;user.setAttribute('form',form.id)}}",
                   json_print(json_text(id)), live->root, live->root);
    }
    return id;
}

void web_login_guard(struct builder *out, bool embed) {
    static const char click[] = {
#embed "../../../web/src/control/login-click.js"
    };
    put(out, TEXT("r.addEventListener('click',"));
    put(out, ((struct slice){click, sizeof click}));
    put(out, embed ? TEXT(",{capture:true,signal:routeEmbedAc.signal});") : TEXT(",true);"));
}
