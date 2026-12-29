//! A linked presenter accepts only its own app and provider inputs (LLP 1231.000 D29).
use super::*;
use exact_module_schema::local::{
    clipboard, links_call, local_network, provider_interface, request_slice, NOTIFICATIONS,
};

pub fn reminders(plan: &Plan) -> bool {
    plan.modules
        .iter()
        .any(|m| provider_interface(plan.str(m.package)) == NOTIFICATIONS)
}

/// Whether the app calls the clipboard package or `copyText`.
pub fn clipboard(plan: &Plan) -> bool {
    let mut modules = plan.modules.iter();
    exact_core_plan::clipboard_writer_required(plan)
        || modules.any(|m| provider_interface(plan.str(m.package)) == clipboard::PACKAGE_ID)
}

pub fn describe(root: &Path, p: &Plan, dev: bool, input: [u8; 32]) -> Result<App, Refusals> {
    Linked {
        input,
        ..Default::default()
    }
    .describe(root, p, dev)
}

#[derive(Clone, Debug, Default)]
pub struct Linked {
    pub input: [u8; 32],
    pub collection: Option<Vec<u8>>,
    pub module: Option<Vec<u8>>,
}

impl Linked {
    pub fn describe(self, root: &Path, plan: &Plan, dev: bool) -> Result<App, Refusals> {
        describe_inner(root, plan, dev, Some(Payload::Providers(self)))
    }

    pub fn envelope(&self) -> Result<Option<exact_plan::collection::CollectionPlan>, String> {
        self.collection
            .as_deref()
            .map(|bytes| origin::validated(bytes, self.module.is_some(), true))
            .transpose()
    }

    pub(super) fn encode(&self, body: &mut Vec<u8>, plan: &Plan) {
        body.extend_from_slice(&self.input);
        body.push(self.collection.is_some() as u8);
        let module = self.module.as_deref().unwrap_or_default();
        body.extend_from_slice(&(module.len() as u64).to_le_bytes());
        body.extend_from_slice(module);
        if let Some(bytes) = &self.collection {
            body.extend_from_slice(bytes);
        } else {
            body.extend_from_slice(&plan.encode());
        }
    }
}

/// How a window with reminders or a collection links its services.
pub struct WindowServices {
    pub features: &'static [&'static str],
    pub lock: &'static str,
    /// What the app uses, for a refusal.
    pub uses: &'static str,
}

impl WindowServices {
    /// A collection without reminders uses the clipboard.
    pub fn select(reminders: bool, collection: bool, script: bool) -> Self {
        if !reminders {
            let (features, lock): (&[_], _) = match script {
                false => (&["commands", "origin"], "commands-origin-Provider.lock"),
                true => (
                    &["commands", "script", "origin"],
                    "script-origin-Provider.lock",
                ),
            };
            return Self {
                features,
                lock,
                uses: "the clipboard in an app with a collection",
            };
        }
        let (features, lock): (&[_], _) = match (collection, script) {
            (false, false) => (&["notifications"], "Provider.lock"),
            (true, false) => (&["notifications", "origin"], "origin-Provider.lock"),
            (false, true) => (&["notifications", "script"], "script-Provider.lock"),
            (true, true) => (
                &["notifications", "script", "origin"],
                "script-origin-Provider.lock",
            ),
        };
        Self {
            features,
            lock,
            uses: "scheduleLocal, cancelLocal or setAppBadge",
        }
    }

    pub fn for_app(app: &App, plan: &Plan) -> Option<Self> {
        let Some(Payload::Providers(data)) = &app.payload else {
            return None;
        };
        let (reminds, collection) = (reminders(plan), data.collection.is_some());
        (reminds || collection).then(|| Self::select(reminds, collection, data.module.is_some()))
    }

    // The script feature compiles command support even for windows that never attach it.
    pub fn commands(&self) -> bool {
        self.features.contains(&"commands")
    }

    pub fn check(&self, plan: &Plan, remote_images: bool) -> Result<(), String> {
        let uses = |other: &dyn Fn(&str) -> bool| {
            let mut modules = plan.modules.iter();
            modules.any(|m| other(provider_interface(plan.str(m.package))))
        };
        let omit = if reminders(plan) && exact_core_plan::clipboard_writer_required(plan) {
            "copyText and clipboard writes"
        } else if reads_page(plan) {
            "exactPage"
        } else if remote_images || !plan.fetches.is_empty() {
            "network requests and remote images"
        } else if !self.commands()
            && (presenter::commands(plan).open_window || origin::commands(plan))
        {
            "commands such as openWindow, checkbox, select, title and aria-keyshortcuts"
        } else if presenter::commands(plan).open_window {
            "openWindow"
        } else if !plan.views.is_empty()
            || uses(&|package| !matches!(package, NOTIFICATIONS | clipboard::PACKAGE_ID))
        {
            "other native modules and views"
        } else {
            return Ok(());
        };
        Err(format!("To use {} on Linux, omit {omit}.", self.uses))
    }
}

