use super::*;

#[test]
fn a_foreground_press_opens_the_picker_without_a_permission() {
    check(schema());
}

#[test]
#[should_panic(expected = "a picker opened without a press")]
fn seeded_pick_without_a_press() {
    let mut seeded = schema();
    seeded.operations[0].requires_user_activation = false;
    check(seeded);
}

#[test]
#[should_panic(expected = "the picker asks for access")]
fn seeded_access_to_every_contact() {
    let mut seeded = schema();
    seeded.slices[0]
        .contributions
        .push(BundleContribution::AndroidPermission {
            name: "android.permission.READ_CONTACTS".into(),
        });
    check(seeded);
}

fn check(schema: ModuleSchema) {
    use exact_module_door::{
        lease::HostCoordinatorRegistry, Binding, CallOrigin, DoorError, ModuleDoor, PermissionState,
    };

    schema.validate().unwrap();
    let slice = &schema.slices[0];
    assert!(
        slice.grants.is_empty()
            && slice
                .contributions
                .iter()
                .all(|c| matches!(c, BundleContribution::AdapterSources { .. })),
        "the picker asks for access"
    );
    let mut door =
        ModuleDoor::new(1, 1, Target::Ios, vec![schema], Default::default(), false).unwrap();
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
    let args = [("properties".to_string(), vec!["tel"].into())].into();
    let mut pick = |pressed| {
        door.admit_call(
            &mut host,
            PACKAGE_ID,
            SELECT,
            &args,
            1,
            CallOrigin::UserGesture,
            pressed,
            true,
            false,
            None,
            None,
        )
    };
    assert!(
        matches!(pick(false), Err(DoorError::UserActivationRequired { .. })),
        "a picker opened without a press"
    );
    pick(true).unwrap();
    assert!(matches!(pick(true), Err(DoorError::Busy { .. })));
}
