//! `exact dev`: local web development server with live reload and interactive
//! platform shortcuts, including human iOS Simulator targets (LLP 1199).

#[cfg(test)]
mod interactive_tests;
mod ios;
mod server;
mod terminal;
pub(super) mod watch;

use exact_apple_tool::{
    build::resident::{InteractiveHost, Publication, Resident},
    interactive::{self, HumanSimulator, Selection},
};
use exact_diag::{ids, Diagnostic};
use exact_macos::build::{self, BuildError};
use exact_op::{Next, Outcome, Request, Verdict};
use serde_json::{json, Value};
use std::{
    collections::BTreeSet,
    fs,
    io::{self, Read, Write},
    path::{Path, PathBuf},
    process::{Child, Command, Stdio},
    thread,
    time::{Duration, Instant, SystemTime, UNIX_EPOCH},
};

use server::DevServer;
use terminal::TerminalGuard;
use watch::{InputWatch, SourceTarget};

const DEV_SESSION: &str = "dev-interactive";

pub fn run(request: &Request) -> Outcome {
    let app = request.cwd.clone();
    if !app.join("app.contract").is_file() {
        return Outcome::refused(vec![Diagnostic::new(
            ids::DEV_NO_APP,
            "no `app.contract` in the current directory",
        )
        .lost("The development launcher did not start.")
        .expected("a directory containing `app.contract`")
        .fix(super::help::step("dev", "See `exact dev` usage"))]);
    }

    let host = request.host;
    let preview = request.string("preview");
    if preview.is_some() && host != Some("macos") {
        return Outcome::refused(vec![refused(
            "To open a named preview, use exact dev macos --preview <name>.",
            None,
        )]);
    }
    if host == Some("linux") {
        return super::linux::dev(request);
    }
    if host == Some("windows") {
        return super::windows::dev(request);
    }
    let pick = request.flag("pick");
    let once = request.flag("once");
    let port = request.integer("port").map(|p| p as u16);
    let lan = request.flag("lan");
    let sim_arg = request.string("sim");
    let can_tty = !request.flag("no-interactive")
        && !once
        && !request.flag("json")
        && terminal::interactive_tty();

    if pick && (!can_tty || matches!(host, Some("web" | "macos"))) {
        let reason = match host {
            Some("web") => "`--pick` selects an iOS Simulator and cannot be combined with host `web`",
            Some("macos") => {
                "`--pick` selects an iOS Simulator and cannot be combined with host `macos`"
            }
            _ => "`--pick` requires an interactive terminal (cannot be used with `--once`, `--json`, `--no-interactive`, or non-TTY stdio)",
        };
        return Outcome::refused(vec![refused(reason, Some("--sim <udid|name>"))]);
    }

    if once {
        return run_once(request);
    }

    let mut ios = IosRunner::new(app.clone());
    let mut ios_host = None;
    if host == Some("ios") {
        match ios.choose(sim_arg, pick, can_tty.then_some(&mut None)) {
            Ok(chosen) => ios_host = chosen,
            Err(err) => return Outcome::refused(ios_refusals(request, err)),
        }
    }

    let start_web = |inputs: &mut InputWatch| -> Result<DevServer, String> {
        let mut server = DevServer::bind(app.clone(), port, lan)?;
        let first = server.rebuild();
        eprintln!("exact dev: serving {}", server.url());
        if lan {
            eprintln!("exact dev: replace 127.0.0.1 with this computer's LAN IPv4 address");
        }
        report_build(inputs, first);
        Ok(server)
    };

    // A save during startup must still be visible to the first poll.
    let mut inputs = InputWatch::new(&app);
    inputs.opens(host);
    // These start no web server unless the person presses `w` (`LLP 1258.002` D1).
    let native = matches!(host, Some("ios" | "macos"));
    let mut last_poll = Instant::now();
    let mut interval = poll_interval(host == Some("macos"), Duration::ZERO);

    let mut server: Option<DevServer> = if native {
        None
    } else {
        match start_web(&mut inputs) {
            Ok(server) => Some(server),
            Err(err) => return Outcome::refused(vec![refused(err, None)]),
        }
    };

    let mut term = if can_tty {
        match TerminalGuard::enter() {
            Ok(guard) if guard.is_raw() => Some(guard),
            Ok(_) => None,
            Err(err) => {
                eprintln!("exact dev: interactive keys unavailable ({err})");
                None
            }
        }
    } else {
        None
    };
    let interactive = term.is_some();

    let mut macos = MacosRunner::new(app.clone());
    macos.preview = preview.map(str::to_owned);
    if let (Some("web"), Some(s)) = (host, server.as_ref()) {
        open_browser(&s.url());
    }
    let launch = match host {
        Some("ios") => {
            observe_ios(&mut inputs, &app);
            ios.stamp_and_launch(ios_host)
                .map_err(|err| ios_refusals(request, err))
        }
        Some("macos") => macos
            .launch(&mut inputs)
            .map_err(|err| macos_refusals(request, err)),
        _ => Ok(()),
    };
    if let Err(refusals) = launch {
        return Outcome::refused(refusals);
    }

    if interactive {
        print_keybar();
    }

    let mut stdin = io::stdin();
    let mut byte = [0u8; 1];

    loop {
        let mut manual = false;
        if interactive {
            match stdin.read(&mut byte) {
                Ok(0) => {
                    // Timeout from `stty min 0 time 1`; not EOF.
                }
                Ok(_) => match byte[0] {
                    b'q' | 0x03 => break,
                    b'w' => {
                        if server.is_none() {
                            match start_web(&mut inputs) {
                                Ok(s) => server = Some(s),
                                Err(err) => eprintln!("exact dev (web): {err}"),
                            }
                        }
                        if let Some(s) = server.as_ref() {
                            let url = s.url();
                            eprintln!("exact dev: opening {url}");
                            open_browser(&url);
                        }
                    }
                    b'r' => manual = true,
                    b'm' => {
                        inputs.opens(Some("macos"));
                        if let Err(err) = macos.launch(&mut inputs) {
                            report_macos_error(request, err);
                        }
                    }
                    key @ (b'i' | b'I') => {
                        inputs.opens(Some("ios"));
                        let chosen = ios.choose(sim_arg, key == b'I', Some(&mut term));
                        if ios.active_sim.is_some() {
                            observe_ios(&mut inputs, &app);
                        }
                        if let Err(err) = chosen.and_then(|host| ios.stamp_and_launch(host)) {
                            report_ios_error(request, err);
                        }
                    }
                    b'l' => {
                        if let Err(err) = ios.toggle_logs() {
                            eprintln!("exact dev (logs): {err}");
                        }
                    }
                    b'?' => print_keybar(),
                    _ => {}
                },
                Err(err) if err.kind() == io::ErrorKind::Interrupted => break,
                Err(_) => break,
            }
        } else {
            thread::sleep(interval.min(Duration::from_millis(200)));
        }

        if manual || last_poll.elapsed() >= interval {
            last_poll = Instant::now();
            let mut scan = last_poll;
            inputs.rebuild(manual, |inputs| {
                // A log of this output can be one of the watched files.
                if interactive || server.is_none() {
                    eprintln!("exact dev: rebuilding...");
                }
                if let Some(s) = server.as_mut() {
                    let built = if manual { s.rebuild() } else { s.refresh() };
                    report_build(inputs, built);
                }
                if ios.active_sim.is_some() {
                    observe_ios(inputs, &app);
                }
                if manual {
                    (ios.running, macos.running) = (None, None);
                }
                if let Err(err) = ios.reload() {
                    report_ios_error(request, err);
                }
                if let Err(err) = macos.reload(inputs) {
                    report_macos_error(request, err);
                }
                scan = Instant::now();
            });
            interval = poll_interval(macos.active, scan.elapsed());
        }
    }

    ios.stop_logs();
    macos.stop();
    drop(term);
    let url = server.as_ref().map(DevServer::url);
    let rebuilds = server
        .as_ref()
        .map_or(macos.generation + ios.generation, DevServer::rebuilds);
    drop(server);
    let url_note = url.as_ref().map(|u| format!(" ({u})")).unwrap_or_default();
    let text = format!("exact dev: stopped after {rebuilds} build(s){url_note}\n");
    dev_result(
        host,
        url,
        rebuilds,
        ios.active_sim.as_ref(),
        interactive,
        text,
    )
}

