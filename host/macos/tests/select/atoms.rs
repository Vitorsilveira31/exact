use super::*;

#[test]
fn only_a_plan_with_atom_faces_links_its_pills() {
    let config = MacosAppConfig::defaults_for("Atoms");
    let parts = [
        include_str!("../../../../apple/fonts/AtomPill.swift"),
        include_str!("../../../../apple/fonts/FieldAtoms.swift"),
        include_str!("../../../../apple/fonts/AtomPress.swift"),
        include_str!("../../swift/AtomPress.swift"),
        include_str!("../../swift/AtomFieldPress.swift"),
    ];
    let text = "text \"[Sam](who:1)\"";
    let field = "textarea aria-label=\"To\" value=\"Hi\"";
    let faces = "atoms=\"who\" atomFaces=[]";
    let pressed = &format!("{faces} atompress=pressed");
    for (tag, atoms, linked) in [
        (text, "", [false; 5]),
        (text, faces, [true, false, false, false, false]),
        (text, pressed, [true, false, true, true, false]),
        (field, "", [false; 5]),
        (field, faces, [true, true, false, false, false]),
        (field, pressed, [true; 5]),
    ] {
        let source = format!(
            "atom who link=\"who:\"\ncomponent App:\n  state said = \"\"\n  action pressed(e: AtomEvent):\n    said = e.href\n  view:\n    column:\n      text said\n      {tag} markup=\"markdown\" {atoms}\n"
        );
        let plan = contract::compile(&source).unwrap();
        for release in [false, true] {
            let (_, links) = emit_links(&select_for_plan(&plan, &config, release));
            assert_eq!(parts.map(|part| links.contains(part)), linked, "{source}");
            if linked[2] {
                let posts = "  postAppNativeEventWithRequest(session, target, kind, 0, value";
                assert!(links.contains(posts), "a press is dropped: {source}");
            }
            assert_eq!(
                links.contains("applyAtoms(snapshot)"),
                linked[1],
                "{source}"
            );
        }
    }
}
