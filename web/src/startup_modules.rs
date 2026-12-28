//! The modules that a page's script imports as it starts, requested beside that script
//! (LLP 1191 D2.3). A script in a file names them only once it has arrived.
use crate::{app_data::esm, native_route, plan::Plan, regions};
use crate::{projection::escape, resource::quote, route_loading};
use exact_plan::Value;
use std::collections::BTreeMap;

type Files = BTreeMap<String, Vec<u8>>;

/// The end of a published import map, and the start of the inline boot after it.
const BOOT: &str = "</script><script>{";

/// The boot adds links at its end, because importing a module here would run it before the page's
/// runtime. The publication server knows a boot by its first statement.
const LINKS: &str = ";for(const href of[$hrefs])document.head.append(Object.assign(document.createElement('link'),{rel:'modulepreload',href}))";

/// One module as a script spells its import, and the addresses that the import fetches.
struct Module {
    import: String,
    addresses: Vec<String>,
}

fn fixed(address: String) -> Module {
    Module {
        import: format!("import({})", quote(&address)),
        addresses: vec![address],
    }
}

/// `app.ts` with the files that it imports, unless the app's own module holds its sources.
fn app_module(plan: &Plan, files: &Files) -> Option<Module> {
    let module = &plan.facts.app_module;
    if module.asset_path.is_empty() || module.has_owned_sources() {
        return None;
    }
    let mut entry = fixed(format!("/{}", module.asset_path));
    if let Some(directory) = module.asset_path.strip_suffix("m0.mjs") {
        let imported = files.keys().filter(|name| name.starts_with(directory));
        let imported = imported.filter(|name| **name != module.asset_path);
        entry
            .addresses
            .extend(imported.map(|name| format!("/{name}")));
    }
    Some(entry)
}

/// Whether every reader's page at `url` calls `app.ts` as it opens. A guard, or a gate that the
/// browser decides, can keep the module from ever loading.
fn asks_app(plan: &Plan, url: &str) -> bool {
    let Ok(runner) = plan.boot(url) else {
        return false;
    };
    !regions::guarded_page(plan, &runner)
        && plan.resources.iter().any(|row| {
            esm::resource(plan, row)
                && plan.module_named(plan.str(row.source)).is_none()
                && row.each.is_empty()
                && row.gate.iter().all(|id| {
                    let gate = plan.arg(id).expr;
                    !native_route::opens_otherwise(plan, gate)
                        && matches!(runner.eval_root(gate), Ok(Value::Bool(true)))
                })
        })
}

/// Adds the requests to each document whose script is a file.
pub(crate) fn request(plan: &Plan, documents: &[(String, String)], files: &mut Files) {
    let mut starts: Vec<_> = crate::modules::host_address(plan)
        .map(fixed)
        .into_iter()
        .collect();
    // A page that sleeps until its first input starts no motion before it.
    if !(plan.resources.is_empty() && crate::tx_lazy::can_wait_for_input(plan)) {
        starts.extend(crate::motion::address(plan).map(|address| Module {
            import: format!("import('{address}')"),
            addresses: vec![address],
        }));
    }
    let app = app_module(plan, files);
    if starts.is_empty() && app.is_none() {
        return;
    }
    let mut changed = Files::new();
    for (url, file) in documents {
        let Some(html) = files.get(file).and_then(|b| std::str::from_utf8(b).ok()) else {
            continue;
        };
        let scripts: Vec<_> = route_loading::startup_files(html)
            .into_iter()
            .filter_map(|path| std::str::from_utf8(files.get(path)?).ok())
            .collect();
        let late = |module: &&Module| {
            !html.contains(&module.import)
                && scripts.iter().any(|script| script.contains(&module.import))
        };
        let app =
            (app.iter().filter(late)).filter(|_| match plan.facts.route_options.client_shell {
                // The one document opens at every address.
                true => crate::routes::requests::samples(plan).all(|url| asks_app(plan, &url)),
                false => asks_app(plan, url),
            });
        let wanted = starts.iter().filter(late).chain(app);
        let addresses: Vec<_> = wanted.flat_map(|module| &module.addresses).collect();
        if addresses.is_empty() {
            continue;
        }
        let Some(head) = html.find("</head><body") else {
            continue;
        };
        let map = html[head..].find(r#"<script type="importmap">"#);
        // A browser that takes one import map ignores it after a module request, so a page with a
        // map in its body asks behind it. A map of the site's own head is before the links.
        let (at, requests): (_, String) = if let Some(map) = map.map(|at| head + at) {
            let boot = html[map..].find(BOOT).map(|at| map + at);
            let end = boot.and_then(|at| Some(at + html[at..].find("}</script>")?));
            let Some(end) = end else { continue };
            let addresses: Vec<_> = addresses.iter().map(|address| quote(address)).collect();
            let requests = LINKS.replace("$hrefs", &addresses.join(","));
            (end, requests)
        } else {
            let link = |address: &&String| {
                format!(r#"<link rel="modulepreload" href="{}">"#, escape(address))
            };
            (head, addresses.iter().map(link).collect())
        };
        let html = [&html[..at], &requests, &html[at..]].concat();
        changed.insert(file.clone(), html.into_bytes());
    }
    files.extend(changed);
}
