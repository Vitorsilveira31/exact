//! The font files that an app declares, for all the text that Pango draws in the process.
//!
//! Labels, fields and the characters of a surface ask Fontconfig for a family by name. Fontconfig
//! has one configuration for a process, so the app's families enter it before their first text.
use exact_plan::{Plan, StackMemberKind as Kind};
use gtk4::glib::{markup_escape_text as escape, object::ObjectType};
use std::{
    ffi::{c_char, c_int, c_void, CString},
    fmt::Write,
    os::unix::ffi::OsStrExt,
    path::Path,
    ptr,
};

#[link(name = "fontconfig")]
extern "C" {
    fn FcConfigCreate() -> *mut c_void;
    fn FcConfigParseAndLoadFromMemory(
        config: *mut c_void,
        rules: *const c_char,
        complain: c_int,
    ) -> c_int;
    fn FcConfigParseAndLoad(config: *mut c_void, file: *const c_char, complain: c_int) -> c_int;
    fn FcConfigBuildFonts(config: *mut c_void) -> c_int;
    fn FcConfigAppFontAddFile(config: *mut c_void, file: *const c_char) -> c_int;
    fn FcConfigSetCurrent(config: *mut c_void) -> c_int;
    fn FcConfigDestroy(config: *mut c_void);
}

#[link(name = "pangoft2-1.0")]
extern "C" {
    fn pango_fc_font_map_config_changed(map: *mut c_void);
}

/// Registers the fonts of the plan that the program opens. Their files are beside the program.
pub(super) fn load(plan: &Plan) -> Result<(), String> {
    let app = std::env::current_exe().map_err(|e| e.to_string())?;
    register(plan, app.parent().unwrap_or(&app))
}

/// Gives the process the families and the font stacks of `plan`, whose files are below `folder`.
/// Call it on GTK's thread before the app's first widget.
pub(super) fn register(plan: &Plan, folder: &Path) -> Result<(), String> {
    let fonts = Fonts::of(plan, folder)?;
    match fonts == Fonts::default() {
        true => Ok(()),
        false => fonts.install(),
    }
}

/// What Fontconfig needs for the text of one plan. A plan with only generic families needs nothing.
#[derive(Clone, Default, PartialEq)]
struct Fonts {
    files: Vec<CString>,
    rules: CString,
}

impl Fonts {
    fn of(plan: &Plan, folder: &Path) -> Result<Self, String> {
        let path = |source: &str| CString::new(folder.join(source).as_os_str().as_bytes());
        let files = plan.faces.iter().map(|face| path(plan.str(face.source)));
        Ok(Self {
            files: files.collect::<Result<_, _>>().map_err(|e| e.to_string())?,
            rules: CString::new(rules(plan, folder)).map_err(|e| e.to_string())?,
        })
    }

    /// Replaces the fonts of the process. Text falls back to the rest of its stack where a file is
    /// missing.
    fn install(&self) -> Result<(), String> {
        // SAFETY: every string outlives its call, and the configuration is this function's until
        // `FcConfigSetCurrent` takes a reference of its own.
        let installed = unsafe {
            let config = FcConfigCreate();
            // A stack is replaced by its families before the system's rules look for aliases.
            let built = !config.is_null()
                && (self.rules.is_empty()
                    || FcConfigParseAndLoadFromMemory(config, self.rules.as_ptr(), 1) != 0)
                && FcConfigParseAndLoad(config, ptr::null(), 0) != 0
                && FcConfigBuildFonts(config) != 0;
            for file in self.files.iter().filter(|_| built) {
                if FcConfigAppFontAddFile(config, file.as_ptr()) == 0 {
                    let file = file.to_string_lossy();
                    eprintln!("Cannot load the font {file}. Its text uses another family.");
                }
            }
            let installed = built && FcConfigSetCurrent(config) != 0;
            if !config.is_null() {
                FcConfigDestroy(config);
            }
            installed
        };
        if !installed {
            return Err("Fontconfig could not load the app's fonts".into());
        }
        refresh();
        Ok(())
    }
}

/// Drops the fonts that Pango has found for this thread. Its widgets and its measurers share one
/// font map.
fn refresh() {
    let map = pangocairo::FontMap::default();
    // SAFETY: on Linux, Pango's Cairo font maps are Fontconfig font maps.
    unsafe { pango_fc_font_map_config_changed(map.as_ptr().cast()) };
}

/// The fonts of the release that a live window shows.
#[cfg(feature = "signed-live")]
#[derive(Default)]
pub(super) struct Live {
    shown: Fonts,
    folder: std::path::PathBuf,
    /// Without a window, this thread is GTK's.
    window: Option<Window>,
}

#[cfg(feature = "signed-live")]
type Window = futures_channel::mpsc::UnboundedSender<Result<super::Frame, String>>;

#[cfg(feature = "signed-live")]
impl Live {
    pub(super) fn new(folder: &Path, window: Option<Window>) -> Self {
        Self {
            shown: Fonts::default(),
            folder: folder.into(),
            window,
        }
    }