pub(super) fn validate(app: &App, plan: &Plan) -> Result<(), String> {
    let Some(Payload::Providers(data)) = &app.payload else {
        return Err("Missing Linux module binding".into());
    };
    if app.provider(plan) != Provider::Providers
        || (plan.modules.is_empty()
            && plan.views.is_empty()
            && !exact_core_plan::clipboard_writer_required(plan))
        || plan
            .views
            .iter()
            .any(|v| !plan.str(v.package).starts_with("local/"))
        || app.workspace.is_some()
        || plan.modules.iter().any(|m| {
            if provider_interface(plan.str(m.package)) == NOTIFICATIONS {
                return !plan.str(m.package).starts_with("local/")
                    || m.live
                    || !m.send
                    || match plan.str(m.declared) {
                        "scheduleLocal" => !plan.str(m.request).starts_with("schema:local:"),
                        "cancelLocal" => !plan.str(m.request).starts_with("schema:dismiss:"),
                        "setAppBadge" | "clearAppBadge" => {
                            !plan.str(m.request).starts_with("schema:badge:")
                        }
                        _ => true,
                    };
            }
            let declared = plan.str(m.declared);
            if plan.str(m.package) == format!("local/{}", clipboard::PACKAGE_ID) {
                let slice = request_slice(plan.str(m.request)).unwrap_or_default();
                return m.live != (declared == clipboard::CHANGES)
                    || !links_call(clipboard::PACKAGE_ID, slice, declared, "linux");
            }
            if provider_interface(plan.str(m.package)) == local_network::PACKAGE_ID {
                return !plan.str(m.package).starts_with("local/")
                    || !m.live
                    || declared != local_network::NEARBY
                    || !plan.str(m.request).starts_with("schema:core:");
            }
            let own = plan.str(m.package).starts_with("local/");
            (m.live && !own)
                || !(own || exact_core_plan::clipboard_module(plan, m))
                || !plan.str(m.request).starts_with("schema:core:")
        })
    {
        return Err(
            "Use Linux providers for the operations, streams and views of local modules, for local reminders and app badges, for the clipboard or for nearbyServices.".into(),
        );
    }
    if data.collection.is_some() || data.module.is_some() {
        if data.collection.is_some() && !reminders(plan) && !clipboard(plan) {
            return Err(
                "Use only local reminders and the clipboard with Linux collections.".into(),
            );
        }
        #[cfg(not(feature = "script"))]
        if data.module.is_some() {
            return Err("Use a Linux provider linked with app.ts.".into());
        }
        #[cfg(feature = "script")]
        if let Some(module) = &data.module {
            if data.collection.is_some() {
                script::verify(plan, module, &[])?;
            } else if app.images.remote() || !plan.fetches.is_empty() {
                return Err("To use app.ts beside the clipboard or native modules on Linux, omit network requests and remote images.".into());
            } else {
                script::validate(app, plan, module, &[])?;
            }
        }
        return Ok(());
    }
    network(app, plan)
}

pub fn links(plan: &Plan) -> exact_core_plan::Links {
    if reminders(plan) {
        return window_links(plan);
    }
    exact_core_plan::Links {
        clipboard: Some(exact_core_plan::admit_clipboard::<true>),
        ..window_links(plan)
    }
    .with_clipboard_writer(exact_core_plan::clipboard_writer_required(plan))
}

#[derive(Clone, Copy)]
pub enum Transport {
    Offline,
    Reads,
    Sends,
}

pub fn transport(app: &App, plan: &Plan) -> Transport {
    if plan.fetches.iter().any(|f| plan.str(f.method) != "GET") {
        Transport::Sends
    } else if app.images.remote() || !plan.fetches.is_empty() {
        Transport::Reads
    } else {
        Transport::Offline
    }
}

pub fn decode(bytes: &[u8], expected: [u8; 32]) -> Result<(App, Plan), String> {
    if Sha256::digest(bytes)[..] != expected {
        return Err("Linux executable and application come from different builds".into());
    }
    let (mut header, payload) = unpack(bytes)?;
    let (input, rest) = payload
        .split_first_chunk::<32>()
        .ok_or("missing Linux module identity")?;
    let (&collection, rest) = rest
        .split_first()
        .filter(|(flag, _)| **flag <= 1)
        .ok_or("invalid Linux provider payload")?;
    let (size, rest) = rest
        .split_first_chunk::<8>()
        .ok_or("missing Linux module size")?;
    let (code, bytes) = rest
        .split_at_checked(u64::from_le_bytes(*size) as usize)
        .ok_or("truncated Linux module")?;
    let linked = Linked {
        input: *input,
        module: (!code.is_empty()).then(|| code.to_vec()),
        collection: (collection == 1).then(|| bytes.to_vec()),
    };
    let plan = match linked.envelope()? {
        Some(envelope) => envelope.into_plan(),
        None => Plan::decode(bytes).map_err(|e| format!("{e:?}"))?,
    };
    header.app.payload = Some(Payload::Providers(linked));
    Ok((validate_header::<false, true>(header, &plan)?, plan))
}
