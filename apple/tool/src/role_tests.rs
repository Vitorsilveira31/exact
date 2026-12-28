use super::*;

#[test]
fn search_and_widget_roles_pass_without_landmarks() {
    for role in ["dialog", "grid", "listbox", "log", "search", "searchbox"] {
        let element = if role == "searchbox" {
            "input role=\"searchbox\" aria-label=\"Find\"".into()
        } else {
            let item = if role == "listbox" {
                "role=\"option\" aria-selected=true"
            } else {
                ""
            };
            format!("column role=\"{role}\" aria-label=\"Find\":\n        row {item}:\n          text \"Body\"")
        };
        let (dir, plan) = compile_ios_plan(&format!(
            "component App:\n  view:\n    main:\n      {element}\n"
        ));
        admit_ios_plan(&plan, dir.path(), false).unwrap_or_else(|e| panic!("{role}: {e:?}"));
        assert!(crate::selection::accessibility(&plan), "{role}");
        assert!(!crate::selection::landmarks(&plan), "{role}");
    }
    let (_, native_dialog) = compile_ios_plan(
        "component App:\n  action open:\n    showModal(\"find\")\n  view:\n    main:\n      button \"Find\" press=open\n      dialog id=\"find\" aria-label=\"Find\":\n        text \"Body\"\n",
    );
    assert!(!crate::selection::accessibility(&native_dialog));
}
