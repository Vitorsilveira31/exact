//! Where a sticky box stands: its scrollport, its containing block and its margins.
use super::*;

#[test]
fn sticky_grid_offsets_follow_the_nearest_scrollport() {
    for (overflow, top, expected) in [
        ("visible", "40px", 10),
        ("auto", "40px", 40),
        ("visible", "50%", 60),
        ("auto", "50%", 130),
        ("visible", "500px", 238),
        ("auto", "500px", 338),
        ("visible", "35.5px", 6),
    ] {
        let page = format!(
            r#"<div style="overflow:auto;width:200px;height:180px;border:3px solid">
            <div style="height:30px"></div>
            <div id="t" style="display:grid;grid-template-rows:100px 100px 160px;
                grid-template-columns:100px;height:260px;position:relative;overflow:{overflow}">
                <div style="position:-webkit-sticky!important;position:sticky;top:{top};
                    height:20px;border:1px solid;align-self:start"
                    data-offset-y="{expected}" data-total-y="{}">
                    <div style="margin-top:4px;height:5px" data-offset-y="4"></div>
                </div>
                <div style="grid-row:3" data-offset-y="200"></div>
            </div><div style="height:1200px"></div></div>"#,
            expected + 1
        );
        admit(&page, CHECK);
        let natural = page.replace(&format!("position:sticky;top:{top}"), "position:relative");
        let run = fixture(&natural, CHECK, crate::seeds::HARNESS);
        assert!(matches!(run.outcome, Outcome::Differs(d)
            if d.attribute == "data-offset-y" && d.got == "0"));
    }
}

#[test]
fn sticky_offsets_respect_alignment_and_the_viewport() {
    for (insets, x, y) in [
        ("top:20px;left:35px", 40, 30),
        ("bottom:50px;right:50px", 30, 10),
        ("left:30px;right:70px;top:10px;bottom:90px", 30, 10),
    ] {
        admit(
            &format!(
                r#"<div id="t" style="position:relative;overflow:auto;width:120px;height:100px;border:3px solid">
                <div style="display:grid;grid-template-rows:100px;place-items:center;height:200px">
                    <div style="position:sticky;width:40px;height:40px;{insets}"
                        data-offset-x="{x}" data-offset-y="{y}"></div>
                </div></div>"#
            ),
            CHECK,
        );
    }
    admit(
        r#"<div id="t" style="height:270px">
            <div style="width:90px;position:sticky;top:40px;left:30px;height:31px;border:2px solid"
                data-offset-x="30" data-offset-y="40">
                <div style="position:absolute;top:6px;left:3px;height:4px" data-offset-x="3" data-offset-y="6"></div>
            </div></div>"#,
        CHECK,
    );
}

#[test]
fn a_lone_sticky_inset_can_move_the_box_past_the_scrollport() {
    for (height, insets, expected) in [
        (40, "top:90px", 140),
        (40, "top:90px;bottom:0", 110),
        (40, "top:auto", 80),
        (120, "top:10px", 60),
        (120, "top:10px;bottom:0", 30),
    ] {
        let page = format!(
            r#"<div style="overflow:hidden;width:100px;height:100px">
            <div id="t" style="display:grid;grid-template-columns:200px;grid-template-rows:100px;
                place-items:center;position:relative;top:-50px;width:100px;height:200px;
                writing-mode:vertical-lr;direction:rtl">
                <div style="position:sticky;width:40px;height:{height}px;{insets}"
                    data-offset-y="{expected}"></div>
            </div></div>"#
        );
        admit(&page, CHECK);
    }
}

#[test]
fn opposing_sticky_insets_yield_at_the_containing_blocks_logical_end() {
    for (mode, direction, x, y) in [
        ("vertical-rl", "ltr", 20, 40),
        ("vertical-lr", "rtl", 40, 20),
        ("vertical-rl", "rtl", 20, 20),
        ("vertical-lr", "ltr", 40, 40),
        ("horizontal-tb", "rtl", 20, 40),
        ("horizontal-tb", "ltr", 40, 40),
    ] {
        for child in ["", "writing-mode:horizontal-tb;direction:ltr"] {
            let page = format!(
                r#"<div id="t" style="position:relative;overflow:hidden;
                writing-mode:{mode};direction:{direction};width:100px;height:100px">
                <div style="position:sticky;left:40px;right:40px;top:40px;bottom:40px;
                    width:40px;height:40px;{child}" data-offset-x="{x}" data-offset-y="{y}"></div>
                </div>"#
            );
            admit(&page, CHECK);
        }
    }
}

