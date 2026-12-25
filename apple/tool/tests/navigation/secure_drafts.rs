use super::*;

pub(super) fn change_draft_after_assignment(
    device: &mut Simulator,
    product: &Product,
    development: bool,
    drop_capture: bool,
) -> Result<()> {
    const MARKED: &str = "marked-change-7c9f";
    const FINAL: &str = "marked-change-7c9fx";
    let mut steps = vec![
        json!({"focus":"Edit"}),
        json!({"compose-undelivered":MARKED, "deliver-marked":"yes", "field-turns":"yes"}),
        json!({"press":"Assign"}),
        json!({"press":"Reveal"}),
    ];
    if drop_capture {
        steps.push(json!({"drop-composition-capture":"yes"}));
    }
    steps.extend([
        json!({"compose-undelivered":FINAL, "deliver-marked":"yes", "field-turns":"yes"}),
        json!({"focus":"Other", "field-turns":"yes"}),
    ]);
    let record = walk_capturing(device, product, "/", &steps, "", |_| false)?;
    let states = record["walk"].as_array().unwrap();
    let candidate = &states[states.len() - 2];
    let completed = states.last().unwrap();
    if states[2]["edit"]["secure"] != true
        || states[2]["edit"]["marked"] != true
        || states[3]["edit"]["marked"] != true
        || states[3]["edit"]["text"] != MARKED
        || !shown_label(&states[3], "Model: Assigned (0)")
        || states[4]["edit"]["secure"] != false
        || states[4]["edit"]["focused"] != true
        || states[4]["editNode"] != states[2]["editNode"]
        || states[4]["editGeneration"] != states[2]["editGeneration"]
        || candidate["edit"]["text"] != FINAL
        || !shown_label(candidate, "Model: Assigned (0)")
        || !shown_label(completed, &format!("Model: {FINAL} (1)"))
    {
        return Err(
            format!("assignment and Reveal must hold the candidate until blur: {record}").into(),
        );
    }
    if development {
        assert!(!candidate["fieldTurns"]
            .as_array()
            .unwrap()
            .iter()
            .any(is_text_turn));
        let turns: Vec<_> = completed["fieldTurns"]
            .as_array()
            .unwrap()
            .iter()
            .filter(|turn| is_text_turn(turn))
            .collect();
        let [turn] = turns.as_slice() else {
            return Err(format!("blur must accept one text turn, got {}", turns.len()).into());
        };
        assert_eq!(turn["verdict"], "Accepted");
        for part in ["cause", "writes"] {
            if contains_text(&turn[part], MARKED) {
                return Err(format!("completion {part} disclosed: {}", turn[part]).into());
            }
        }
    }
    eprintln!("development={development}, change-only assignment: one text edit on blur");
    Ok(())
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub(super) enum CompositionCase {
    Reveal,
    RepeatSecure,
    Assignment,
}

pub(super) fn private_composition(
    device: &mut Simulator,
    product: &Product,
    development: bool,
    case: CompositionCase,
    drop_capture: bool,
) -> Result<()> {
    const MARKED: &str = "marked-input-7c9f";
    let repeat_secure = case == CompositionCase::RepeatSecure;
    let assignment = case == CompositionCase::Assignment;
    let final_text = if assignment {
        "marked-input-7c9fx"
    } else {
        "marked-input-7c9f-committed"
    };
    let mut steps = vec![json!({"focus":"Edit"})];
    if repeat_secure {
        steps.push(json!({"press":"Reveal"}));
    }
    steps.push(json!({"compose-undelivered":MARKED, "deliver-marked":"yes", "field-turns":"yes"}));
    let initially_marked = steps.len();
    if repeat_secure {
        steps.extend([
            json!({"press":"Hide"}),
            json!({"compose-undelivered":MARKED, "deliver-marked":"yes", "field-turns":"yes"}),
        ]);
    }
    let securely_marked = steps.len();
    if assignment {
        steps.push(json!({"press":"Assign"}));
    }
    let before_reveal = steps.len();
    steps.extend([
        json!({"press":"Reveal"}),
        json!({"compose-undelivered":final_text}),
        json!({"commit-marked":"yes", "field-turns":"yes"}),
    ]);
    if drop_capture {
        let clear = if assignment {
            before_reveal
        } else {
            steps.len() - 1
        };
        steps[clear]["drop-composition-capture"] = json!("yes");
    }
    let record = walk_capturing(device, product, "/", &steps, "", |_| false)?;
    let states = record["walk"].as_array().unwrap();
    let completed = states.last().unwrap();
    if states[initially_marked]["edit"]["secure"] != !repeat_secure
        || states[initially_marked]["edit"]["marked"] != true
        || !shown_label(&states[initially_marked], &format!("Model: {MARKED} (1)"))
        || states[securely_marked]["edit"]["secure"] != true
        || states[securely_marked]["edit"]["marked"] != true
        || states[securely_marked]["edit"]["text"] != MARKED
        || states[before_reveal]["edit"]["marked"] != true
        || states[before_reveal]["edit"]["text"] != MARKED
        || states[before_reveal + 1]["edit"]["secure"] != false
        || states[before_reveal + 1]["editNode"] != states[initially_marked]["editNode"]
        || states[before_reveal + 1]["editGeneration"] != states[initially_marked]["editGeneration"]
        || !shown_label(
            &states[before_reveal + 2],
            &if assignment {
                "Model: Assigned (1)".into()
            } else {
                format!("Model: {MARKED} (1)")
            },
        )
        || states[states.len() - 2]["committedBuffer"] != final_text
        || completed["edit"]["marked"] != false
        || !shown_label(completed, &format!("Model: {final_text} (2)"))
    {
        return Err(format!(
            "composition must deliver one marked input and a different completion: {record}"
        )
        .into());
    }
    if development {
        let turns = completed["fieldTurns"].as_array().unwrap();
        let edits: Vec<_> = turns.iter().filter(|turn| is_text_turn(turn)).collect();
        let [marked, completion] = edits.as_slice() else {
            return Err(format!("composition expected two text turns, got {}", edits.len()).into());
        };
        for (turn, when) in [(marked, "marked"), (completion, "composition")] {
            assert_eq!(turn["verdict"], "Accepted");
            for part in ["cause", "writes"] {
                let visible = repeat_secure && when == "marked";
                if contains_text(&turn[part], MARKED) != visible {
                    let observation = if visible { "missing" } else { "disclosed" };
                    return Err(format!("{when} {part} {observation}").into());
                }
            }
        }
    }
    eprintln!("development={development} composition {case:?}: marked input and changed completion accepted");
    Ok(())
}

pub(super) fn is_text_turn(row: &Value) -> bool {
    let event = &row["cause"]["Event"];
    event.get("Text").is_some() || event["Shown"]["input"].get("Text").is_some()
}

pub(super) fn contains_text(part: &Value, sample: &str) -> bool {
    let text = part.to_string();
    let octets = sample
        .as_bytes()
        .iter()
        .map(u8::to_string)
        .collect::<Vec<_>>()
        .join(",");
    text.contains(sample) || text.contains(&octets)
}

#[derive(Clone, Copy, PartialEq, Eq)]
pub(super) enum DraftSeed {
    None,
    DropCapture,
    OmitReturnSettlement,
}

pub(super) fn reveal_draft(
    device: &mut Simulator,
    product: &Product,
    development: bool,
    settle: &str,
    captured_secure: bool,
    seed: DraftSeed,
) -> Result<()> {
    const HELD: &str = "held-input-7c9f";
    const EXTENDED: &str = "held-input-7c9f-continued";
    const FRESH: &str = "fresh-input-04ea";
    let focus = json!({"focus":"Edit"});
    let reveal = json!({"press":"Reveal", "field-turns":"yes"});
    let blur = json!({"focus":"Other", "field-turns":"yes"});
    let mut steps = vec![focus.clone()];
    if settle == "ordinary" {
        steps.push(reveal.clone());
    } else if settle == "marked" {
        steps
            .push(json!({"compose-undelivered":HELD, "deliver-marked":"yes", "field-turns":"yes"}));
        steps.push(reveal.clone());
        steps.push(json!({"commit-marked":"yes"}));
    } else {
        steps.push(json!({"edit":HELD}));
        steps.push(reveal);
        if settle == "blur" {
            steps.push(json!({"edit":EXTENDED}));
        }
    }
    let expected = match settle {
        "return" => {
            let mut done = json!({"keyboard-return":"Edit", "field-turns":"yes"});
            if seed == DraftSeed::OmitReturnSettlement {
                done["omit-return-settlement"] = json!("yes");
            }
            steps.push(done);
            steps.push(blur.clone());
            format!("Model: {HELD} (1)")
        }
        "cancel" => {
            steps.push(json!({"press":"Toggle enabled"}));
            steps.push(blur.clone());
            steps.push(json!({"press":"Toggle enabled", "field-turns":"yes"}));
            "Model: Initial (0)".into()
        }
        "assign" => {
            steps.push(json!({"press":"Assign"}));
            steps.push(blur.clone());
            "Model: Assigned (0)".into()
        }
        "retire" => {
            steps.push(json!({"press":"Mount"}));
            steps.push(json!({"press":"Mount", "field-turns":"yes"}));
            "Model: Initial (0)".into()
        }
        "ordinary" => "Model: Initial (0)".into(),
        _ => {
            let mut finish = blur.clone();
            if seed == DraftSeed::DropCapture {
                finish["drop-draft-capture"] = json!("yes");
            }
            steps.push(finish);
            let value = if settle == "blur" { EXTENDED } else { HELD };
            format!("Model: {value} (1)")
        }
    };
    let settled = steps.len();
    steps.extend([focus, json!({"edit":FRESH}), blur.clone()]);
    steps.extend([
        json!({"focus":"Plain"}),
        json!({"editor":"Plain", "edit":"always-ordinary-9afa"}),
        blur,
    ]);
    let record = walk_capturing(device, product, "/", &steps, "", |_| false)?;
    let states = record["walk"].as_array().unwrap();
    let check = |holds, message: &str| -> Result<()> {
        if holds {
            Ok(())
        } else {
            Err(message.to_owned().into())
        }
    };
    let reveal_at = if settle == "ordinary" { 2 } else { 3 };
    check(states[1]["edit"]["secure"] == true, "capture starts secure")?;
    check(
        states[reveal_at]["edit"]["secure"] == false
            && states[reveal_at]["edit"]["focused"] == true
            && states[reveal_at]["editNode"] == states[1]["editNode"]
            && states[reveal_at]["editGeneration"] == states[1]["editGeneration"],
        "Reveal preserves the focused editor",
    )?;
    if settle == "marked" {
        check(
            states[2]["edit"]["marked"] == true && states[2]["edit"]["secure"] == true,
            "UIKit held marked text",
        )?;
        if development {
            check(
                !states[2]["fieldTurns"]
                    .as_array()
                    .unwrap()
                    .iter()
                    .any(is_text_turn),
                "change-only composition waits for settlement",
            )?;
        }
    }
    if settle == "return" {
        check(
            shown_label(&states[settled - 1], &expected),
            "Return must save the held text immediately",
        )?;
        check(
            shown_label(&states[settled - 1], "Returns: 1")
                && shown_label(&states[settled], "Returns: 1"),
            "Return must run its submit action exactly once",
        )?;
        if development {
            for state in &states[settled - 1..=settled] {
                let edits: Vec<_> = state["fieldTurns"]
                    .as_array()
                    .unwrap()
                    .iter()
                    .filter(|turn| is_text_turn(turn))
                    .collect();
                check(
                    edits.len() == 1 && edits[0]["verdict"] == "Accepted",
                    "Return accepts one edit and blur adds none",
                )?;
            }
        }
    }
    check(shown_label(&states[settled], &expected), "held settlement")?;
    let changes = if captured_secure { 3 } else { 2 };
    check(
        shown_label(
            &states[settled + 3],
            &format!("Model: {FRESH} ({})", changes - 1),
        ),
        "fresh settlement",
    )?;
    let last = states.last().unwrap();
    check(
        shown_label(last, &format!("Model: always-ordinary-9afa ({changes})")),
        "ordinary field settlement",
    )?;
    if development {
        let rows = last["fieldTurns"].as_array().unwrap();
        let text_turns: Vec<_> = rows.iter().filter(|row| is_text_turn(row)).collect();
        check(
            text_turns.len() == changes,
            "exactly one turn for each settled edit",
        )?;
        for (index, turn) in text_turns.into_iter().enumerate() {
            check(turn["verdict"] == "Accepted", "accepted edit")?;
            let sample = match index {
                0 if captured_secure && settle == "blur" => EXTENDED,
                0 if captured_secure => HELD,
                _ if index + 1 == changes => "always-ordinary-9afa",
                _ => FRESH,
            };
            let ordinary = index != 0 || !captured_secure;
            for part in ["cause", "writes"] {
                let matches_policy = contains_text(&turn[part], sample) == ordinary;
                let original_is_private = settle == "ordinary" || !contains_text(&turn[part], HELD);
                if !matches_policy || !original_is_private {
                    eprintln!(
                        "{settle} edit {}: {part} {}, accepted cause {}",
                        index + 1,
                        turn[part],
                        turn["cause"]
                    );
                    return Err(format!("capture policy in turn {part}").into());
                }
            }
            if settle == "marked" && index == 0 {
                eprintln!("change-only marked settlement cause: {}", turn["cause"]);
            }
        }
    }
    eprintln!("development={development}, {settle}: {changes} accepted text edits");
    Ok(())
}

pub(super) fn ordinary_draft_return(
    device: &mut Simulator,
    product: &Product,
    development: bool,
    live_trait_only: bool,
    resample: bool,
) -> Result<()> {
    const DRAFT: &str = "ordinary-return-80ea";
    let make_secure = if live_trait_only {
        json!({"secure-editor-trait":"yes", "field-turns":"yes"})
    } else {
        json!({"press":"Hide", "field-turns":"yes"})
    };
    let mut done = json!({"keyboard-return":"Edit", "field-turns":"yes"});
    if resample {
        done["resample-held-capture"] = json!("yes");
    }
    let steps = [
        json!({"focus":"Edit"}),
        json!({"press":"Reveal"}),
        json!({"edit":DRAFT}),
        make_secure,
        done,
        json!({"focus":"Other", "field-turns":"yes"}),
    ];
    let record = walk_capturing(device, product, "/", &steps, "", |_| false)?;
    let states = record["walk"].as_array().unwrap();
    assert_eq!(states[3]["edit"]["secure"], false);
    assert_eq!(states[4]["edit"]["secure"], true);
    assert_eq!(states[4]["edit"]["text"], DRAFT);
    assert_eq!(states[4]["editGeneration"], states[3]["editGeneration"]);
    assert!(shown_label(&states[4], "Model: Initial (0)"));
    for state in &states[5..] {
        assert!(shown_label(state, &format!("Model: {DRAFT} (1)")));
        assert!(shown_label(state, "Returns: 1"));
    }
    if development {
        assert!(!states[4]["fieldTurns"]
            .as_array()
            .unwrap()
            .iter()
            .any(is_text_turn));
        for state in &states[5..] {
            let edits: Vec<_> = state["fieldTurns"]
                .as_array()
                .unwrap()
                .iter()
                .filter(|turn| is_text_turn(turn))
                .collect();
            let [turn] = edits.as_slice() else {
                return Err("ordinary Return must accept one edit".into());
            };
            assert_eq!(turn["verdict"], "Accepted");
            for part in ["cause", "writes"] {
                if contains_text(&turn[part], DRAFT) != live_trait_only {
                    return Err(format!("ordinary Return capture policy in {part}").into());
                }
            }
        }
    }
    eprintln!("development={development} liveTraitOnly={live_trait_only}: ordinary draft returned once, with no change on blur");
    Ok(())
}
