use super::*;

#[test]
fn interestfor_names_the_hint_mounted_in_each_row_and_leaves_press_alone() {
    let path = std::path::Path::new("interest.contract");
    let mut compiler = contract::CompileSession::new();
    compiler.set_contract_overlay(path, include_str!("interest.contract").to_owned());
    let contract::PortCompiled::Ordinary(plan, _) = compiler
        .check_target(path, Some("android"), &mut Default::default())
        .unwrap()
    else {
        panic!("expected app")
    };
    let viewport = Viewport {
        width: 390.,
        height: 844.,
        font: 16.,
    };
    let mut session = Session::boot(
        &plan.encode(),
        1,
        viewport,
        SafeAreaInsets::default(),
        FixedMeasure,
    )
    .unwrap();
    let mut mirror = wire::Mirror::default();
    mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    for (i, label) in ["Draft", "Report"].into_iter().enumerate() {
        let id = mirror.by_test_id(label).unwrap();
        let button = &mirror.nodes[&id];
        let words = format!("Save {label}");
        assert_eq!(button.description, words);
        assert_eq!(mirror.nodes[&button.interest].text, words);
        assert!(session.press(mirror.revision, id, button.generation, i as u64 + 1));
        mirror.apply(&session.take_and_acknowledge_delta().unwrap());
        assert_eq!(
            mirror.nodes[&mirror.by_test_id("count").unwrap()].text,
            format!("Saved {}", i + 1)
        );
    }
}
