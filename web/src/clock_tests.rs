use super::*;
#[test]
fn seeded_interval_hook_refuses_missing_and_duplicate_firing() {
    let source = include_str!("clock.js");
    let anchor = "t.at=Infinity;turn(t.f);";
    assert!(interval(source).is_ok());
    for replacement in [String::new(), anchor.repeat(2)] {
        assert!(interval(&source.replace(anchor, &replacement)).is_err());
    }
}
#[test]
fn seeded_clock_hooks_refuse_missing_and_duplicate_anchors() {
    let plan = contract::compile_path(
        std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
            .ancestors()
            .find(|p| p.join("apps/web-fixture/clock/app.contract").is_file())
            .expect("the repository's clock fixture")
            .join("apps/web-fixture/clock/app.contract")
            .as_path(),
    )
    .unwrap();
    let plan = crate::plan::Plan::new(&plan);
    let runtime = include_str!("mutation.js");
    assert!(wire(&plan, runtime.into(), true, false, false).is_ok());
    for &anchor in if plan.facts.cold_region.is_some() {
        &HOOKS[1..]
    } else {
        &HOOKS[..]
    } {
        for changed in [
            runtime.replace(anchor, ""),
            runtime.replace(anchor, &anchor.repeat(2)),
        ] {
            let error = wire(&plan, changed, true, false, false).unwrap_err();
            assert!(error.contains(anchor), "{error}");
            assert!(error.contains("exactly one"), "{error}");
        }
    }
}
