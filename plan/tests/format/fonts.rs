//! Font tables: their round trip, their identity graph and their sources.

use super::*;

/// A face at `weight` (one weight, or a range) of normal width.
fn face(source: &str, weight: [u16; 2]) -> Face<'_> {
    Face {
        source,
        weight,
        stretch: [1000, 1000],
        italic: false,
        optical: [0, 0],
    }
}

#[test]
fn font_tables_round_trip_and_validate_their_identity_graph() {
    let mut b = PlanBuilder::new(0xdead_beef, 0x1234);
    let family = b.font_family(
        "Fixture Sans",
        &[
            face("assets/FixtureSans.ttf", [400, 400]),
            face("assets/FixtureSans-Bold.ttf", [700, 700]),
        ],
    );
    let stack = b.font_stack(&[(StackMemberKind::Family, Some(family))]);
    let plan = b.finish().unwrap();
    assert_eq!(stack.0, 8, "the eight generic stacks keep their low ids");
    assert_eq!(plan.families.len(), 1);
    assert_eq!(plan.faces.len(), 2);
    assert_eq!(Plan::decode(&plan.encode()).unwrap(), plan);

    let mut duplicate_coordinate = plan.clone();
    duplicate_coordinate.faces[1].weight = 400;
    duplicate_coordinate.faces[1].weight_max = 400;
    assert_eq!(
        duplicate_coordinate.validate(),
        Err(PlanError::DuplicateFace {
            family: 0,
            face: 1,
            weight: 400,
            italic: false,
        })
    );

    // A variable face's ranges: one face beside the static ones is not a
    // duplicate, and a range that runs backwards is refused.
    let mut ranged = plan.clone();
    ranged.faces[1].weight = 100;
    ranged.faces[1].weight_max = 900;
    ranged.faces[1].stretch_min = 750;
    ranged.faces[1].stretch_max = 1250;
    ranged.faces[1].optical_min = 14;
    ranged.faces[1].optical_max = 32;
    assert_eq!(ranged.validate(), Ok(()));
    let mut backwards = ranged.clone();
    backwards.faces[1].weight_max = 99;
    assert_eq!(
        backwards.validate(),
        Err(PlanError::FaceWeight {
            face: 1,
            weight: 100
        })
    );
    let mut narrow = ranged.clone();
    narrow.faces[1].stretch_max = 700;
    assert_eq!(narrow.validate(), Err(PlanError::FaceStretch { face: 1 }));
    let mut small = ranged;
    small.faces[1].optical_max = 13;
    assert_eq!(small.validate(), Err(PlanError::FaceOptical { face: 1 }));

    let mut dangling = plan.clone();
    dangling.stack_members[8].family = Some(exact_plan::FamiliesId(99));
    assert_eq!(
        dangling.validate(),
        Err(PlanError::BadReference {
            table: "stack_members",
            row: 8,
            field: "family",
        })
    );

    let mut not_a_family = plan;
    not_a_family.stack_members[8].kind = StackMemberKind::Serif;
    assert_eq!(
        not_a_family.validate(),
        Err(PlanError::StackMember { member: 8 })
    );
}

#[test]
fn font_sources_are_portable_local_relative_paths() {
    let build = |source: &str| {
        let mut b = PlanBuilder::new(0xdead_beef, 0x1234);
        let family = b.font_family("Fixture Sans", &[face(source, [400, 400])]);
        b.font_stack(&[(StackMemberKind::Family, Some(family))]);
        b.finish()
    };
    assert!(build("assets/Fixture Sans.ttf").is_ok());
    for source in [
        "",
        "/font.ttf",
        "//host/font.ttf",
        "https://example.invalid/font.ttf",
        "data:font/ttf,bytes",
        "../font.ttf",
        "assets/../font.ttf",
        "./font.ttf",
        "assets/font.ttf?version=1",
        "assets/font.ttf#face",
        "assets\\font.ttf",
        "assets/%2e%2e/font.ttf",
        "assets//font.ttf",
    ] {
        assert_eq!(
            build(source),
            Err(PlanError::FaceSource { face: 0 }),
            "accepted {source:?}"
        );
    }
}
