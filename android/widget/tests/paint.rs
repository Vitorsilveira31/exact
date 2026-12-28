//! One component in an app and in a widget, for `android/hybrid/tests/material/WidgetPaintTest.kt`. That
//! test draws both and compares their pixels. This one keeps its input the same as what the two
//! libraries write. `EXACT_UPDATE=1` writes the input again.
#![cfg(all(exact_native, exact_gradients, exact_background_layers))]

use exact_android::{FixedMeasure, Session};
use exact_android_widget::{frame, Lines, Moment};
use exact_engine_api::{Metrics, SafeAreaInsets, Viewport};
use exact_scene::text::ResolvedStyle;
use std::path::Path;

struct Fixed;

impl Lines for Fixed {
    fn measure(&self, _: &str, _: &ResolvedStyle, _: f32, _: u32) -> Metrics {
        Metrics::new(0., 0., 0.)
    }
}

const VIEW: &str = r#"
    column width="100%" height="100%" box-sizing="border-box" padding=6 gap=4 background-color="light-dark(white, #202020)" border="1px solid light-dark(black, red)"
      row gap=4 height=30
        view width="40%" background-image="linear-gradient(to right, light-dark(red, yellow), blue)" border-radius="12px 2px"
        view width="40%" background-color="yellow" background-image="linear-gradient(45deg, transparent, lime), radial-gradient(red, blue)" border-radius=8 border="3px dashed light-dark(black, white)"
      row gap=4 height=24 opacity=0.5
        view width="30%" background-color="light-dark(green, orange)"
          view width=12 height=12 background-color="blue" opacity=0.5
        view width="30%" border="4px dotted red" border-radius=10
        view width=20 background-color="purple" border-radius="0 10px 10px 0"
      row gap=4 flex-grow=1
        image "symbol:star" width=20 height=20 color="light-dark(red, aqua)"
        image "assets/fog.png" width=32 height=16 object-fit="contain" border-radius=5 -exact-tint-color="light-dark(blue, lime)"
        image "assets/fog.png" width=16 height=16 object-fit="cover"
        image "assets/fog.png" width=16 height=10 object-fit="fill"
        image "assets/fog.png" width="14%" height="100%" object-fit="scale-down"
        progress value=1 max=4 width="20%" height=20
"#;

fn input() -> String {
    let source = format!("component App:\n  view:{VIEW}");
    let plan = contract::compile(&source).unwrap().encode();
    let now = Moment {
        unix_ms: 1_700_000_000_000.,
        offset: 0.,
    };
    let mut lines = Vec::new();
    for (width, height) in [(180., 100.), (300., 140.)] {
        let size = Viewport {
            width,
            height,
            font: 16.,
        };
        let fields = frame(&plan, None, None, size, now, Fixed).unwrap();
        lines.push(format!("{width} {height}"));
        lines.push(fields.join("|"));
        for dark in [false, true] {
            let safe = SafeAreaInsets::default();
            let mut app = Session::boot(&plan, 1, size, safe, FixedMeasure).unwrap();
            app.set_dark(dark);
            let scene = app.take_and_acknowledge_delta().unwrap();
            lines.push(scene.iter().map(|byte| format!("{byte:02x}")).collect());
        }
    }
    lines.join("\n") + "\n"
}

#[test]
fn the_pixel_comparison_reads_what_the_app_and_the_widget_write() {
    let folder = Path::new(env!("CARGO_MANIFEST_DIR")).join("../hybrid/tests/material/widget");
    let file = folder.join("assets/widget-paint.txt");
    let input = input();
    if std::env::var_os("EXACT_UPDATE").is_some() {
        std::fs::write(&file, &input).unwrap();
    }
    let kept = std::fs::read_to_string(&file).unwrap_or_default();
    assert!(
        kept == input,
        "write {} again with EXACT_UPDATE=1, and run WidgetPaintTest",
        file.display()
    );
}
