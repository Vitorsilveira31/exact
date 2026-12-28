//! The launcher owns the active signed generation across drawing reloads.
use super::*;
use api::delivery::linked::{self, Content};
use std::{io::Seek, path::PathBuf};

impl Installation {
    pub(super) fn drawing(&self, bytes: &[u8]) -> Result<Content, String> {
        linked::open(
            bytes,
            &self.config.bootstrap.domain,
            &self.config.envelope.target,
        )
    }
}

pub(in crate::desktop) struct Launch {
    pub facts: DeliveryFacts,
    #[cfg(all(feature = "signed-live", exact_canvas_draw))]
    pub active: Option<live::drawing::Active>,
    pub(super) bytes: Vec<u8>,
    pub(super) domain: String,
    pub(super) profile: String,
    /// The installed files.
    pub(super) folder: PathBuf,
}

impl Launch {
    /// Reads the current release and registers its fonts. Call it on GTK's thread.
    pub(in crate::desktop) fn open(&mut self) -> Result<Content, String> {
        let content = self.read()?;
        self.fonts(&content)?;
        Ok(content)
    }

    /// A live update that changes the declared fonts waits for the next start, as the engine
    /// keeps the tables of its plan.
    fn fonts(&self, content: &Content) -> Result<(), String> {
        fonts::register(&content.session.plan, &self.folder)
    }

    fn read(&mut self) -> Result<Content, String> {
        #[cfg(all(feature = "signed-live", exact_canvas_draw))]
        if let Some(active) = &self.active {
            let (facts, content) = active.open()?;
            self.facts = facts;
            return Ok(content);
        }
        linked::open(&self.bytes, &self.domain, &self.profile)
    }
}

pub(in crate::desktop) fn installed(
    exe: &Path,
    worker: &Path,
    verify: bool,
    entry: LaunchUrl,
    check: impl FnOnce(&Content) -> Result<(), String>,
    show: impl FnOnce(Launch, Content, Option<Witness>) -> Result<(), String>,
) -> Result<(), String> {
    let mut image = fs::File::open("/proc/self/exe").map_err(detail)?;
    let stamp = package::Stamp::read(&mut image)?;
    let size = image
        .metadata()
        .map_err(detail)?
        .len()
        .checked_sub(stamp.encode()?.len() as u64)
        .ok_or("Truncated Linux presenter")?;
    image.rewind().map_err(detail)?;
    let (boot, _) =
        DeliveryBootstrap::parse_for_launch(&serde_json::to_vec(&stamp.bootstrap).map_err(detail)?)
            .map_err(detail)?;
    let presenter = package::installed_profile(&boot, stamp.embedded)?;
    if presenter != api::Provider::DrawingActivities {
        return Err("Install the matching Linux drawing release.".into());
    }
    let config = Installation::configuration(
        &boot,
        stamp.embedded,
        exe.parent().ok_or("Missing installation directory")?,
        presenter,
    )?;
    let embedded = linked::open(&read_embedded(&config)?, &boot.domain, &boot.target)?;
    if linked::measure(image.take(size))? != embedded.native.presenter
        || linked::measure(fs::File::open(worker).map_err(detail)?)? != embedded.native.worker
    {
        return Err("Restore the original installed Linux presenter and query worker.".into());
    }
    check(&embedded)?;
    if verify {
        return Ok(());
    }
    let app = Installation {
        entry,
        online: true,
        origin: boot.origin,
        presenter,
        installed: embedded
            .session
            .installed
            .as_ref()
            .map(|i| i.facts())
            .unwrap_or_default(),
        #[cfg(feature = "signed-live")]
        name: embedded.session.name,
        #[cfg(feature = "signed-live")]
        hint_delays: embedded.session.hint_delays,
        config,
    };
    let app = app.private()?;
    #[cfg(all(feature = "signed-live", exact_canvas_draw))]
    if package::live_target(&app.config.envelope.target) {
        let folder = app.config.embedded_dir.clone();
        let active = live::drawing::Active::new(app)?;
        let mut launch = Launch {
            facts: Default::default(),
            active: Some(active.clone()),
            bytes: Vec::new(),
            domain: boot.domain,
            profile: boot.target,
            folder,
        };
        let result = launch
            .open()
            .and_then(|content| show(launch, content, None));
        return active.finish(result);
    }
    app.observed(
        |app, session| {
            let mut facts = app.release_facts(session.active_release());
            facts.refused = refused::facts(session);
            let mut launch = Launch {
                #[cfg(all(feature = "signed-live", exact_canvas_draw))]
                active: None,
                facts,
                bytes: session.open_asset(ASSET).map_err(detail)?,
                domain: app.config.bootstrap.domain.clone(),
                profile: app.config.envelope.target.clone(),
                folder: app.config.embedded_dir.clone(),
            };
            let content = launch.read()?;
            Ok((launch, content))
        },
        |(launch, content), witness| {
            launch.fonts(&content)?;
            show(launch, content, witness)
        },
    )
}