    /// Waits until GTK draws with the fonts of `plan`, and then measures this thread's text with
    /// them. A window that has closed needs no fonts.
    pub(super) fn show(&mut self, plan: &Plan) -> Result<(), String> {
        let fonts = Fonts::of(plan, &self.folder)?;
        if fonts == self.shown {
            return Ok(());
        }
        if let Some(window) = &self.window {
            let (done, answer) = std::sync::mpsc::channel();
            let change = Change {
                fonts: fonts.clone(),
                done,
            };
            let _ = window.unbounded_send(Ok(super::Frame {
                fonts: Some(change),
                ..Default::default()
            }));
            answer.recv().unwrap_or(Ok(()))?;
            refresh();
        } else {
            fonts.install()?;
        }
        self.shown = fonts;
        Ok(())
    }
}

/// The worker waits for the answer, or for the window to drop the change.
#[cfg(feature = "signed-live")]
pub(super) struct Change {
    fonts: Fonts,
    done: std::sync::mpsc::Sender<Result<(), String>>,
}

#[cfg(feature = "signed-live")]
impl Change {
    pub(super) fn run(self) {
        let _ = self.done.send(self.fonts.install());
    }
}

/// Draws all text again. A label can keep its words, its size and the name of its list while the
/// list has other families, and GTK would then show what it drew before.
#[cfg(feature = "signed-live")]
pub(super) fn repaint(widget: &gtk4::Widget) {
    use gtk4::prelude::WidgetExt;
    widget.queue_resize();
    let mut child = widget.first_child();
    while let Some(widget) = child {
        repaint(&widget);
        child = widget.next_sibling();
    }
}

/// A bundled family also gets a name that no installed font has, which a request for the declared
/// name asks for first. Without a file the name stays as it is.
fn rules(plan: &Plan, folder: &Path) -> String {
    let mut out = String::new();
    let mut rule = |target: &str, (test, value): (&str, &str), edits: &[(&str, &[String])]| {
        let value = escape(value);
        write!(
            out,
            "<match target=\"{target}\"><test name=\"{test}\"><string>{value}</string></test>"
        )
        .unwrap();
        for (edit, names) in edits.iter().filter(|(_, names)| !names.is_empty()) {
            write!(out, "<edit name=\"family\" {edit}>").unwrap();
            for name in *names {
                write!(out, "<string>{}</string>", escape(name)).unwrap();
            }
            out.push_str("</edit>");
        }
        out.push_str("</match>");
    };
    for (index, stack) in plan.stacks.iter().enumerate() {
        let Some(name) = crate::shaped::stack(index as u16) else {
            continue;
        };
        let members = stack.members.iter().map(|id| plan.stack_member(id));
        let names = members.map(|member| match (member.kind, member.family) {
            (Kind::Family, Some(id)) => (true, plan.str(plan.familie(id).name)),
            (Kind::Serif | Kind::UiSerif, _) => (false, "serif"),
            (Kind::Monospace | Kind::UiMonospace, _) => (false, "monospace"),
            _ => (false, "sans-serif"),
        });
        let (own, names): (Vec<_>, Vec<_>) = names.map(|(own, n)| (own, n.to_owned())).unzip();
        // No font is called `serif`, so a strong name after it would win over the fonts it stands for.
        let first = own.iter().take_while(|own| **own).count();
        let (names, rest) = names.split_at(names.len().min(first + 1));
        let assign = ("mode=\"assign\" binding=\"strong\"", names);
        let append = ("mode=\"append_last\" binding=\"weak\"", rest);
        rule("pattern", ("family", &name), &[assign, append]);
    }
    for family in plan.families.iter().filter(|f| f.faces.len > 0) {
        let name = plan.str(family.name);
        let bundled = [format!("-exact-{name}")];
        let before = [("mode=\"prepend\" binding=\"same\"", &bundled[..])];
        for face in family.faces.iter().map(|id| plan.face(id)) {
            let file = folder.join(plan.str(face.source));
            rule("scan", ("file", &file.to_string_lossy()), &before);
        }
        rule("pattern", ("family", name), &before);
    }
    if out.is_empty() {
        return out;
    }
    format!("<?xml version=\"1.0\"?><fontconfig>{out}</fontconfig>")
}

/// The width of "HOME" at 20 px in a font map of its own, as a surface makes one.
#[cfg(test)]
pub(super) fn width(family: &str) -> i32 {
    use gtk4::pango::{self, prelude::FontMapExt};
    let context = pangocairo::FontMap::new().create_context();
    let layout = pango::Layout::new(&context);
    let mut font = pango::FontDescription::new();
    font.set_family(family);
    font.set_absolute_size(20. * f64::from(pango::SCALE));
    layout.set_font_description(Some(&font));
    layout.set_text("HOME");
    layout.pixel_size().0
}
