//! Fills to the right and downwards, and the running totals they extend.
use super::*;

#[test]
fn hourly_seeded_fill_right_shifts_columns_then_fills_down_from_the_applied_formula() {
    let original = "5\t10\t20\t30\n7\t=SUM($A$1:a$1)+$A2\t\t\n8\tA1\t\t\n9\t=Z1\t\t";
    let (mut app, rx) = open_with_wake(original);
    let shift = Held {
        shift: true,
        ..Held::default()
    };
    let ctrl = Held {
        control: true,
        ..Held::default()
    };
    click(&mut app, "D4");
    for key in ["ArrowLeft", "ArrowLeft", "ArrowUp", "ArrowUp"] {
        app.dispatch(Input::Stroke(key, shift, false), |f, _| Ok(f))
            .unwrap();
    }
    assert_eq!(app.host.text("range").as_deref(), Some("B2:D4"));
    app.dispatch(Input::Stroke("r", ctrl, true), |f, _| Ok(f))
        .unwrap();
    assert_eq!(app.host.title(), Some("Sheet"));
    app.dispatch(Input::Stroke("r", ctrl, false), |f, _| Ok(f))
        .unwrap();
    settle(&mut app, &rx);
    assert_eq!(app.host.text("value-D2").as_deref(), Some("42"));
    assert_eq!(app.host.text("value-D3").as_deref(), Some("A1"));
    assert_eq!(app.host.text("value-D4").as_deref(), Some("#REF!"));
    let filled = export(&mut app);
    assert!(filled.contains("\t=SUM($A$1:c$1)+$A2\n"));
    assert!(filled.ends_with("\t=Z1\t=AA1\t=AB1"));
    click(&mut app, "fill-right");
    settle(&mut app, &rx);
    click(&mut app, "undo");
    settle(&mut app, &rx);
    assert_eq!(export(&mut app), original);
    click(&mut app, "redo");
    settle(&mut app, &rx);
    assert_eq!(export(&mut app), filled);
    click(&mut app, "D2");
    app.dispatch(Input::Stroke("ArrowDown", shift, false), |f, _| Ok(f))
        .unwrap();
    click(&mut app, "fill-down");
    settle(&mut app, &rx);
    assert_eq!(app.host.text("value-D3").as_deref(), Some("43"));
    assert_eq!(
        open(&export(&mut app)).host.text("value-D3").as_deref(),
        Some("43")
    );
}

#[test]
fn hourly_seeded_fill_right_checks_reference_growth_before_changing_a_whole_row() {
    let data = format!(
        "{}\n=A1*$A$1\t",
        (1..=26)
            .map(|i| i.to_string())
            .collect::<Vec<_>>()
            .join("\t")
    );
    let (mut app, rx) = open_with_wake(&data);
    click(&mut app, "row-2");
    click(&mut app, "fill-right");
    settle(&mut app, &rx);
    assert!(export(&mut app).ends_with("\t=Z1*$A$1"));

    let data = format!("={}Z1\t{}", " ".repeat(253), "2\t".repeat(24));
    let mut app = open(&data);
    click(&mut app, "row-1");
    assert_eq!(app.host.text("range").as_deref(), Some("A1:Z1"));
    assert!(app.host.find("fill-limit").is_some());
    click(&mut app, "fill-right");
    assert_eq!(app.host.title(), Some("Sheet"));
    assert_eq!(app.host.unanswered(), 0);
}

#[test]
fn hourly_seeded_fill_down_moves_only_relative_rows_and_undoes_the_rectangle() {
    let original = "5\t\t\t\n2\t=SUM($A$2:a2)\t=$A2*A$1\tA2\n7\t99\t\told\n3\t\t\t";
    let (mut app, rx) = open_with_wake(original);
    let (face, frame) = app.input_face().unwrap();
    let mut draft = exact_windows_editor::Document::new(face.field, frame, "").unwrap();
    let change = draft.replace(0..0, "untouched").unwrap().unwrap();
    app.deliver(app.targets().edit(change), |f, _| Ok(f))
        .unwrap();
    click(&mut app, "D4");
    let shift = Held {
        shift: true,
        ..Held::default()
    };
    for key in ["ArrowUp", "ArrowUp", "ArrowLeft", "ArrowLeft"] {
        app.dispatch(Input::Stroke(key, shift, false), |f, _| Ok(f))
            .unwrap();
    }
    assert_eq!(app.host.text("range").as_deref(), Some("B2:D4"));
    let ctrl = Held {
        control: true,
        ..Held::default()
    };
    app.dispatch(Input::Stroke("d", ctrl, true), |f, _| Ok(f))
        .unwrap();
    assert_eq!(app.host.title(), Some("Sheet"));
    app.dispatch(Input::Stroke("d", ctrl, false), |f, _| Ok(f))
        .unwrap();
    settle(&mut app, &rx);
    assert_eq!(app.host.text("value-B4").as_deref(), Some("12"));
    assert_eq!(app.host.text("value-C3").as_deref(), Some("35"));
    assert_eq!(app.host.field_text(face.field.node), "untouched");
    assert_eq!(app.host.text("range").as_deref(), Some("B2:D4"));
    let filled = export(&mut app);
    assert!(filled.ends_with("7\t=SUM($A$2:a3)\t=$A3*A$1\tA2\n3\t=SUM($A$2:a4)\t=$A4*A$1\tA2"));
    assert_eq!(open(&filled).host.text("value-C4").as_deref(), Some("15"));
    click(&mut app, "fill-down");
    settle(&mut app, &rx);
    click(&mut app, "undo");
    settle(&mut app, &rx);
    assert_eq!(export(&mut app), original);
    click(&mut app, "redo");
    settle(&mut app, &rx);
    assert_eq!(export(&mut app), filled);
}

