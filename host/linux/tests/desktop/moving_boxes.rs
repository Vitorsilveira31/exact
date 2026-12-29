use super::*;
use exact_linux_api::{origin, MotionWindow};

const SOURCE: &str = r##"keyframes turn:
  from rotate="0deg" scale=1 translate="0 0"
  to rotate="360deg" scale="1.5 0.5" translate="10px 50%"

keyframes breathe:
  0%, 100% opacity=1 background-color="#ff0000"
  50% opacity=0.4 background-color="#0000ff"

keyframes tint:
  to color="#112233"

component App:
  state open = false
  state seen = "a"
  action toggle:
    open = !open
  view:
    column:
      button "Toggle" press=toggle
      box width=80 height=40 opacity=(open ? 1 : 0.25) translate=(open ? "60px 0" : "0 0") background-color=(open ? "#00ff00" : "#ff0000") rotate=(open ? "90deg" : "0deg") scale=(open ? "2 1" : "1 1") transition="opacity 200ms linear, translate 200ms steps(4), scale 0s -exact-spring(180, 12, 1), rotate 200ms ease, background-color 200ms linear(0, 0.5 20%, 1)":
        text "Inside"
      box width=20 height=20 background-color="#0000ff" animation=(open ? "turn 1s linear infinite" : "none")
      box width=20 height=20 background-color="#0000ff" animation="breathe 1s steps(5) infinite"
"##;

fn admit(source: &str) -> Result<exact_linux_api::App, String> {
    let plan = contract::compile(source).map_err(|e| format!("{e:?}"))?;
    let root = tempfile::tempdir().unwrap();
    Ok(describe(root.path(), &plan, false)?)
}

#[test]
fn seeded_window_plays_five_properties_and_two_keyframe_lists() {
    let app = admit(SOURCE).unwrap();
    let plan = contract::compile(SOURCE).unwrap();
    assert_eq!(app.provider(&plan), Provider::Motion);
    let package = encode(&app, &plan).unwrap();
    assert!(decode(&package).is_ok());
    // A window without the player cannot open it.
    assert!(exact_linux_api::decode_desktop::<false, true>(&package).is_err());
    // An app that only declares keyframes needs no player.
    let still = SOURCE.split("component App").next().unwrap().to_owned()
        + "component App:\n  view:\n    text \"Still\"\n";
    let plan = contract::compile(&still).unwrap();
    assert_eq!(admit(&still).unwrap().provider(&plan), Provider::Plain);
}

#[test]
fn seeded_exit_alone_asks_for_a_window_with_the_player() {
    let source = r#"keyframes leave:
  to opacity=0

component App:
  state shown = true
  action close:
    shown = false
  view:
    column:
      button "Close" press=close
      if shown:
        text "Bye" -exact-exit-animation=(shown ? "leave 1s both" : "leave 2s both")
"#;
    let plan = contract::compile(source).unwrap();
    assert_eq!(admit(source).unwrap().provider(&plan), Provider::Motion);
    let gesture = "gesture=\"swipe(left, knee=56, commit=110)\" swipeleft=close";
    let held = source.replace("text \"Bye\"", &format!("box {gesture}"));
    let why = admit(&held).unwrap_err();
    assert!(why.contains("A Linux box with a gesture plays no"), "{why}");
}

#[test]
fn seeded_window_opens_an_app_that_chooses_between_transitions() {
    let chosen = SOURCE.replace(
        "transition=\"opacity 200ms linear, translate",
        "transition=(open ? \"none\" : \"opacity 200ms linear, translate",
    );
    let chosen = chosen.replace("0.5 20%, 1)\":", "0.5 20%, 1)\"):");
    let app = admit(&chosen).unwrap();
    let plan = contract::compile(&chosen).unwrap();
    assert_eq!(app.provider(&plan), Provider::Motion);
    let links = exact_linux_api::desktop_links();
    exact_linux::Host::<(), ()>::admit(plan, links).unwrap();
}

