use super::*;

#[test]
fn sdui_selection_is_false_for_hello_and_notes_and_true_for_assistant() {
    let hello = contract::compile_path(&root().join("apps/hello/app.contract")).unwrap();
    assert!(
        !crate::selection::sdui(&hello),
        "P9: hello must not select SDUI"
    );

    let notes = contract::compile_path(&root().join("apps/notes/app.contract")).unwrap();
    assert!(
        !crate::selection::sdui(&notes),
        "P9: notes app without SDUI must not select SDUI"
    );

    let assistant = contract::compile_path(&root().join("apps/notes/assistant.contract")).unwrap();
    assert!(
        crate::selection::sdui(&assistant),
        "apps/notes/assistant.contract must select opt-in Apple SDUI bridge"
    );
}

#[test]
fn seeded_sdui_selection_and_bridge_assets_match_contract_surfaces() {
    let widget_only = contract::compile("component App\n  view\n    widget-surface\n").unwrap();
    assert!(crate::selection::sdui(&widget_only));

    let plain = contract::compile("component App\n  view\n    text \"plain\"\n").unwrap();
    assert!(!crate::selection::sdui(&plain));

    let include_line = bridge_include(&root());
    assert!(include_line.starts_with("#include \""));
    assert!(include_line.contains("sdui/include/exact_sdui.h"));
    assert!(root().join("sdui/include/exact_sdui.h").is_file());
    assert!(swift_source(&root()).is_file());
    assert!(tree_view_swift_source(&root()).is_file());
}
