//! Start an application package in its window, by what the package holds.
use super::*;

#[cfg(feature = "sends")]
pub fn run_sends() -> Result<(), String> {
    let provider = api::Provider::Sends;
    let Some((bundle, dev, entry)) = package_for::<false>(provider)? else {
        return Ok(());
    };
    let (app, plan) = bundle.decode(api::decode_for::<false>)?;
    entry.admit(&plan)?;
    if provider != app.provider(&plan) || (dev && !app.dev) {
        return Err("wrong Linux host or launch mode".into());
    }
    let Some(entry) = entry.first(&plan, dev)? else {
        return Ok(());
    };
    let catalogue = vector::decode(&app)?;
    let options = Options::single(&app, &plan, entry, dev);
    with_sends(app, plan, (), catalogue, options)
}

#[cfg(feature = "sends")]
fn with_sends(
    app: api::App,
    plan: exact_plan::Plan,
    calls: impl crate::Calls + Send + 'static,
    catalogue: vector::Catalogue,
    mut options: Options,
) -> Result<(), String> {
    let (sender, notices) = unbounded();
    options.drain_on_close = true;
    options.notices = Some(notices);
    let name = app.name.clone();
    let start = worker::work::<false, _, _>(plan, false, catalogue, move |plan| {
        let path = data_dir(&app)?.join("submissions");
        let http = crate::sends::Service::open(&path, plan)?.window(
            1,
            move |notice| {
                let _ = sender.unbounded_send(notice);
            },
            std::sync::Arc::default(),
            || {},
        )?;
        Ok((app.images, calls, http))
    });
    window(name, options, start)
}

#[cfg(feature = "queries")]
pub fn run_queries(provider: api::Provider) -> Result<(), String> {
    let Some((bundle, dev, entry)) = package_for::<false>(provider)? else {
        return Ok(());
    };
    let file = std::env::current_exe()
        .map_err(|e| e.to_string())?
        .with_file_name(api::live::FILE);
    let (app, plan) = bundle.decode(|data| api::live::decode(data, &file, provider))?;
    entry.admit(&plan)?;
    if dev && !app.dev {
        return Err("wrong Linux query launch mode".into());
    }
    let catalogue = vector::decode(&app)?;
    let (calls, supervisor) = crate::live::Queries::start(file)?;
    let result = facts::resource_window(app, plan, entry, dev, catalogue, calls);
    supervisor
        .join()
        .map_err(|_| "Linux query supervisor failed")?;
    result
}