#[test]
fn sticky_offsets_follow_scrollport_edits() {
    let script = format!("<script>{CHANGE_SCROLLPORT}</script>");
    let run = fixture(STICKY_GRID, &script, crate::seeds::HARNESS);
    assert!(matches!(run.outcome, Outcome::Matched), "{:?}", run.outcome);
    assert_eq!((run.reading.calls, run.reading.expectations), (2, 2));
    let stale = fixture(
        STICKY_GRID,
        &script.replace("'auto'", "'visible'"),
        crate::seeds::HARNESS,
    );
    assert!(matches!(stale.outcome, Outcome::Differs(d)
        if d.attribute == "data-offset-y" && d.got == "10" && d.expected == "40"));
}

#[test]
fn sticky_offsets_follow_a_line_move_inside_an_unchanged_grid() {
    let script = format!("<script>{MOVE_STICKY_LINE}</script>");
    let run = fixture(STICKY_ROWS, &script, crate::seeds::HARNESS);
    assert!(matches!(run.outcome, Outcome::Matched), "{:?}", run.outcome);
    assert_eq!((run.reading.calls, run.reading.expectations), (3, 3));
    let stale = fixture(
        STICKY_ROWS,
        &script.replace("'14'", "'16'"),
        crate::seeds::HARNESS,
    );
    assert!(matches!(stale.outcome, Outcome::Differs(d)
        if d.attribute == "data-offset-y" && d.got == "14" && d.expected == "16"));
}

#[test]
fn sticky_offsets_require_the_text_that_positions_their_parent() {
    let page = r#"<p>Track positions</p>
        <div id="t" style="float:left;display:grid;position:relative;width:40px;height:90px;
            grid-template-rows:repeat(auto-fill,30px)">
            <div style="grid-row:1;position:sticky;top:60px" data-offset-y="10"></div>
        </div>"#;
    refuse(page, CHECK, "font");
    admit(
        &page
            .replace("Track positions", "")
            .replace("\"10\"", "\"44\""),
        CHECK,
    );
    admit(
        &page.replace("data-offset-y=\"10\"", "data-expected-height=\"30\""),
        CHECK,
    );
}

#[test]
fn a_float_or_wrapping_column_can_move_a_sticky_box_across_axes() {
    let atom = r#"<span style="display:inline-block;height:1px;width:1px"></span>"#;
    let sticky = r#"<div style="position:sticky;left:150px;width:10px;height:10px"
        data-offset-x="42"></div>"#;
    let float = format!(
        r#"<div style="float:left;width:100px;font-size:60px">{atom}</div>
        <div style="height:65px"></div>
        <div id="t" style="position:relative;display:flow-root;width:200px;height:180px">
            {sticky}</div>"#
    );
    let wrap = format!(
        r#"<div style="display:flex;flex-direction:column;flex-wrap:wrap;width:300px;height:90px;align-content:start">
        <div style="font-size:60px;width:100px">{atom}</div>
        <div id="t" style="position:relative;width:200px;height:25px">{sticky}</div></div>"#
    );
    for page in [float, wrap] {
        refuse(&page, CHECK, "font");
        admit(
            &page
                .replace(atom, "")
                .replace("font-size:60px", "height:69px"),
            CHECK,
        );
    }
}

#[test]
fn a_body_break_can_move_the_sticky_parent_below_a_float() {
    let page = r#"<div style="float:left;width:100px;height:10px"></div><br>
        <div id="t" style="display:flow-root;position:relative;width:200px;height:180px">
        <div style="position:sticky;left:150px;width:10px;height:10px"
            data-offset-x="142"></div></div>"#;
    refuse(page, CHECK, "br context");
    admit(
        &page.replace("<br>", "").replace("\"142\"", "\"42\""),
        CHECK,
    );
}

