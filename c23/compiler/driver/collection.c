// contract/cli/src/collection.rs
#include "driver.h"

// collection.rs:13-15
bool collection_drags_tiles(struct slice target) {
    return slice_in(target, "android", "web");
}

// collection.rs:17-30
struct lower_error collection_grid_refusal(struct slice target, struct syntax_span span) {
    struct slice remedy =
        TEXT("Use a vertical `list virtualized=true` with a height and no grid or flex layout");
    if (slice_is(target, "windows"))
        remedy = TEXT("Use buttons to move tiles earlier or later");
    else if (slice_is(target, "linux"))
        remedy = TEXT("Use a vertical `list virtualized=true` with a height and `box` handles");
    return (struct lower_error){
        .id = TEXT("lower-reorder-collection"),
        .span = span,
        .message = format("`{}` cannot drag tiles with `reorderdrop`. {}, or target Android or web.", target,
                          remedy),
    };
}

// collection.rs:104-111
bool collection_ported_in(struct compile_cx *cx, struct slice path, struct capture_sites capture,
                          struct slice_option target, struct port_compiled *out,
                          struct compile_error_list *error) {
    return collection_compile_in(cx, path, capture, true, target, out, error);
}

// collection.rs:113-149
bool collection_compile_in(struct compile_cx *cx, struct slice path, struct capture_sites capture,
                           bool collection_port, struct slice_option target, struct port_compiled *out,
                           struct compile_error_list *error) {
    struct lowered_plan_source_map_option_pair compiled = {};
    TRY(lowered_compile_publication_in(cx, path, (struct slice_option){}, capture, collection_port, target,
                                       nullptr, (struct captured_manifest_option){}, &compiled, error));
    struct lowered_plan lowered = compiled.first;
    if (!compiled.second.some)
        UNREACHABLE("a mapped compile has a map");
    struct source_map map = compiled.second.value;
    if (target.some) {
        const struct plan *plan = lowered.kind == LOWERED_PLAN_ORDINARY
                                      ? &lowered.ordinary
                                      : collection_plan_plan(&lowered.collection.first);
        TRY(source_map_check_host_support(&map, target.value, plan, error));
    }
    if (lowered.kind == LOWERED_PLAN_ORDINARY) {
        out->kind = PORT_COMPILED_ORDINARY;
        out->ordinary.first = lowered.ordinary;
        out->ordinary.second = map;
        return true;
    }
    struct slice directory = {};
    TRY(driver_app_root(path, &directory, error));
    out->kind = PORT_COMPILED_COLLECTION;
    out->collection = (struct compiled_collection){
        .envelope = lowered.collection.second,
        .plan = lowered.collection.first,
        .map = map,
        .directory = directory,
    };
    return true;
}
