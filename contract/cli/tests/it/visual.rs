//! LLP 1077 D1–D3: `corner-shape`, `mask-image` and `text-shadow` reach the
//! kernel as CSS, in a literal, a `style` and a conditional, and what the
//! hosts do not draw is refused at compile time, by name.

use crate::exact_runner::Kernel;
use crate::exact_runner::{DataError, DataSource, Runner};
use exact_kernel_style::corner::{Corner, CornerShape};
use exact_kernel_style::gradient::BackgroundImage;
use exact_kernel_style::style::TextShadow;
use exact_plan::Value;

#[derive(Default)]
struct NoData;
impl DataSource for NoData {
    fn query(&mut self, s: &str, _: &[Value]) -> Result<Value, DataError> {
        Err(DataError::UnknownSource(s.into()))
    }
}

fn boot(src: &str) -> Runner<NoData> {
    let plan = contract::bake(contract::compile(src).unwrap(), NoData).unwrap();
    Runner::boot(
        plan,
        NoData,
        Kernel::with_monospace(),
        Default::default(),
        "/",
    )
    .unwrap()
}

fn style_of(r: &Runner<NoData>, id: &str) -> exact_kernel_style::StyleProps {
    let k = r.kernel();
    k.node_by_key(k.find_by_test_id(id)[0])
        .unwrap()
        .style
        .clone()
}

fn refused(attrs: &str) -> contract::CompileError {
    contract::compile(&format!("component App\n  view\n    view {attrs}\n")).unwrap_err()
}

#[test]
fn the_three_rows_take_css_in_a_literal_a_style_and_a_conditional() {
    let r = boot(
        "style Card\n  corner-shape=\"-exact-continuous\"\n  mask-image=\"linear-gradient(#000, transparent)\"\n\ncomponent App\n  state on = true\n  view\n    column\n      view class=Card testId=\"a\"\n      view corner-shape=(on ? \"squircle bevel\" : \"round\") testId=\"b\"\n      text \"x\" text-shadow=(on ? \"1px 2px 3px #000\" : \"none\") testId=\"c\"\n",
    );
    let a = style_of(&r, "a");
    assert!(a.rare.corner_shape.is_apple_continuous());
    assert_eq!(
        a.rare.mask_image,
        BackgroundImage::parse("linear-gradient(#000, transparent)").unwrap()
    );
    let b = style_of(&r, "b");
    assert_eq!(b.rare.corner_shape.0[1], Corner::Superellipse(0.0));
    assert_eq!(
        b.rare.corner_shape,
        CornerShape::check("squircle bevel").unwrap()
    );
    let c = style_of(&r, "c");
    assert_eq!(
        c.text_shadow,
        TextShadow::check("1px 2px 3px #000").unwrap()
    );
}

#[test]
fn what_no_host_draws_is_refused_by_name() {
    for (attr, says) in [
        ("corner-shape=\"circle\"", "squircle"),
        (
            "corner-shape=\"round round round round round\"",
            "one to four",
        ),
        ("mask-image=\"url(a.png)\"", "an image"),
        (
            "mask-image=\"linear-gradient(#000, #fff), linear-gradient(#fff, #000)\"",
            "several",
        ),
        ("text-shadow=\"1px 1px #000, 2px 2px #fff\"", "one shadow"),
        ("text-shadow=\"1px 1px 2px 3px #000\"", "no spread"),
    ] {
        let e = refused(attr);
        assert_eq!(e.id, "lower-attr-value", "{attr}: {e}");
        assert!(e.message.contains(says), "{attr}: {e}");
    }
}