fn dev_result(
    host: Option<&str>,
    url: Option<String>,
    rebuilds: u64,
    simulator: Option<&HumanSimulator>,
    interactive: bool,
    text: String,
) -> Outcome {
    let result = json!({
        "url": url,
        "host": host,
        "rebuilds": rebuilds,
        "simulator": simulator.map(simulator_json),
        "interactive": interactive,
    });
    Outcome::new(result, text)
}

// Keep the normal cadence on large trees. InputWatch finishes each
// rebuild with a clean scan, so compiler time never sets the interval.
fn poll_interval(mac: bool, scan: Duration) -> Duration {
    if mac && scan <= Duration::from_millis(1) {
        Duration::from_millis(100)
    } else {
        Duration::from_millis(300)
    }
}

/// A change of host changes the bundle's name. Leave no earlier build for a script to open.
fn remove_older_hosts(cache: &Path, built: &Path) {
    for entry in fs::read_dir(cache).into_iter().flatten().flatten() {
        let path = entry.path();
        let resources = path.join("Contents/Resources");
        // Only a bundle that Exact built holds a plan.
        let ours = path.extension().is_some_and(|e| e == "app")
            && ["plan.bin", "origin.plan"]
                .iter()
                .any(|plan| resources.join(plan).is_file());
        if ours && path.file_name() != built.file_name() {
            if let Err(error) = fs::remove_dir_all(&path) {
                eprintln!(
                    "exact dev (macOS): could not remove {}: {error}",
                    path.display()
                );
            }
        }
    }
}

// The gate fingerprints even ignored files below declared app inputs.
pub(crate) fn dev_cache(app: &Path, host: &str) -> PathBuf {
    for apps in app.ancestors().filter(|path| path.ends_with("apps")) {
        let root = apps.parent().unwrap();
        if root.join("loop/tables/units.toml").is_file()
            && root.join("cli/tables/operations.toml").is_file()
        {
            let relative = app.strip_prefix(root).unwrap();
            return root.join("target").join(host).join(relative).join("host");
        }
    }
    app.join(".exact").join(host)
}

fn run_id() -> String {
    let now_ms = SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_millis())
        .unwrap_or(0);
    format!("{}-{now_ms}", std::process::id())
}

