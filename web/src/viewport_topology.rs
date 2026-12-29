//! Browser media preferences, posture and viewport segments rendered only for selected viewport reads.

use super::{quote, value, viewport_size, Checked};
use crate::control_emission::optional;
use crate::events::Template;
use exact_plan_analysis::{
    viewport::{Contrast, Pointer, Viewport},
    viewport_reads::{Constant, Reads},
};

// No match also covers browsers without the media feature.
const CONTRAST_QUERIES: [Contrast; 3] = [Contrast::More, Contrast::Less, Contrast::Custom];

#[derive(Clone, Copy)]
pub(super) enum Field {
    PixelRatio,
    ColorScheme,
    Contrast,
    ReducedMotion,
    ReducedTransparency,
    DisplayMode,
    Fullscreen,
    KeyboardHeight,
    SafeArea(&'static str, &'static str),
    Posture,
    Horizontal,
    Vertical,
    Segments,
    Hover,
    AnyHover,
    AnyPointer,
    Visual,
    OrientationType,
    OrientationAngle,
}

/// The order of a segment's numbers in a sample.
pub(super) const FRAME: [&str; 4] = ["x", "y", "width", "height"];
/// The order of the visual viewport's numbers in a sample.
pub(super) const VISUAL: [&str; 5] = ["width", "height", "offsetLeft", "offsetTop", "scale"];

impl Field {
    const ALL: [Self; 22] = [
        Self::PixelRatio,
        Self::ColorScheme,
        Self::Contrast,
        Self::ReducedMotion,
        Self::ReducedTransparency,
        Self::DisplayMode,
        Self::Fullscreen,
        Self::KeyboardHeight,
        Self::SafeArea("safeAreaTop", "top"),
        Self::SafeArea("safeAreaRight", "right"),
        Self::SafeArea("safeAreaBottom", "bottom"),
        Self::SafeArea("safeAreaLeft", "left"),
        Self::Posture,
        Self::Horizontal,
        Self::Vertical,
        Self::Segments,
        Self::Hover,
        Self::AnyHover,
        Self::AnyPointer,
        Self::Visual,
        Self::OrientationType,
        Self::OrientationAngle,
    ];

    pub(super) fn named(name: &str) -> Option<Self> {
        Self::ALL.into_iter().find(|field| field.names().0 == name)
    }

    fn names(self) -> (&'static str, &'static str) {
        match self {
            Self::PixelRatio => ("devicePixelRatio", "platformPixelRatio"),
            Self::ColorScheme => ("prefersColorScheme", "platformColorScheme"),
            Self::Contrast => ("prefersContrast", "platformContrast"),
            Self::ReducedMotion => ("prefersReducedMotion", "platformReducedMotion"),
            Self::ReducedTransparency => {
                ("prefersReducedTransparency", "platformReducedTransparency")
            }
            Self::DisplayMode => ("displayMode", "platformDisplayMode"),
            Self::Fullscreen => ("fullscreen", "platformFullscreen"),
            Self::KeyboardHeight => ("keyboardHeight", "platformKeyboardHeight"),
            Self::Posture => ("devicePosture", "platformDevicePosture"),
            Self::Horizontal => (
                "horizontalViewportSegments",
                "platformHorizontalViewportSegments",
            ),
            Self::Vertical => (
                "verticalViewportSegments",
                "platformVerticalViewportSegments",
            ),
            Self::Segments => ("segments", "platformSegmentFrames"),
            Self::SafeArea(name, _) => (name, "platformSafeArea"),
            Self::Hover => ("hover", "platformHover"),
            Self::AnyHover => ("anyHover", "platformAnyHover"),
            Self::AnyPointer => ("anyPointer", "platformAnyPointer"),
            Self::Visual => ("visualViewport", "platformVisualViewport"),
            Self::OrientationType => ("orientationType", "platformOrientation"),
            Self::OrientationAngle => ("orientationAngle", "platformOrientation"),
        }
    }