#[test]
fn sticky_offsets_depend_on_the_parent_line_strut_even_without_text() {
    let page = r#"<div style="font-size:60px">
        <span style="display:inline-block;height:1px;width:1px"></span></div>
        <div id="t" style="position:relative;height:180px">
            <div style="position:sticky;top:150px;height:10px" data-offset-y="73"></div>
        </div>"#;
    refuse(page, CHECK, "font");
    admit(
        &page.replace("data-offset-y=\"73\"", "data-expected-height=\"10\""),
        CHECK,
    );
    let horizontal = page
        .replace("top:150px", "left:50px;width:10px")
        .replace("data-offset-y=\"73\"", "data-offset-x=\"42\"");
    refuse(&horizontal, CHECK, "font");
    let verified = horizontal.replace("font-size:60px", "font:60px/1 Ahem");
    admit(&format!("{AHEM}{verified}"), READY);
}

#[test]
fn sticky_offsets_require_the_block_extent_of_body_breaks() {
    let page = r#"<br><div id="t" style="height:180px;position:relative">
        <div style="position:sticky;top:100px;height:10px" data-offset-y="74"></div></div>"#;
    refuse(page, CHECK, "br context");
    admit(&page.replace("<br>", "").replace("\"74\"", "\"92\""), CHECK);
    admit(
        &page.replace("data-offset-y=\"74\"", "data-expected-height=\"10\""),
        CHECK,
    );
    let horizontal = page
        .replace("top:100px", "left:50px;width:10px")
        .replace("data-offset-y=\"74\"", "data-offset-x=\"42\"");
    refuse(&horizontal, CHECK, "br context");
    admit(&horizontal.replace("<br>", ""), CHECK);
}

#[test]
fn sticky_margins_need_the_containing_blocks_inline_basis() {
    let page = r#"<div id="t" style="display:grid;position:relative;overflow:hidden;
        width:200px;height:100px;grid-template-columns:200px;grid-template-rows:100px">
        <div style="writing-mode:vertical-rl;position:sticky;height:20px;
            top:90px;margin-bottom:20px" data-offset-y="60"></div></div>"#;
    admit(page, CHECK);
    for value in ["10%", "calc(5% + 10px)"] {
        let percentage = page.replace("margin-bottom:20px", &format!("margin-bottom:{value}"));
        admit(&percentage.replace("vertical-rl", "horizontal-tb"), CHECK);
        refuse(&percentage, CHECK, "sticky orthogonal margin");
    }
}

#[test]
fn sticky_offsets_require_the_space_between_atomic_inlines() {
    let page = r#"<div style="display:inline-grid;width:100px;height:30px"></div> <div id="t"
        style="position:relative;display:inline-grid;width:100px;height:30px">
        <div style="position:sticky;left:130px;width:20px;height:10px" data-offset-x="18"></div>
        </div>"#;
    for prefix in ["", "<div></div>"] {
        let spaced = format!("{prefix}{page}");
        refuse(&spaced, CHECK, "font");
        let adjacent = spaced.replace("> <", "><").replace("\"18\"", "\"22\"");
        refuse(&adjacent, CHECK, "font");
        admit(
            &format!(r#"{AHEM}<body style="font:16px/1 Ahem">{adjacent}"#),
            READY,
        );
        admit(
            &spaced.replace("data-offset-x=\"18\"", "data-expected-width=\"20\""),
            CHECK,
        );
    }
    refuse(
        &page.replace("data-offset-x", "data-total-x"),
        CHECK,
        "font",
    );
    refuse(
        &page.replace("data-offset-x=\"18\"", "id=\"item\""),
        "<script>item.setAttribute('data-offset-x', '18'); checkLayout('#t');</script>",
        "font",
    );
}

#[test]
fn sticky_projection_refuses_unmodeled_limits() {
    for (from, to, reason) in [
        (
            "width:200px",
            "width:200px;padding:10px",
            "sticky scroller padding",
        ),
        (
            "position:relative",
            "position:sticky",
            "sticky-nested-or-inline",
        ),
        (
            "height: 20px",
            "height: 20px;margin:auto",
            "sticky placement",
        ),
    ] {
        refuse(&STICKY_GRID.replace(from, to), CHECK, reason);
    }
    refuse(
        STICKY_GRID,
        "<script>item.style.position = '-webkit-sticky'; checkLayout('#t');</script>",
        "value position",
    );
}