fn run_once(request: &Request) -> Outcome {
    let app = request.cwd.as_path();
    let host = request.host;
    let sim_arg = request.string("sim");
    if host == Some("ios") {
        let mut runner = IosRunner::new(app.to_owned());
        let host = match runner.preflight(io::stderr()) {
            Ok(host) => host,
            Err(error) => return Outcome::refused(ios_refusals(request, error)),
        };
        let choice = resolve_simulator(app, &host, sim_arg, false, None)
            .and_then(|sim| sim.ok_or_else(|| "no iOS Simulator selected".into()));
        let (sim, remember) = match choice {
            Ok(choice) => choice,
            Err(err) => return Outcome::refused(vec![refused(err, Some("--sim <udid|name>"))]),
        };
        eprintln!("exact dev (iOS): building for {}...", simulator_label(&sim));
        return stamp_ios_once(request, &sim, remember, |out| {
            if matches!(host, InteractiveHost::Resident) {
                return Resident::launch_live(DEV_SESSION, out, app).map(|_| None);
            }
            let (bundle, _) = runner.modules.build(&host, app, out)?;
            Ok(Some(bundle).filter(|bundle| !bundle.starts_with(out)))
        });
    }
    if host == Some("macos") {
        let cache = dev_cache(app, "dev-macos");
        let product =
            match build::build_dev_selection(app, &cache, None, None, request.string("preview")) {
                Ok(product) => product.bundle,
                Err(err) => return Outcome::refused(macos_refusals(request, err)),
            };
        remove_older_hosts(&cache, &product);
        let text = format!("exact dev --once: macOS dev host build passed. To open the app, leave out --once.\nApp: {}\n", product.display());
        return dev_result(host, None, 1, None, false, text);
    }

    let out_dir = dev_cache(app, "dev-web").join(format!("once-{}", run_id()));
    let request = exact_static_web::Build {
        app: app.to_path_buf(),
        out: out_dir.clone(),
        development: true,
        fragment: None,
    };
    let mut session = exact_static_web::DevSession::with_surfaces(crate::web_surfaces::compile);
    let envelope = exact_static_web::build_dev(&request, &mut session);
    let _ = fs::remove_dir_all(&out_dir);
    if envelope.verdict != Verdict::Pass {
        if envelope.findings.is_empty() {
            return Outcome::refused(vec![refused(envelope.text, None)]);
        }
        return Outcome::refused(envelope.findings);
    }

    let text = "exact dev --once: web build passed. For its files, run `exact build web`.\n";
    dev_result(host, None, 1, None, false, text.into())
}

/// `stamp` builds into a temporary folder, or answers where the app stays.
fn stamp_ios_once(
    request: &Request,
    sim: &HumanSimulator,
    remember: bool,
    stamp: impl FnOnce(&Path) -> exact_apple_tool::Result<Option<PathBuf>>,
) -> Outcome {
    let build = tempfile::tempdir()
        .map_err(Into::into)
        .and_then(|out| stamp(out.path()));
    let stays = match build {
        Ok(stays) => stays,
        Err(error) => return Outcome::refused(ios_refusals(request, error)),
    };
    if remember {
        let _ = interactive::write_remembered(&request.cwd, &sim.udid);
    }
    let target = simulator_label(sim);
    let mut text = format!("exact dev --once: iOS build passed for {target}. It installed no app: one on the Simulator or under .exact/dev-ios/run-* is from an earlier run.\n");
    if let Some(bundle) = stays {
        text += &format!("App: {}\n", bundle.display());
    }
    let mut out = dev_result(Some("ios"), None, 1, Some(sim), false, text);
    out.next.push(Next {
        argv: ["exact", "dev", "ios"].map(String::from).to_vec(),
        why: "Build, install and open the app".into(),
        applicability: exact_diag::Applicability::None,
    });
    out
}

// A cancelled picker returns None. Only an explicit choice should be remembered.
// Without `term`, there is no terminal to ask.
fn resolve_simulator(
    app: &Path,
    host: &InteractiveHost,
    sim_arg: Option<&str>,
    force_pick: bool,
    term: Option<&mut Option<TerminalGuard>>,
) -> Result<Option<(HumanSimulator, bool)>, String> {
    let candidates = interactive::list_available().map_err(|e| e.to_string())?;
    let installed = installed_for_app(app, host, &candidates);
    let remembered = interactive::read_remembered(app);
    let remembered = remembered.as_deref();
    let choices = if force_pick {
        interactive::sort_candidates(&candidates, remembered)
    } else {
        let env = std::env::var("EXACT_SIM").ok();
        let query = sim_arg.or_else(|| env.as_deref().filter(|s| !s.trim().is_empty()));
        match interactive::select_simulator(&candidates, query, &installed, remembered) {
            Selection::Chosen { device, .. } => {
                if let (None, Some(note)) = (query, also_booted(&device, &candidates)) {
                    eprintln!("{note}");
                }
                return Ok(Some((device, query.is_some())));
            }
            Selection::Ambiguous(list) if term.is_some() => list,
            Selection::Ambiguous(list) => return Err(format_ambiguous(&list)),
            // The list is empty if no Simulator is available, and then the message says so.
            Selection::NotFound(msg) => return Err(msg + &simulator_list(&candidates)),
        }
    };
    let chosen = pick_simulator_interactive(&choices, remembered, term.unwrap_or(&mut None))?;
    Ok(chosen.map(|sim| (sim, true)))
}

struct IosRunner {
    app: PathBuf,
    run_root: PathBuf,
    generation: u64,
    current: Option<Publication>,
    edits: Option<tempfile::TempDir>,
    modules: ios::Modules,
    watch: interactive::WatchApp,
    current_dir: Option<PathBuf>,
    /// What the running app was built into.
    running: Option<String>,
    active_sim: Option<HumanSimulator>,
    warned_split: bool,
    /// Why the last build linked the whole app.
    whole: Option<String>,
    launched_pid: Option<u32>,
    log_child: Option<Child>,
    logs_enabled: bool,
}

