//! Compiles an app's surfaces for its pages (LLP 1009 D17).
use exact_static_web::SurfaceModule;
use std::{collections::BTreeMap, path::Path};

pub fn compile(
    app: &Path,
    rows: &BTreeMap<String, String>,
    plan: &exact_plan::Plan,
    map: &contract::SourceMap,
) -> SurfaceModule {
    use exact_apple_tool::build;
    let given = build::given_to_surfaces(plan, map);
    let root = exact_apple_tool::root();
    match build::web_surface_module(&root, app, rows, &given) {
        Ok(module) => SurfaceModule {
            files: Ok(module.files),
            sources: module.sources.into_iter().collect(),
        },
        // Cargo lists the sources of a build that passed. The app's own folder is watched anyway.
        Err(why) => SurfaceModule {
            files: Err(why.to_string()),
            sources: build::surface_repairs(&root, app, rows)
                .iter()
                .filter(|path| !path.starts_with(app))
                .flat_map(|path| exact_engine_carrier::contents(path))
                .collect(),
        },
    }
}
