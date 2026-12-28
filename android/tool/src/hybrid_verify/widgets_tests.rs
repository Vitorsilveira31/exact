use super::*;
use crate::hybrid_verify::widgets::*;
use crate::widgets::{CLASS, CONFIGURE};
use std::collections::HashSet;

const TREE: &str = "      E: application (line=2)\n";

fn receiver(slug: &str) -> String {
    format!("          E: receiver (line=6)\n            A: http://schemas.android.com/apk/res/android:name(0x01010003)=\"{CLASS}{slug}\" (Raw: \"{CLASS}{slug}\")\n            A: http://schemas.android.com/apk/res/android:exported(0x01010010)=false\n              E: intent-filter (line=7)\n")
}

fn screen() -> String {
    format!("          E: activity (line=8)\n            A: http://schemas.android.com/apk/res/android:name(0x01010003)=\"{CONFIGURE}\"\n")
}

/// Checks an APK with these receivers, and with the plans, classes and library of `slugs`.
fn verify(receivers: &str, slugs: &[&str], library: bool) -> Result<String> {
    verify_choices(receivers, slugs, library, false, false)
}

/// The same with the class of the choices' screen, and with a `configuration` in app.json.
fn verify_choices(
    receivers: &str,
    slugs: &[&str],
    library: bool,
    class: bool,
    configured: bool,
) -> Result<String> {
    let mut names: Vec<_> = slugs
        .iter()
        .flat_map(|s| {
            [
                format!("{PLANS}{s}.plan"),
                format!("res/xml/exact_widget_{s}.xml"),
            ]
        })
        .collect();
    let mut dex: HashSet<_> = slugs.iter().map(|slug| format!("{CLASS}{slug}")).collect();
    if library {
        names.push(LIB.into());
        dex.insert(NATIVE.into());
    }
    if class {
        dex.insert(CONFIGURE.into());
    }
    let entries = names.iter().map(|name| (&**name, &[][..])).collect();
    let tools = MockTools::plain("a.b", false)
        .with_android_exports("Java_exact_android_WidgetNative_frame T 00001000 00000010\n");
    let mut json = serde_json::json!({"widgets": [{"kind": "a", "component": "Next", "props": "Card",
        "refresh": "next", "families": ["systemSmall"], "preview": {}}]});
    if configured {
        json["widgets"][0]["configuration"] = serde_json::json!({"title": "A", "parameters": [
            {"name": "unit", "type": "enum", "title": "Unit", "values": [{"value": "c", "title": "C"}]}]});
    }
    let manifest = contract::Manifest {
        json,
        id: "a.b".into(),
        name: "A".into(),
        declared: true,
    };
    check(
        &format!("{TREE}{receivers}"),
        &entries,
        &dex,
        Some(&manifest),
        &tools,
    )
}

#[test]
fn an_apk_has_the_receivers_of_app_json_and_their_parts() {
    assert_eq!(verify(&receiver("61"), &["61"], true).unwrap(), TREE);
    let another = "          E: receiver (line=9)\n            A: http://schemas.android.com/apk/res/android:name(0x01010003)=\"a.Other\"\n";
    let kept = verify(&(receiver("61") + another), &["61"], true).unwrap();
    assert_eq!(kept, format!("{TREE}{another}"));
    for (receivers, slugs, library, said) in [
        (receiver("61"), &["61"][..], false, "widgets need"),
        (receiver("61"), &[], true, "disagree"),
        (String::new(), &["61"], true, "disagree"),
        (
            receiver("61").replace("=false", "=true"),
            &["61"],
            true,
            "exported",
        ),
        (receiver("61").repeat(2), &["61"], true, "two receivers"),
        (receiver("62"), &["62"], true, "app.json declares"),
        (String::new(), &[], true, "violates P9"),
    ] {
        let refused = verify(&receivers, slugs, library).unwrap_err();
        assert!(refused.contains(said), "{refused}");
    }
    // A build can leave the widgets out.
    assert_eq!(verify("", &[], false).unwrap(), TREE);
}

#[test]
fn only_an_app_with_a_configuration_has_the_screen_of_its_choices() {
    let [with, without] = [receiver("61") + &screen(), receiver("61")];
    let slugs = &["61"][..];
    assert_eq!(
        verify_choices(&with, slugs, true, true, true).unwrap(),
        TREE
    );
    for (components, class, configured, said) in [
        (&with, true, false, "leaves it out"),
        (&without, false, true, "leaves it out"),
        (&without, true, true, "disagrees"),
        (&with, false, true, "disagrees"),
    ] {
        let refused = verify_choices(components, slugs, true, class, configured).unwrap_err();
        assert!(refused.contains(said), "{refused}");
    }
    let refused = verify_choices(&screen(), &[], false, true, false).unwrap_err();
    assert!(refused.contains("violates P9"), "{refused}");
}