    pub(super) fn read(self) -> String {
        let watcher = self.names().1;
        match self {
            Self::ReducedTransparency | Self::ReducedMotion => format!("{watcher}.matches"),
            Self::ColorScheme => format!("({watcher}.matches?'dark':'light')"),
            Self::Contrast => format!(
                "({watcher}.find(([,q])=>q.matches)?.[0]??'{}')",
                Contrast::default().keyword()
            ),
            Self::Hover | Self::AnyHover => format!("({watcher}.matches?'hover':'none')"),
            Self::AnyPointer => {
                format!("{watcher}.filter(([,q])=>q.matches).map(([kind])=>kind)")
            }
            Self::Segments => format!("{watcher}()"),
            Self::OrientationType => format!(
                "({watcher}?.type??(screen.width>screen.height?'landscape-primary':'portrait-primary'))"
            ),
            Self::OrientationAngle => format!("({watcher}?.angle??0)"),
            Self::SafeArea(_, edge) => format!("{watcher}.{edge}()"),
            _ => format!("{watcher}.read()"),
        }
    }

    fn window(self) -> bool {
        matches!(self, Self::DisplayMode | Self::KeyboardHeight)
    }

    fn media_query(self) -> Option<&'static str> {
        match self {
            Self::ReducedMotion => Some("(prefers-reduced-motion: reduce)"),
            Self::ReducedTransparency => Some("(prefers-reduced-transparency: reduce)"),
            Self::ColorScheme => Some("(prefers-color-scheme: dark)"),
            Self::Hover => Some("(hover: hover)"),
            Self::AnyHover => Some("(any-hover: hover)"),
            _ => None,
        }
    }

    /// The object that holds the answer and sends `change` for it.
    fn target(self) -> Option<String> {
        match self {
            Self::OrientationType | Self::OrientationAngle => Some("screen.orientation".into()),
            _ => Some(format!("matchMedia('{}')", self.media_query()?)),
        }
    }

    fn listener(self, action: &str, changed: &str) -> String {
        let watcher = self.names().1;
        if matches!(self, Self::OrientationType | Self::OrientationAngle) {
            // Without ScreenOrientation, a resize can still change the display's shape.
            format!(
                "({watcher}??window).{action}EventListener({watcher}?'change':'resize',{changed});"
            )
        } else {
            format!("{watcher}.{action}EventListener('change',{changed});")
        }
    }

    /// Whether the watcher is a list of keywords, each with its media query.
    fn keywords(self) -> bool {
        matches!(self, Self::Contrast | Self::AnyPointer)
    }

    /// The baked answer as the text that the browser makes of a sample.
    fn baked_text(self, baked: &Viewport) -> Option<String> {
        match self {
            Self::AnyPointer => Some(quote(Pointer::Fine.keyword())),
            Self::Visual => Some(quote(&format!("{},{},0,0,1", baked.width, baked.height))),
            _ => None,
        }
    }

    fn axis(self) -> Option<&'static str> {
        match self {
            Self::Horizontal => Some("horizontal"),
            Self::Vertical => Some("vertical"),
            _ => None,
        }
    }

    pub(super) fn valid(self, input: &str, order: impl ExactSizeIterator<Item = usize>) -> String {
        match self {
            Self::PixelRatio => format!("(Number.isFinite({input})&&{input}>0)"),
            Self::ColorScheme => format!("({input}==='light'||{input}==='dark')"),
            Self::Contrast => {
                let choices = CONTRAST_QUERIES.map(Contrast::keyword).join("','");
                format!(
                    "['{}','{choices}'].includes({input})",
                    Contrast::default().keyword()
                )
            }
            Self::ReducedTransparency | Self::ReducedMotion | Self::Fullscreen => {
                format!("typeof {input}==='boolean'")
            }
            Self::Hover | Self::AnyHover => format!("({input}==='hover'||{input}==='none')"),
            Self::AnyPointer => {
                format!("(Array.isArray({input})&&{input}.every(k=>k==='coarse'||k==='fine'))")
            }
            Self::Visual => format!(
                "(Array.isArray({input})&&{input}.length==={}&&{input}.every(Number.isFinite))",
                order.len()
            ),
            Self::SafeArea(..) => format!("(Number.isFinite({input})&&{input}>=0)"),
            Self::KeyboardHeight | Self::OrientationAngle => {
                format!("(Number.isInteger({input})&&{input}>=0)")
            }
            Self::DisplayMode | Self::OrientationType => format!("typeof {input}==='string'"),
            Self::Posture => format!("({input}==='continuous'||{input}==='folded')"),
            Self::Horizontal | Self::Vertical => {
                format!("Number.isInteger({input})&&{input}>=1&&{input}<=4294967295")
            }
            Self::Segments => {
                let len = order.len();
                let mut fields = String::new();
                for (i, at) in order.enumerate() {
                    fields.push_str(&format!("&&Number.isFinite(s[{i}])"));
                    if matches!(FRAME[at], "width" | "height") {
                        fields.push_str(&format!("&&s[{i}]>=0"));
                    }
                }
                format!("Array.isArray({input})&&!{input}.includes(undefined)&&{input}.every(s=>Array.isArray(s)&&s.length==={len}{fields})")
            }
        }
    }
}

