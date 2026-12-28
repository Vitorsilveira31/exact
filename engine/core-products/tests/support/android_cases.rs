//! Apps with a property that only the Android host reads.

pub fn products() -> [(&'static str, exact_plan::Plan); 3] {
    let input = r#"input bind=draft aria-label="Address" -exact-text-axis="vertical" field-sizing="content""#;
    [
        ("vertical", String::new(), input.to_owned()),
        (
            "vertical-branch",
            "  state open = true\n  action toggle:\n    open = !open\n".into(),
            format!("button \"Toggle\" press=toggle\n      if open:\n        {input}"),
        ),
        (
            "window-requests",
            String::new(),
            r#"column screencapture="none" screenbrightness=1"#.to_owned(),
        ),
    ]
    .map(|(name, state, body)| {
        let source = format!(
            "component App:\n  state draft = \"\"\n{state}  view:\n    column:\n      {body}\n"
        );
        let plan = contract::compile(&source).unwrap_or_else(|e| panic!("{source}: {e}"));
        (name, plan)
    })
}
