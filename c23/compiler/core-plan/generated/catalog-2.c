// exact-core-plan/out/catalog.rs
#include "../core-plan.h"

// catalog.rs:163-540
// The table is CATALOG_PROPS, defined in generated/catalog.c (376 entries).

// catalog.rs:805-805
// The table is PAGE_TABLES, defined in generated/catalog.c (one entry).

// catalog.rs:806-814
void catalog_header(const struct plan *p, void (*visit)(void *context, struct slice), void *context) {
    if (p->app_id.length)
        visit(context, TEXT("header.app_id"));
    if (p->router.some)
        visit(context, TEXT("header.router"));
    if (p->locale.some)
        visit(context, TEXT("header.locale"));
    if (p->format.some)
        visit(context, TEXT("header.format"));
    if (p->snapshot_entry.length)
        visit(context, TEXT("header.snapshot_entry"));
    if (p->surface.length)
        visit(context, TEXT("header.surface"));
    if (p->snapshot_refresh.some)
        visit(context, TEXT("header.snapshot_refresh"));
}

// catalog.rs:815-890
void catalog_features(const struct plan *p, void (*visit)(void *context, struct slice, struct slice),
                      void *context) {
    EACH (r, p->types)
        visit(context, TEXT("types.kind."), type_kind_name(r->kind));
    EACH (r, p->slots) {
        if (r->init.len != 0)
            visit(context, TEXT("slots.init"), TEXT(""));
        if (r->owner.some)
            visit(context, TEXT("slots.owner"), TEXT(""));
        if (r->late)
            visit(context, TEXT("slots.late"), TEXT(""));
        if (r->persist)
            visit(context, TEXT("slots.persist"), TEXT(""));
    }
    EACH (r, p->resources) {
        if (r->args.len != 0)
            visit(context, TEXT("resources.args"), TEXT(""));
        if (r->context != 0)
            visit(context, TEXT("resources.context"), TEXT(""));
        if (r->initial.len != 0)
            visit(context, TEXT("resources.initial"), TEXT(""));
        if (r->initial_args.len != 0)
            visit(context, TEXT("resources.initial_args"), TEXT(""));
        if (r->reader)
            visit(context, TEXT("resources.reader"), TEXT(""));
        if (r->placeholder.some)
            visit(context, TEXT("resources.placeholder"), TEXT(""));
        if (r->placeholder_value.len != 0)
            visit(context, TEXT("resources.placeholder_value"), TEXT(""));
        if (r->each.len != 0)
            visit(context, TEXT("resources.each"), TEXT(""));
        if (r->transient)
            visit(context, TEXT("resources.transient"), TEXT(""));
        if (r->keep)
            visit(context, TEXT("resources.keep"), TEXT(""));
        if (r->gate.len != 0)
            visit(context, TEXT("resources.gate"), TEXT(""));
    }
    EACH (r, p->mutations) {
        if (r->refreshes.len != 0)
            visit(context, TEXT("mutations.refreshes"), TEXT(""));
        if (r->then.some)
            visit(context, TEXT("mutations.then"), TEXT(""));
        visit(context, TEXT("mutations.mode."), generated_mutation_mode_name(r->mode));
    }
    EACH (r, p->fetches) {
        if (!slice_is(plan_str(p, r->method), "GET"))
            visit(context, TEXT("fetches.method"), TEXT(""));
        if (r->params.len != 0)
            visit(context, TEXT("fetches.params"), TEXT(""));
        if (r->headers.len != 0)
            visit(context, TEXT("fetches.headers"), TEXT(""));
        if (plan_str(p, r->body).length != 0)
            visit(context, TEXT("fetches.body"), TEXT(""));
        if (slice_is(plan_str(p, r->body), "graphql"))
            visit(context, TEXT("fetches.document"), TEXT(""));
        if (plan_str(p, r->pointer).length != 0)
            visit(context, TEXT("fetches.pointer"), TEXT(""));
    }
    EACH (r, p->timers) {
        if (r->change)
            visit(context, TEXT("timers.change"), TEXT(""));
        if (r->wait != 0)
            visit(context, TEXT("timers.wait."), format("{}", r->wait));
        if (r->max_ms != 0)
            visit(context, TEXT("timers.max_ms"), TEXT(""));
        if (r->tolerance_ms != 0)
            visit(context, TEXT("timers.tolerance_ms"), TEXT(""));
        if (r->interval_ms != 0)
            visit(context, TEXT("timers.interval_ms"), TEXT(""));
        if (r->once)
            visit(context, TEXT("timers.once"), TEXT(""));
        if (r->frame)
            visit(context, TEXT("timers.frame"), TEXT(""));
        if (r->gated)
            visit(context, TEXT("timers.gated"), TEXT(""));
        if (r->gated)
            visit(context, TEXT("timers.gate"), TEXT(""));
        if (r->keyed)
            visit(context, TEXT("timers.keyed"), TEXT(""));
        if (r->keyed)
            visit(context, TEXT("timers.key"), TEXT(""));
    }
    EACH (r, p->sequences) {
        if (r->gated)
            visit(context, TEXT("sequences.gated"), TEXT(""));
        if (r->gated)
            visit(context, TEXT("sequences.gate"), TEXT(""));
        if (r->keyed)
            visit(context, TEXT("sequences.keyed"), TEXT(""));
        if (r->keyed)
            visit(context, TEXT("sequences.key"), TEXT(""));
        if (r->tracks.len != 0)
            visit(context, TEXT("sequences.tracks"), TEXT(""));
        if (r->bpm.len != 0)
            visit(context, TEXT("sequences.bpm"), TEXT(""));
        if (r->from.len != 0)
            visit(context, TEXT("sequences.from"), TEXT(""));
        if (r->count_in.len != 0)
            visit(context, TEXT("sequences.count_in"), TEXT(""));
        if (r->clock.len != 0)
            visit(context, TEXT("sequences.clock"), TEXT(""));
        if (r->clock_out.len != 0)
            visit(context, TEXT("sequences.clock_out"), TEXT(""));
        if (r->ended.some)
            visit(context, TEXT("sequences.ended"), TEXT(""));
    }
    EACH (r, p->regions)
        visit(context, TEXT("regions.kind."), region_kind_name(r->kind));
    EACH (r, p->surfaces)
        visit(context, TEXT("surfaces.mode."), surface_args_mode_name(r->mode));
    EACH (r, p->handlers)
        visit(context, TEXT("handlers.event."), event_kind_name(r->event));
    EACH (r, p->routes) {
        if (r->parent.some)
            visit(context, TEXT("routes.parent"), TEXT(""));
        if (r->tab)
            visit(context, TEXT("routes.tab"), TEXT(""));
        if (r->notfound)
            visit(context, TEXT("routes.notfound"), TEXT(""));
        visit(context, TEXT("routes.render."), render_policy_name(r->render));
        visit(context, TEXT("routes.activate."), activate_policy_name(r->activate));
        visit(context, TEXT("routes.paint."), paint_policy_name(r->paint));
        if (plan_str(p, r->pages).length != 0)
            visit(context, TEXT("routes.pages"), TEXT(""));
        if (r->pages_args.len != 0)
            visit(context, TEXT("routes.pages_args"), TEXT(""));
        visit(context, TEXT("routes.presentation."), route_presentation_name(r->presentation));
    }
    EACH (r, p->route_params)
        visit(context, TEXT("route_params.kind."), route_param_kind_name(r->kind));
    EACH (r, p->field_defaults)
        visit(context, TEXT("field_defaults.kind."), type_kind_name(r->kind));
}

// catalog.rs:891-896
void catalog_module_features(const struct plan *p, const struct modules_row *r,
                             void (*visit)(void *context, struct slice, struct slice), void *context) {
    if (r->send)
        visit(context, TEXT("modules.send"), TEXT(""));
    if (r->live)
        visit(context, TEXT("modules.live"), TEXT(""));
    if (plan_str(p, r->request).length != 0)
        visit(context, TEXT("modules.request"), TEXT(""));
    if (plan_str(p, r->sync).length != 0)
        visit(context, TEXT("modules.sync"), TEXT(""));
    if (plan_str(p, r->substitute).length != 0)
        visit(context, TEXT("modules.substitute"), TEXT(""));
}
