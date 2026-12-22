use super::{check_guide, duo_presentations, json, ContentScroll, Frame, Result};
use serde_json::Value;

fn label<'a>(state: &'a Value, id: &str) -> &'a Value {
    state["labels"]
        .as_array()
        .unwrap()
        .iter()
        .find(|l| l["testId"] == id)
        .unwrap_or_else(|| panic!("{} missing {id}", state["url"]))
}

fn frame(value: &Value) -> Frame {
    serde_json::from_value(value.clone()).unwrap()
}

fn close(a: f64, b: f64) -> bool {
    (a - b).abs() <= 0.5
}

fn first_row([x, y, w, _]: Frame, [left, top, width, height]: Frame) -> bool {
    height > 0. && close(left, x + 16.) && close(top, y + 16.) && close(width, w - 32.)
}

#[test]
fn navigation_row_rejects_a_second_title_and_a_covered_side() {
    let guide = [0., 82., 382., 562.];
    assert!(first_row(guide, [16., 98., 350., 41.]));
    assert!(!first_row(guide, [16., 156., 350., 41.]));
    assert!(!first_row(guide, [16., 98., 434., 41.]));
}

pub(super) fn titles_follow_the_controller() -> Result<()> {
    let steps = [
        json!({"open": "/safe-areas/nav-inline","wait-for-clock":"settle","check-search":"yes"}),
        json!({"open": "/safe-areas/nav-large", "wait-for-clock": "settle"}),
        json!({"scroll": "400", "wait-for-clock": "settle"}),
        json!({"open": "/safe-areas/nav-large/inline", "wait-for-clock": "settle"}),
        json!({"back": "yes", "wait-for-clock":"settle"}),
        json!({"wait-for-clock":"settle"}),
    ];
    let states = duo_presentations("Titles", "/safe-areas/nav-search", &steps)?;
    assert_eq!(states.len(), steps.len() + 1);
    let guide = |i: usize| frame(&states[i]["stack"]["contentFrame"]);
    for (i, prefix) in [
        (0, "nav-search"),
        (1, "nav-inline"),
        (2, "nav-large"),
        (3, "nav-large"),
        (4, "nav-large-pushed"),
        (6, "nav-large"),
    ] {
        let state = &states[i];
        let stack = &state["stack"];
        let bar = frame(&stack["bar"]);
        let port: ContentScroll = serde_json::from_value(state["contentScroll"].clone())?;
        let [_, top, _, height] = guide(i);
        assert_eq!(stack["barHidden"], false);
        assert!(close(bar[1] + bar[3], top), "step {i}: {bar:?} vs {top}");
        assert_eq!(port.mode, 0);
        assert!(port.automatic);
        assert!(close(port.frame[1] + port.adjusted[0], top));
        assert!(close(
            port.frame[1] + port.frame[3] - port.adjusted[1],
            top + height
        ));
        if !matches!(i, 3 | 6) {
            assert!(port.follows_guide(frame(&stack["frame"]), guide(i), 0.));
            let row = label(state, &format!("{prefix}-intro"));
            assert!(
                first_row(guide(i), frame(&row["frame"])),
                "step {i}: {row} vs {:?}",
                guide(i)
            );
        }
        for suffix in [
            "root-top",
            "root-right",
            "root-bottom",
            "root-left",
            "first-top",
            "first-observes",
        ] {
            let id = format!("{prefix}-{suffix}-verdict");
            assert_eq!(label(state, &id)["text"], "holds", "step {i} {id}");
        }
    }
    assert!(guide(2)[1] > guide(3)[1]);
    let row = |i: usize| &label(&states[i], "nav-large-row-5")["frame"];
    let offset = |i: usize| states[i]["contentScroll"]["offset"].as_f64().unwrap();
    assert!(offset(3) > 0. && frame(row(3))[3] > 0.);
    assert!(close(
        frame(row(2))[1] + offset(2),
        frame(row(3))[1] + offset(3)
    ));
    // Back can reattach the scroll view one sample before its inset report.
    // The readout must hold its place through both samples.
    for i in [5, 6] {
        check_guide(i, row(3), row(i));
        assert!(close(offset(3), offset(i)));
    }
    let [_, y, w, h] = frame(&states[0]["searchField"]);
    assert!(w > 0. && h > 0. && y + h <= guide(0)[1] + 0.5);
    Ok(())
}

