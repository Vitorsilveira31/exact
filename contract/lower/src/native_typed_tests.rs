use super::{fits, names_case};
use contract_types::native_view::receives;
use contract_types::Ty;

#[test]
fn a_declared_type_admits_its_own_values() {
    let marker = Ty::Record("MapMarker".into());
    let markers = Ty::List(Box::new(marker.clone()));
    assert!(fits("option<MapMarker[]>", &markers));
    assert!(fits("MapMarker[]", &markers));
    assert!(fits("option<number>", &Ty::Option(Box::new(Ty::Number))));
    assert!(fits("handle<track>", &Ty::String));
    assert!(!fits("MapMarker[]", &marker));
    assert!(!fits("number", &Ty::String));
    assert!(!fits("Other[]", &markers));
}

#[test]
fn a_string_literal_admits_an_enum_only_by_one_of_its_cases() {
    let kinds = "option<enum<plain|buy|order>>";
    assert!(!fits(kinds, &Ty::String));
    assert!(names_case(kinds, "order"));
    assert!(names_case("enum<plain|buy>", "plain"));
    assert!(!names_case(kinds, "rent"));
    assert!(!names_case("string", "order"));
}

/// A prop takes an enum whose every case it declares; an action
/// parameter takes an event's enum when it holds every case the event
/// carries. Both hold under `option` and `list`.
#[test]
fn an_enum_agrees_with_a_declaration_by_its_cases() {
    let cases = |cs: &[&str]| Ty::Enum(cs.iter().map(|c| c.to_string()).collect());
    let plain_buy = cases(&["plain", "buy"]);
    let rent = cases(&["rent"]);
    let rent_order = cases(&["rent", "order"]);
    let wrap = |t: &Ty| {
        [
            (t.clone(), "enum<rent|order>"),
            (Ty::Option(Box::new(t.clone())), "option<enum<rent|order>>"),
            (Ty::List(Box::new(t.clone())), "enum<rent|order>[]"),
        ]
    };
    for (t, decl) in wrap(&plain_buy) {
        assert!(!fits(decl, &t), "{t} given as {decl}");
        assert!(!receives(&t, decl), "{decl} received as {t}");
    }
    for (t, decl) in wrap(&rent) {
        assert!(fits(decl, &t), "{t} given as {decl}");
        assert!(!receives(&t, decl), "{decl} received as {t}");
    }
    for (t, decl) in wrap(&cases(&["rent", "order", "late"])) {
        assert!(!fits(decl, &t), "{t} given as {decl}");
        assert!(receives(&t, decl), "{decl} received as {t}");
    }
    assert!(fits("enum<order|rent>", &rent_order));
    assert!(receives(&rent_order, "enum<order|rent>"));
    // A string prop takes any enum; an enum parameter takes no string.
    assert!(fits("string", &plain_buy));
    assert!(!receives(&plain_buy, "string"));
}
