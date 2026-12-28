//! A private provider for the pictures of a share. A text or a URL needs no provider.

use exact_module_schema::android::Component;
use exact_plan::Plan;

pub(super) const ID: &str = "@exact/share";
pub(super) const PROVIDER: &str = include_str!("SharedPngs.kt");

pub(crate) fn used(plan: &Plan) -> bool {
    exact_core_plan::share_required(plan)
        && plan.actions.iter().any(|action| {
            let ops: Vec<_> = exact_plan::bytecode::instructions_of(plan.code_at(action.body))
                .flatten()
                .collect();
            exact_plan_analysis::arguments::shares_files(plan, &ops, "android")
        })
}

pub(crate) const CLASS: &str = "exact.modules.exact_share.SharedPngs";

pub(super) fn provider() -> Component {
    let attributes = [
        ("authorities", "${applicationId}.exact-share"),
        ("exported", "false"),
        ("grantUriPermissions", "true"),
    ];
    Component {
        element: "provider".into(),
        name: CLASS.into(),
        attributes: attributes.map(|(k, v)| (k.into(), v.into())).into(),
        metadata: Default::default(),
        properties: Default::default(),
        filters: vec![],
    }
}

#[test]
fn a_geometry_read_before_html_does_not_add_the_picture_provider() {
    for (call, expected) in [
        (r#"share(text="Notes", html=body)"#, false),
        (r##"share(text="Notes", files=["#card"], html=body)"##, true),
    ] {
        let plan = contract::compile(&format!(
            r#"component App:
  action send:
    let box = frame("card")
    let body = box.width > 0 ? "<b>Notes</b>" : "Notes"
    {call}
  view:
    button "Share" id="card" press=send
"#
        ))
        .unwrap();
        assert_eq!(used(&plan), expected, "{call}");
    }
}

#[test]
fn a_web_only_file_share_does_not_link_the_picture_provider() {
    let plan = contract::compile(
        r##"type Page = { canShareFiles: bool }
component App:
  resource page = exactPage() as shape Page
  action send:
    if page.canShareFiles:
      share(files=["app:/data/notes.txt"])
    else:
      share(text="Notes")
  view:
    button "Share" press=send
"##,
    )
    .unwrap();
    assert!(!used(&plan));
}