#[test]
fn seeded_unplayed_motion_is_refused_by_its_own_name() {
    for (from, to, name) in [
        (
            "opacity 200ms linear,",
            "color 200ms linear,",
            "transition of color",
        ),
        (
            "opacity 200ms linear,",
            "height 200ms linear,",
            "transition of height",
        ),
        ("opacity=0.4 ", "color=\"#112233\" ", "keyframes of color"),
        (
            "box width=80",
            "box position=\"sticky\" top=0 width=80",
            "sticky",
        ),
        ("box width=80", "box popover=\"auto\" width=80", "popover"),
        (
            "box width=80",
            "box gesture=\"swipe(left, knee=56, commit=110)\" swipeleft=toggle width=80",
            "gesture",
        ),
        (
            "        text \"Inside\"",
            "        svg(viewBox=\"0 0 9 9\", width=9, height=9, transition=\"opacity 1s\"):\n          circle(cx=5, cy=5, r=4)",
            "An svg",
        ),
        (
            "        text \"Inside\"",
            "        text:\n          text \"In\"\n          text \"side\" transition=\"opacity 1s\"",
            "paragraph",
        ),
        (
            "box width=80",
            "box -exact-exit-animation=\"tint 1s\" width=80",
            "keyframes of color",
        ),
        (
            "box width=80",
            "box position=\"sticky\" top=0 -exact-exit-animation=\"breathe 1s\" width=80",
            "sticky",
        ),
        (
            "box width=80",
            "box -exact-layout-transition=\"1s ease\" width=80",
            "style.layout_transition",
        ),
        (
            "infinite\"\n",
            "both\" animation-timeline=\"scroll()\"\n",
            "animation_timeline",
        ),
        (
            "infinite\"\n",
            "both\" animation-timeline=\"view()\"\n",
            "animation_timeline",
        ),
        (
            "rotate=(open ? \"90deg\"",
            "rotate=(open ? \"x 90deg\"",
            "rotate",
        ),
        (
            "animation=(open ? \"turn 1s linear infinite\" : \"none\")",
            "animation=`turn 1s linear ${seen}`",
            "animation",
        ),
    ] {
        let source = SOURCE.replace(from, to);
        assert_ne!(source, SOURCE);
        let why = admit(&source).unwrap_err();
        assert!(why.contains(name), "{to}: {why}");
    }
}

#[test]
fn seeded_color_moves_on_a_text_and_only_there() {
    let text = "        text \"Inside\"";
    for (style, on_text) in [
        ("transition=\"color 1s\"", true),
        ("transition=\"all 1s\"", true),
        ("animation=\"tint 1s\"", true),
        ("transition=\"color 1s\"", false),
        ("animation=\"tint 1s\"", false),
    ] {
        let color = r##"color=(open ? "#ff0000" : "#00ff00")"##;
        let moved = if on_text {
            format!("{text} {color} {style}")
        } else {
            format!("        box {color} {style}")
        };
        let answer = admit(&SOURCE.replace(text, &moved));
        if on_text {
            assert!(answer.is_ok(), "{style}: {:?}", answer.err());
        } else {
            let why = answer.err().unwrap();
            assert!(why.contains("on a text"), "{style}: {why}");
        }
    }
}

#[test]
fn a_transform_list_needs_the_player_and_scales_for_no_state() {
    let sheared = |attrs: &str| {
        let button = format!("button \"Hang\" press=toggle appearance=\"none\" {attrs}");
        format!("component App:\n  state open = false\n  action toggle:\n    open = !open\n  view:\n    {button}\n")
    };
    let list = "transform=(open ? \"skewX(3deg)\" : \"none\")";
    for drawn in [list, "transform=\"skewX(3deg)\" transform-origin=\"50% 0\""] {
        let source = sheared(drawn);
        let plan = contract::compile(&source).unwrap();
        assert_eq!(admit(&source).unwrap().provider(&plan), Provider::Motion);
    }
    let listed = SOURCE.replacen(
        "from rotate=\"0deg\" ",
        "from transform=\"skewX(3deg)\" ",
        1,
    );
    assert!(admit(&listed).is_ok());
    let shape = "component App:\n  view:\n    svg width=9 height=9 viewBox=\"0 0 9 9\":\n      rect width=9 height=9 transform=\"skewX(5)\"\n";
    let plan = contract::compile(shape).unwrap();
    assert_ne!(admit(shape).unwrap().provider(&plan), Provider::Motion);
    // The style sheet would scale the box inside its shear, about its center.
    let sway = "keyframes sway:\n  to transform=\"skewX(3deg)\"\n\n";
    for (own, name) in [
        (list, "transform"),
        ("transform-origin=\"50% 0\"", "transform-origin"),
        ("animation=\"sway 1s\"", "transform"),
        ("-exact-exit-animation=\"sway 1s\"", "transform"),
    ] {
        for state in ["hover", "active", "focus-visible"] {
            let source = sheared(&format!("{own}:\n      :{state}:\n        scale=0.9"));
            let why = admit(&format!("{sway}{source}")).expect_err(state);
            assert!(why.contains(&format!("that has a {name}.")), "{why}");
        }
    }
    let source = sheared("animation=\"sway 1s\"");
    assert!(admit(&format!("{sway}{source}")).is_ok());
}