pub(super) struct Watches<'a> {
    fields: Vec<Field>,
    reads: &'a Reads,
}

impl<'a> Watches<'a> {
    pub(super) fn new(reads: &'a Reads) -> Self {
        Self {
            reads,
            fields: Field::ALL
                .into_iter()
                .filter(|field| reads.reads(field.names().0))
                .collect(),
        }
    }

    pub(super) fn is_empty(&self) -> bool {
        self.fields.is_empty()
    }

    // Frame and count reads share each axis. All safe area edges share one observer.
    fn subscriptions(&self) -> impl Iterator<Item = Field> + '_ {
        let mut seen = std::collections::BTreeSet::new();
        self.fields
            .iter()
            .flat_map(|field| match field {
                Field::Segments => &[Field::Horizontal, Field::Vertical][..],
                _ => std::slice::from_ref(field),
            })
            .copied()
            .filter(move |field| seen.insert(field.names().1))
    }

    pub(super) fn install(&self, script: &mut String, changed: &str) {
        use std::fmt::Write;
        script.push_if(
            self.fields.iter().any(|f| f.window()),
            include_str!("viewport-window.js"),
        );
        script.push_if(
            self.reads.reads("fullscreen"),
            include_str!("viewport-fullscreen.js"),
        );
        script.push_if(
            self.reads.reads("devicePixelRatio"),
            include_str!("viewport-resolution.js"),
        );
        script.push_if(
            self.reads.reads("devicePosture"),
            include_str!("viewport-posture.js"),
        );
        script.push_if(
            self.reads.reads("segments") || self.fields.iter().any(|f| f.axis().is_some()),
            include_str!("viewport-segments.js"),
        );
        script.push_if(
            self.reads.reads("segments"),
            include_str!("viewport-segment-frames.js"),
        );
        script.push_if(
            self.reads.reads("visualViewport"),
            include_str!("viewport-visual.js"),
        );
        for field in self.subscriptions() {
            let watcher = field.names().1;
            if let Some(axis) = field.axis() {
                write!(
                    script,
                    "const {watcher}=watchViewportSegments('{axis}',{changed});"
                )
                .unwrap();
            } else if let Some(target) = field.target() {
                write!(script, "const {watcher}={target};").unwrap();
                script.push_str(&field.listener("add", changed));
            } else if matches!(field, Field::Contrast) {
                let baked = Viewport::default();
                let differs = changes_answer(self.reads, field.names().0, baked);
                let queries = crate::resource::comma(
                    CONTRAST_QUERIES
                        .into_iter()
                        .filter(|&contrast| {
                            let mut sample = baked;
                            sample.preferences.contrast = contrast;
                            differs(sample)
                        })
                        .map(|contrast| {
                            let value = contrast.keyword();
                            format!("['{value}',matchMedia('(prefers-contrast: {value})')]")
                        }),
                );
                write!(script, "const {watcher}=[{queries}];for(const [,q]of {watcher})q.addEventListener('change',{changed});").unwrap();
            } else if matches!(field, Field::AnyPointer) {
                write!(script, "const {watcher}=['coarse','fine'].map(kind=>[kind,matchMedia('(any-pointer: '+kind+')')]);for(const [,q]of {watcher})q.addEventListener('change',{changed});").unwrap();
            } else if matches!(field, Field::Visual) {
                write!(script, "const {watcher}=watchVisualViewport({changed});").unwrap();
            } else if matches!(field, Field::SafeArea(..)) {
                script.push_str(include_str!("viewport-safe-area.js"));
                write!(script, "const {watcher}=watchSafeArea({changed},{{").unwrap();
                for &field in &self.fields {
                    if let Field::SafeArea(_, edge) = field {
                        write!(script, "{edge}:'env(safe-area-inset-{edge},0px)',").unwrap();
                    }
                }
                script.push_str("});");
            } else if field.window() {
                write!(
                    script,
                    "const {watcher}=watchWindowFact('{}',{changed});",
                    field.names().0
                )
                .unwrap();
            } else if matches!(field, Field::Fullscreen) {
                write!(script, "const {watcher}=watchFullscreen({changed});").unwrap();
            } else if matches!(field, Field::PixelRatio) {
                write!(
                    script,
                    "const {watcher}=watchViewportResolution({changed});"
                )
                .unwrap();
            } else {
                write!(script, "const {watcher}=watchViewportPosture({changed});").unwrap();
            }
        }
    }

    pub(super) fn close(&self, script: &mut String, changed: &str) {
        use std::fmt::Write;
        for field in self.subscriptions() {
            let watcher = field.names().1;
            if field.target().is_some() {
                script.push_str(&field.listener("remove", changed));
            } else if field.keywords() {
                write!(
                    script,
                    "for(const [,q]of {watcher})q.removeEventListener('change',{changed});"
                )
                .unwrap();
            } else {
                write!(script, "{watcher}.close();").unwrap();
            }
        }
    }

    pub(super) fn refresh(&self, script: &mut String) {
        use std::fmt::Write;
        for field in self.subscriptions() {
            if field.target().is_none()
                && !field.keywords()
                && !matches!(field, Field::SafeArea(..) | Field::Visual)
            {
                write!(script, "{}.refresh();", field.names().1).unwrap();
            }
        }
    }
}

