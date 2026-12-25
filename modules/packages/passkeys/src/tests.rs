use super::*;

#[test]
fn one_press_on_a_visible_screen_owns_the_sheet() {
    check(schema());
}

#[test]
#[should_panic(expected = "a request without a press")]
fn seeded_request_without_a_press() {
    let mut seeded = schema();
    seeded.operations[0].requires_user_activation = false;
    check(seeded);
}

#[test]
#[should_panic(expected = "a hidden screen opened the sheet")]
fn seeded_request_from_a_hidden_screen() {
    let mut seeded = schema();
    seeded.operations[1].requires_foreground = false;
    check(seeded);
}

#[test]
#[should_panic(expected = "a second sheet opened over the first")]
fn seeded_second_sheet() {
    let mut seeded = schema();
    seeded.operations[1].resources.clear();
    check(seeded);
}

fn check(schema: ModuleSchema) {
    use exact_module_door::{
        lease::HostCoordinatorRegistry, Binding, CallOrigin, DoorError, ModuleDoor,
        PermissionState, SessionGrants,
    };

    schema.validate().unwrap();
    let mut grants = SessionGrants::default();
    grants.allow_capability(GRANT);
    let mut door = ModuleDoor::new(1, 1, Target::Ios, vec![schema], grants, false).unwrap();
    door.bind_package(
        PACKAGE_ID,
        "default",
        Binding::Double,
        [CORE.into()].into(),
        true,
        PermissionState::Granted,
    )
    .unwrap();
    let mut host = HostCoordinatorRegistry::default();
    let options = [("options".into(), "{}".into())].into();
    let mut ask = |op, pressed, foreground| {
        door.admit_call(
            &mut host,
            PACKAGE_ID,
            op,
            &options,
            1,
            CallOrigin::UserGesture,
            pressed,
            foreground,
            false,
            None,
            None,
        )
    };
    for op in [CREATE, GET] {
        assert!(
            matches!(
                ask(op, false, true),
                Err(DoorError::UserActivationRequired { .. })
            ),
            "a request without a press"
        );
        assert!(
            matches!(
                ask(op, true, false),
                Err(DoorError::ForegroundRequired { .. })
            ),
            "a hidden screen opened the sheet"
        );
    }
    ask(CREATE, true, true).unwrap();
    assert!(
        matches!(ask(GET, true, true), Err(DoorError::Busy { .. })),
        "a second sheet opened over the first"
    );
}

#[test]
fn the_relying_party_is_a_plain_domain() {
    let read = |value: &str| {
        let manifest = serde_json::json!({"config": {PACKAGE_ID: {RP_ID: value}}});
        rp_id(&manifest).map(str::to_owned)
    };
    for domain in [
        "example.com",
        "login.example.co.uk",
        "xn--bcher-kva.example",
    ] {
        assert_eq!(read(domain).as_deref(), Ok(domain));
    }
    for wrong in [
        "",
        "example",
        "https://example.com",
        "example.com/login",
        "example.com:8443",
        "Example.com",
        "*.example.com",
        "example.com.",
        "bücher.example",
        "-a.example",
        "203.0.113.7",
        "example.com?mode=developer",
    ] {
        let refusal = read(wrong).unwrap_err();
        assert!(refusal.contains(RP_ID) && refusal.contains("example.com"));
    }
}
