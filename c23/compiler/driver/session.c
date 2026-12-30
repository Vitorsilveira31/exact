// contract/cli/src/session.rs
#include "check-target.h"
#include "../base/file.h"


// session.rs:81-87
struct compile_session compile_session_for_target(struct slice_option target) {
    struct compile_session self = {};
    self.target = target;
    self.hostless = !target.some;
    return self;
}

// The context of one call: the session's overlays, policy and cache, and nothing else.
static struct compile_cx compile_session_fresh_cx(struct compile_session *self) {
    struct compile_cx cx = {
        .contract_overlays = slice_slice_map_clone(self->contract_overlays),
        .design_overlay = slice_slice_pair_option_clone(self->design_overlay),
        .cache = &self->cache,
        .authored_test = self->authored_test,
        .hostless = self->hostless,
        .page_target = self->target,
        .observed_paths = self->observed_paths.some ? &self->observed_paths.value : nullptr,
    };
    if (self->workspace_policy.some)
        cx.policy =
            (struct active_policy_option){true, active_policy_from_policy(&self->workspace_policy.value)};
    return cx;
}

// What a call leaves in the session after it.
static void compile_session_keep_cx(struct compile_session *self, struct compile_cx *cx) {
    self->design_overlay = cx->design_overlay;
    self->checked = cx->checked;
    EXTEND(&self->target_warnings, cx->target_warnings);
}

// session.rs:201-227
struct check_report compile_session_with_cx_check_report(struct compile_session *self,
                                                         struct check_report (*f)(void *context,
                                                                                  struct compile_cx *),
                                                         void *context) {
    struct compile_cx cx = compile_session_fresh_cx(self);
    struct check_report result = f(context, &cx);
    compile_session_keep_cx(self, &cx);
    return result;
}

// session.rs:201-227
bool compile_session_with_cx_port_compiled_compile_error_list_result(
    struct compile_session *self,
    bool (*f)(void *context, struct compile_cx *, struct port_compiled *out,
              struct compile_error_list *error),
    void *context, struct port_compiled *out, struct compile_error_list *error) {
    struct compile_cx cx = compile_session_fresh_cx(self);
    bool ok = f(context, &cx, out, error);
    compile_session_keep_cx(self, &cx);
    return ok;
}

struct ported_target_request {
    struct slice path;
    struct slice target;
};

static bool compile_session_ported_cx(void *context, struct compile_cx *cx, struct port_compiled *out,
                                      struct compile_error_list *error) {
    const struct ported_target_request *request = context;
    return collection_ported_in(cx, request->path, (struct capture_sites){.kind = CAPTURE_SITES_ADMISSION},
                                (struct slice_option){true, request->target}, out, error);
}

// session.rs:365-378
bool compile_session_compile_path_ported_for_target(struct compile_session *self, struct slice path,
                                                    struct slice target, struct port_compiled *out,
                                                    struct compile_error_list *error) {
    struct ported_target_request request = {path, target};
    return compile_session_with_cx_port_compiled_compile_error_list_result(self, compile_session_ported_cx,
                                                                           &request, out, error);
}

struct check_path_source_request {
    struct slice path;
    struct slice src;
    struct slice_option host;
};

// session.rs, check_target. Preview has no selected platform. Android checks
// the same collection restrictions as its native build.
static bool check_target(void *context, struct compile_cx *cx, struct port_compiled *out,
                         struct compile_error_list *errors) {
    const struct slice *path = context;
    struct slice_option target = cx->page_target;
    bool port = !target.some || !slice_is(target.value, "android");
    struct capture_sites capture = {.kind = CAPTURE_SITES_ADMISSION};
    TRY(collection_compile_in(cx, *path, capture, port, target, out, errors));
    if (target.some)
        return true;
    const struct plan *plan = out->kind == PORT_COMPILED_ORDINARY ? &out->ordinary.first
                                                                  : &out->collection.plan.plan;
    const struct source_map *map = out->kind == PORT_COMPILED_ORDINARY ? &out->ordinary.second
                                                                       : &out->collection.map;
    const struct plan_source_map_pair *full = source_map_unpruned(map);
    const struct sites *sites = full ? full->second.sites : map->sites;
    struct slice preview = TEXT("preview");
    EACH (span, sites->grid_reorder) {
        struct lower_error grid = collection_grid_refusal(preview, *span);
        PUSH(errors, sources_sources_resolve(map->sources, compile_error_from_lower_error(grid)));
    }
    EACH (error, dials_refusals(plan, preview, map))
        PUSH(errors, sources_sources_resolve(map->sources, *error));
    return errors->count == 0;
}

static void target_source(struct compile_cx *cx, struct slice_slice_map *files, struct slice_option file) {
    if (!file.some)
        return;
    struct slice path = file.value;
    const struct slice *text = slice_slice_map_get(cx->diagnostic_sources.value, path);
    if (text) {
        slice_slice_map_put(files, path, *text);
        return;
    }
    // A Contract file absent from the graph was refused. Never reopen it to locate an error.
    struct slice_option extension = path_extension(path);
    if ((extension.some && slice_is(extension.value, "contract")) || slice_slice_map_has(*files, path))
        return;
    struct slice_option read = workspace_policy_read_for_diagnostics(cx->policy.some ? &cx->policy.value : nullptr,
                                                                    path);
    if (read.some)
        slice_slice_map_put(files, path, read.value);
}

bool compile_session_check_target_files(struct compile_session *self, struct slice path,
                                        struct slice_slice_map *files, struct port_compiled *out,
                                        struct compile_error_list *errors) {
    struct compile_cx cx = compile_session_fresh_cx(self);
    cx.diagnostic_sources.some = files != nullptr;
    bool ok = check_target(&path, &cx, out, errors);
    if (!ok && files) {
        EACH (error, *errors) {
            target_source(&cx, files, error->file);
            EACH (related, error->related)
                target_source(&cx, files, related->file);
        }
    }
    if (ok && out->kind == PORT_COMPILED_ORDINARY) {
        const struct plan_source_map_pair *full = source_map_unpruned(&out->ordinary.second);
        if (full) {
            out->ordinary.first = full->first;
            out->ordinary.second = full->second;
        }
    }
    compile_session_keep_cx(self, &cx);
    return ok;
}

bool compile_session_check_target(struct compile_session *self, struct slice path,
                                  struct port_compiled *out, struct compile_error_list *errors) {
    return compile_session_check_target_files(self, path, nullptr, out, errors);
}

static struct check_report compile_session_check_path_source_cx(void *context, struct compile_cx *cx) {
    const struct check_path_source_request *request = context;
    cx->page_target = request->host;
    return edits_check_path_source_in(cx, request->path, request->src);
}

// session.rs:488-499
// Check the same page answers as the target's subsequent admission.
struct check_report compile_session_check_path_source_for_target(
    struct compile_session *self, struct slice path, struct slice src, struct slice_option host) {
    self->target_warnings.count = 0;
    struct check_path_source_request request = {path, src, host};
    return compile_session_with_cx_check_report(self, compile_session_check_path_source_cx, &request);
}
