// engine/core-plan/src/tabs/windows.rs
#include "../core-plan.h"

// windows.rs:22-37
struct tabs_facts_ref_list_option window_facts_at(struct window_facts self, struct slice path) {
    if (self.kind == WINDOW_FACTS_PASS) {
        struct tabs_facts_ref_list *rows = slice_tabs_facts_ref_list_map_get(self.pass.candidates, path);
        if (rows)
            return (struct tabs_facts_ref_list_option){true, tabs_facts_ref_list_clone(*rows)};
        return windows_row_panel_facts(self.pass.windows, path);
    }
    struct any_list_option facts = self.hook->window_facts(self.hook->self, path);
    if (!facts.some)
        return (struct tabs_facts_ref_list_option){};
    // downcast_ref::<Facts>().expect(...): a window's panel facts are always Facts here.
    struct tabs_facts_ref_list out = {};
    EACH (address, facts.value)
        PUSH(&out, (const struct tabs_facts *)address->at);
    return (struct tabs_facts_ref_list_option){true, out};
}

// windows.rs:42-57
void windows_kept_window(struct any program, struct slice node, struct tabs_facts_ref_list rows) {
    struct tabbed *tabbed = program.kind == ANY_TABBED ? program.at : nullptr;
    if (!tabbed)
        return;
    struct slice_list waiting = {};
    EACH (facts, rows)
        EACH (name, (*facts)->waiting)
            PUSH(&waiting, *name);
    if (tabbed->seen.some && waiting.count)
        PUSH(&tabbed->seen.value, {node, (struct slice){}, {.waiting = waiting}});
}

// windows.rs:81-120
bool windows_window_selection(struct window_selection at, struct core_eval_scope *scope,
                              struct slice_tabs_facts_ref_list_map candidates,
                              struct slice_list_size_set_pair *out, struct trap *error) {
    struct any authored = cells_authored(at.program);
    struct tabbed *tabbed = authored.kind == ANY_TABBED ? authored.at : nullptr;
    if (!tabbed) {
        *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = 0}};
        return false;
    }
    struct slice_tabs_facts_map fresh = {};
    struct tabs_blocks blocks = {};
    struct tabs_facts_ref_list *rows = slice_tabs_facts_ref_list_map_get(candidates, TEXT(""));
    struct tab_rows *kept = at.kept.kind == ANY_TAB_ROWS ? at.kept.at : nullptr;
    if (rows) {
        blocks.top = tabs_facts_ref_list_clone(*rows);
    } else if (kept) {
        struct tab_patch *patch = at.patch.kind == ANY_TAB_PATCH ? at.patch.at : nullptr;
        if (patch)
            blocks = tab_rows_blocks(
                kept, patch->replacement_facts.some ? patch->replacement_facts.value : patch->facts,
                patch->rows);
        else
            blocks = tab_rows_blocks(kept, fresh, (struct any){});
    } else {
        if (at.outer)
            PUSH(&blocks.top, at.outer);
        else if (at.windows->panels.some)
            PUSH(&blocks.top, &at.windows->panels.value);
    }
    blocks.windows = (struct window_facts_option){
        true, {.kind = WINDOW_FACTS_PASS, .pass = {.candidates = candidates, .windows = at.windows}}};
    struct tabs_tree_size_set_pair tree = {};
    TRY(tabbed_tree(tabbed, at.plan, scope, &blocks, (struct slice_set){}, &tree, error));
    *out = (struct slice_list_size_set_pair){tabs_tree_to_open(&tree.first), tree.second};
    return true;
}
