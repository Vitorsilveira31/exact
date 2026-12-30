#ifndef COMPILER_WEB_PROJECTION_H
#define COMPILER_WEB_PROJECTION_H
#include "output.h"
#include "assets.h"
#include "dialogs.h"
#include "scroll.h"
#include "commands.h"
#include "grouped.h"

struct web_field {
    struct slice value;
    uint32_t depth;
    bool set;
};

struct web_login_user {
    uint32_t position;
    struct slice section;
};

struct web_page {
    struct web_login_user login_user;
    uint32_t login_count;
    bool login_rows, login_embed;
    bool preview_load;
    bool single_select, option_lines, option_rows;
    bool uses_wasm, draws;
    bool named_positions;
    bool tooltip, hint_rows, dialog_popover, popover_display, hint_blur;
    bool fieldset, press_haptic;
    struct bool_option has_press_haptic;
    struct web_height_drags *height_drags;
    struct web_decorations *decorations;
    struct u32_set anchor_rows;
    struct web_dialogs dialogs;
    bool row_keys;
    struct web_closing *closing;
    struct web_scroll scroll;
    struct web_commands commands;
    bool outbound, share_send, share_files;
    bool shortcuts, shortcut_links, command_key, live_shortcuts, disclosure;
    bool shape_door;
    struct web_expr_helpers *expr_helpers;
    struct builder markup;
    struct slice activation;
    struct builder look_css;
    struct u32_slice_map styled_looks;
    struct u32_set mode_controls;
    struct slice_set press_rules;
    bool mode_helpers, local_accent, motion_css;
    struct web_field title, description, image, canonical, robots;
    struct web_field status;
    struct u32_set head_fields;
    bool live_head, head_checked, live_preview, live_canonical;
    bool live_images, live_media, grouped_css, grouped_symbols;
    struct web_symbols *symbols;
    struct u32_set grouped_headers, grouped_lengths;
    struct web_groups groups;
    uint32_t grouped_copies;
    bool grouped_references, grouped_refresh;
    uint32_t hidden, fields;
    bool covered;
    struct web_cold_panes *panes;
    struct slice_list preloads;
    bool headings, root_height, paired_paint;
    bool has_root, visit_rows, joined_height, hold_pages, page_scrolls;
    struct slice ground_css, ground_script;
    bool deferred_views, static_routes;
    struct slice_option cold_outlet;
    struct u32_set kept;
    bool reads_query, interactive;
    bool buttons, areas, disabled, rules, descriptions;
    bool markdown_inside, markdown_outside, markdown_atoms;
    struct u32_set live_readers;
    struct slice scheme;
    struct web_media *media;
    struct web_early_controls *cold;
};

struct web_reader_table {
    struct builder rows;
    bool capture;
};

struct web_scope {
    const struct web_scope *caller;
    uint32_t use_id;
    struct plan_value_list params;
    struct u32_option region;
    struct plan_value item;
    uint32_t index;
    struct slice item_js, index_js, visit_js;
    struct slice row_key;
    uint32_t instance_base;
    uint32_t mounted_arm;
    struct u32_list instance_slots;
    struct web_reader_table *reader_table;
};

struct web_selection {
    struct web_select *menu;
    bool group_disabled;
};

const struct regions_row *web_frame_region(const struct plan *plan, uint32_t arm, uint32_t depth);

struct web_projection {
    const struct plan *plan;
    struct web_provenance *provenance;
    struct web_snapshot *snapshot;
    struct u32_plan_value_map answers;
    const struct sources_sources *sources;
    struct slice_list declared_modals;
    const struct sites *sites;
    struct web_worlds *worlds;
    struct web_previews *previews;
    struct web_drawings *drawings;
    struct web_modules *modules;
    struct web_esm *esm;
    struct slice_list separate;
    struct slice_list numbered_queries;
    bool client_shell, preserve_query_order, reserve_literals;
    bool split;
    bool modal_inert, authored_inert, keyed_panes;
    struct u32_set shape_buttons;
    struct web_tab_keys *tabs;
    struct u32_set unseen_widths;
    struct web_recording *recording;
    struct web_closure *closure;
    const struct manifest *manifest;
    struct slice directory;
    struct web_assets assets;
    struct web_page page;
    struct web_actions *actions;
    struct web_selection selection;
    struct core_route_routes_plan_value_pair launch;
    const struct web_scope *scope;
    struct topology *tree;
    struct slice_set paths;
    struct slice_set wasm_documents;
    bool reader;
    struct slice_u32_map head_statuses;
    struct slice_slice_list_map head_sources;
    struct slice title;
    struct external_paths external;
    struct slice_set cold_targets, shells;
    bool cold_heads, browser_location, local_workers, route_history;
    struct u32_set location_fields;
    uint32_t depth;
    struct roles roles;
    struct slice theme_css;
    bool theme_paired;
    struct slice_list_list axis_values;
    struct u32_list axis_steps, mode_at_depth;
    struct slice_list mode_js;
    struct u32_set look_sites;
    uint32_t tuples;
    bool window_mode, style_template;
    struct slice css_names[GENERATED_STYLE_ID_COUNT];
    struct web_pointer_sheet *pointer;
    struct web_css_sheet *sheet;
    struct web_request_head *early;
    struct web_route_reports *reports;
    struct web_route_page *report;
    struct web_regions *regions;
    struct web_data_views *route_views;
    struct web_ink *ink;
    struct web_markdown_documents *markdown_documents;
};

bool web_static_pages(const struct route_route *route, struct slice_slice_pair_list *out,
                      struct slice *error);
bool web_document_path(struct slice url, struct slice *error);
bool web_document_assets(const struct web_assets *assets, struct slice_slice_pair_list pages,
                         struct slice *error);
bool web_literal_documents(struct web_projection *context, struct slice_slice_pair_list *out,
                           struct slice *error);
bool web_evaluate(struct web_projection *context, struct plan_code code, struct plan_value *value,
                  struct slice *error);
bool web_evaluate_prop(struct web_projection *context, struct plan_code code, struct plan_value *value,
                       struct slice *error);
bool web_href(struct web_projection *context, struct slice raw, struct slice *out, struct slice *error);
bool web_launch(struct web_projection *context, struct slice url, struct slice *error);
void web_escape(struct builder *out, struct slice value);
void web_attribute(struct builder *out, struct slice name, struct slice value);
bool web_inert_prop(enum generated_prop_id id);
void web_grouped_end(struct web_projection *context, uint32_t site);
bool web_part_rules(struct web_projection *context, struct slice *error);
bool web_anchor_runtime(struct web_projection *context, struct slice *error);
bool web_open_node(struct web_projection *context, uint32_t site, bool run, struct slice *tag,
                   struct slice *error);
struct web_requests;
bool web_project(struct web_projection *context, struct web_requests *requests, struct slice *error);
bool web_theme_prepare(struct web_projection *context, struct slice *error);
bool web_font_faces(struct web_projection *context, struct slice *out, struct slice *error);
bool web_node_styles(struct web_projection *context, const struct nodes_row *node, struct slice tag, bool templated,
                     struct builder *css, struct builder *live_css, struct slice *error);
#endif
