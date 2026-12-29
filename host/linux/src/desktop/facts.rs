use super::*;

pub fn run_facts(provider: api::Provider) -> Result<(), String> {
    let Some((bundle, dev, entry)) = package_for::<false>(provider)? else {
        return Ok(());
    };
    let (app, plan) = bundle.decode(|data| api::delivery::decode_for(data, provider))?;
    if dev && !app.dev {
        return Err("wrong Linux launch mode".into());
    }
    entry.admit(&plan)?;
    let Some(entry) = entry.first(&plan, dev)? else {
        return Ok(());
    };
    #[cfg(all(feature = "commands", feature = "wall-clock"))]
    if provider == api::Provider::TimedCommands {
        return windows::run::<false, _>(app, plan, entry, dev, |_| Ok(()));
    }
    let catalogue = vector::decode(&app)?;
    resource_window(app, plan, entry, dev, catalogue, ())
}

pub(super) fn resource_window(
    app: api::App,
    plan: exact_plan::Plan,
    entry: LaunchUrl,
    dev: bool,
    catalogue: vector::Catalogue,
    calls: impl crate::Calls + Send + 'static,
) -> Result<(), String> {
    let settings = settings::open(&plan, || data_dir(&app));
    let before_unload = Rc::new(Cell::new(api::before_unload(&plan)));
    let installed = api::delivery::installed(&app).map(|v| v.facts());
    #[cfg(feature = "surfaces")]
    let surfaces = surface::App::new(&app);
    show(
        app,
        plan,
        catalogue,
        calls,
        installed,
        Options {
            settings,
            before_unload,
            entry,
            dev,
            #[cfg(feature = "surfaces")]
            surfaces,
            ..Default::default()
        },
    )
}

pub(super) fn show(
    app: api::App,
    plan: exact_plan::Plan,
    catalogue: vector::Catalogue,
    calls: impl crate::Calls + Send + 'static,
    installed: Option<exact_core_plan::host_facts::DeliveryFacts>,
    mut options: Options,
) -> Result<(), String> {
    options.hint_delays = app.hint_delays;
    window(app.name, options, move |font, channels| {
        worker::work_session::<false, _>(
            plan,
            false,
            (calls, ()),
            catalogue,
            app.images,
            font,
            channels,
            installed,
            #[cfg(feature = "activities")]
            None,
        )
    })
}