// A preference that leaves every comparison unchanged can use the baked answer.
fn changes_answer(reads: &Reads, field: &str, baked: Viewport) -> impl Fn(Viewport) -> bool {
    let comparisons = reads.comparisons_for(field);
    move |sample| match &comparisons {
        Some(tests) => tests
            .iter()
            .any(|test| test.holds(&sample) != test.holds(&baked)),
        None => sample != baked,
    }
}

fn pointer_difference(reads: &Reads, baked: Viewport) -> Option<String> {
    if !reads.reads("pointer") {
        return None;
    }
    let differs = changes_answer(reads, "pointer", baked);
    let queries = [Pointer::Fine, Pointer::Coarse, Pointer::None]
        .into_iter()
        .filter(|&pointer| {
            let mut sample = baked;
            sample.preferences.pointer = pointer;
            differs(sample)
        })
        .map(|pointer| format!("(pointer: {})", pointer.keyword()))
        .collect::<Vec<_>>();
    (!queries.is_empty()).then(|| queries.join(","))
}

/// Hide the mount only while the measured answers differ from the snapshot.
pub(crate) fn paint_guard(
    document: bool,
    reads: &Reads,
    autofocus: bool,
    large: bool,
) -> Checked<String> {
    if !document {
        return Err(
            "an embedded mount does not measure itself yet; publish a standalone document".into(),
        );
    }
    let topology = Watches::new(reads);
    let baked = Viewport::default();
    let pointer = pointer_difference(reads, baked);
    let mut differences = Vec::new();
    let mut inputs = Vec::new();
    for (field, size) in [("width", baked.width), ("height", baked.height)] {
        if !reads.reads(field) {
            continue;
        }
        let input = format!("v[{}]", inputs.len());
        inputs.push(viewport_size(field).expect("admitted size"));
        if let Some(media) = reads.media_for(field) {
            for m in media {
                differences.push(format!(
                    "({})!=={}",
                    viewport_comparison(m.op, &m.constant, &input)?,
                    m.holds(&baked)
                ));
            }
        } else {
            differences.push(format!("{input}!=={size}"));
        }
    }
    let resize = !inputs.is_empty() || reads.reads("segments");
    if !resize && topology.is_empty() && pointer.is_none() {
        return Ok(String::new());
    }
    let mut inputs: Vec<_> = inputs.into_iter().map(str::to_owned).collect();
    let mut valid = if topology.is_empty() {
        "v.every(n=>Number.isInteger(n)&&n>=0)".into()
    } else {
        let sizes = inputs.len();
        format!("v.slice(0,{sizes}).every(n=>Number.isInteger(n)&&n>=0)")
    };
    for &field in &topology.fields {
        use std::fmt::Write;
        let input = format!("v[{}]", inputs.len());
        inputs.push(field.read());
        let numbers = match field {
            Field::Visual => VISUAL.len(),
            _ => FRAME.len(),
        };
        write!(valid, "&&{}", field.valid(&input, 0..numbers)).unwrap();
        if matches!(field, Field::SafeArea(..)) {
            differences.push(format!("{input}!==0"));
        } else if matches!(field, Field::Segments) {
            differences.push(format!("{input}.length>0"));
        } else if let Some(text) = field.baked_text(&baked) {
            differences.push(format!("String({input})!=={text}"));
        } else if let Some(comparisons) = reads.comparisons_for(field.names().0) {
            for comparison in comparisons {
                differences.push(format!(
                    "({})!=={}",
                    viewport_comparison(comparison.op, &comparison.constant, &input)?,
                    comparison.holds(&baked)
                ));
            }
        } else {
            let baked = baked
                .field(field.names().0)
                .expect("admitted viewport fact");
            differences.push(format!("{input}!=={}", value(&baked)?));
        }
    }
    if !topology.is_empty() {
        valid = format!("({valid})");
    }
    let mut install = String::new();
    let mut close = String::new();
    topology.install(&mut install, "check");
    topology.close(&mut close, "check");
    if let Some(query) = pointer {
        use std::fmt::Write;
        write!(
            install,
            "const pointer=matchMedia({});pointer.addEventListener('change',check);",
            quote(&query)
        )
        .unwrap();
        differences.push("pointer.matches".into());
        close.push_str("pointer.removeEventListener('change',check);");
    }
    if resize {
        install.push_str("addEventListener('resize',check);");
        close.push_str("removeEventListener('resize',check);");
    }
    let sample = optional(!inputs.is_empty(), || {
        format!("const v=[{}];if(!{valid})return;", inputs.join(","))
    });
    let condition = differences.join("||");
    // Subscription handoff removes the guard before the first turn commits.
    // Let that turn settle which controls are focusable before retrying autofocus.
    let (show, remove) = if autofocus {
        (
            "const show=()=>{if(!guard.isConnected)return;guard.remove();\
             if(matchMedia('screen').matches)queueMicrotask(()=>{for(const el of root.querySelectorAll('[autofocus]')){\
             if(document.activeElement!==root)return;\
             if(!el.closest('[aria-hidden=true]')&&el.checkVisibility({visibilityProperty:true,opacityProperty:true}))\
             el.focus({preventScroll:true})}})};",
            "show()",
        )
    } else {
        ("", "guard.remove()")
    };
    // The published rows can be the wrong ones for this screen. Skip their
    // layout until the first reveal. A rule on the sheet disappears when the
    // guard detaches, so a later resize keeps the reader's scroll position.
    // On the body itself, the containment would keep its color off the canvas.
    let skip = if large {
        "if(!location.hash&&performance.getEntriesByType('navigation')[0]?.type==='navigate')guard.sheet?.insertRule('@media screen{body>*{content-visibility:hidden}}');"
    } else {
        ""
    };
    let guard = format!(
        "<script>(()=>{{const root=document.currentScript.parentElement,guard=document.createElement('style');guard.dataset.exactViewportPending='';guard.textContent='@media screen{{body,body *{{visibility:hidden!important}}}}';{show}const check=()=>{{{sample}if({condition})document.head.append(guard);else {remove};}},reveal=()=>{{{remove};clearTimeout(timer);{close}removeEventListener('error',reveal);delete root._viewportReveal;}},timer=setTimeout(reveal,1000);root._viewportReveal=reveal;addEventListener('error',reveal);{install}check();{skip}document.currentScript.remove();}})();</script>"
    );
    Ok(guard)
}

pub(super) fn viewport_comparison(
    opcode: exact_plan::Opcode,
    constant: &Constant,
    input: &str,
) -> Checked<String> {
    use exact_plan::Opcode::*;
    let op = match opcode {
        Lt => "<",
        Le => "<=",
        Gt => ">",
        Ge => ">=",
        Eq => "===",
        Ne => "!==",
        _ => {
            return Err(
                "viewport comparison has no web operator; use <, <=, >, >=, == or !=".into(),
            )
        }
    };
    let constant = match constant {
        Constant::Number(v) => exact_plan::bytecode::js_number(*v),
        Constant::Str(v) => quote(v),
        Constant::Bool(v) => v.to_string(),
    };
    Ok(format!("{input}{op}{constant}"))
}