#[test]
fn seeded_last_matching_entry_decides_whether_a_property_is_refused() {
    let border = r##"border="1px solid" border-color=(open ? "#ff0000" : "#00ff00")"##;
    let color = r##"color=(open ? "#ff0000" : "#00ff00")"##;
    let weight = "font-weight=(open ? 700 : 400)";
    for (style, transition, refused) in [
        ("", "all 1s", None),
        ("", "color 1s, color 0s", None),
        (color, "all 1s", Some("color")),
        (color, "all 1s, color 0s", None),
        (weight, "all 1s", Some("font-weight")),
        (weight, "all 1s, font-weight 0s", None),
        (border, "all 1s", Some("border-top-color")),
        (border, "all 1s, border-color 0s", None),
        (border, "border-color 1s", Some("border-color")),
        (border, "border-color 1s, border-color 0s", None),
        ("", "filter 1s", Some("filter")),
        ("", "filter 1s, all 0s", None),
        ("", "transform 1s", None),
        ("", "-exact-tint-color 1s", Some("-exact-tint-color")),
    ] {
        let source = SOURCE
            .replace("opacity 200ms linear,", &format!("{transition},"))
            .replace("box width=80", &format!("box {style} width=80"));
        let named = refused.map(|name| format!("Linux plays no transition of {name}."));
        match (admit(&source), named) {
            (Ok(_), None) => {}
            (Err(why), Some(name)) if why.contains(&name) => {}
            (answer, _) => panic!("{style} {transition}: {:?}", answer.err()),
        }
    }
}

const SUMMARY: &str = "  resource summary = heading(draft) as shape string else empty()\n";

/// The collection of a sample, whose first box is `list`. An `app.ts` can answer a part of it.
fn collection(dir: &Path, sample: &str, list: &str, scripted: bool) -> Vec<u8> {
    let root = Path::new(env!("CARGO_MANIFEST_DIR"))
        .join("../../apps/notes")
        .join(sample);
    std::fs::copy(root.join("app.json"), dir.join("app.json")).unwrap();
    let source = std::fs::read_to_string(root.join("app.contract")).unwrap();
    let file = dir.join("app.contract");
    let source = source
        .replacen(
            "  resource wall",
            &format!("{SUMMARY}  resource wall"),
            scripted as usize,
        )
        .replacen("column gap=8:", list, 1);
    std::fs::write(&file, source).unwrap();
    contract::compile_path_collection_mapped(&file)
        .unwrap()
        .envelope
}

fn notes(sample: &str, list: &str) -> Result<(exact_linux_api::App, exact_plan::Plan), String> {
    let project = tempfile::tempdir().unwrap();
    let dir = project.path();
    let envelope = collection(dir, sample, list, false);
    if sample == "release" {
        return Ok(exact_linux_api::account::describe(
            dir,
            envelope,
            account::login(dir),
            false,
        )?);
    }
    Ok(origin::describe(dir, envelope, false)?)
}

const FADE: &str = "column gap=8 opacity=(draft == \"\" ? 1 : 0.5) transition=\"opacity 1s\":";
const SWIPE: &str = "gesture=\"swipe(left, knee=56, commit=110)\" swipeleft=done";

#[test]
fn seeded_collection_that_fades_has_a_window_with_the_player() {
    let (app, plan) = notes("fixtures/local", FADE).unwrap();
    let provider = app.provider(&plan);
    assert_eq!(provider, Provider::MotionWindow(MotionWindow::Origin));
    assert_eq!(provider.runner(), "exact-linux-origin-motion");
    assert!(provider.collection());
    let package = encode(&app, &plan).unwrap();
    origin::decode_moving(&package).unwrap();
    assert!(origin::decode(&package).is_err());
}

#[test]
fn seeded_window_without_a_player_names_the_part_of_the_app() {
    let swipe = format!("column gap=8 {SWIPE}:");
    let home = swipe.replace("=done", "=home");
    let both = format!(
        "{} box width=9 height=9 {SWIPE}",
        "column gap=8 opacity=0.5 transition=\"opacity 1s\":\n     "
    );
    for (sample, list, refusal) in [
        (
            "release",
            FADE,
            "an app with an account plays no transition",
        ),
        ("release", &home, "an app with an account takes no gesture"),
        (
            "fixtures/local",
            &swipe,
            "an app with a collection takes no gesture",
        ),
        (
            "fixtures/local",
            &both,
            "an app with a collection takes no gesture",
        ),
    ] {
        let why = notes(sample, list).err().unwrap();
        assert!(why.contains(refusal), "{list}: {why}");
    }
    let project = tempfile::tempdir().unwrap();
    let scripted = collection(project.path(), "fixtures/local", &swipe, true);
    let scripted = origin::scripted_plan(&scripted).err();
    let refusal = "an app with a collection and app.ts takes no gesture";
    assert!(scripted.unwrap().contains(refusal));
}

