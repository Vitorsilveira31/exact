// engine/core-plan/src/state/mount.rs
#include "../core-plan.h"

// The `modes::open` call of the theme batch: the modes of the plan, parsed with the style's parser.
struct mount_modes_context {
    const struct plan *p;
    const struct core_plan_links *links;
};

static struct modes mount_open_modes(void *context) {
    const struct mount_modes_context *c = context;
    const struct style_unit *styles = c->links->styles;
    return modes_open(c->p, styles ? styles->parse : nullptr, 0);
}

// The lookup of the admission table for the host of these links.
static struct support_lower_option mount_lookup(void *context, struct slice key) {
    const struct core_plan_links *links = context;
    return core_plan_links_target_lookup(*links, core_plan_links_admission_host(*links), key);
}

// Whether a node of the launch has a property binding.
struct mount_shows_context {
    const struct plan *p;
    struct u32_list order;
};

static bool mount_shows_prop(void *context, size_t i) {
    const struct mount_shows_context *c = context;
    struct nodes_row node = plan_node(c->p, c->order.at[i]);
    EACH (id, bindings_range_iter(node.bindings)) {
        if (plan_binding(c->p, *id).kind == BINDING_KIND_PROP)
            return true;
    }
    return false;
}

// mount.rs:5-33
bool mount_prepare_style(const struct core_plan_links *links, const struct plan *plan,
                         struct bindings_row binding, bool paint, struct computed_mounted at,
                         struct bound_style **out, struct slice *error) {
    if (!links->styles) {
        *error = TEXT("link the computed style");
        return false;
    }
    struct bound_style *bound = style_unit_prepare(
        links->styles, plan, binding, paint, (struct computed_mounted_option){true, at}, links->style_column);
#if !EXACT_CORE_PRODUCT
    if (links->columns && links->columns->lenient) {
        *out = BOX(lenient_as_bound_style(BOX(((struct lenient){links->columns, binding.id, bound}))));
        return true;
    }
#endif
    if (!bound) {
        *error = format("unrepresented style alternative for {}", style_selection_binding_name(binding));
        return false;
    }
    *out = bound;
    return true;
}