impl IosRunner {
    fn new(app: PathBuf) -> Self {
        let run_root = dev_cache(&app, "dev-ios").join(format!("run-{}", run_id()));
        Self {
            app,
            run_root,
            generation: 0,
            current: None,
            edits: None,
            modules: ios::Modules::default(),
            watch: interactive::WatchApp::default(),
            current_dir: None,
            running: None,
            active_sim: None,
            warned_split: false,
            whole: None,
            launched_pid: None,
            log_child: None,
            logs_enabled: false,
        }
    }

    fn warn_split(&mut self, omitted: bool, mut warnings: impl Write) -> io::Result<()> {
        if omitted && !self.warned_split {
            let message = super::release::split_warning(exact_apple_stamp::SdkTarget::Simulator);
            writeln!(warnings, "exact dev (iOS) warning: {message}")?;
        }
        self.warned_split = omitted;
        Ok(())
    }

    fn preflight(&mut self, mut warnings: impl Write) -> exact_apple_tool::Result<InteractiveHost> {
        let mut preview = Resident::preflight_interactive(DEV_SESSION, &self.app)?;
        let omitted = if preview.uses_split && std::env::var_os("EXACT_TOOLCHAIN_ROOT").is_some() {
            // Only a checkout can compile the resident host from source.
            preview.host = InteractiveHost::Modules;
            !self.modules.split_presenter(&self.app)?
        } else {
            false
        };
        if omitted && preview.reads_split {
            let remedy = super::release::split_pack_help(exact_apple_stamp::SdkTarget::Simulator);
            return Err(
                format!("splitCollapsed needs a host with the split presenter. {remedy}").into(),
            );
        }
        self.warn_split(omitted, &mut warnings)?;
        let whole = match &preview.host {
            InteractiveHost::Standalone(why) => Some(why.clone()),
            _ => None,
        };
        if let Some(why) = whole.as_ref().filter(|_| whole != self.whole) {
            writeln!(warnings, "exact dev (iOS): Linking a standalone app. {why}")?;
        }
        self.whole = whole;
        Ok(preview.host)
    }

    // `None` means that the picker was cancelled.
    fn choose(
        &mut self,
        sim_arg: Option<&str>,
        force_pick: bool,
        term: Option<&mut Option<TerminalGuard>>,
    ) -> exact_apple_tool::Result<Option<InteractiveHost>> {
        let host = self.preflight(io::stderr())?;
        let choice = resolve_simulator(&self.app, &host, sim_arg, force_pick, term)?;
        let Some((chosen, remember)) = choice else {
            eprintln!("exact dev: simulator selection cancelled");
            return Ok(None);
        };
        if remember {
            let _ = interactive::write_remembered(&self.app, &chosen.udid);
        }
        self.active_sim = Some(chosen);
        Ok(Some(host))
    }

    fn reload(&mut self) -> exact_apple_tool::Result<()> {
        if self.active_sim.is_none() {
            return Ok(());
        }
        let host = self.preflight(io::stderr())?;
        self.stamp(Some(host), self.running.is_some())
    }

    fn stamp_and_launch(&mut self, host: Option<InteractiveHost>) -> exact_apple_tool::Result<()> {
        self.stamp(host, false)
    }

    fn stamp(
        &mut self,
        host: Option<InteractiveHost>,
        saving: bool,
    ) -> exact_apple_tool::Result<()> {
        let (Some(sim), Some(host)) = (self.active_sim.clone(), host) else {
            return Ok(());
        };
        prune_stale_runs(self.run_root.parent().unwrap());
        fs::create_dir_all(&self.run_root)
            .map_err(|e| format!("create {}: {e}", self.run_root.display()))?;
        self.generation += 1;
        let gen_dir = self.run_root.join(format!("gen-{}", self.generation));
        eprintln!(
            "exact dev (iOS): building for {} ({})...",
            sim.name,
            sim.os_label()
        );
        let (bundle, identifier, publication) = match host {
            InteractiveHost::Resident => {
                let publication = Resident::launch_live(DEV_SESSION, &gen_dir, &self.app)?;
                let (bundle, id) = (publication.bundle.clone(), publication.identifier.clone());
                (bundle, id, Some(publication))
            }
            linked => {
                let (bundle, id) = self.modules.build(&linked, &self.app, &gen_dir)?;
                (bundle, id, None)
            }
        };
        let built = bundle_digest(&bundle);
        let open = self.launched_pid.filter(|pid| pid_alive(*pid));
        if open.is_some() && built.is_some() && built == self.running {
            eprintln!("exact dev (iOS): nothing in the app changed, so it keeps running");
            self.follow_watch(&sim, &bundle);
            drop(publication);
            let _ = fs::remove_dir_all(gen_dir);
            return Ok(());
        }
        if let Some(pid) = open.filter(|_| saving) {
            if let (Some(edits), Some(current)) = (&self.edits, &self.current) {
                let result = ios::publish(
                    edits.path(),
                    ios::bundle(current),
                    publication.as_ref().and_then(ios::bundle),
                    &mut self.running,
                    built,
                );
                if let Err(why) = result {
                    drop(publication);
                    let _ = fs::remove_dir_all(gen_dir);
                    return Err(
                        format!("{why} Press r or restart `exact dev ios` to rebuild.").into(),
                    );
                }
                self.follow_watch(&sim, &bundle);
                drop(publication);
                let _ = fs::remove_dir_all(gen_dir);
                eprintln!("exact dev (iOS): applied the save in place [pid {pid}]");
                return Ok(());
            }
        }
        let (url, accepts_edits) = interactive::launch_details(&self.app, &bundle)?;
        let edits = (cfg!(unix) && publication.is_some() && accepts_edits)
            .then(|| {
                let mut builder = tempfile::Builder::new();
                #[cfg(unix)]
                {
                    use std::os::unix::fs::PermissionsExt;
                    builder.permissions(fs::Permissions::from_mode(0o700));
                }
                builder.prefix("exact-edit-").tempdir_in("/tmp")
            })
            .transpose()?;
        let socket = edits.as_ref().map(|dir| dir.path().join("edit"));
        interactive::boot_and_raise(&sim)?;
        let pid =
            interactive::launch_with_edits(&sim, &bundle, &identifier, &url, socket.as_deref())?;
        self.edits = edits;

        // Swap the live publication only after stamp, install, and launch succeed so the
        // previous generation stays locked until replaced and no directory deadlock occurs.
        let previous_dir = self.current_dir.replace(gen_dir);
        self.current = publication;
        self.running = built;
        if let Some(old) = previous_dir {
            let _ = fs::remove_dir_all(old);
        }
        self.launched_pid = pid;
        if self.logs_enabled {
            self.restart_logs()?;
        }
        eprintln!("{}", running_ios(&identifier, &sim, pid));
        self.follow_watch(&sim, &bundle);
        Ok(())
    }

