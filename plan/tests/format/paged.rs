use super::*;

fn paged_sample() -> Plan {
    let mut p = sample();
    p.code.to_mut().resize(64 * 1024, Opcode::Return as u8);
    let p = Plan::decode_admitted::<{ exact_plan::table_id::ALL_MASK }>(&p.encode()).unwrap();
    assert!(p.is_code_paged());
    p
}

#[cfg(not(exact_core_no_std))]
#[test]
fn a_worker_can_share_a_paged_plan_across_a_panic_boundary() {
    let plan = std::sync::Arc::new(paged_sample());
    let worker = plan.clone();
    let range = plan.actions[0].body;
    let first = std::panic::catch_unwind(move || worker.code_at(range)[0]).unwrap();
    assert_eq!(first, plan.code_at(range)[0]);
    assert!(!plan.is_code_materialized());
}

#[test]
fn editing_a_paged_clone_detaches_its_bytecode() {
    let original = paged_sample();
    let mut edited = original.clone();
    let range = edited.actions[0].body;
    let pc = range.offset as usize;
    let expected = original.code_at(range)[0];
    let mut replacement = original.code.to_vec();
    replacement[pc] = u8::MAX;
    edited.code = replacement.into();
    assert!(edited.validate().is_err());
    assert_ne!(edited.encode(), original.encode());
    let mut edited = original.clone();
    assert_eq!(edited.code.to_mut().len(), original.code_len());
    edited.code.to_mut()[pc] = u8::MAX;
    assert!(edited.validate().is_err());
    assert_eq!(original.code_at(range)[0], expected);
    assert!(!original.is_code_materialized());
}

#[test]
fn validating_a_paged_plan_leaves_the_hot_cache_cold() {
    let plan = paged_sample();
    plan.validate().unwrap();
    assert_eq!(plan.code_cache_pages(), 0);
    assert!(!plan.is_code_materialized());
}

#[test]
fn owned_and_borrowed_instructions_report_the_same_error_offset() {
    use exact_plan::bytecode::{instructions, instructions_of};
    let bytes = [Opcode::Unit as u8, Opcode::Number as u8, 0];
    let mut owned = instructions_of(exact_plan::CodeSlice::borrowed(&bytes));
    assert_eq!(owned.next(), instructions(&bytes).next());
    assert_eq!(
        owned.next(),
        Some(Err(exact_plan::bytecode::DecodeError { pc: 1 }))
    );
    assert_eq!(owned.next(), None);
}

