use super::*;

#[test]
fn repeated_palette_calls_have_a_total_work_bound() {
    let mut source = String::from("fn f0() -> number = 1\n");
    for n in 1..=12 {
        let p = n - 1;
        source.push_str(&format!("fn f{n}() -> number = f{p}() + f{p}() + f{p}()\n"));
    }
    let file = contract_syntax::parse(&source).unwrap();
    assert_eq!(constant(&file.fns[12].body, &file.fns), None);
    assert_eq!(constant(&file.fns[1].body, &file.fns), Some("3".into()));
}
#[test]
fn constructed_string_bytes_refuse_an_unbounded_folder_seed() {
    for doubles in [16, 27] {
        let expression = (0..doubles).fold("\"x\"".to_owned(), |s, _| format!("double({s})"));
        let source = format!(
            "fn double(x: string) -> string = x + x\nfn condition() -> bool = {expression} == \"\"\n"
        );
        let file = contract_syntax::parse(&source).unwrap();
        let lookup = |name: &str| {
            file.fns
                .iter()
                .find(|f| f.name == name)
                .map(|f| (f, &f.body))
        };
        let expression = &file.fns[1].body;
        let expected = 2 * ((1usize << doubles).min(MAX_STRING) - 1);
        let accepted = |budget: &Budget, value: Option<Constant<'_>>| {
            budget.constructed == expected
                && budget.constructed <= (FOLD_STEPS - budget.steps) * MAX_STRING
                && if doubles == 16 {
                    value == Some(Constant::Bool(false))
                } else {
                    value.is_none() && budget.exhausted == Some(Limit::Bytes)
                }
        };
        for seed in [false, true] {
            let mut budget = Budget {
                skip_string_limit: seed,
                ..Budget::new()
            };
            let start = std::time::Instant::now();
            let value = fold::<true>(expression, &lookup, &mut Vec::new(), 0, &mut budget);
            let passes = accepted(&budget, value);
            eprintln!(
                "double^{doubles} seed={seed} visits={} constructed={} expected={expected} accepted={passes} ms={:.3}",
                FOLD_STEPS - budget.steps, budget.constructed, start.elapsed().as_secs_f64() * 1000.
            );
            assert_eq!(passes, !seed || doubles == 16);
            if seed && doubles == 27 {
                assert_eq!(budget.constructed, (1 << 28) - 2);
            }
        }
    }
}

#[test]
fn short_circuit_acceptance_refuses_the_eager_operand_seed() {
    let file =
        contract_syntax::parse("fn selected() -> bool = false && (\"a\" < \"b\")\n").unwrap();
    let expr = &file.fns[0].body;
    let lookup = |_: &str| None;
    let accepted = |value| value == Ok(Some(false));
    assert!(accepted(condition(expr, &lookup, &mut 0)));
    let Expr::Binary(_, _, right, _) = expr else {
        panic!("binary seed")
    };
    let eager = condition(right, &lookup, &mut 0).and_then(|value| match value {
        Some(_) => condition(expr, &lookup, &mut 0),
        None => Ok(None),
    });
    assert!(
        !accepted(eager),
        "eager evaluation reaches unsupported string ordering"
    );
}
