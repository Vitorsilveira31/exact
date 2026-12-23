//! Pay-for-use HTML `<video>` / `<audio>` playback and gallery/route transition support.
//! Emits zero bytes on plans with no `NodeType::Video` nodes (`P9`, `P12`).
use crate::control_emission::{choose, optional, pick};
use crate::events::Template;
use crate::{
    census::Census,
    control::ColdControls,
    expr::{lower, Scope},
    plan::{first_prop, Plan},
    projection::props,
};
use exact_kernel_style::{NodeType, PropId, PropList};
use exact_plan::{BindingKind, NodesRow};
use std::collections::BTreeSet;

#[derive(Clone, Default)]
pub(crate) struct Media {
    pub(crate) enabled: bool,
}

impl Media {
    pub(crate) fn init(plan: &mut Plan, census: &mut Census) {
        if plan
            .nodes
            .iter()
            .any(|node| node.node_type == NodeType::Video as u8)
        {
            plan.facts.media.enabled = true;
            census.media.enabled = true;
        }
    }

    pub(crate) fn enabled(&self) -> bool {
        self.enabled
    }
}

/// Emit the `,media:{...}` live row field for a `NodeType::Video` (`<video>` / `<audio>`) node
/// so `mediaSync(node, row.media)` synchronizes controlled playback props and route/gallery
/// visibility state on every mount and commit.
pub(crate) fn row_field(plan: &Plan, node: &NodesRow, scope: &Scope) -> Result<String, String> {
    if !plan.facts.media.enabled() || node.node_type != NodeType::Video as u8 {
        return Ok(String::new());
    }
    let mut entries = Vec::new();
    for b in crate::plan::bindings(plan, node) {
        if b.kind != BindingKind::Prop {
            continue;
        }
        let Some(prop) = PropId::from_wire(b.id) else {
            continue;
        };
        let key = match prop {
            PropId::Src => "src",
            PropId::Muted => "muted",
            PropId::Paused => "paused",
            PropId::Volume => "volume",
            PropId::PlaybackRate => "playbackRate",
            PropId::CurrentTime => "currentTime",
            PropId::PreservesPitch => "preservesPitch",
            PropId::PlaybackVisibilityThreshold => "playbackVisibilityThreshold",
            PropId::Disablepictureinpicture => "disablepictureinpicture",
            PropId::AllowsPictureInPicturePlayback => "allowsPictureInPicturePlayback",
            _ => continue,
        };
        let value = lower(plan, b.expr, scope)?;
        let expr = if prop == PropId::Src {
            props::Printer::Media.live_text(plan, &value, crate::projection::nodes::HTML)?
        } else {
            value
        };
        entries.push(format!("{key}:{expr}"));
    }
    Ok(format!(",media:{{{}}}", entries.join(",")))
}

/// The media events that a document's own nodes hear, and what their recorder carries for them.
#[derive(Default)]
pub(crate) struct Early {
    pub(crate) kinds: BTreeSet<&'static str>,
    pub(crate) needs: Needs,
    /// A managed frame has an action, whose event only a script in a module can miss.
    frames: bool,
    /// A player without an action can take another source, and it has `paused` or `currentTime`.
    silent: [bool; 2],
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash)]
pub(crate) struct Needs {
    /// An element with `paused` tells in an event that it plays or stopped.
    /// `mediaSyncPlayback` then gives no command for what the element already does.
    playback: bool,
    /// Such an element can start without anyone's choice, and the page can stop it.
    autoplay: bool,
    /// An action that hears where an element is can also move it.
    times: bool,
    /// An element can take another source.
    sources: bool,
}

impl Needs {
    /// An element gets commands, which leave what a person chose later. The recorder counts
    /// those choices for the load they are of.
    fn commands(&self) -> bool {
        self.playback || self.times
    }

    fn loads(&self) -> bool {
        self.commands() && self.sources
    }
}

impl Early {
    /// `props` are what the document prints for the element.
    pub(crate) fn hear(&mut self, plan: &Plan, node: &NodesRow, props: &PropList, census: &Census) {
        let heard = crate::active::events::media(plan, node);
        // A module of its own fills a managed frame, after an inline script has run.
        let frame = !heard.is_empty() && crate::preview::managed(plan, node);
        self.frames |= frame;
        let silent = heard.is_empty();
        if silent && node.node_type != NodeType::Video as u8
            || frame && (census.own_scripts || !census.data_regions)
        {
            return;
        }
        let changes = |prop| {
            first_prop(plan, node, prop)
                .is_some_and(|row| !crate::bindings::settled(plan, row.expr, node.arm))
        };
        let sources = changes(PropId::Src) || changes(PropId::ImageSource);
        let paused = first_prop(plan, node, PropId::Paused).is_some();
        let needs = &mut self.needs;
        needs.autoplay |= props.bool(PropId::Autoplay) == Some(true)
            && (props.bool(PropId::Paused) == Some(true) || changes(PropId::Paused));
        if silent {
            self.silent[0] |= sources && paused;
            self.silent[1] |= sources && changes(PropId::CurrentTime);
            return;
        }
        needs.sources |= sources;
        needs.times |= heard.contains(&"timeupdate") && changes(PropId::CurrentTime);
        needs.playback |= paused
            && ["play", "playing", "pause", "ended"]
                .iter()
                .any(|kind| heard.contains(kind));
        self.kinds.extend(heard);
    }