    fn follow_watch(&mut self, sim: &HumanSimulator, phone: &Path) {
        let out = self.run_root.join("watch");
        let line = self.watch.follow(&self.app, sim, phone, &out, pid_alive);
        if let Some(line) = line {
            eprintln!("exact dev (iOS): {line}");
        }
    }

    fn toggle_logs(&mut self) -> Result<(), String> {
        if self.logs_enabled {
            self.logs_enabled = false;
            self.stop_logs();
            eprintln!("exact dev: iOS logs off");
            Ok(())
        } else {
            if self.active_sim.is_none() {
                return Err("launch iOS first with `i` before streaming logs".into());
            }
            self.logs_enabled = true;
            self.restart_logs()?;
            eprintln!("exact dev: iOS logs on");
            Ok(())
        }
    }

    fn restart_logs(&mut self) -> Result<(), String> {
        self.stop_logs();
        let Some(ref sim) = self.active_sim else {
            return Ok(());
        };
        let child = interactive::spawn_log_stream(&sim.udid, self.launched_pid)
            .map_err(|e| e.to_string())?;
        self.log_child = Some(child);
        Ok(())
    }

    fn stop_logs(&mut self) {
        if let Some(mut child) = self.log_child.take() {
            let _ = child.kill();
            let _ = child.wait();
        }
    }
}

/// A build that makes what is running came from an edit to a file the app does not use.
fn bundle_digest(bundle: &Path) -> Option<String> {
    let files = exact_engine_carrier::contents(bundle).into_iter();
    let read = files.filter(|path| path.is_file()).map(|path| {
        let name = path.strip_prefix(bundle).ok()?.to_owned();
        Some((name, exact_toolchain::digest(&fs::read(path).ok()?)))
    });
    let read = read.collect::<Option<Vec<_>>>()?;
    Some(exact_toolchain::digest(format!("{read:?}").as_bytes()))
}

/// The development host's bundle ID is not the one in `app.json`, and `simctl` needs it.
fn running_ios(identifier: &str, sim: &HumanSimulator, pid: Option<u32>) -> String {
    let pid = pid.map_or_else(String::new, |p| format!(" [pid {p}]"));
    let target = simulator_label(sim);
    format!("exact dev (iOS): running {identifier} on {target}{pid}")
}

impl Drop for IosRunner {
    fn drop(&mut self) {
        self.stop_logs();
    }
}

struct MacosRunner {
    preview: Option<String>,
    app: PathBuf,
    cache_dir: PathBuf,
    generation: u64,
    current_bundle: Option<PathBuf>,
    running: Option<String>,
    child: Option<Child>,
    active: bool,
}

impl MacosRunner {
    fn new(app: PathBuf) -> Self {
        let cache_dir = dev_cache(&app, "dev-macos");
        Self {
            app,
            cache_dir,
            preview: None,
            generation: 0,
            current_bundle: None,
            running: None,
            child: None,
            active: false,
        }
    }

    fn launch(&mut self, inputs: &mut InputWatch) -> Result<(), BuildError> {
        self.active = true;
        self.reload(inputs)
    }

