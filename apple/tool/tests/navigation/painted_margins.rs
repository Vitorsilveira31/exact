use super::super::paint_capture;
use super::{
    build, fixture, json, last,
    painted_backing::{appearance, near, samples},
    prepare_native, walk, Options, Result, Simulator, Value,
};

const ROOT_FILL: [u8; 3] = [190, 41, 109];

fn margin_points(stack: &Value) -> [[f64; 2]; 7] {
    let width = stack["navigationFrame"][2].as_f64().unwrap();
    let height = stack["navigationFrame"][3].as_f64().unwrap();
    let bar_y = stack["bar"][1].as_f64().unwrap();
    let bar_height = stack["bar"][3].as_f64().unwrap();
    assert!(bar_y >= 0. && bar_height >= 30., "{stack}");
    [
        [40., 20.],
        [width - 50., 20.],
        [30., bar_y + bar_height / 2.],
        [width - 35., bar_y + bar_height / 2.],
        [width / 3., height * 0.4],
        [width * 0.7, height * 0.7],
        [40., height - 14.],
    ]
}

#[test]
#[ignore = "reads external screen, bar and safe-area pixels in light and dark appearance"]
fn the_navigation_view_shows_the_root_fill_in_its_margins() -> Result<()> {
    prepare_native()?;
    let source = fixture("painted-margins", include_str!("painted_margins.contract"));
    let mut device = Simulator::create()?;
    let mut failures = Vec::new();
    for development in [true, false] {
        let product = build::build_app_from(
            Options {
                simulator: true,
                development,
                reference: false,
            },
            "painted-margins",
            &source,
        )?;
        for style in ["light", "dark"] {
            appearance(&device, style)?;
            for delay in [None, Some(0)]
                .into_iter()
                .take(if style == "light" { 2 } else { 1 })
            {
                let reading = paint_capture::walk(
                    &mut device,
                    &product,
                    &[],
                    delay,
                    |state, _, scale, shot| {
                        margin_points(&state["stack"])
                            .into_iter()
                            .all(|point| near(shot.at_point(point, scale), ROOT_FILL))
                    },
                )?;
                let record = last(&reading);
                let stack = &record["stack"];
                assert_eq!(record["refusal"], "");
                assert_eq!(stack["parent"], "SceneBox");
                let points = margin_points(stack);
                let colors = samples(&reading, &points);
                eprintln!(
                    "root margins dev={development} {style} delay={delay:?}: {stack} {colors:?}"
                );
                for (point, color) in points.into_iter().zip(colors) {
                    if !near(color, ROOT_FILL) {
                        failures.push(format!(
                            "dev={development} {style} delay={delay:?}: root point {point:?} had {color:?}"
                        ));
                    }
                }
            }
        }
    }
    a_page_fill_reaches_its_own_margins(&mut device, &mut failures)?;
    assert!(failures.is_empty(), "{}", failures.join("\n"));
    device.delete()
}

#[test]
#[ignore = "reads the pixels around the bars of a tab, on a phone and beside an empty pane on a tablet"]
fn a_tab_continues_its_colour_from_the_first_frame() -> Result<()> {
    prepare_native()?;
    let source = fixture("tab-ground", include_str!("tab_ground.contract"));
    let product = build::build_app_from(
        Options {
            simulator: true,
            development: true,
            reference: false,
        },
        "tab-ground",
        &source,
    )?;
    let mut failures = Vec::new();
    for tablet in [false, true] {
        let mut device = if tablet {
            Simulator::pad(&format!("tab-ground-{}", std::process::id()))?
        } else {
            Simulator::create()?
        };
        appearance(&device, "light")?;
        let record = walk(&mut device, &product, "/", &[], "")?;
        assert_eq!(last(&record)["refusal"], "");
        let [width, height] = [2, 3].map(|at| {
            last(&record)["stack"]["navigationFrame"][at]
                .as_f64()
                .unwrap()
        });
        // Beside the title and the tab bar, and at the top of the empty pane.
        let points = if tablet {
            vec![[20., 60.], [600., 60.], [600., 120.]]
        } else {
            vec![[30., 80.], [width - 100., 80.], [20., height - 80.]]
        };
        for (point, color) in points.iter().zip(samples(&record, &points)) {
            if !near(color, ROOT_FILL) {
                failures.push(format!("tablet={tablet}: {point:?} had {color:?}"));
            }
        }
        device.delete()?;
    }
    assert!(failures.is_empty(), "{}", failures.join("\n"));
    Ok(())
}