#[test]
fn hourly_seeded_fill_down_uses_applied_sources_and_freezes_dependent_fills() {
    let (mut app, rx) = open_with_wake("1\t=A1\n2\t\n3\t\n4\t\n5\t");
    let shift = Held {
        shift: true,
        ..Held::default()
    };
    for first in ["B1", "B3"] {
        click(&mut app, first);
        for _ in 0..2 {
            app.dispatch(Input::Stroke("ArrowDown", shift, false), |f, _| Ok(f))
                .unwrap();
        }
        click(&mut app, "fill-down");
        settle(&mut app, &rx);
    }
    assert_eq!(app.host.text("value-B5").as_deref(), Some("5"));
    click(&mut app, "B3");
    click(&mut app, "apply");
    settle(&mut app, &rx);
    assert_eq!(export(&mut app), "1\t=A1\n2\t=A2\n3\t\n4\t=A4\n5\t=A5");
}

#[test]
fn hourly_seeded_delete_clears_the_selected_range_once_and_keeps_the_draft() {
    let original = "6\t=A1*2\t=SUM(A1:B2)\n4\t3\t=COUNT(A1:B2)";
    let (mut app, rx) = open_with_wake(original);
    let (face, shown) = app.input_face().unwrap();
    let mut draft = exact_windows_editor::Document::new(face.field, shown, "").unwrap();
    let edit = draft.replace(0..0, "next").unwrap().unwrap();
    app.deliver(app.targets().edit(edit), |f, _| Ok(f)).unwrap();
    click(&mut app, "column-A");
    let delete = |app: &mut Display<Table>, shift, repeat| {
        let held = Held {
            shift,
            ..Held::default()
        };
        app.dispatch(Input::Stroke("Delete", held, repeat), |f, _| Ok(f))
            .unwrap();
        settle(app, &rx);
    };
    delete(&mut app, true, false);
    delete(&mut app, false, true);
    assert_eq!(app.host.title(), Some("Sheet"));
    delete(&mut app, false, false);
    assert_eq!(app.host.text("value-C1").as_deref(), Some("3"));
    assert_eq!(app.host.text("value-C2").as_deref(), Some("2"));
    assert_eq!(app.host.text("range").as_deref(), Some("A1:A2"));
    assert_eq!(app.host.field_text(face.field.node), "next");
    delete(&mut app, false, false);
    click(&mut app, "undo");
    settle(&mut app, &rx);
    assert_eq!(app.host.title(), Some("Sheet"));
    assert_eq!(export(&mut app), original);
    click(&mut app, "redo");
    settle(&mut app, &rx);
    assert_eq!(export(&mut app), "\t=A1*2\t=SUM(A1:B2)\n\t3\t=COUNT(A1:B2)");
    click(&mut app, "B1");
    delete(&mut app, false, false);
    assert_eq!(app.host.text("value-C2").as_deref(), Some("1"));
}

#[test]
fn hourly_seeded_full_grid_fill_keeps_cells_intact_past_the_export_limit() {
    let field = "茶".repeat(256);
    let data = format!("{}\n{}", [field.as_str(); 12].join("\t"), "1\n".repeat(511));
    let (mut app, rx) = open_with_wake(&data);
    let shift = Held {
        shift: true,
        ..Held::default()
    };
    app.dispatch(Input::Stroke("End", shift, false), |f, _| Ok(f))
        .unwrap();
    click(&mut app, "fill-down");
    settle(&mut app, &rx);
    assert_eq!(app.host.text("value-L512").as_deref(), Some(field.as_str()));
    assert!(app.host.find("copy-limit").is_some());
    click(&mut app, "clear-cells");
    settle(&mut app, &rx);
    assert_eq!(export(&mut app), vec!["\t".repeat(11); 512].join("\n"));
    click(&mut app, "undo");
    settle(&mut app, &rx);
    assert_eq!(app.host.text("value-L512").as_deref(), Some(field.as_str()));
    assert!(app.host.find("copy-limit").is_some());
    click(&mut app, "undo");
    settle(&mut app, &rx);
    assert!(export(&mut app).ends_with(&format!("1{}", "\t".repeat(11))));
}

