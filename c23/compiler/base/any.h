// Values whose type only the running program knows: Rust's `dyn Any`.
#ifndef COMPILER_ANY_H
#define COMPILER_ANY_H
#include <stdint.h>

// What `at` points to. ANY_X is the type `struct x`; the comment has its Rust name.
enum any_kind : uint8_t {
    ANY_NOTHING,
    ANY_BESIDE_CHANGE,   // exact_core_plan::state::rows::beside::Change
    ANY_CELLS,   // exact_core_plan::lists::cells::Cells
    ANY_COLUMNS_CARRIED,   // exact_core::scene_delta::columns::Carried
    ANY_CORE_DATA_PAGES_PAGES,   // exact_core_data::pages::Pages
    ANY_CORE_DATA_PREPARED,   // exact_core_data::Prepared
    ANY_CORE_LAYOUT_DRIVER,   // exact_core_layout::CoreLayoutDriver
    ANY_CORE_PLAN_ROWS_ROWS,   // exact_core_plan::state::rows::Rows
    ANY_DATA,   // exact_core_data::Data
    ANY_FAMILY,   // exact_core_data::members::Family
    ANY_FOREST,   // exact_core_regions::template::Forest
    ANY_FOREST_PAYLOAD,   // exact_core_plan::state::list::forest::Payload
    ANY_INLINE_HELD,   // exact_layout_block::inline::Held
    ANY_LAND,   // exact_core_data::members::Land
    ANY_LIST_LIST,   // exact_core_plan::state::list::List
    ANY_LIST_PATCH,   // exact_core_plan::state::list::Patch
    ANY_LOOK_AHEAD,   // exact_layout_block::lookahead::LookAhead
    ANY_MAP_PART_U32,   // exact_core::scene_delta::properties::styles::MapPart
    ANY_MAP_PART_U32_X2,   // exact_core::scene_delta::properties::styles::MapPart
    ANY_MEMBERS_EDIT,   // exact_core_data::members::Edit
    ANY_MUTATION_CHANGES,   // exact_core_data::mutations::MutationChanges
    ANY_PAGED_PAGED,   // exact_origin_state::paged::Paged
    ANY_PAGES_CHANGE,   // exact_core_data::pages::Change
    ANY_PREPARED_CORE_CACHE,   // exact_layout_block::inline_cache::PreparedCoreCache
    ANY_REGION_CHANGE_OPTION_FOREST_CHANGES_PAIR,   // (Option<exact_core_plan::state::RegionChange>, exact_core_plan::state::list::forest::Changes)
    ANY_ROOT,   // exact_core_plan::state::rows::beside::Root
    ANY_ROWS_PATCH,   // exact_core_plan::state::rows::Patch
    ANY_SAVED,   // exact_layout::incremental::children::Saved
    ANY_STATE_STATE,   // exact_core_plan::state::State
    ANY_STATE_STATE_ROOT_FONT_OPTION_PAIR,   // exact_core_plan::state::root_font::WithFont
    ANY_TAB_PATCH,   // exact_core_plan::tabs::TabPatch
    ANY_TAB_ROWS,   // exact_core_plan::tabs::TabRows
    ANY_TABBED,   // exact_core_plan::tabs::Tabbed
    ANY_TABS_FACTS,   // exact_core_plan::tabs::Facts
    ANY_TERMINAL_LAYOUT_DRIVER,   // exact_core_layout::terminal::TerminalLayoutDriver
    ANY_WINDOWS_FOREST_LANDING_PAIR,   // (exact_core_plan::state::list::forest::Windows, exact_core_plan::state::list::forest::Landing)
};

// A null `at` is no value. `x.kind == ANY_Y ? (struct y *)x.at : nullptr` is `x.downcast_ref::<Y>()`.
struct any {
    void *at;
    enum any_kind kind;
};

static inline bool any_equal(struct any a, struct any b) {
    return a.at == b.at;
}

static inline int any_compare(struct any a, struct any b) {
    return (a.at > b.at) - (a.at < b.at);
}
#endif
