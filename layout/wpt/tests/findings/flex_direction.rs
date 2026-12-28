use super::*;

const PAGE: &str = r#"<style>
  html { line-height:1; font-size:18px }
  .flex { flex:1; min-height:0 }
  .layout-column, .layout-row { display:flex }
  .layout-column { flex-direction:column }
  #relpos { position:relative; top:1px }
</style>
<p>XXX and YYY should be on separate lines and not overlap.</p>
<div class="layout-column" id="container">
  <div class="layout-row"><div class="layout-column">
    <div class="flex" data-expected-height="18">XXX<span id="relpos"></span></div>
    <div>YYY</div>
  </div></div>
</div>"#;
const SCRIPT: &str = r##"<script>
  document.body.offsetHeight;
  document.getElementById("relpos").innerText = " ";
  checkLayout("#container");
</script>"##;

fn edit(source: &str, from: &str, to: &str) -> String {
    let edited = source.replace(from, to);
    assert_ne!(edited, source, "{from}");
    edited
}

#[test]
fn nested_column_item_keeps_its_line_height_after_a_space_write() {
    admit(PAGE, SCRIPT);
    // The words' glyphs and the paragraph's lines do not reach the height.
    admit(&edit(PAGE, "<div>YYY</div>", "<div>Other</div>"), SCRIPT);
    admit(
        &edit(PAGE, "not overlap.", &"not overlap. ".repeat(20)),
        SCRIPT,
    );
    let zero = edit(PAGE, "height=\"18\"", "height=\"0\"");
    let differs = fixture(&zero, SCRIPT, HARNESS).outcome;
    assert!(
        matches!(&differs, Outcome::Differs(d) if d.got == "18"),
        "{differs:?}"
    );
}

#[test]
fn space_write_refuses_other_scripts() {
    let write = "document.getElementById(\"relpos\").innerText = \" \";";
    for (from, to) in [
        ("\" \"", "\"x\""),
        ("\" \"", "\"\""),
        ("innerText = ", "innerText += "),
        (write, &write.repeat(2)),
        ("\"relpos\"", "\"missing\""),
        ("\"relpos\"", "\"container\""),
        ("\"#container\"", "\"#relpos\""),
        ("document.body.offsetHeight;", ""),
        ("document.body", "document.getElementById(\"missing\")"),
        (
            "document.body.offsetHeight",
            "let missing = document.getElementById(\"missing\"); missing.offsetHeight",
        ),
    ] {
        refuse(PAGE, &edit(SCRIPT, from, to), "script");
    }
}

#[test]
fn space_write_refuses_other_boxes_and_checks() {
    for (from, to) in [
        // The containers.
        ("flex-direction:column", "flex-direction:row"),
        (
            "flex-direction:column",
            "flex-direction:column; flex-wrap:wrap",
        ),
        ("class=\"layout-row\"", "style=\"display:flex; height:9px\""),
        (
            "class=\"layout-row\"",
            "style=\"display:flex; aspect-ratio:1\"",
        ),
        // The item.
        ("flex:1", "flex:2"),
        ("flex:1", "flex:1 2 0"),
        ("flex:1", "flex:1 1 10px"),
        ("min-height:0", "min-height:auto"),
        ("line-height:1;", "line-height:1.03;"),
        ("line-height:1;", ""),
        (">XXX<span", "><span"),
        (">XXX<span", ">XXX XXX<span"),
        // The span.
        ("top:1px", "top:2px"),
        ("top:1px", "top:1px; left:5px"),
        ("top:1px", "top:1px; white-space:pre"),
        ("top:1px", "top:1px; overflow-wrap:anywhere"),
        ("top:1px", "top:1px; aspect-ratio:1"),
        ("top:1px", "top:1px; overflow:auto"),
        ("top:1px", "top:1px; writing-mode:vertical-lr"),
        ("top:1px", "top:1px; font-size:100px"),
        ("top:1px", "top:1px; font-family:monospace"),
        ("top:1px", "top:1px; font-weight:700"),
        ("top:1px", "top:1px; line-height:50px"),
        ("top:1px", "top:1px; padding:20px"),
        ("top:1px", "top:1px; margin:0 20px"),
        ("top:1px", "top:1px; border:3px solid"),
        ("></span>", "><span></span></span>"),
        (
            "</style>",
            "#relpos::before { content:''; display:block }</style>",
        ),
        // The sibling.
        ("<div>YYY", "<div>YYY YYY"),
        ("<div>YYY", "<div style=\"font-size:30px\">YYY"),
        ("<div>YYY", "<div style=\"width:10px\">YYY"),
        ("<div>YYY", "<div style=\"padding-top:100%\">YYY"),
        // Expectations that depend on the other boxes.
        ("<p>", "<p data-expected-height=\"18\">"),
        ("id=\"container\"", "id=\"container\" data-offset-y=\"54\""),
        ("<div>YYY", "<div data-expected-height=\"18\">YYY"),
        (
            "data-expected-height=\"18\"",
            "data-expected-height=\"18\" data-expected-width=\"40\"",
        ),
    ] {
        refuse(&edit(PAGE, from, to), SCRIPT, "script");
    }
    for style in ["width:10px", "float:left"] {
        let page = edit(PAGE, "<p>", &format!("<p style=\"{style}\">"));
        refuse(&page, SCRIPT, "font");
    }
}
