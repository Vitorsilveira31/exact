// A sheet keeps the page underneath mounted. A non-modal push hides it.
// Use the visit position, since templates need not be in visit order.
static void project_layers(Node *tree, int count, int *dialog) {
    int page = 0;
    for (int i = 0; i < count; ++i) {
        Node *n = &tree[i];
        if (n->visible && n->layer > page && !equal(property(i, "navigationPresentation"), "modal"))
            page = n->layer;
    }
    for (int i = 0; i < count; ++i) {
        Node *n = &tree[i];
        bool covered=n->layer && n->layer < page;
#ifdef EX_ROUTE_SPLIT
        if (i==EX_ROUTE_SPLIT) covered=false;
#endif
        if (covered || (n->parent >= 0 && !tree[n->parent].visible))
            n->visible = 0;
    }
    if (*dialog && !tree[*dialog - 1].visible) *dialog = 0;
}
#ifdef EX_PRESENTATION
int ex_dialog(void) { return overflow ? -1 : model.dialog - 1; }
int ex_modal(void) {
    int at = -1;
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && nodes[i].layer && (at < 0 || nodes[i].layer > nodes[at].layer) &&
            equal(property(i, "navigationPresentation"), "modal"))
            at = i;
    return at;
}
static bool inside(int i, int parent) {
    for (; i >= 0; i = ex_parent(i))
        if (i == parent) return true;
    return false;
}
static bool active_node(int i) {
    int top = ex_dialog();
    if (top < 0) top = ex_modal();
    return top < 0 || inside(i, top);
}
int ex_dismiss(void) {
    if (ex_dialog() < 0) return 0;
    pending = model;
    pending.prevented = 0;
    dialog_listener(ex_dialog(), 1);
    if (!pending.prevented) {
        pending.dialog = 0;
#ifndef EX_NAMED_CLOSE
        dialog_listener(ex_dialog(), 0);
#endif
    }
    return commit();
}
#ifdef EX_NAMED_CLOSE
// A replacement can already be open when the first dialog's close
// event arrives. Dispatch to the retired dialog without clearing its successor.
EX_API(ex_dialog_closed) int ex_dialog_closed(int i) {
    if (!valid(i) || !equal(ex_tag(i),"dialog") || !ex_visible(ex_parent(i))) return 0;
    pending=model;
    pending.prevented=0;
    dialog_listener(i,0);
    return commit();
}
#endif
#ifdef EX_BOUND_DIALOGS
EX_API(ex_dialog_bound) int ex_dialog_bound(int i) { return bound_slot(&model,i)!=NULL; }
EX_API(ex_dialog_key) const char *ex_dialog_key(int i) {
    const Json **slot=bound_slot(&model,i);
    return slot && *slot && ex_visible(i) ? json_text(*slot) : NULL;
}
// A close action reads the opening value from model. Clear only the draft,
// so an explicit assignment in that action can open the next item.
EX_API(ex_dialog_event) int ex_dialog_event(int i,int cancel) {
    if (!ex_dialog_key(i)) return 0;
    pending=model;
    pending.prevented=0;
    if (!cancel) *bound_slot(&pending,i)=NULL;
    dialog_listener(i,cancel);
    if (!commit()) return 0;
    return model.prevented ? 2 : 1;
}
// Positive commands close directly. Negative commands first request cancel.
EX_API(ex_bound_command) int ex_bound_command(int i) {
    const char *cmd=property(i,"command");
    int request=equal(cmd,"request-close");
    if (!request && !equal(cmd,"close")) return 0;
    int target=dialog_target(property(i,"commandfor"));
    if (!target || !ex_dialog_bound(target-1)) return 0;
    return request ? -target : target;
}
#endif
static int dialog_command(int i) {
    if (!ex_visible(i) || ex_disabled(i) || !active_node(i)) return 0;
#ifdef EX_BOUND_DIALOGS
    if (ex_bound_command(i)) {
        if (!ex_pressable(i)) return 1;
        pending=model;
        return dispatch(i,"") && commit();
    }
#endif
    const char *key = property(i, "commandfor");
    const char *cmd = property(i, "command");
    if (equal(cmd,"request-close") && ex_dialog()>=0 && equal(key,ex_dom_id(ex_dialog())))
        return ex_dismiss();
    if (equal(cmd, "close")) {
        if(ex_dialog()<0 || !equal(key,ex_dom_id(ex_dialog()))) return 0;
        pending=model;
        if(ex_pressable(i) && !dispatch(i,"")) return 0;
        pending.dialog=0;
#ifndef EX_NAMED_CLOSE
        dialog_listener(ex_dialog(),0);
#endif
        return commit();
    }
    if (!equal(cmd, "show-modal") || ex_dialog() >= 0) return 0;
    for (int j = 0; j < ex_count(); ++j) {
        if (!equal(ex_tag(j), "dialog") || !equal(key, ex_dom_id(j)) || !ex_visible(ex_parent(j)))
            continue;
        pending = model;
        pending.dialog = j + 1;
        return commit();
    }
    return 0;
}
int ex_wake(void) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && equal(property(i, "wakelock"), "screen")) return 1;
    return 0;
}
static int lock_bits(int i) {
    const char *word = property(i, "orientationlock");
    if (!*word || equal(word, "none")) return 0;
    if (equal(word, "portrait")) return 3;
    if (equal(word, "landscape")) return 12;
    if (equal(word, "portrait-primary")) return 1;
    if (equal(word, "portrait-secondary")) return 2;
    if (equal(word, "landscape-primary")) return 4;
    if (equal(word, "landscape-secondary")) return 8;
    if (equal(word, "any")) return 15;
    if (equal(word, "current")) return 15 | 16;
    if (equal(word, "natural")) return 15 | 32;
    return 0;
}
// Count the uppermost layer containing any holders. Inside that layer a
// descendant overrides its ancestor, and independent holders intersect.
int ex_orientation(void) {
    int highest = -1;
    int flags = 0, allowed = 15;
    for (int i = 0; i < ex_count(); ++i) {
        int bits = lock_bits(i);
        if (!bits || !ex_visible(i) || inside(i, ex_dialog())) continue;
        int layer = 0;
        for (int j = i; j >= 0; j = ex_parent(j))
            if (nodes[j].layer) {
                layer = nodes[j].layer;
                break;
            }
        if (layer < highest) continue;
        bool shadowed = false;
        for (int j = i + 1; j < ex_count() && inside(j, i); ++j)
            if (ex_visible(j) && lock_bits(j) && !inside(j, ex_dialog())) {
                shadowed = true;
                break;
            }
        if (shadowed) continue;
        if (layer > highest) {
            allowed = 15;
            flags = 0;
            highest = layer;
        }
        allowed &= bits;
        flags |= bits & ~15;
    }
    return highest < 0 ? 0 : allowed ? allowed | flags : -1;
}
#else
int ex_dialog(void) { return -1; }
int ex_dismiss(void) { return 0; }
int ex_modal(void) { return -1; }
int ex_wake(void) { return 0; }
int ex_orientation(void) { return 0; }
#endif
