use super::{
    build, fixture, json, last,
    painted_backing::{appearance, near, samples},
    prepare_native, walk, walk_capturing, Options, Result, Simulator,
};

#[test]
#[ignore = "presents a commanded sheet and checks its routed UIKit subtree on an owned simulator"]
fn a_painted_stack_stays_inside_its_sheet() -> Result<()> {
    prepare_native()?;
    let source = fixture("painted-sheet", include_str!("painted_sheet.contract"));
    let mut device = Simulator::create()?;
    pushed_visit_changes_presenter(&mut device)?;
    first_sheet_preserves_the_home_link_frame(&mut device)?;
    let steps = [json!({"press":"Open sheet"})];
    for development in [true, false] {
        let product = build::build_app_from(
            Options {
                simulator: true,
                development,
                reference: false,
            },
            "painted-sheet",
            &source,
        )?;
        for style in ["light", "dark"] {
            appearance(&device, style)?;
            let record = walk(&mut device, &product, "/", &steps, "")?;
            let row = last(&record);
            let stack = &row["stack"];
            let checkpoint = format!("sheet development={development}, {style}");
            assert_eq!(row["refusal"], "", "{checkpoint}: refusal");
            assert_eq!(
                stack["insidePresentedController"], true,
                "{checkpoint}: stack inside presented controller"
            );
            assert_eq!(
                stack["ownedByPresentedController"], true,
                "{checkpoint}: stack owned by presented controller"
            );
            let shown = row["labels"]
                .as_array()
                .unwrap()
                .iter()
                .any(|label| label["text"] == "Sheet screen" && label["shown"] == true);
            assert!(
                shown,
                "{checkpoint}: Sheet screen visibility actual {shown}, expected true"
            );
            let f = &stack["frame"];
            let point = [
                f[0].as_f64().unwrap() + f[2].as_f64().unwrap() / 2.,
                f[1].as_f64().unwrap() + 42.,
            ];
            let colors = samples(&record, &[point]);
            assert!(
                near(colors[0], [22, 138, 205]),
                "{checkpoint}: actual pixel {:?}, expected near [22, 138, 205]",
                colors[0]
            );
            if development && style == "light" {
                let seed = walk(
                    &mut device,
                    &product,
                    "/",
                    &steps,
                    "lifts-stack-outside-wrapper",
                )?;
                assert_eq!(last(&seed)["refusal"], "");
                assert_eq!(last(&seed)["stack"]["insidePresentedController"], false);
                eprintln!("lifts-stack-outside-wrapper: refused for sheet containment");
            }
        }
    }
    transparent_fullscreen_keeps_the_presenting_page_visible(&mut device)?;
    device.delete()
}

fn transparent_fullscreen_keeps_the_presenting_page_visible(device: &mut Simulator) -> Result<()> {
    let source = fixture(
        "painted-fullscreen",
        include_str!("painted_fullscreen.contract"),
    );
    let product = build::build_app_from(
        Options {
            simulator: true,
            development: true,
            reference: false,
        },
        "painted-fullscreen",
        &source,
    )?;
    let record = walk(
        device,
        &product,
        "/",
        &[json!({"press":"Show overlay"})],
        "",
    )?;
    let row = last(&record);
    assert_eq!(row["refusal"], "");
    assert!(
        row["labels"]
            .as_array()
            .unwrap()
            .iter()
            .any(|label| { label["text"] == "Dismiss" && label["shown"] == true }),
        "overlay did not open"
    );
    let pixel = samples(&record, &[[120., 210.]])[0];
    assert!(
        near(pixel, [20, 101, 187]),
        "expected blue behind overlay, saw {pixel:?}"
    );
    Ok(())
}

fn first_sheet_preserves_the_home_link_frame(device: &mut Simulator) -> Result<()> {
    let source = fixture("sheet-return", include_str!("sheet_return.contract"));
    let product = build::build_app_from(
        Options {
            simulator: true,
            development: false,
            reference: false,
        },
        "sheet-return",
        &source,
    )?;
    let steps = [
        json!({"press": "Open sheet", "wait-for-label": "Close"}),
        json!({"press": "Close"}),
    ];
    let record = walk_capturing(device, &product, "/", &steps, "", |_| false)?;
    let states = &record["walk"];
    assert_eq!(states[1]["url"], "/sheet");
    assert!(states[1]["sheetContentFrame"].is_array(), "{record}");
    let guide = &states[0]["stack"]["contentFrame"];
    let [before, after] = [&states[0], &states[2]].map(|state| {
        assert_eq!(state["url"], "/");
        assert!(state.get("sheetContentFrame").is_none(), "{state}");
        super::super::root_chrome(state, guide).unwrap();
        state["labels"]
            .as_array()
            .unwrap()
            .iter()
            .find(|label| label["text"] == "Open sheet" && label["shown"] == true)
            .expect("visible home link")["frame"]
            .clone()
    });
    assert_eq!(before, after, "home link moved across the first sheet");
    assert_eq!(before[1], guide[1].as_f64().unwrap() + 96.);
    Ok(())
}

fn pushed_visit_changes_presenter(device: &mut Simulator) -> Result<()> {
    let source = fixture("requested", include_str!("../sheet_request/app.contract"));
    let product = build::build_app_from(
        Options {
            simulator: true,
            development: false,
            reference: false,
        },
        "requested",
        &source,
    )?;
    let steps = [
        "Open", "Change", "Close", "Open", "Tap", "Expand", "Close", "Open", "Shrink", "Close",
    ]
    .map(|name| match name {
        "Expand" | "Shrink" => json!({"press": name, "wait-for-control": "Close"}),
        _ => json!({"press": name}),
    });
    let record = walk_capturing(device, &product, "/", &steps, "", |_| false)?;
    let states = &record["walk"];
    for (index, full) in [
        (2, false),
        (4, false),
        (5, false),
        (6, true),
        (8, true),
        (9, false),
    ] {
        let row = &states[index];
        assert_eq!(row["url"], "/note", "{index}: {row}");
        assert_eq!(row["projectedFullscreen"], full, "{index}: {row}");
        let sheet = row["formSheet"] == true || row["pageSheet"] == true;
        assert_eq!(sheet, !full, "{index}: {row}");
        assert_eq!(row["fullScreen"], full, "{index}: {row}");
        assert!(row["modalVisit"].is_number());
    }
    assert_eq!(states[4]["modalVisit"], states[6]["modalVisit"]);
    assert_eq!(states[8]["modalVisit"], states[9]["modalVisit"]);
    assert_ne!(states[6]["modalVisit"], states[8]["modalVisit"]);
    for index in [3, 7, 10] {
        let row = &states[index];
        assert_eq!(row["url"], "/", "{index}: {row}");
        assert!(row["sheetContentFrame"].is_null(), "{row}");
    }
    Ok(())
}