/// A page continues its own colour, also over a root with another one, unless the page is a part of
/// its screen.
fn a_page_fill_reaches_its_own_margins(
    device: &mut Simulator,
    failures: &mut Vec<String>,
) -> Result<()> {
    const HOME: [u8; 3] = [22, 138, 205];
    const NIGHT: [u8; 3] = [16, 16, 24];
    const WHITE: [u8; 3] = [255; 3];
    let plain = include_str!("page_ground.contract");
    let painted = plain.replace("main width", "main background-color=\"#be296d\" width");
    assert_ne!(plain, painted);
    let plain = fixture("page-ground", plain);
    let painted = fixture("page-ground-painted", &painted);
    appearance(device, "light")?;
    for (source, development, rest) in [
        (&plain, true, WHITE),
        (&plain, false, WHITE),
        (&painted, false, ROOT_FILL),
    ] {
        let product = build::build_app_from(
            Options {
                simulator: true,
                development,
                reference: false,
            },
            "page-ground",
            source,
        )?;
        for (steps, wanted) in [
            (vec![], HOME),
            (vec![json!({"press":"Show detail"})], NIGHT),
            (
                vec![json!({"press":"Show detail"}), json!({"back":"true"})],
                HOME,
            ),
            (vec![json!({"press":"Show short"})], rest),
        ] {
            let record = walk(device, &product, "/", &steps, "")?;
            assert_eq!(last(&record)["refusal"], "");
            let stack = &last(&record)["stack"];
            let frame = &stack["navigationFrame"];
            let edge = |at: usize| frame[at].as_f64().unwrap();
            // This stack ends at the safe areas. The last point is in the lower one.
            assert!(edge(1) > 40., "{stack}");
            let mut points = margin_points(stack).to_vec();
            points.push([edge(2) / 4., edge(1) + edge(3) + 10.]);
            // The glass of the Back button lies over a pushed page.
            points.retain(|point| wanted == HOME || point[0] != 30.);
            if wanted == NIGHT {
                // The title of a pushed page is drawn once, over the page's own colour.
                let [y, height] = [1, 3].map(|at| stack["bar"][at].as_f64().unwrap());
                let title: Vec<[f64; 2]> = (0..180)
                    .map(|step| [edge(2) / 2. - 30. + f64::from(step) / 3., y + height / 2.])
                    .collect();
                // The clock is at the start of the status bar.
                let clock: Vec<[f64; 2]> = (0..180)
                    .map(|step| [45. + f64::from(step) / 3., y / 2. + 2.])
                    .collect();
                for (part, points) in [("title", title), ("clock", clock)] {
                    if !samples(&record, &points)
                        .iter()
                        .any(|rgb| rgb.iter().all(|&channel| channel > 200))
                    {
                        failures.push(format!(
                            "dev={development} {rest:?}: a dark page has a dark {part}"
                        ));
                    }
                }
            }
            for (point, color) in points.iter().zip(samples(&record, &points)) {
                // The short page covers the middle of the screen only in part.
                let middle = point[1] > 200. && point[1] < 700.;
                if !near(color, wanted) && !(wanted == rest && middle) {
                    failures.push(format!(
                        "dev={development} {rest:?} page after {steps:?}: {point:?} had {color:?}, not {wanted:?}"
                    ));
                }
            }
        }
    }
    Ok(())
}