pub(super) fn toolbar_follows_the_controller() -> Result<()> {
    let steps = [
        json!({"scroll":"end", "wait-for-clock":"settle", "check-toolbar":"yes"}),
        json!({"back":"yes", "wait-for-clock":"settle"}),
    ];
    let states = duo_presentations("Toolbar", "/safe-areas/nav-toolbar", &steps)?;
    assert_eq!(states.len(), 3);
    let mut edge = 0.;
    for (i, state) in states[..2].iter().enumerate() {
        assert_eq!(state["toolbarHidden"], false);
        assert_eq!(state["tools"], json!(["", "Press"]));
        let port: ContentScroll = serde_json::from_value(state["contentScroll"].clone())?;
        let stack = &state["stack"];
        let guide = frame(&stack["contentFrame"]);
        assert!(port.automatic && port.mode == 0);
        if i == 0 {
            assert!(port.follows_guide(frame(&stack["frame"]), guide, 0.));
            edge = guide[1] + guide[3];
        } else {
            assert!(port.offset > 0. && close(edge, guide[1] + guide[3]));
        }
        assert!(close(
            port.frame[1] + port.frame[3] - port.adjusted[1],
            edge
        ));
        assert_eq!(
            label(state, "nav-toolbar-root-bottom-verdict")["text"],
            "holds"
        );
    }
    let last = label(&states[1], "nav-toolbar-last-observes-verdict");
    assert_eq!(last["text"], "holds");
    let [_, y, _, h] = frame(&last["frame"]);
    assert!(y > 0. && close(y + h + 16., edge));
    assert_eq!(states[2]["toolbarHidden"], true);
    Ok(())
}

pub(super) fn vertical_bar_follows_the_controller() -> Result<()> {
    let steps = [
        json!({"press":"Disable the vertical bar","check-vertical":"yes","wait-for-clock":"settle"}),
        json!({"press-bar":"Compression","wait-for-clock":"settle"}),
        json!({"press-bar":"Compression","wait-for-clock":"settle"}),
        json!({"press":"Allow the vertical bar","wait-for-clock":"settle"}),
        json!({"press-bar":"Compression","wait-for-clock":"settle"}),
        json!({"press":"Disable the vertical bar","wait-for-clock":"settle"}),
        json!({"back":"yes","wait-for-clock":"settle"}),
    ];
    let states = duo_presentations("Vertical", "/safe-areas/vertical-bar", &steps)?;
    assert_eq!(states.len(), steps.len() + 1);
    for (i, index) in [0, 0, 1, 2, 2, 0, 0].into_iter().enumerate() {
        let s = &states[i];
        let disabled = matches!(i, 1..=3 | 6);
        assert_eq!(
            label(s, "vertical-bar-behavior")["text"],
            if disabled { "disabled" } else { "automatic" }
        );
        assert_eq!(
            label(s, "vertical-bar-compression")["text"],
            ["automatic", "prefers-bar-items", "prefers-tab-bar"][index]
        );
        let guide = frame(&s["stack"]["contentFrame"]);
        assert!(first_row(
            guide,
            frame(&label(s, "vertical-bar-intro")["frame"])
        ));
        for edge in ["top", "right", "bottom", "left"] {
            assert_eq!(
                label(s, &format!("vertical-bar-root-{edge}-verdict"))["text"],
                "holds"
            );
        }
        assert_eq!(label(s, "vertical-bar-side-verdict")["text"], "holds");
        if s["verticalDisabled"].is_null() {
            assert_eq!(label(s, "vertical-bar-edge")["text"], "unavailable");
        } else {
            assert_eq!(s["verticalDisabled"], disabled);
            let native = states[0]["nativeCompression"][index].as_u64().unwrap();
            assert_eq!(s["compression"], native);
            let expected = if disabled {
                json!(0)
            } else {
                states[0]["verticalEdge"].clone()
            };
            assert_eq!(s["verticalEdge"], expected);
            assert_eq!(
                label(s, "vertical-bar-edge")["text"],
                ["unspecified", "leading", "trailing"][expected.as_u64().unwrap() as usize]
            );
            if !disabled {
                check_guide(
                    i,
                    &states[0]["stack"]["contentFrame"],
                    &s["stack"]["contentFrame"],
                );
            }
        }
    }
    assert_eq!(states[7]["url"], "/combos");
    assert_eq!(states[7]["verticalDisabled"], states[0]["verticalDisabled"]);
    assert_eq!(states[7]["verticalEdge"], states[0]["verticalEdge"]);
    Ok(())
}
