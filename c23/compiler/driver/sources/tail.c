// contract/cli/src/sources/tail.rs
#include "../driver.h"

// tail.rs:10-43
struct graph_base tail_graph_base_from_compiled(const struct sources_sources *sources, struct slice app_root,
                                                const struct ast_file *file) {
    struct slice root_key =
        sources->paths.count ? sources->paths.at[0] : path_join(app_root, TEXT("app.contract"));
    struct sources_source_list base = {};
    for (uint32_t i = 0; i < sources->paths.count && i < sources->origins.count; i++)
        PUSH(&base, {sources->paths.at[i], resolve_origin_clone(&sources->origins.at[i])});
    struct svg_images images = svg_images_collect(file);
    struct param_token_list params = params_tokens(file);
    struct slice_list identities = params_identities(file);
    return (struct graph_base){
        .root_key = root_key,
        .sources = sources_sources_clone(sources),
        .base = base,
        .images = images,
        .params = params,
        .loaded_identities = slice_list_clone(identities),
        .identities = identities,
        .errors = {},
        .app_root = app_root,
    };
}