/// Every literal `haptic()` can be, through a choice, is a kind, and a near
/// miss is named.
#[test]
fn a_haptic_kind_is_checked_in_each_arm_and_a_near_one_named() {
    let haptic = |kind: &str| {
        contract::compile(&format!(
            "component App\n  state n = 0\n  action buzz\n    haptic({kind})\n  view\n    button press=buzz\n      text \"Buzz\"\n"
        ))
    };
    for (kind, near) in [
        ("n >= 16 ? \"heavy\" : \"impact-light\"", "\"impact-heavy\""),
        ("\"Medium\"", "\"impact-medium\""),
        ("\"notification-success\"", "\"success\""),
        ("\"selections\"", "\"selection\""),
    ] {
        let e = haptic(kind).unwrap_err();
        assert_eq!(e.id, "type-haptic", "{kind}: {e}");
        assert!(
            e.message.contains(&format!("did you mean {near}?"))
                && e.message.contains("by `-exact-press-haptic`"),
            "{kind}: {e}"
        );
    }
    let e = haptic("3").unwrap_err();
    assert_eq!(e.id, "type-haptic", "{e}");
    assert!(haptic("n > 1 ? \"impact-rigid\" : \"error\"").is_ok());
    assert!(haptic("`impact-${n > 1 ? \"heavy\" : \"light\"}`").is_ok());
}

#[test]
fn regular_native_button_size_uses_the_existing_medium_operand() {
    let app = |size: &str| {
        format!("component App\n  view\n    button appearance=\"auto\" -exact-control-size=\"{size}\" testId=\"face\"\n      text \"Done\"\n")
    };
    let size = |name| style_of(&boot(&app(name)), "face").control_size;
    assert_eq!(size("regular"), size("medium"));
    assert_ne!(size("regular"), size("small"));
    assert_ne!(size("extra-large"), size("large"));
    let lint = |size| contract_lower::lint(&contract_syntax::parse(&app(size)).unwrap());
    assert!(lint("regular").is_empty(), "{:?}", lint("regular"));
    assert_eq!(lint("oversized").len(), 1);
    let error = contract::compile(&app("extraLarge")).err().unwrap();
    assert!(error.to_string().contains("extra-large"), "{error}");
    let color = r#"component App:
  view:
    input type="color" aria-label="Ink" -exact-control-size="small"
"#;
    let error = contract::compile(color).err().unwrap();
    assert!(error.to_string().contains("-exact-control-size"), "{error}");
    let sheet = "style Face\n  -exact-control-size=\"regular\"\n\ncomponent App\n  view\n    button appearance=\"auto\" class=Face testId=\"face\"\n      text \"Done\"\n";
    assert_eq!(style_of(&boot(sheet), "face").control_size, size("medium"));
    assert!(contract::compile(&app("oversized")).is_err());
}

