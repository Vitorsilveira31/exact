use exact_android::{FixedMeasure, Session};
use exact_engine_api::{SafeAreaInsets, DEFAULT_VIEWPORT};

#[cfg(all(exact_native, exact_android_slider))]
mod wire;

const MIXER: &str = r##"component App:
  state level = 2
  state tenth = 0.2
  state loud = false
  state heard = ""
  action slide(value: number):
    level = value
    heard = heard + ` input ${value}`
  action keep(value: number):
    heard = heard + ` change ${value}`
  action refuse(value: number):
    heard = heard + ` asked ${value}`
  action mute:
    loud = !loud
  view:
    column accent-color="#aa3300":
      input type="range" min=0 max=10 step=2 value=level input=slide change=keep aria-label="Level" testId="level"
      label:
        text "Tenth"
        input type="range" min=0 max=1 step=0.1 bind=tenth testId="tenth"
      input type="range" step="any" value=30 input=refuse aria-valuetext="30 seconds" aria-label="Time" testId="time"
      box direction="rtl":
        input type="range" min=0 max=4 value=1 disabled=loud aria-label="Mirrored" testId="rtl"
      button "Mute" press=mute testId="mute"
      text heard testId="heard"
"##;

fn boot(source: &str) -> Result<Session, String> {
    let app = tempfile::tempdir().unwrap();
    let entry = app.path().join("app.contract");
    std::fs::write(&entry, source).unwrap();
    let checked = contract::compile_path_for_build(&entry, Default::default(), Some("android"));
    let (plan, _) = checked.unwrap().compiled.0.unwrap();
    Session::boot(
        &plan.encode(),
        1,
        DEFAULT_VIEWPORT,
        SafeAreaInsets::default(),
        FixedMeasure,
    )
}

#[cfg(not(all(exact_native, exact_android_slider)))]
#[test]
fn an_unlinked_slider_is_refused_before_mount() {
    let error = boot(MIXER).err().expect("unlinked slider");
    assert!(error.contains("exact_android_slider"), "{error}");
}

#[cfg(all(exact_native, exact_android_slider))]
struct Page {
    session: Session,
    scene: wire::Mirror,
    now: u64,
}

#[cfg(all(exact_native, exact_android_slider))]
impl Page {
    fn open() -> Self {
        Self::of(MIXER)
    }

    fn of(source: &str) -> Self {
        let mut page = Page {
            session: boot(source).unwrap(),
            scene: wire::Mirror::default(),
            now: 0,
        };
        page.apply();
        page
    }

    /// How many bytes the changes take.
    fn apply(&mut self) -> usize {
        let mut bytes = 0;
        while let Some(delta) = self.session.take_and_acknowledge_delta() {
            bytes += delta.len();
            self.scene.apply(&delta);
        }
        bytes
    }

    fn node(&self, name: &str) -> (u32, wire::Node) {
        let id = self.scene.by_test_id(name).unwrap();
        (id, self.scene.nodes[&id].clone())
    }

    fn range(&self, name: &str) -> [f32; 4] {
        self.node(name).1.range.unwrap()
    }

    fn send(&mut self, name: &str, kind: exact_scene::NativeEvent, value: &str) -> bool {
        let (id, node) = self.node(name);
        self.now += 1;
        let revision = self.scene.revision;
        let value = value.to_owned();
        self.session
            .native_event(revision, id, node.generation, kind as u32, value, self.now)
    }
}

#[cfg(all(exact_native, exact_android_slider))]
#[test]
fn a_slider_hears_input_and_change_and_the_action_decides_its_value() {
    use exact_scene::NativeEvent::{ControlChange, ControlInput};
    let mut page = Page::open();
    assert_eq!(page.range("level"), [2., 0., 10., 2.]);
    assert_eq!(page.range("tenth"), [0.2, 0., 1., 0.1]);
    assert_eq!(page.range("time"), [30., 0., 100., 0.]);
    for value in ["4.0", "2.0", "6.0"] {
        assert!(page.send("level", ControlInput, value));
        page.apply();
    }
    assert_eq!(page.range("level"), [6., 0., 10., 2.]);
    assert!(page.send("level", ControlChange, "6.0"));
    page.apply();
    let heard = " input 4 input 2 input 6 change 6";
    assert_eq!(page.node("heard").1.text, heard);
    // The nearest binary32 value becomes the exact step.
    for (sent, step) in [("0.3", 0.3), ("0.70000005", 0.7)] {
        assert!(page.send("tenth", ControlInput, sent));
        page.apply();
        assert_eq!(page.range("tenth")[0], step);
    }
    assert!(page.send("time", ControlInput, "31.5"));
    page.apply();
    assert_eq!(page.range("time")[0], 30.);
    assert_eq!(page.node("heard").1.text, heard.to_owned() + " asked 31.5");
}

#[cfg(all(exact_native, exact_android_slider))]
#[test]
fn a_slider_has_its_touch_height_its_colour_and_its_words() {
    let mut page = Page::open();
    let look = |page: &Page, name: &str| {
        let node = page.node(name).1;
        (node.kind, node.frame[3], node.text_color)
    };
    assert_eq!(look(&page, "level"), (14, 48., 0xFFAA_3300));
    assert!(page.node("level").1.frame[2] > 200.);
    assert_eq!(page.node("tenth").1.label, "Tenth");
    assert_eq!(page.node("time").1.text, "30 seconds");
    let mirrored = |name| page.node(name).1.flags & exact_scene::flag::LAYOUTRTL != 0;
    assert_eq!(["level", "rtl"].map(mirrored), [false, true]);
    let (id, mute) = page.node("mute");
    assert!(page
        .session
        .press(page.scene.revision, id, mute.generation, 1));
    page.apply();
    let (kind, _, grey) = look(&page, "rtl");
    assert_eq!(kind, 14);
    assert_ne!(grey, 0xFFAA_3300);
    assert!(!page.send("rtl", exact_scene::NativeEvent::ControlInput, "3.0"));
}

#[cfg(all(exact_native, exact_android_slider))]
#[test]
fn a_slider_carries_the_parts_that_its_app_styles() {
    let mut page = Page::of(
        r##"component App:
  state level = 2
  view:
    column:
      input type="range" min=0 max=10 bind=level aria-label="Styled" testId="styled":
        ::slider-track:
          background-color="#cccccc"
          height=6
        ::slider-fill:
          background-color="#00aa0080"
        ::slider-thumb:
          background-color="#cc0000"
          width="20px"
      input type="range" min=0 max=10 bind=level aria-label="Fill" testId="fill":
        ::slider-fill:
          background-color="#00aa00"
      input type="range" min=0 max=10 bind=level aria-label="Plain" testId="plain"
"##,
    );
    let size = |pixels: f32| Some(pixels.to_bits());
    let styled = [
        Some(0xFFCC_CCCC),
        Some(0x8000_AA00),
        Some(0xFFCC_0000),
        size(6.),
        size(20.),
    ];
    assert_eq!(page.node("styled").1.slider_parts, styled);
    let fill = [None, Some(0xFF00_AA00), None, None, None];
    assert_eq!(page.node("fill").1.slider_parts, fill);
    assert_eq!(page.node("plain").1.slider_parts, [None; 5]);
    assert!(page.send("plain", exact_scene::NativeEvent::ControlInput, "7.0"));
    page.apply();
    let (_, node) = page.node("styled");
    assert_eq!((node.range.unwrap()[0], node.slider_parts), (7., styled));
}