// mount.rs:36-181
bool mount_boot_admitted(const struct boot_admitted *admitted, struct session_inputs inputs,
                         struct constraints space, struct slice location, double now_ms,
                         bool (*launch_rooted)(const struct plan *, struct slice,
                                               struct core_route_routes_plan_value_pair *out,
                                               struct slice *error),
                         struct viewport_geometry split_geom, struct host_facts_option host_facts,
                         const struct kept_image *kept_seed, struct carry_seed *carry,
                         struct state_session *out, struct slice *error) {
    const struct plan *p = admitted->plan;
    struct core_plan_links links = admitted->links;
    TRY(boot_launchable(now_ms, links, error));
#if EXACT_TIER2_TEXT
    struct layout_driver *override_driver = inputs.driver_instance;
    inputs.driver_instance = nullptr;
    bool (*shaper_hook)(void *context, struct layout_driver *, struct layout_driver **out,
                        struct slice *error) = inputs.shaper_attach;
    void *shaper_hook_context = inputs.shaper_attach_context;
    inputs.shaper_attach = nullptr;
    inputs.shaper_attach_context = nullptr;
#else
    struct layout_driver *override_driver = nullptr;
#endif
    struct f32_x2 points = inputs.viewport_points.some
                               ? inputs.viewport_points.value
                               : (struct f32_x2){{(float)space.width / 64.0f, (float)space.height / 64.0f}};
    struct i32_x4 insets = inputs.insets;
    struct env_layout_env_option initial_env = inputs.layout_env;
    struct core_data_viewport_sample viewport_sample;
    if (initial_env.some) {
        viewport_sample = core_data_viewport_sample_from_env(&initial_env.value);
    } else {
        viewport_sample = core_data_viewport_sample_from_points(points);
        viewport_sample.points = points;
        viewport_sample.safe_area = (struct f32_x4){{
            (float)insets.at[0] / 64.0f,
            (float)insets.at[1] / 64.0f,
            (float)insets.at[2] / 64.0f,
            (float)insets.at[3] / 64.0f,
        }};
    }
    viewport_sample.preferences = inputs.viewport_preferences;
    viewport_sample = core_data_viewport_sample_with_host_body(
        viewport_sample,
        admission_host_uikit_viewport(core_plan_links_admission_host(links), links.style_column),
        body_font_points(inputs.body));

    struct border_paint (*borders)(const struct computed_style *) =
        links.styles ? links.styles->borders : nullptr;
    struct state_session session = {
        .plan = SHARE(admitted->plan),
        .now_ms = now_ms,
        .core = session_inputs_with_links(inputs, borders, root_font_readers(links, admitted->used)),
        .mounted = mounted_sites_default(),
    };
    struct core_session *core = &session.core;
    if (links.styles && links.styles->insets) {
        if (initial_env.some)
            insets_enable_with_env(core, initial_env.value);
        else
            links.styles->insets(core, insets);
    }
    struct mount_modes_context modes_context = {p, &links};
    core_session_link_modes(core, theme_in_batch_modes(&links, p, mount_open_modes, &modes_context));
    if (links.styles && links.styles->font_math)
        core_session_link_font_calculations(core, links.styles->font_math, viewport_sample.points);
    struct layout_driver *driver = nullptr;
#if EXACT_TIER2_TEXT
    TRY(selection_build_layout_driver(p, links, override_driver, shaper_hook, shaper_hook_context, &driver,
                                      error));
#else
    TRY(selection_build_layout_driver(p, links, override_driver, &driver, error));
#endif
    core_session_set_layout_driver(core, driver);

    struct u32_list_u32_size_pair_option_pair scheduled = {};
    if (core_plan_links_mounts_scene(&links))
        scheduled = translate_schedule(p, links.regions);
    struct u32_list order = scheduled.first;
    struct u32_size_pair_option marker = scheduled.second;

    bool stateful_flag = selection_needs_session(p, admitted->used, links.opcodes);
    // The column that carries `visibility` is a session's.
#if !EXACT_CORE_PRODUCT
    stateful_flag =
        stateful_flag || (core_plan_links_authored(&links) && visibility_selected(admitted->used));
#endif
    if (core_plan_links_mounts_scene(&links)) {
        session.styles = baked_mount_operands(session.plan, links, stateful_flag);
        if (plan_has_dials(p)) {
            dials_refill(session.styles, core);
            struct paint_rows *paint = session.styles ? session.styles->paint(session.styles->self) : nullptr;
            struct dial_reader readers = dials_readers(p, &links, paint, order);
            core_session_link_dial_paint(core, readers.call, readers.context);
        }
        struct paint_rows *paint = session.styles ? session.styles->paint(session.styles->self) : nullptr;
        if (paint) {
            if (p->theme.count && links.theme.some && links.theme.value.batch)
                paint_rows_warm(paint, p, order);
            if (paint->link_body)
                paint->link_body(paint, p, core, order);
        }
    }

    struct launch_scene launch = {};
    TRY(translate_scene(p, space, mount_lookup, &links, links, stateful_flag, order, &launch, error));
    if (!stateful_flag) {
        struct mount_shows_context shows = {p, order};
        struct core_verdict verdict = {};
        if (!core_session_boot_named(core, &launch, mount_shows_prop, &shows, &session.mounted.names,
                                     &verdict)) {
            *error = admission_support_boot_refused(verdict);
            return false;
        }
        *out = session;
        return true;
    }
    return mount_stateful(session, admitted, order, marker, &launch, location, viewport_sample, launch_rooted,
                          split_geom, host_facts, carry, kept_seed, out, error);
}