    /// Non-destructive staged reload (`LLP 1258.002` D2, `P13`): stamp, sign, and launch the
    /// next generation bundle BEFORE terminating the running app or deleting the prior bundle.
    fn reload(&mut self, inputs: &mut InputWatch) -> Result<(), BuildError> {
        if !self.active {
            return Ok(());
        }
        eprintln!("exact dev (macOS): stamping and launching native AppKit host...");
        let next_gen = self.generation + 1;
        let mut paths = Vec::new();
        let product = build::build_dev_selection(
            &self.app,
            &self.cache_dir,
            Some(next_gen),
            Some(&mut paths),
            self.preview.as_deref(),
        );
        inputs.observe(SourceTarget::Macos, paths, product.is_ok());
        let product = product?;
        let built = bundle_digest(&product.bundle);
        let child = self.child.as_mut();
        let open = child.is_some_and(|child| matches!(child.try_wait(), Ok(None)));
        if open && built.is_some() && built == self.running {
            Self::prune_generation_bundle(&self.cache_dir, &product.bundle);
            eprintln!("exact dev (macOS): nothing in the app changed, so it keeps running");
            return Ok(());
        }
        let child = match Command::new(&product.executable)
            .stdout(Stdio::null())
            .stderr(Stdio::inherit())
            .spawn()
        {
            Ok(c) => c,
            Err(e) => {
                Self::prune_generation_bundle(&self.cache_dir, &product.bundle);
                return Err(format!("launch {}: {e}", product.executable.display()).into());
            }
        };
        let pid = child.id();
        // New generation is live: now stop the old process and clean up its generation directory.
        let prev_child = self.child.replace(child);
        let prev_bundle = self.current_bundle.replace(product.bundle.clone());
        self.generation = next_gen;
        self.running = built;
        if let Some(mut old) = prev_child {
            let _ = old.kill();
            let _ = old.wait();
        }
        if let Some(old_bundle) = prev_bundle {
            if old_bundle != product.bundle {
                Self::prune_generation_bundle(&self.cache_dir, &old_bundle);
            }
        }
        eprintln!(
            "exact dev (macOS): running {} [pid {pid}]",
            product.bundle.display()
        );
        Ok(())
    }

    fn prune_generation_bundle(cache_dir: &Path, bundle: &Path) {
        if let Some(parent) = bundle.parent() {
            if parent != cache_dir
                && parent.parent() == Some(cache_dir)
                && parent
                    .file_name()
                    .and_then(|s| s.to_str())
                    .is_some_and(|n| n.starts_with("app-gen-"))
            {
                let _ = fs::remove_dir_all(parent);
                return;
            }
        }
        if bundle.parent() == Some(cache_dir)
            && bundle
                .file_name()
                .and_then(|s| s.to_str())
                .is_some_and(|n| n.starts_with("ExactDevHost.app.gen-"))
        {
            let _ = fs::remove_dir_all(bundle);
        }
    }

    fn stop(&mut self) {
        if let Some(mut child) = self.child.take() {
            let _ = child.kill();
            let _ = child.wait();
        }
    }
}

impl Drop for MacosRunner {
    fn drop(&mut self) {
        self.stop();
    }
}

fn report_ios_error(request: &Request, error: exact_apple_tool::Failure) {
    use exact_apple_tool::Failure::{Admission, DevelopmentHost, Internal, ResidentSwift};
    if matches!(
        error,
        Admission(_) | DevelopmentHost(_) | ResidentSwift { .. } | Internal(_)
    ) {
        for refusal in ios_refusals(request, error) {
            eprint!("{}", exact_diag::render(&refusal));
        }
    } else {
        eprintln!("exact dev (iOS): {error}");
    }
}

/// For an app that the target cannot run, give the findings of `exact check ios`. They name the
/// line and the repair. The host knows only that it cannot run the app.
fn ios_refusals(request: &Request, error: exact_apple_tool::Failure) -> Vec<Diagnostic> {
    let app = &request.cwd;
    if let exact_apple_tool::Failure::Internal(log) = &error {
        if let Some(d) = crate::module_error(app, log, &request.argv) {
            return vec![d];
        }
    }
    use exact_apple_tool::Failure::{DevelopmentHost, Environment, ResidentSwift, Usage};
    if matches!(error, Environment(_) | ResidentSwift { .. } | Usage(..)) {
        return vec![launch_refusal(app, error)];
    }
    let argv = ["check", "ios"].map(String::from);
    let mut found = crate::parse::parse(&crate::grammar(), &argv, app)
        .map(|(op, request)| (op.handler)(&request).findings)
        .unwrap_or_default();
    found.retain(|finding| finding.severity == exact_diag::Severity::Error);
    if found.is_empty() {
        found = match error {
            DevelopmentHost(named) => named,
            error => vec![launch_refusal(app, error)],
        };
    }
    found
}

fn report_macos_error(request: &Request, error: BuildError) {
    if matches!(
        error,
        BuildError::Source(_)
            | BuildError::Presentation(_)
            | BuildError::Tool(_)
            | BuildError::GroupIdentity(_)
            | BuildError::GroupProfile(_)
            | BuildError::ExternalSigning
    ) {
        for refusal in macos_refusals(request, error) {
            eprint!("{}", exact_diag::render(&refusal));
        }
    } else {
        eprintln!("exact dev (macOS): {error}");
    }
}

fn macos_refusals(request: &Request, error: BuildError) -> Vec<Diagnostic> {
    match error {
        BuildError::Source(findings) => findings,
        error @ (BuildError::Presentation(_)
        | BuildError::GroupProfile(_)
        | BuildError::GroupIdentity(_)
        | BuildError::ExternalSigning) => {
            super::release::macos_refusal(request, true, error).findings
        }
        BuildError::Tool(log) => {
            vec![crate::module_error(&request.cwd, &log, &request.argv)
                .unwrap_or_else(|| refused(log, None))]
        }
        error => vec![refused(error.to_string(), None)],
    }
}

const SIMULATOR_BUILD: &str = "exact build ios --sdk simulator --profile direct";