#[test]
fn only_a_native_button_with_a_text_title_names_its_other_titles() {
    let compile = |element: &str| {
        contract::compile(&format!(
            "component App\n  state n = 1\n  state all = [\"Hide\"]\n  state pick: option<string> = none\n  view\n    {element}\n"
        ))
    };
    for titles in [
        "[]",
        r#"["Hide", "Show"]"#,
        "all",
        r#"[n > 1 ? "Hide" : "Show"]"#,
    ] {
        compile(&format!("button \"Show\" -exact-sizing-titles={titles}")).unwrap();
    }
    let beside = |symbol: &str| {
        format!("button -exact-sizing-titles=[\"Hide\"]\n      {symbol}\n      if n > 1\n        text \"Show\"\n      else\n        text \"Hide\"")
    };
    compile(&beside("image \"symbol:forward-chevron\"")).unwrap();
    // A symbol that comes, goes or changes with the title gives each title another width.
    for symbol in [
        "if n > 1\n        image \"symbol:forward-chevron\"",
        "image (n > 1 ? \"symbol:forward-chevron\" : \"symbol:close\")",
    ] {
        let error = compile(&beside(symbol)).unwrap_err();
        assert_eq!(error.id, "lower-button-style-attr", "{symbol}: {error}");
        assert!(
            error.message.contains("one symbol that stays the same"),
            "{error}"
        );
    }
    let (kind, face) = ("lower-attr-type", "lower-button-style-attr");
    for (element, id) in [
        (r#"button "Show" -exact-sizing-titles="Hide""#, kind),
        (r#"button "Show" -exact-sizing-titles=[1, 2]"#, kind),
        (r#"button "Show" -exact-sizing-titles=["Hide\nit"]"#, kind),
        (r#"button "Show" -exact-sizing-titles=[`Hide\nit`]"#, kind),
        (r#"button "Show" -exact-sizing-titles=["Hide\u000dit", `${n}`]"#, kind),
        (r#"text "Show" -exact-sizing-titles=["Hide"]"#, face),
        (r#"button "Show" appearance="none" -exact-sizing-titles=["Hide"]"#, face),
        (
            "button aria-label=\"Show\" -exact-sizing-titles=[\"Hide\"]\n      image \"symbol:forward-chevron\"",
            face,
        ),
        (
            "button role=\"tab\" aria-controls=\"panel\" -exact-sizing-titles=[\"Hide\"]\n      text \"Show\"\n      row background-color=\"red\"\n        text \"3\"",
            face,
        ),
        (
            "button -exact-sizing-titles=[\"Hide\"]\n      match pick\n        case some(title)\n          text title\n        case none\n          text \"Show\"",
            face,
        ),
        (
            "button -exact-sizing-titles=[\"Hide\"]\n      text \"Show\"\n      with style(color=\"red\")\n        text \"it\"",
            face,
        ),
    ] {
        let error = compile(element).unwrap_err();
        assert_eq!(error.id, id, "{element}: {error}");
        assert!(error.message.contains("-exact-sizing-titles"), "{error}");
    }
}

/// Beside a `buttonStyle` too, the refusal stands at `-exact-sizing-titles`, says what to write,
/// and the button it describes compiles.
#[test]
fn a_styled_button_that_cannot_keep_its_width_is_told_what_to_write() {
    let app = |face: &str| {
        format!("enum Mode = Play | Pause\n\ncomponent App\n  state n = 1\n  state mode: Mode = Mode.Play\n  state pick: option<string> = none\n  view\n    button buttonStyle=\"filled\" -exact-sizing-titles=[\"Hide\"]\n{face}")
    };
    for (face, says, fixed) in [
        (
            "      if n > 1\n        image \"symbol:close\"\n      text \"Show\"\n",
            "write one `image`, outside every `if` and `match`, with one literal source",
            "      image \"symbol:close\"\n      text \"Show\"\n",
        ),
        (
            "      image (n > 1 ? \"symbol:close\" : \"symbol:add\")\n      text \"Show\"\n",
            "write one `image`, outside every `if` and `match`, with one literal source",
            "      image \"symbol:add\"\n      text \"Show\"\n",
        ),
        (
            "      match pick\n        case some(title)\n          text title\n        case none\n          text \"Show\"\n",
            "write one `text` that takes its value, such as `text (match",
            "      text (match pick { case some(title) => title, case none => \"Show\" })\n",
        ),
        (
            "      match mode\n        case Play\n          text \"Show\"\n        case Pause\n          text \"Hide\"\n",
            "write one `text` that takes its value, such as `text (match",
            "      text (match mode { case Play => \"Show\", case Pause => \"Hide\" })\n",
        ),
        (
            "      text \"Show\"\n      text \"more\"\n",
            "write one `text` that is never empty",
            "      text \"Show\"\n",
        ),
    ] {
        let source = app(face);
        let error = contract::compile(&source).unwrap_err();
        assert_eq!(error.id, "lower-button-style-attr", "{face}: {error}");
        let line = source.lines().nth(error.span.line as usize - 1).unwrap();
        let at = &line[error.span.col as usize - 1..];
        assert!(at.starts_with("-exact-sizing-titles"), "{face}: {error}");
        assert!(error.message.contains(says), "{face}: {error}");
        contract::compile(&app(fixed)).unwrap_or_else(|e| panic!("{fixed}: {e}"));
    }
    // A face no native button shows keeps its refusal at `buttonStyle`, whose custom face
    // takes neither attribute.
    let error = contract::compile(&app("      row\n        text \"Show\"\n")).unwrap_err();
    assert_eq!(error.id, "lower-button-style", "{error}");
    let custom = "remove `buttonStyle` and `-exact-sizing-titles`";
    assert!(error.message.contains(custom), "{error}");
}

#[test]
fn native_buttons_accept_touch_feedback_and_distinguish_action_outcomes() {
    let app = |kind: &str| {
        format!(
        "component App\n  action add\n    haptic(\"success\")\n  view\n    button press=add buttonStyle=\"glass\" -exact-press-haptic=\"{kind}\"\n      text \"Add\"\n"
    )
    };
    for kind in exact_plan::HAPTIC_KINDS.into_iter().chain(["none", "buzz"]) {
        let compiled = contract::compile(&app(kind));
        if matches!(kind, "impact" | "success" | "warning" | "error" | "buzz") {
            let error = compiled.unwrap_err();
            assert_eq!(error.id, "lower-attr-value", "{kind}: {error}");
            if matches!(kind, "success" | "warning" | "error") {
                assert!(
                    error.message.contains(&format!("haptic(\"{kind}\")")),
                    "{error}"
                );
            }
        } else {
            compiled.unwrap();
        }
    }
}

/// The refusal of the names that a browser also has for a cancelled press.
#[test]
fn a_cancelled_press_has_one_handler() {
    let compile = |name: &str| {
        contract::compile(&format!(
            "component App\n  state x = 0\n  action end(e: PointerEvent)\n    x = e.clientX\n  view\n    button pointerup=end {name}=end\n      text \"Hold\"\n",
        ))
    };
    compile("pointercancel").unwrap();
    for name in ["touchcancel", "lostpointercapture"] {
        let e = compile(name).unwrap_err();
        assert_eq!(e.id, "lower-unknown-attr");
        assert!(
            e.message
                .contains("a cancelled pointer ends with `pointercancel`"),
            "{e}"
        );
    }
}

#[test]
fn a_motion_end_handler_names_the_action_and_supported_hosts() {
    for name in ["animationend", "transitionend"] {
        let e = contract::compile(&format!(
            "component App\n  state shown = true\n  action hide\n    shown = false\n  view\n    view {name}=hide\n      text \"Toast\"\n",
        ))
        .unwrap_err();
        assert_eq!(e.id, "lower-unknown-attr");
        assert!(
            e.message.contains(r#"motion("card", then=advance)"#)
                && e.message
                    .contains("web, on Linux and in standalone iOS and macOS apps")
                && !e.message.contains("after("),
            "{e}"
        );
    }
}

#[test]
fn a_vendor_prefixed_name_is_an_attribute_before_its_equals_and_a_negation_elsewhere() {
    // LLP 1077 D7: glued to `=` or spaced from it, as any attribute may be.
    let r = boot(
        "component App\n  state w = 3\n  view\n    column\n      text \"a\" -webkit-text-stroke=\"2px #ff0000\" testId=\"a\"\n      text \"b\" -webkit-text-stroke-width = w testId=\"b\"\n      text `${10 -w}` testId=\"c\"\n",
    );
    let a = style_of(&r, "a");
    assert_eq!(a.text_stroke_width, 2.0);
    assert!(a.text_stroke_color.is_some());
    assert_eq!(style_of(&r, "b").text_stroke_width, 3.0);
}

/// LLP 1115.003 D3: a plan that binds `-exact-content-transition` uses the numerals
/// capability, which links numeric text on Apple; one that does not, does not.
#[test]
fn a_rolling_number_uses_the_numerals_capability() {
    use crate::exact_runner::Capability;
    let rolls = contract::compile(
        "component A\n  view\n    text \"1,234\" -exact-content-transition=\"numeric\"\n",
    )
    .unwrap();
    assert!(crate::exact_runner::uses(&rolls).has(Capability::Numerals));
    let still = contract::compile("component A\n  view\n    text \"1,234\"\n").unwrap();
    assert!(!crate::exact_runner::uses(&still).has(Capability::Numerals));
}
