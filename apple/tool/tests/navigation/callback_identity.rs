use super::*;

pub(super) fn a_retired_list_report_leaves_the_screen_visible() -> Result<()> {
    prepare_native()?;
    let source = source_with(
        include_str!("../../../images/tests/scroll/app.contract"),
        "scroll-batch",
        "",
        false,
        false,
    );
    let mut device = Simulator::named(&format!("scroll-batch-{}", std::process::id()))?;
    let result = (|| -> Result<()> {
        for development in [true, false] {
            let product = build::build_app_from(
                Options {
                    simulator: true,
                    development,
                    reference: false,
                },
                "scroll-batch",
                &source,
            )?;
            for (batch, sent, edges) in [
                ("edges", 2, "First: 1 Second: 0"),
                ("queued", 1, "First: 0 Second: 0"),
            ] {
                let record = walk_capturing(
                    &mut device,
                    &product,
                    "/",
                    &[json!({"scroll-batch":batch})],
                    "",
                    |_| false,
                )?;
                let before = &record["walk"][0];
                let after = &record["walk"][1];
                assert_eq!(before["batchSent"], sent, "{before}");
                assert_eq!(before["batchRemaining"], 1, "{before}");
                assert!(shown_label(before, "First: 0 Second: 0"), "{before}");
                assert_eq!(after["refusal"], "", "{after}");
                assert!(shown_label(after, edges), "{after}");
                eprintln!("batch={batch}, development={development}: posted {sent}, {edges}, one list remains");
            }
        }
        Ok(())
    })();
    let deleted = device.delete();
    result?;
    deleted
}

pub(super) fn rebound_field_delivers_its_generation_in_release() -> Result<()> {
    prepare_native()?;
    let source = source_with(
        include_str!("field_generation.contract"),
        "field-generation",
        "",
        false,
        false,
    );
    let steps = [
        json!({"press":"Toggle editor"}),
        json!({"press":"Toggle editor"}),
        json!({"field-generation":"rebound"}),
    ];
    let mut device = Simulator::named(&format!("field-generation-{}", std::process::id()))?;
    let result = (|| -> Result<()> {
        for development in [false, true] {
            let product = build::build_app_from(
                Options {
                    simulator: true,
                    development,
                    reference: false,
                },
                "phase-field-generation",
                &source,
            )?;
            for seed in ["", "field-target-generation-zero"]
                .into_iter()
                .filter(|seed| development || seed.is_empty())
            {
                let record = walk_capturing(&mut device, &product, "/", &steps, seed, |_| false)?;
                let walk = record["walk"].as_array().unwrap();
                assert_eq!(walk[0]["editGeneration"], 1, "{record}");
                assert!(walk[1]["editGeneration"].is_null(), "{record}");
                let generation = walk[2]["editGeneration"]
                    .as_u64()
                    .expect("recreated field generation");
                assert!(
                    generation > 1,
                    "the edit must target a reused field: {record}"
                );
                let final_state = &walk[3];
                assert_eq!(final_state["editGeneration"], generation, "{record}");
                assert_eq!(final_state["refusal"], "", "{record}");
                let value = if seed.is_empty() { "rebound" } else { "ready" };
                assert_eq!(final_state["edit"]["text"], value, "{record}");
                assert!(
                    shown_label(final_state, &format!("Model: {value}")),
                    "{record}"
                );
                if development {
                    assert_eq!(final_state["work"]["field-edit-read"], 1, "{record}");
                    assert_eq!(final_state["work"]["input-turn"], 1, "{record}");
                    let turns = final_state["editTurns"].as_array().unwrap().as_slice();
                    if seed.is_empty() {
                        let [turn] = turns else {
                            panic!("expected one engine edit turn: {record}");
                        };
                        let shown = &turn["cause"]["Event"]["Shown"];
                        assert_eq!(shown["input"]["Text"]["text"], "rebound", "{turn}");
                        assert_eq!(shown["generation"], generation, "{turn}");
                        assert_eq!(turn["verdict"], "Accepted", "{turn}");
                        assert_eq!(turn["writes"].as_array().unwrap().len(), 1, "{turn}");
                    } else {
                        assert!(
                            turns.is_empty(),
                            "the stale edit appended a turn: {turns:?}"
                        );
                    }
                }
                eprintln!("rebound generation {generation}, development={development}, seed={seed:?}: {value}");
            }
        }
        Ok(())
    })();
    let deleted = device.delete();
    result?;
    deleted
}