/// Why no prebuilt host of `exact dev ios` runs an app with its own module, by the plan of its
/// build, and the first setting to blame. The check names the `styles` with their lines, in
/// warnings of their own. Otherwise, whether that build links from source and takes no host pack.
pub(super) fn module_refusal(app: &Path, styles: bool) -> Result<bool, (String, Option<String>)> {
    use exact_apple_stamp::classify::{module_supplies, NativeReason};
    let argv = SIMULATOR_BUILD.split(' ').skip(1).chain(["--plan"]);
    let argv: Vec<_> = argv.map(String::from).collect();
    // An app can select the same provider and lose its link by adding a video.
    let plan = crate::parse::parse(&crate::grammar(), &argv, app)
        .ok()
        .filter(|(_, request)| request.flag("plan"))
        .map(|(op, request)| (op.handler)(&request).result)
        .unwrap_or(Value::Null);
    let standalone = plan["state"] == "prepared";
    if plan["module_link"] == true || standalone {
        return Ok(standalone);
    }
    let mut blockers: Vec<NativeReason> =
        serde_json::from_value(plan["native_reasons"].clone()).unwrap_or_default();
    blockers.retain(|r| !module_supplies(r, true, true));
    let count = blockers.len();
    blockers.retain(|r| styles || r.kind != "uikit_style_unsupported");
    if blockers.is_empty() && count > 0 {
        return Ok(false);
    }
    let mut message = String::from(
        "The prebuilt hosts of `exact dev ios` cannot run this app with its own module.",
    );
    if blockers.is_empty() {
        message.push_str(" The module SDK lacks its audio, another package or a part of its page.");
    }
    for reason in &blockers {
        message.push_str(&format!(" {}.", reason.detail.trim_end_matches('.')));
    }
    Err((message, blockers.into_iter().find_map(|r| r.key)))
}

fn launch_refusal(app: &Path, error: exact_apple_tool::Failure) -> Diagnostic {
    use exact_diag::{Applicability, Fix};
    let exact_apple_tool::Failure::ResidentSwift {
        provider,
        bundle,
        identifier,
    } = error
    else {
        return refused(error.to_string(), None);
    };
    let lost = "The development launcher did not complete.";
    let standalone = match module_refusal(app, true) {
        Ok(standalone) => standalone,
        Err((message, setting)) => {
            return Diagnostic::new(ids::DEV_REFUSED, message)
                .actual(setting.unwrap_or(provider))
                .lost(lost)
                .fix(Fix::command(
                    "Check the standalone simulator build",
                    Applicability::None,
                    SIMULATOR_BUILD.split(' ').chain(["--plan", "--json"]),
                ));
        }
    };
    let output = format!(".exact/build/ios/simulator/{bundle}");
    let mut guidance = String::from(
        "The prebuilt iOS development host cannot load this provider. With Xcode and one booted simulator, run these commands in order from the app directory.",
    );
    if !standalone && std::env::var_os("EXACT_TOOLCHAIN_ROOT").is_none() {
        guidance.push_str(
            " For a source checkout, add `--host-pack <simulator-pack-directory>` to the build command.",
        );
    }
    let command =
        |title, argv: &[&str]| Fix::command(title, Applicability::None, argv.iter().copied());
    let build: Vec<_> = SIMULATOR_BUILD.split(' ').collect();
    Diagnostic::new(ids::DEV_REFUSED, guidance)
        .actual(provider)
        .lost(lost)
        .fix(command("Build the standalone app", &build))
        .fix(command(
            "Install the app",
            &["xcrun", "simctl", "install", "booted", &output],
        ))
        .fix(command(
            "Launch the app",
            &["xcrun", "simctl", "launch", "booted", &identifier],
        ))
}

fn installed_for_app(
    app: &Path,
    host: &InteractiveHost,
    candidates: &[HumanSimulator],
) -> BTreeSet<String> {
    let booted: Vec<_> = candidates
        .iter()
        .filter(|d| d.is_booted())
        .cloned()
        .collect();
    if booted.len() < 2 {
        return BTreeSet::new();
    }
    ios::bundle_id(app, host)
        .map(|id| interactive::installed_on(&booted, &id))
        .unwrap_or_default()
}

fn stamped_bundle_id(app: &Path) -> Option<String> {
    let value: Value = serde_json::from_slice(&fs::read(app.join("app.json")).ok()?).ok()?;
    let id = value
        .pointer("/app/id")
        .or_else(|| value.get("id"))?
        .as_str()?;
    Some(format!("org.exact.skeleton.{id}.development.{DEV_SESSION}"))
}

fn pick_simulator_interactive(
    candidates: &[HumanSimulator],
    remembered: Option<&str>,
    term: &mut Option<TerminalGuard>,
) -> Result<Option<HumanSimulator>, String> {
    if candidates.is_empty() {
        return Err(
            "no available iOS 16+ simulator was found; install an iOS simulator runtime in Xcode"
                .into(),
        );
    }
    let prompt_fn = || -> Result<Option<HumanSimulator>, String> {
        let mut err = io::stderr();
        let _ = writeln!(err, "\nSelect an iOS Simulator:");
        for (i, sim) in candidates.iter().enumerate() {
            let suffix = match (sim.is_booted(), remembered == Some(sim.udid.as_str())) {
                (true, true) => " [booted, last]",
                (true, false) => " [booted]",
                (false, true) => " [last]",
                (false, false) => "",
            };
            let number = i + 1;
            let _ = writeln!(err, "  {number}) {} ({}){suffix}", sim.name, sim.os_label());
        }
        let count = candidates.len();
        let _ = write!(err, "Enter 1-{count} (default 1, q to cancel): ");
        let _ = err.flush();
        let mut line = String::new();
        if io::stdin().read_line(&mut line).is_err() {
            return Ok(None);
        }
        let trimmed = line.trim();
        if trimmed.eq_ignore_ascii_case("q") {
            return Ok(None);
        }
        if trimmed.is_empty() {
            return Ok(Some(candidates[0].clone()));
        }
        let idx: usize = trimmed
            .parse()
            .map_err(|_| format!("invalid selection `{trimmed}`"))?;
        if idx == 0 || idx > candidates.len() {
            return Err(format!(
                "selection {idx} is out of range 1..={}",
                candidates.len()
            ));
        }
        Ok(Some(candidates[idx - 1].clone()))
    };
    match term {
        Some(guard) => guard.suspend(prompt_fn),
        None => prompt_fn(),
    }
}