#[test]
fn seeded_drag_that_an_animation_names_is_admitted_with_the_player() {
    let card = "      box width=9 height=9 gesture=\"swipe(right, knee=64)\" swiperight=toggle -exact-drag-timeline=\"--grade x\"\n";
    let mark = "infinite\"\n";
    let view = "      box width=20 height=20 background-color=\"#0000ff\" animation=\"breathe";
    let source = SOURCE
        .replace("    column:\n", "    column timeline-scope=\"--grade\":\n")
        .replace(view, &format!("{card}{view}"))
        .replace(
            mark,
            "both\" animation-timeline=\"--grade\" animation-range=\"0px 64px\"\n",
        );
    let plan = contract::compile(&source).unwrap();
    let app = admit(&source).unwrap();
    assert_eq!(app.provider(&plan), Provider::Motion);
    decode(&encode(&app, &plan).unwrap()).unwrap();
    // Linux has no scroll timelines.
    let scrolled = source.replace(
        "    column timeline-scope",
        "    scroll height=99 scroll-timeline-name=\"--page\" timeline-scope",
    );
    let why = admit(&scrolled).err().unwrap();
    assert!(why.contains("scroll_timeline_name"), "{why}");
}

#[test]
fn seeded_reordered_row_is_refused_by_its_own_name() {
    let view = "      box width=20 height=20 background-color=\"#0000ff\" animation=\"breathe";
    let list = r#"      list id="rows" virtualized=true reorderdrop=move height=100 estimated-item-height=44:
        for n in rows key=n:
          row height=44 transition="opacity 1s":
            box reorderFor="rows" width=44 height=44 touch-action="none" aria-label="Move"
            text n
"#;
    let source = SOURCE
        .replace("  action toggle:", "  state rows = [\"a\", \"b\"]\n  action move(key: string, before: string?):\n    seen = key\n  action toggle:")
        .replace(view, &format!("{list}{view}"));
    let why = admit(&source).err().unwrap();
    assert!(why.contains("A row that a drag reorders takes no"), "{why}");
}

#[test]
fn seeded_a_dialog_only_fades() {
    let source = r##"keyframes arrive:
  from opacity=0
keyframes rise:
  from translate="0 9px"
keyframes sway:
  from transform="skewX(9deg)"
component App:
  state open = true
  action close:
    open = false
  view:
    dialog id="card" width=200 opacity=(open ? 1 : 0) transition="opacity 1s" animation="arrive 1s":
      button "Close" press=close
"##;
    let plan = contract::compile(source).unwrap();
    assert_eq!(admit(source).unwrap().provider(&plan), Provider::Motion);
    let fill = r##"background-color=(open ? "#ff0000" : "#00ff00")"##;
    for (from, to, why) in [
        ("arrive 1s", "rise 1s", "keyframes of translate on a dialog"),
        (
            "opacity 1s",
            "translate 1s",
            "transition of translate on a dialog",
        ),
        (
            "transition=\"opacity 1s\"",
            &format!("{fill} transition=\"all 1s\""),
            "background-color on a dialog",
        ),
        ("arrive 1s", "sway 1s", "keyframes of transform on a dialog"),
        (
            "opacity 1s",
            "transform 1s",
            "transition of transform on a dialog",
        ),
        ("animation=", "scale=2 animation=", "A dialog only fades"),
        (
            "animation=",
            "transform=\"skewX(9deg)\" animation=",
            "A dialog only fades",
        ),
        (
            "animation=",
            "transform-origin=\"0 0\" animation=",
            "A dialog only fades",
        ),
        (
            "animation=",
            "-exact-exit-animation=",
            "A dialog only fades",
        ),
    ] {
        let source = source.replace(from, to);
        let said = admit(&source).unwrap_err();
        assert!(said.contains(why), "{to}: {said}");
    }
    let still = source.replace(
        "transition=\"opacity 1s\"",
        &format!("{fill} transition=\"all 1s, background-color 0s\""),
    );
    admit(&still).unwrap();
}
