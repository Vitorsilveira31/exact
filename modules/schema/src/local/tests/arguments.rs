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