#[cfg(feature = "providers")]
pub fn run_providers(
    identity: [u8; 32],
    release: &[u8],
    packages: Vec<crate::providers::Package>,
    factories: &[views::Bindings],
) -> Result<(), String> {
    let provider = api::Provider::Providers;
    let Some((bundle, dev, entry)) = package_for::<false>(provider)? else {
        return Ok(());
    };
    let (mut app, plan) = bundle.decode(|data| api::providers::decode(data, identity))?;
    app.images.open_saved(&plan, data_dir(&app).ok());
    entry.check(&plan)?;
    if dev && !app.dev {
        return Err("wrong Linux module launch mode".into());
    }
    let catalogue = vector::decode(&app)?;
    let release: exact_module_schema::local::Release =
        serde_json::from_slice(release).map_err(|e| e.to_string())?;
    if release.surface.artifact_id != app.id {
        return Err("Linux module application identity changed".into());
    }
    let schemas = packages.iter().map(|p| &p.schema).collect::<Vec<_>>();
    let grants = exact_module_door::SessionGrants {
        capabilities: release.linux_capabilities(&schemas)?,
        programs: release.programs.clone(),
        ..Default::default()
    };
    let mut calls = crate::providers::Services::start(
        &plan,
        packages,
        grants,
        data_dir(&app).ok().as_deref(),
        exact_module_schema::Target::Linux,
    )?;
    let views = views::Registry::bind(&plan, &calls, factories)?;
    if cfg!(feature = "clipboard") != exact_core_plan::clipboard_writer_required(&plan) {
        return Err("Linux clipboard writer and application disagree".into());
    }
    let module_commands = api::module_commands(&app, &plan);
    if module_commands && !cfg!(feature = "commands") {
        return Err("Linux module presenter lacks the required window commands".into());
    }
    #[cfg_attr(not(feature = "clipboard-image"), allow(unused_mut))]
    let mut editors = editor::Inbox::connect(&mut calls, factories, &views)?;
    #[cfg(feature = "clipboard-image")]
    if let Some(reads) = editors.as_mut().and_then(|inbox| inbox.reads.as_mut()) {
        let photos = app.images.photos.clone();
        reads.pictures = clipboard_read::image::Pictures::new(photos, data_dir(&app).ok());
    }
    #[cfg(all(feature = "notifications", feature = "tray"))]
    let badges = Some(calls.badges());
    if std::env::args_os().nth(1).as_deref() == Some(std::ffi::OsStr::new("--verify")) {
        return entry::check_surfaces(&app);
    }
    fonts::load(&plan)?;
    let Some(entry) = entry.first(&plan, dev)? else {
        return Ok(());
    };
    #[cfg(feature = "notifications")]
    let (receiver, entry) = {
        let mut entry = entry;
        let service = std::env::args_os().nth(1).is_some_and(|s| s == "--dbus");
        let receiver = if exact_module_schema::local::routed_reminders(&plan) {
            let Some(receiver) = reminders::Receiver::register(&app, &plan, &mut entry, service)?
            else {
                return Ok(());
            };
            Some(receiver)
        } else if service {
            return Err("D-Bus activation requires a reminder with tapUrl.".into());
        } else {
            None
        };
        (receiver, entry)
    };
    #[cfg(any(feature = "origin", feature = "commands"))]
    let commands = module_commands
        || api::providers::WindowServices::for_app(&app, &plan).is_some_and(|row| row.commands());
    #[cfg(feature = "script")]
    if let Some(api::Payload::Providers(data)) = &app.payload {
        if let Some(module) = &data.module {
            calls.run_script(&plan, module.clone())?;
        }
    }
    #[cfg(feature = "origin")]
    if let Some(api::Payload::Providers(data)) = &app.payload {
        if let Some(envelope) = data.envelope()? {
            let mut options = Options::collection(&app.id, commands, &plan, dev);
            options.entry = entry;
            options.hint_delays = app.hint_delays;
            #[cfg(feature = "surfaces")]
            {
                options.surfaces = surface::App::new(&app);
            }
            options.editors = editors;
            #[cfg(feature = "notifications")]
            {
                options.reminders = receiver;
            }
            #[cfg(all(feature = "notifications", feature = "tray"))]
            {
                options.badges = badges;
            }
            return window(app.name.clone(), options, move |font, channels| {
                origin::run::<false>(
                    data_dir(&app)?,
                    app,
                    envelope,
                    catalogue,
                    font,
                    channels,
                    dev,
                    Some(Box::new(|_, input| {
                        Ok(script::CollectionCalls::linked(calls, input))
                    })),
                )
            });
        }
    }
    use api::providers::Transport;
    let options = Options {
        settings: settings::open(&plan, || data_dir(&app)),
        #[cfg(feature = "notifications")]
        reminders: receiver,
        #[cfg(all(feature = "notifications", feature = "tray"))]
        badges,
        #[cfg(feature = "commands")]
        commands: commands.then(|| commands::Policy::read(&plan)),
        #[cfg(feature = "commands")]
        slider: exact_core_plan::needs_slider(&plan),
        #[cfg(feature = "tray")]
        tray: tray::Spec::read(&app.id, &plan),
        #[cfg(feature = "surfaces")]
        surfaces: surface::App::new(&app),
        views,
        editors,
        entry,
        dev,
        hint_delays: app.hint_delays,
        ..Default::default()
    };
    match api::providers::transport(&app, &plan) {
        Transport::Offline => {
            let start = worker::work::<false, _, _>(plan, false, catalogue, move |_| {
                Ok((app.images, calls, ()))
            });
            window(app.name, options, start)
        }
        #[cfg(feature = "reads")]
        Transport::Reads => {
            let start = worker::work::<false, _, _>(plan, false, catalogue, move |_| {
                let reads = crate::reads::Reads::open()?;
                Ok((app.images, calls, reads))
            });
            window(app.name, options, start)
        }
        #[cfg(feature = "sends")]
        Transport::Sends => with_sends(app, plan, calls, catalogue, options),
        #[cfg(not(feature = "sends"))]
        _ => Err("Linux module presenter lacks the required HTTP transport".into()),
    }
}

pub fn run<const MOTION: bool, H: Http + 'static>(
    provider: api::Provider,
    open: impl FnOnce(&api::App) -> Result<H, String> + Send + 'static,
) -> Result<(), String> {
    let Some((bundle, dev, entry)) = package_for::<MOTION>(provider)? else {
        return Ok(());
    };
    let (app, plan) = bundle.open::<MOTION>(provider, dev, &entry)?;
    let Some(entry) = entry.first(&plan, dev)? else {
        return Ok(());
    };
    #[cfg(feature = "commands")]
    if provider.base() == api::Provider::Commands {
        return windows::run::<MOTION, _>(app, plan, entry, dev, |_| Ok(()));
    }
    show::<MOTION, H>(app, plan, entry, dev, open)
}

/// Embed the presenter around an in-process application and its own
/// provider. Installed executables enter through `run` and validate the package.
pub fn present<H: Http + 'static>(
    app: api::App,
    plan: exact_plan::Plan,
    dev: bool,
    open: impl FnOnce(&api::App) -> Result<H, String> + Send + 'static,
) -> Result<(), String> {
    show::<false, H>(app, plan, LaunchUrl::default(), dev, open)
}

pub(super) fn show<const MOTION: bool, H: Http + 'static>(
    app: api::App,
    plan: exact_plan::Plan,
    entry: LaunchUrl,
    dev: bool,
    open: impl FnOnce(&api::App) -> Result<H, String> + Send + 'static,
) -> Result<(), String> {
    let catalogue = vector::decode(&app)?;
    let mut options = Options::single(&app, &plan, entry, dev);
    options.motion::<MOTION>(&plan);
    #[cfg(feature = "wayland-desktop")]
    if direct::try_root::<MOTION>(&options.entry, dev) {
        options.prepare_direct(&plan, &app.id);
        let id = options.direct_id.as_ref();
        options.first = id.and_then(|_| direct::First::lower(&plan));
    }
    let name = app.name.clone();
    let start = worker::work::<MOTION, _, H>(plan, options.reorder, catalogue, move |_| {
        let http = open(&app)?;
        Ok((app.images, (), http))
    });
    window(name, options, start)
}