    /// The recorder hears every player of the document. One without an action needs a part of it
    /// only beside one that has an action.
    fn settle(&mut self) {
        let needs = &mut self.needs;
        needs.autoplay &= needs.playback;
        needs.sources |= self.silent[0] && needs.playback || self.silent[1] && needs.times;
    }
}

/// The boot of a data split keeps an event that follows a press it holds.
pub(crate) const HELD: &str = "r._boot?.([n,send])||";
/// A submit that follows one also waits, and the browser then sends it again.
pub(crate) const HELD_SUBMIT: &str = "r._boot?.([n,()=>n.form?.requestSubmit()])||";

/// Sends the events of a page that logs no press, after the elements have their listeners. The
/// first listener schedules it for all of them.
const SEND: &str = "if(r._media&&!r._media.due){r._media.due=1;queueMicrotask(()=>{const early=r._media;r._media=null;for(const [,send] of early)send();});}";

/// Whether to keep each marked part of a script, whose documents can record media events. The
/// runtime module of a data split sends what no log delivers; an `inline` script does it itself.
pub(crate) fn parts(records: bool, inline: bool) -> [(&'static str, bool); 2] {
    [("media.log", records), ("media.send", records && inline)]
}

impl ColdControls {
    /// Takes what the script needs for the media events in `early`. In a module, the script has
    /// the parts of every document between marks, so that all documents write the same one.
    pub(crate) fn hear(&mut self, plan: &Plan, early: &mut Early, census: &Census) {
        // An embedding module writes the markup and attaches the actions in one task.
        if census.embed.is_some() {
            *early = Early::default();
        }
        early.settle();
        let hears = |node: &NodesRow| !crate::active::events::media(plan, node).is_empty();
        self.shared = census.data_regions
            && plan.facts.cold_region.is_none()
            && plan.view_nodes().any(|(_, node)| hears(&node));
        self.media = !early.kinds.is_empty();
        if let Some(choices) = census.shared_log {
            self.media = true;
            self.choice_reader |= choices;
        }
        self.early = pick(!self.shared, early.needs);
        self.frames = early.frames;
    }

    fn part(self, name: &str, text: &str) -> String {
        if self.shared {
            format!("/*{name}{{*/{text}/*}}{name}*/")
        } else {
            pick(self.media, text).into()
        }
    }

    /// A part of the script that delivers the log.
    pub(crate) fn logged(self, text: &str) -> String {
        self.part("media.log", text)
    }

    /// The delivery of a page that records its media events and has no log.
    pub(crate) fn sent(self) -> String {
        optional(!self.actions(), || self.part("media.send", SEND))
    }

    /// The listeners that keep the document's media events, in `early`, for the script.
    /// `module` says that the actions come in modules.
    pub(crate) fn recorder(self, early: &Early, module: bool) -> String {
        let (kinds, early) = (&early.kinds, early.needs);
        // An event keeps the values it carried. Where an action can change a source, or
        // change it away and back, it counts while its element keeps the load that sent it.
        let read = [
            ("timeupdate", "currentTime"),
            ("durationchange", "duration"),
            ("error", "error"),
        ]
        .into_iter()
        .filter_map(|(kind, value)| kinds.contains(kind).then_some(value));
        let values = crate::resource::comma(read);
        let (read, values) = if values.is_empty() {
            Default::default()
        } else {
            let target = format!("Object.defineProperty(e,'target',{{value:{{{values}}}}});");
            (format!(",{{{values}}}=n"), target)
        };
        // A command from before a choice that a person made would undo it, so the choices that
        // wait in the log are counted. A first `play` can come from `autoplay`, unless a person
        // just used the player: a browser that blocks it leaves the start to them. The player's
        // own buttons send the page no event, so the pointer or the focus on it tells that.
        // Before the script, `_early` tells whether the element stopped. While an event is sent,
        // it is what that event tells.
        let mut types = kinds.clone();
        let (mut choice, mut chosen) = Default::default();
        if early.commands() {
            let plays = choose(
                early.autoplay,
                "halted||type==='play'&&(!n.autoplay||n._early!==undefined||navigator.userActivation?.isActive&&n.matches(':hover,:focus-within'))?'plays':",
                "halted||type==='play'?'plays':",
            );
            types.extend(["pause", "play"].into_iter().filter(|_| early.playback));
            types.extend(early.times.then_some("seeking"));
            choice = format!(
                "{}const choice={}{}0;if(choice)load[choice]=(load[choice]|0)+1;{}",
                pick(
                    early.playback,
                    "const halted={play:false,playing:false,pause:true,ended:true}[type];"
                ),
                pick(early.times, "type==='seeking'?'moves':"),
                pick(early.playback, plays),
                pick(early.playback, "if(halted!==undefined)n._early=halted;"),
            );
            chosen = "if(choice)load[choice]--;";
        }
        // A stop of the page takes back each start before it, up to the next choice of a person.
        // Where the page has just moved an element, that element still seeks, and the updates
        // from before tell a place that it has left.
        let undone = pick(
            early.playback,
            "&&(halted!==false||load.stop!==(load.plays|0))",
        )
        .to_owned()
            + pick(
                early.times,
                "&&(type!=='timeupdate'||load.moves||!n.seeking)",
            );
        let load = match (early.commands(), early.sources) {
            (true, true) => ",load=n._load??={src:n.getAttribute('src')}",
            (true, false) => ",load=n._load??={}",
            (false, sources) => pick(sources, ",load=n._load"),
        };
        let hold = match (early.playback, early.times) {
            (true, true) => "n._early=halted??currentTime;",
            (true, false) => "n._early=halted;",
            (false, times) => pick(times, "n._early=currentTime;"),
        };
        let sample = pick(self.edits(), "log.sample();");
        let push = pick(module, HELD).to_owned() + "log.push([n,send]);";
        let source = include_str!("control/early-media.js");
        crate::routes::select_template(source, "control.sources", early.sources)
            .replace("/*control.types*/", &format!("{:?}", Vec::from_iter(types)))
            .replace("/*control.log*/", choose(self.actions(), "_log", "_media"))
            .replace("/*control.read*/", &read)
            .replace("/*control.values*/", &values)
            .replace("/*control.load*/", load)
            .replace("/*control.choice*/", &choice)
            .replace("/*control.chosen*/", chosen)
            .replace("/*control.undone*/", &undone)
            .replace("/*control.hold*/", hold)
            .replace(
                "/*control.free*/",
                pick(!hold.is_empty(), "n._early=undefined;"),
            )
            .replace("/*control.sample*/", sample)
            .replace("/*control.push*/", &push)
    }
}

/// Inline media controller runtime emitted only when `plan.facts.media.enabled()`, with what the
/// document's early events need.
pub(crate) fn runtime(plan: &Plan, cold: ColdControls) -> String {
    if !plan.facts.media.enabled() {
        return String::new();
    }
    let early = cold.early;
    let source = include_str!("media.js");
    // A part for `autoplay` is inside one for early events, so its choice comes first.
    let source = crate::routes::select_template(source, "media.auto", early.autoplay);
    let source = crate::routes::select_template(&source, "media.early", early.playback);
    let source = crate::routes::select_template(&source, "media.times", early.times);
    let source = crate::routes::select_template(&source, "media.loads", early.loads());
    crate::events::compact_script(&source)
}

/// Wire `pagehide` teardown into the transactional runtime when media is active.
pub(crate) fn wire(plan: &Plan, mut runtime: String) -> Result<String, String> {
    if !plan.facts.media.enabled() {
        return Ok(runtime);
    }
    runtime.after(
        "addEventListener('pagehide',event=>{if(event.persisted)return;hidden=true;",
        "mediaDestroyAll();",
    )?;
    Ok(runtime)
}

/// Combine optional `mediaSyncAll()` with `routeSplitCommit()` and `documentHead()` after-patch hooks.
pub(crate) fn after_patch(head_nonempty: bool, split: bool, media: bool) -> &'static str {
    match (split, head_nonempty, media) {
        (true, false, false) => "if(parent===r)routeSplitCommit();",
        (true, true, false) => "if(parent===r){routeSplitCommit();documentHead();}",
        (true, false, true) => "if(parent===r){routeSplitCommit();mediaSyncAll();}",
        (true, true, true) => "if(parent===r){routeSplitCommit();mediaSyncAll();documentHead();}",
        (false, false, true) => "if(parent===r)mediaSyncAll();",
        (false, true, true) => "if(parent===r){mediaSyncAll();documentHead();}",
        (false, _, false) => "",
    }
}

