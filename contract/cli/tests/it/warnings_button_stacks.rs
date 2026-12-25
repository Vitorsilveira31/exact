//! `lower-button-stacks`: an icon and a label in a `button` that says nothing about their
//! layout. Each case that is named is laid out too, and so is the repair.

use crate::exact_runner::{DataError, DataSource, Kernel, Offer, Runner, Value};

const ID: &str = "lower-button-stacks";
const ICON: &str =
    "svg id=\"icon\" width=20 height=20 viewBox=\"0 0 20 20\"\n  circle cx=10 cy=10 r=8";
const LABEL: &str = "text \"Send\" id=\"label\"";

struct NoData;

impl DataSource for NoData {
    fn query(&mut self, source: &str, _: &[Value]) -> Result<Value, DataError> {
        Err(DataError::UnknownSource(source.into()))
    }
}

fn app(button: &str, children: &[&str]) -> String {
    let children: String = children
        .iter()
        .flat_map(|child| child.lines())
        .map(|line| format!("        {line}\n"))
        .collect();
    format!("style Key\n  appearance=\"none\" height=48\n\nstyle Laid\n  display=\"flex\"\n\ncomponent App\n  state on = false\n  action go\n    on = !on\n  view\n    column width=200\n      {button} press=go\n{children}")
}

fn messages(button: &str, children: &[&str]) -> Vec<String> {
    let (plan, warnings) = contract::compile_warned(&app(button, children));
    plan.unwrap_or_else(|e| panic!("{button}: {e:?}"));
    let named = warnings.into_iter().filter(|w| w.id == ID);
    named.map(|w| w.message).collect()
}

/// The top left corners of the icon and the label within the button.
fn corners(button: &str) -> [(f32, f32); 2] {
    let plan = contract::compile(&app(button, &[ICON, LABEL])).unwrap();
    let kernel = Kernel::with_monospace();
    let mut runner = Runner::boot(plan, NoData, kernel, Default::default(), "/").unwrap();
    let kernel = runner.kernel_mut();
    let root = kernel.roots()[0];
    kernel
        .compute_layout(root, Offer::definite(400., 800.))
        .unwrap();
    ["icon", "label"].map(|id| {
        let frame = kernel.node(kernel.find_by_id(id)[0]).unwrap().frame;
        (frame.x, frame.y)
    })
}

#[test]
fn an_icon_beside_a_label_is_named_with_a_repair_that_puts_them_in_a_row() {
    for button in [
        "button class=Key width=200",
        "button border-radius=8 width=200",
    ] {
        let named = messages(button, &[ICON, LABEL]);
        assert_eq!(named.len(), 1, "{button}: {named:?}");
        let [icon, label] = corners(button);
        assert!(
            icon.0 == 0. && label.1 >= icon.1 + 20.,
            "{icon:?} {label:?}"
        );

        let fix = named[0].split('`').nth(3).unwrap();
        assert!(fix.starts_with("display=\"flex\""), "{fix}");
        let button = format!("{button} {fix}");
        assert!(messages(&button, &[ICON, LABEL]).is_empty(), "{button}");
        let [icon, label] = corners(&button);
        assert!(icon.0 > 0. && label.0 >= icon.0 + 28., "{icon:?} {label:?}");
    }
    let picture = "image \"/a.png\" alt=\"\" width=20 height=20";
    assert_eq!(messages("button class=Key", &[LABEL, picture]).len(), 1);
}

#[test]
fn a_button_that_says_its_layout_or_may_be_the_platforms_is_not_named() {
    for button in [
        "button class=Key display=\"flex\"",
        "button style=[Key, Laid]",
        "button class=Key text-align=\"left\"",
    ] {
        assert!(messages(button, &[ICON, LABEL]).is_empty(), "{button}");
    }
    for native in ["button", "button appearance=\"auto\""] {
        let face = &["image \"symbol:add\"", "text \"Send\""];
        assert!(messages(native, face).is_empty(), "{native}");
    }
    let wide = "image \"/a.png\" alt=\"\" width=\"100%\" height=20";
    let placed = "image \"/a.png\" alt=\"\" width=20 height=20 position=\"absolute\"";
    let boxed = format!("row gap=8\n  {LABEL}");
    for children in [&[LABEL][..], &[wide, LABEL], &[placed, LABEL], &[&boxed]] {
        assert!(
            messages("button class=Key", children).is_empty(),
            "{children:?}"
        );
    }
    // `lower-flex-on-block` already says what to write there.
    assert!(messages("button class=Key align-items=\"center\"", &[ICON, LABEL]).is_empty());
}