#[test]
fn hourly_seeded_fill_down_reaches_unmounted_cells_and_checks_growth_before_editing() {
    let mut data = String::from("1\t=SUM(A$1:A1)\n");
    for i in 2..=512 {
        data.push_str(&format!("{i}\n"));
    }
    let (mut app, rx) = open_with_wake(&data);
    click(&mut app, "B1");
    let shift = Held {
        shift: true,
        ..Held::default()
    };
    app.dispatch(Input::Stroke("End", shift, false), |f, _| Ok(f))
        .unwrap();
    click(&mut app, "fill-down");
    settle(&mut app, &rx);
    assert_eq!(app.host.text("value-B512").as_deref(), Some("131328"));
    assert!(app.host.presented().unwrap().controls.len() < 192);
    assert!(export(&mut app).ends_with("512\t=SUM(A$1:A512)"));

    let long = format!("1\t={}A9\n{}", " ".repeat(253), "1\t2\n".repeat(9));
    let mut app = open(&long);
    click(&mut app, "B1");
    app.dispatch(Input::Stroke("ArrowDown", shift, false), |f, _| Ok(f))
        .unwrap();
    assert!(app.host.find("fill-limit").is_some());
    click(&mut app, "fill-down");
    assert_eq!(app.host.title(), Some("Sheet"));
    assert_eq!(app.host.unanswered(), 0);
}

#[test]
fn hourly_seeded_running_totals_reach_the_last_row_after_edit_and_undo() {
    let ledger = (1..=512)
        .map(|i| format!("{i}\t=SUM(A1:A{i})\t=AVERAGE(A1:A{i})\n"))
        .collect::<String>();
    let (mut app, rx) = open_with_wake(&ledger);
    let check = |app: &mut Display<Table>, total: &str, average: &str| {
        app.dispatch(Input::Stroke("End", Held::default(), false), |f, _| Ok(f))
            .unwrap();
        assert_eq!(app.host.text("value-B512").as_deref(), Some(total));
        assert_eq!(app.host.text("value-C512").as_deref(), Some(average));
        assert!(app.host.presented().unwrap().controls.len() < 192);
    };
    check(&mut app, "131328", "256.5");
    app.dispatch(Input::Stroke("Home", Held::default(), false), |f, _| Ok(f))
        .unwrap();
    let (face, shown) = app.input_face().unwrap();
    let mut draft = exact_windows_editor::Document::new(face.field, shown, "").unwrap();
    let change = draft.replace(0..0, "513").unwrap().unwrap();
    app.deliver(app.targets().edit(change), |f, _| Ok(f))
        .unwrap();
    click(&mut app, "apply");
    settle(&mut app, &rx);
    check(&mut app, "131840", "257.5");
    click(&mut app, "undo");
    settle(&mut app, &rx);
    check(&mut app, "131328", "256.5");
}

#[test]
fn seeded_running_totals_only_extend_complete_matching_ranges() {
    let app = open(concat!(
        "100\t7\t=SUM(A1:B1)\t=SUM(A1:B2)\t=MIN(A1:B2)\n",
        "-5\t0\t=SUM(A1:B1)\t=SUM(A2:B2)\t=COUNT(A2:B3)\n",
        "Tea\t9\t=MAX(A2:B3)\t=SUM(A2:A3)\t=SUM(B2:B3)\n",
        "6\t=1/0\t=SUM(A2:B4)\t=SUM(A2:B4)\t=SUM(A2:B3)\n",
        "1\t=SUM(A5:B5)\t=COUNT(A5:B5)\t\t"
    ));
    for (address, expected) in [
        ("D1", "102"),
        ("E1", "-5"),
        ("C2", "107"),
        ("D2", "-5"),
        ("E2", "3"),
        ("C3", "9"),
        ("D3", "-5"),
        ("E3", "9"),
        ("C4", "#DIV/0!"),
        ("D4", "#DIV/0!"),
        ("E4", "4"),
        ("C5", "#CYCLE!"),
    ] {
        assert_eq!(
            app.host.text(&format!("value-{address}")).as_deref(),
            Some(expected),
            "{address}"
        );
    }
}

#[test]
fn hourly_seeded_running_totals_still_bound_unshared_reads_and_deep_references() {
    let ledger = (1..=512)
        .map(|i| format!("1\t=SUM(A{i}:A512)\n"))
        .collect::<String>();
    let mut app = open(&ledger);
    app.dispatch(Input::Stroke("End", Held::default(), false), |f, _| Ok(f))
        .unwrap();
    assert_eq!(app.host.text("value-B512").as_deref(), Some("#LIMIT!"));

    for aggregate in ["SUM(A1:A1)", "COUNTIF(A1:A1,1)"] {
        let mut chain = format!("1\t={aggregate}\t=C2\n");
        for row in 3..=33 {
            chain.push_str(&format!("\t\t=C{row}\n"));
        }
        chain.push_str(&format!("\t\t={aggregate}"));
        let app = open(&chain);
        assert_eq!(app.host.text("value-C1").as_deref(), Some("#LIMIT!"));
        assert_eq!(app.host.text("value-C2").as_deref(), Some("1"));
    }
}