fn push_surface_hooks(plan: &Plan, site: &mut String) {
    site.push_if(
        plan.facts.worlds.has_live_scale(),
        "if(row.worldScale!==undefined)gameScale(node,row.worldScale);",
    );
    site.push_if(
        plan.facts.worlds.enabled(),
        "if(row.world)worldMount(node,row.world);",
    );
    site.push_if(
        plan.facts.media.enabled(),
        "if(row.media)mediaSync(node,row.media);",
    );
}

/// Append adoption hooks for worlds, media, and app-owned native views.
pub(crate) fn push_adopt_hooks(plan: &Plan, adopt_site: &mut String) {
    push_surface_hooks(plan, adopt_site);
    adopt_site.push_if(
        plan.facts.modules.has_views(),
        "if(row.nativeView)$modMountView(node,row.nativeView);",
    );
}

/// Append per-row mount/update hooks for worlds, media, and app-owned native views.
pub(crate) fn push_row_hooks(plan: &Plan, row_hooks: &mut crate::control_emission::RowHooks) {
    push_surface_hooks(plan, &mut row_hooks.record);
    row_hooks.native_views = plan.facts.modules.has_views();
}

/// Collect surface retirement calls (`worldUnmount`, `mediaUnmount`, `$modUnmountView`) for removed rows.
pub(crate) fn retire_surface_hooks(plan: &Plan) -> String {
    let mut out = String::new();
    out.push_if(plan.facts.worlds.enabled(), "worldUnmount(node);");
    out.push_if(plan.facts.media.enabled(), "mediaUnmount(node);");
    out.push_if(plan.facts.modules.has_views(), "$modUnmountView(node);");
    out
}

