use super::*;

#[test]
fn an_inert_check_stops_at_a_modal_dialog() {
    let script =
        "if(!a.b.closest('[inert]')&&!n.closest(\"[hidden],[inert]\")&&n.closest('[id]'))go();";
    assert_eq!(Inert::Ancestors.guard(script), script);
    assert_eq!(
        Inert::Modal(None).guard(script),
        "if(!a.b.closest('[inert],dialog:modal')?.matches('[inert]')\
         &&!(n.closest('[hidden]')||n.closest('[inert],dialog:modal')?.matches('[inert]'))\
         &&n.closest('[id]'))go();"
    );
}

#[test]
fn a_page_pays_for_the_modal_check_only_with_a_dialog_in_an_inert_part() {
    let page = |view: &str, hosted: bool| {
        let source = format!("component App\n  view\n{view}");
        let plan = contract::compile(&source).unwrap();
        let mut plan = Plan::new(&plan);
        plan.facts.route_options.hosted = hosted;
        Inert::for_plan(&plan)
    };
    let inert = |children: &str, hosted| page(&format!("    column\n{children}"), hosted);
    let dialog = "      dialog id=\"d\" aria-label=\"D\"\n        text \"D\"\n";
    let locked = "      column inert=true\n        text \"Page\"\n";
    assert_eq!(inert(dialog, false), Inert::Ancestors);
    assert_eq!(inert(&format!("{locked}{dialog}"), false), Inert::Ancestors);
    let within =
        "      column inert=true\n        dialog id=\"d\" aria-label=\"D\"\n          text \"D\"\n";
    assert_eq!(inert(within, false), Inert::Modal(None));
    // The page around a fragment can be inert.
    let root = "    dialog aria-label=\"D\"\n      text \"D\"\n";
    assert_eq!(page(root, false), Inert::Ancestors);
    assert_eq!(page(root, true), Inert::Modal(None));
    assert_eq!(inert(dialog, true), Inert::Modal(None));
    assert_eq!(inert(locked, true), Inert::Ancestors);
}
