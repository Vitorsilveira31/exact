use super::*;

#[test]
fn an_argument_list_can_continue_over_several_lines() {
    let schema = |source: &str| {
        let (module, _) = parse::read(source, "local/meter").unwrap();
        serde_json::to_value(module.schema).unwrap()
    };
    let long = r#"module:
  async describe(
    label: string,
    // The largest side.
    size: int,
  ) -> string
  stream samples(rate: number,
      device: string): string lossless(8)
  view meter-view:
    prop label: string = "("
    event moved(
      place: string
    )
    command turn(degrees: number,
      slowly: boolean) once
"#;
    let short = r#"module:
  async describe(label: string, size: int) -> string
  stream samples(rate: number, device: string): string lossless(8)
  view meter-view:
    prop label: string = "("
    event moved(place: string)
    command turn(degrees: number, slowly: boolean) once
"#;
    assert_eq!(schema(long), schema(short));

    let open = "module:\n  read first() -> string\n  async describe(\n    label: string\n  value ready: boolean\n";
    let error = parse::read(open, "local/meter").err().unwrap();
    assert_eq!(error, "line 3: missing closing parenthesis");
}

#[test]
fn seeded_a_type_below_module_is_sent_above_it() {
    for (declaration, line, start) in [
        ("  type Row = {\n    id: string,\n  }\n", 2, "type Row"),
        ("type Row = {\n  id: string,\n}\n", 2, "type Row"),
        ("  use Row from \"local/rows\"\n", 2, "use Row"),
        ("  view row-list:\n    type Row = {\n", 3, "type Row"),
    ] {
        let source = format!("module:\n{declaration}  async read() -> string\n");
        let error = parse::read(&source, "local/meter").err().unwrap();
        assert_eq!(
            error,
            format!("line {line}: write `{start}` above `module:`, at the start of its line")
        );
    }
}
