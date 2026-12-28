//! What the parser says about an attribute list or a ternary broken over several lines.
use contract_syntax::parse;

#[test]
fn a_colon_after_the_last_attribute_line_names_where_it_goes() {
    let how = "an element's `:` ends its own first line. After attributes on lines of their own, write its children on the next lines, indented like those attributes, with no `:` between";
    for (view, id, found) in [
        (
            "    column gap=8\n      padding=16:\n      text \"a\"\n",
            "syntax-expected-newline",
            "end of line",
        ),
        (
            "    column\n      gap=8\n      padding=16\n    :\n      text \"a\"\n",
            "syntax-expected-node",
            "a view node",
        ),
    ] {
        let e = parse(&format!("component App:\n  view:\n{view}")).unwrap_err();
        assert_eq!(e.id, id);
        assert_eq!(e.message, format!("expected {found}, found `:`; {how}"));
    }
    // Both forms that the message names.
    for view in [
        "    column gap=8\n      padding=16\n      text \"a\"\n",
        "    column gap=8:\n      padding=16\n      text \"a\"\n",
    ] {
        parse(&format!("component App:\n  view:\n{view}")).unwrap();
    }
}

#[test]
fn a_line_that_ends_inside_a_ternary_is_told_to_open_a_parenthesis() {
    let app = "component App:\n  view:\n    text \"a\"\n";
    for (mark, body) in [
        ("?", "a ?\n  \"x\" :\n  \"y\""),
        (":", "a ? \"x\" :\n  \"y\""),
    ] {
        let e = parse(&format!("fn f(a: bool) -> string = {body}\n\n{app}")).unwrap_err();
        assert_eq!(e.id, "syntax-expected-expression");
        let start = format!("the line ends after the ternary's `{mark}`, and a line ends an expression outside brackets: wrap the whole ternary in parentheses");
        assert!(e.message.starts_with(&start), "{}", e.message);
        parse(&format!("fn f(a: bool) -> string = ({body})\n\n{app}")).unwrap();
    }
}