fn simulator_label(sim: &HumanSimulator) -> String {
    format!("{} ({}, {})", sim.name, sim.os_label(), sim.udid)
}

/// Names the other running Simulators, when `exact dev` chose one of them by itself.
fn also_booted(chosen: &HumanSimulator, all: &[HumanSimulator]) -> Option<String> {
    let mut others = all.to_vec();
    others.retain(|sim| sim.is_booted() && sim.udid != chosen.udid);
    (!others.is_empty()).then(|| {
        format!(
            "exact dev (iOS): chose {}. To use another booted Simulator, pass `--sim <udid|name>`.{}",
            simulator_label(chosen),
            simulator_list(&others)
        )
    })
}

fn format_ambiguous(list: &[HumanSimulator]) -> String {
    format!(
        "Multiple iOS Simulators match. Pass `--sim <udid|name>` or use `--pick` on a TTY.{}",
        simulator_list(list)
    )
}

fn simulator_list(list: &[HumanSimulator]) -> String {
    let line = |sim| format!("\n  - {}", simulator_label(sim));
    list.iter().map(line).collect()
}

fn prune_stale_runs(root: &Path) {
    let Ok(entries) = fs::read_dir(root) else {
        return;
    };
    for entry in entries.flatten() {
        let path = entry.path();
        let pid = entry
            .file_name()
            .to_str()
            .and_then(|name| name.strip_prefix("run-"))
            .and_then(|rest| rest.split('-').next())
            .and_then(|pid| pid.parse().ok());
        if pid.is_some_and(|pid| pid != std::process::id() && !pid_alive(pid)) {
            let _ = fs::remove_dir_all(&path);
        }
    }
}

fn pid_alive(pid: u32) -> bool {
    #[cfg(unix)]
    {
        Command::new("/bin/kill")
            .args(["-0", &pid.to_string()])
            .stdout(Stdio::null())
            .stderr(Stdio::null())
            .status()
            .is_ok_and(|s| s.success())
    }
    #[cfg(not(unix))]
    {
        let listed = Command::new("tasklist")
            .args(["/NH", "/FO", "CSV", "/FI", &format!("PID eq {pid}")])
            .output();
        // Keep the folder when nobody can say.
        listed.map_or(true, |o| {
            String::from_utf8_lossy(&o.stdout).contains(&format!("\"{pid}\""))
        })
    }
}

fn open_browser(url: &str) {
    let command = match std::env::consts::OS {
        "macos" => "open",
        "linux" => "xdg-open",
        "windows" => "explorer.exe",
        _ => return,
    };
    let _ = Command::new(command)
        .arg(url)
        .stdin(Stdio::null())
        .stdout(Stdio::null())
        .stderr(Stdio::null())
        .spawn();
}

fn observe_ios(inputs: &mut InputWatch, app: &Path) {
    let entry = app.join("app.contract");
    let (built, paths) = contract::CompileSession::new()
        .observe_source_paths(|session| session.compile_path_ported_for_target(&entry, "ios"));
    if let Ok(product) = &built {
        let plan = match product {
            contract::PortCompiled::Ordinary(plan, _) => plan,
            contract::PortCompiled::Collection(app) => app.plan.plan(),
        };
        inputs.draws_ios_canvas(exact_apple_tool::selection::app_drawers_requested(
            plan, app, false,
        ));
    }
    inputs.observe(SourceTarget::Ios, paths, built.is_ok());
}

fn report_build(inputs: &mut InputWatch, outcome: server::BuildOutcome) {
    inputs.observe(SourceTarget::Web, outcome.source_paths, outcome.passed);
    if outcome.repeated {
        return;
    }
    if outcome.passed {
        eprintln!("exact dev (web): built ({})", outcome.revision);
        for warning in &outcome.warnings {
            eprintln!("{warning}");
        }
    } else {
        eprintln!(
            "exact dev (web): build failed ({})\n{}",
            outcome.revision, outcome.summary
        );
    }
}

fn print_keybar() {
    eprintln!("keys: w web · i iOS · I pick sim · m macOS · r reload · l logs · ? keys · q quit");
}

fn simulator_json(sim: &HumanSimulator) -> Value {
    json!({
        "udid": sim.udid,
        "name": sim.name,
        "runtime": sim.runtime,
    })
}

fn refused(message: impl Into<String>, hint: Option<&str>) -> Diagnostic {
    let mut diag = Diagnostic::new(ids::DEV_REFUSED, message.into())
        .lost("The development launcher did not complete.");
    if let Some(flag) = hint {
        diag = diag.expected(flag);
    }
    diag.fix(super::help::step("dev", "See `exact dev` options"))
}

#[cfg(test)]
#[path = "dev_tests.rs"]
mod dev_tests;