pub(super) fn scroll_keeps_its_callback_identity() -> Result<()> {
    prepare_native()?;
    let mut device = Simulator::named(&format!("scroll-identity-{}", std::process::id()))?;
    let result = (|| -> Result<()> {
        for (development, images) in [(true, false), (false, false), (true, true), (false, true)] {
            let name = if images {
                "scroll-identity-image"
            } else {
                "scroll-identity-core"
            };
            let source = source_with(&rotation_source(64, images), name, "", false, false);
            let product = build::build_app_from(
                Options {
                    simulator: true,
                    development,
                    reference: false,
                },
                name,
                &source,
            )?;
            for (change, seed) in [
                ("publish", ""),
                ("retired", ""),
                ("replace", ""),
                ("in-flight", ""),
                ("publish", "scroll-restamps-target"),
                ("retired", "scroll-restamps-target"),
                ("replace", "scroll-ignores-replaced-view"),
                ("in-flight", "rotation-cancels-scroll-observer"),
                ("in-flight", "reports-reset-offset"),
            ] {
                if (!development && !seed.is_empty()) || (images && change == "replace") {
                    continue;
                }
                let steps = [json!({"scroll-identity":change})];
                let record = walk_capturing(&mut device, &product, "/", &steps, seed, |_| false)?;
                let before = &record["walk"][0];
                let after = &record["walk"][1];
                assert_eq!(after["refusal"], "", "{record}");
                assert_eq!(before["retainedReports"], 0, "{record}");
                let accepted = if change == "replace" {
                    before["identitySent"] == 0 && shown_label(after, "Edges: 0")
                } else {
                    let retired = change == "retired";
                    assert_eq!(before["pendingAck"], true, "{record}");
                    assert_eq!(before["afterAck"] == true, retired, "{record}");
                    if change == "in-flight" {
                        assert_eq!(
                            before["scrollRevision"], before["laterRevision"],
                            "{record}"
                        );
                    } else {
                        assert!(
                            before["laterRevision"].as_u64() > before["scrollRevision"].as_u64(),
                            "{before}"
                        );
                    }
                    let matches_report = |turn: &Value| {
                        let target = &turn["cause"]["Event"]["Observed"]["record"];
                        target["revision"] == before["scrollRevision"]
                            && target["session"] == before["scrollSession"]
                            && target["node"] == before["scrollNode"]
                            && target["node_generation"] == before["scrollGeneration"]
                            && turn["verdict"] == if retired { "Dropped" } else { "Accepted" }
                            && turn["writes"]
                                .as_array()
                                .is_some_and(|writes| writes.len() == usize::from(!retired))
                    };
                    match seed {
                        "rotation-cancels-scroll-observer" => {
                            assert_eq!(before["identitySent"], 0, "{record}");
                            assert!(shown_label(after, "Edges: 0"), "{record}");
                        }
                        "reports-reset-offset" => assert_eq!(before["identitySent"], 2, "{record}"),
                        _ => {}
                    }
                    before["identitySent"] == 1
                        && (!development
                            || before["identityTurns"].as_array().is_some_and(
                                |turns| matches!(turns.as_slice(), [turn] if matches_report(turn)),
                            ))
                        && shown_label(after, if retired { "Edges: 0" } else { "Edges: 1" })
                };
                eprintln!("{change}, image={images}, development={development}, seed={seed:?}: {} reports, callback revision {}, later revision {}", before["identitySent"], before["scrollRevision"], before["laterRevision"]);
                assert_eq!(accepted, seed.is_empty(), "{record}");
            }
        }
        Ok(())
    })();
    let deleted = device.delete();
    result?;
    deleted
}