#[test]
fn paginated_resources_negotiate_and_validate_before_loading() {
    use exact_plan::{asm::Arg, table_id};
    let mut builder = PlanBuilder::new(0, 0);
    let cursor = builder.primitive(TypeKind::String);
    let page = builder.option(cursor);
    let pages = builder.list_with_maximum(page, core::num::NonZeroU32::new(3));
    let mut expr = Asm::new();
    expr.load_param(0);
    let param = builder.code(expr);
    let resource = builder.resource("feed", "fetch", &[param], pages, None);
    let key = builder.constant(&Value::list(vec![]));
    let plain = builder.plan().clone();
    assert_eq!(plain.populated_tables_mask() & table_id::PAGINATED_MASK, 0);
    let base = Plan::decode_admitted::<{ table_id::BASE_MASK }>(&plain.encode()).unwrap();
    assert!(base.resource_pages.is_empty());
    builder.resource_pages(resource, cursor, key, param, 3);
    let mut more = Asm::new();
    more.op(Opcode::MoreResource, &[Arg::Idx(resource.0)]);
    let body = builder.code(more);
    builder.action("next", &[], &[], body);
    let plan = builder.finish().unwrap();
    let bytes = plan.encode();
    assert_eq!(
        Plan::decode_admitted::<{ table_id::BASE_MASK }>(&bytes),
        Err(PlanError::UnadmittedTable {
            id: table_id::RESOURCE_PAGES,
            table: "resource_pages",
        })
    );
    let decoded =
        Plan::decode_admitted::<{ table_id::BASE_MASK | table_id::PAGINATED_MASK }>(&bytes)
            .unwrap();
    assert_eq!(decoded, plan);
    let refuse = |mutate: fn(&mut Plan)| {
        let mut bad = plan.clone();
        mutate(&mut bad);
        assert!(Plan::decode(&bad.encode()).is_err(), "accepted {bad:?}");
    };
    refuse(|bad| bad.resource_pages[0].max_pages = 0);
    refuse(|bad| bad.resource_pages[0].max_pages = 4);
    refuse(|bad| bad.resource_pages[0].cursor_ty = bad.type_(bad.resources[0].ty).elem.unwrap());
    refuse(|bad| bad.resource_pages[0].query_key_expr.len = 0);
    refuse(|bad| bad.resource_pages[0].next_expr.len = u32::MAX);
    refuse(|bad| bad.resource_pages[0].query_key_expr = bad.resource_pages[0].next_expr);
    refuse(|bad| bad.resource_pages[0].next_expr = bad.actions[0].body);
    refuse(|bad| bad.resource_pages.push(bad.resource_pages[0].clone()));
    refuse(|bad| bad.resources[0].keep = true);
    refuse(|bad| bad.resources[0].context = 1);
    refuse(|bad| bad.args[0].expr = bad.actions[0].body);
    refuse(|bad| bad.resources[0].gate = bad.resources[0].args);
    let mut orphan = plan.clone();
    orphan.resource_pages.clear();
    let bytes = orphan.encode();
    let missing_page = Err(PlanError::BadCode {
        table: "actions",
        row: 0,
        field: "body",
        error: CodeError::BadIndex {
            pc: 0,
            table: "resource_pages",
            index: resource.0,
        },
    });
    assert_eq!(Plan::decode(&bytes), missing_page);
    assert_eq!(
        Plan::decode_admitted::<{ table_id::BASE_MASK }>(&bytes),
        missing_page
    );
    let check = |plan: &Plan, pages| {
        const VALIDATE: exact_plan::input::Validator = exact_plan::input::Tables {
            components: false,
            paginated: true,
            #[cfg(exact_functions)]
            functions: false,
            failures: false,
            refusals: false,
            #[cfg(exact_live_reads)]
            lives: false,
            #[cfg(exact_timeouts)]
            timeouts: false,
            timer_delays: false,
            #[cfg(exact_field_defaults)]
            field_defaults: false,
        }
        .validator();
        VALIDATE(plan.into(), pages).map(|_| ())
    };
    assert_eq!(
        (check(&plain, false), check(&plain, true)),
        (Ok(()), Ok(()))
    );
    assert_eq!(check(&plan, true), Ok(()));
    let refused = PlanError::UnadmittedTable {
        id: table_id::RESOURCE_PAGES,
        table: "resource_pages",
    };
    assert_eq!(check(&plan, false), Err(refused));
    for pages in [false, true] {
        assert_eq!(
            check(&orphan, pages),
            missing_page.clone().map(|_: Plan| ())
        );
    }

    let mut edited = PlanBuilder::from_plan(plan.clone());
    let start = edited.constant(&Value::str(""));
    let query = edited.slot("query", cursor, start);
    let mut read = Asm::new();
    read.load_slot(query);
    let replacement = edited.code(read);
    edited
        .rewrite_code(&mut |code| {
            if *code == param {
                *code = replacement;
            }
        })
        .unwrap();
    let edited = edited.finish().unwrap();
    assert_eq!(edited.resource_pages[0].next_expr, replacement);
    assert_ne!(edited.resource_pages[0].query_key_expr, key);

    let mut builder = PlanBuilder::from_plan(plan);
    let home = builder.route("home", "/", None, false, false);
    let info = builder.route("info", "/info", Some(home), false, false);
    builder.set_route_presentation(info, exact_plan::RoutePresentation::Sheet, "");
    builder.route_inspector(info);
    let both = builder.finish().unwrap();
    let bytes = both.encode();
    const ROUTES: u128 = table_id::BASE_MASK | table_id::COMPONENT_MASK;
    const PAGES: u128 = table_id::PAGINATED_MASK;
    assert_eq!(table_id::ROUTE_INSPECTORS, 58);
    assert_eq!(
        Plan::decode_admitted::<{ ROUTES | PAGES }>(&bytes).unwrap(),
        both
    );
    assert!(matches!(
        Plan::decode_admitted::<ROUTES>(&bytes),
        Err(PlanError::UnadmittedTable {
            id: table_id::RESOURCE_PAGES,
            ..
        })
    ));
    assert!(matches!(
        Plan::decode_admitted::<{ table_id::BASE_MASK | PAGES }>(&bytes),
        Err(PlanError::UnadmittedTable {
            id: table_id::ROUTE_INSPECTORS,
            ..
        })
    ));
}