#[cfg(test)]
mod tests {
    #[test]
    fn hello_emits_zero_media_runtime() {
        let html = crate::tests::app_index("hello");
        assert!(!html.contains("mediaSync"));
        assert!(!html.contains("mediaDestroyAll"));
    }

    #[test]
    fn video_hashes_local_assets_and_wires_controlled_playback_runtime() {
        let temp = tempfile::tempdir().unwrap();
        let app = temp.path().join("app");
        std::fs::create_dir_all(app.join("assets")).unwrap();
        std::fs::write(
            app.join("app.json"),
            r#"{"name":"Clip","app":{"id":"dev.exact.clip","name":"Clip"}}"#,
        )
        .unwrap();
        std::fs::write(app.join("assets/clip.mp4"), b"fake-mp4-bytes").unwrap();
        std::fs::write(
            app.join("assets/poster.svg"),
            b"<svg xmlns='http://www.w3.org/2000/svg' width='10' height='10'></svg>",
        )
        .unwrap();
        std::fs::write(
            app.join("app.contract"),
            r#"component App
  state paused = true
  state current = 0
  action toggle
    paused = !paused
  action onTime(t: number)
    current = t
  view
    column
      video src="assets/clip.mp4" poster="assets/poster.svg" muted=true playsinline=true loop=true paused=paused timeupdate=onTime testId="player" width=320 height=180
      button press=toggle testId="toggle"
        text (paused ? "Play" : "Pause")
"#,
        )
        .unwrap();
        let out = temp.path().join("site");
        let html = crate::tests::publish(&app, &out);
        assert!(html.contains("<video"), "{html}");
        assert!(html.contains("mediaSync("), "{html}");
        assert!(html.contains("mediaDestroyAll()"), "{html}");
        assert!(html.contains("mediaUnmount("), "{html}");
        assert!(html.contains("mediaSyncAll()"), "{html}");
        // Local video and poster assets are content-hashed and copied into out/assets/.
        let assets: Vec<_> = std::fs::read_dir(out.join("assets"))
            .unwrap()
            .map(|e| e.unwrap().file_name().to_string_lossy().into_owned())
            .collect();
        assert!(
            assets
                .iter()
                .any(|f| f.starts_with("clip.") && f.ends_with(".mp4")),
            "{assets:?}"
        );
        assert!(
            assets
                .iter()
                .any(|f| f.starts_with("poster.") && f.ends_with(".svg")),
            "{assets:?}"
        );
    }

    #[test]
    fn media_refuses_javascript_and_data_src_urls() {
        for bad in [
            "javascript:alert(1)",
            "data:video/mp4;base64,AAAA",
            "//evil.example/a.mp4",
        ] {
            assert!(
                crate::projection::props::media_url(bad).is_err(),
                "expected refusal for {bad}"
            );
        }
        assert!(crate::projection::props::media_url("https://example.com/a.mp4").is_ok());
        assert!(crate::projection::props::media_url("assets/a.mp4").is_ok());
    }

    #[test]
    #[ignore = "invoked by web/tests/media-native-views-browser.test.mjs"]
    fn export_site_for_browser_test() {
        let app = std::path::PathBuf::from(std::env::var("EXACT_BROWSER_APP").unwrap());
        let out = std::path::PathBuf::from(std::env::var("EXACT_BROWSER_OUT").unwrap());
        crate::tests::publish(&app, &out);
    }
}
