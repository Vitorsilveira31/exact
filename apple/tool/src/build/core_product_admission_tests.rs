use super::*;

#[test]
fn core_products_admit_session_transport_shown_and_inputs_and_refuse_companions() {
    for development in [false, true] {
        for catalogue in [
            "rust",
            "rust-typography",
            "rust-native",
            "rust-admission",
            "rust-vectors",
            "rust-vectors-typography",
            "rust-vectors-native",
            "rust-vectors-admission",
            "rust-vectors-images",
            "rust-vectors-native-images",
        ] {
            for piece in ["session", "transport", "shown", "inputs"] {
                assert!(
                    admit(development, catalogue, piece).is_ok(),
                    "development={development} catalogue={catalogue} piece={piece}"
                );
            }
        }
    }
    for (development, catalogue, piece, lacks) in [
        (false, "rust-vectors", "vectors", "vectors archive"),
        (false, "rust", "images", "images archive"),
        (false, "rust", "images_shown", "images_shown archive"),
        (false, "rust-unknown", "session", "rust-unknown"),
    ] {
        let refusal = admit(development, catalogue, piece).unwrap_err();
        assert!(format!("{refusal:?}").contains(lacks), "{refusal:?}");
    }
    let hello = recipe(
        "out",
        "aarch64-apple-ios",
        false,
        "rust",
        "session",
        false,
        false,
        Some("links.rs"),
    );
    assert!(hello.iter().any(|a| a.contains(NO_STD)), "{hello:?}");
    let own = Selected::of(&BuildAction::LinkOwn(Own::Core));
    let identified = own.ios_plan(false, ("rust", "aarch64-apple-ios", "session"), true);
    let args = core_archive_recipe("out", &identified, Some("links.rs")).unwrap();
    assert!(!args.iter().any(|a| a.contains(NO_STD)), "{args:?}");
    let notes = recipe(
        "out",
        "aarch64-apple-ios",
        false,
        "rust",
        "shown",
        false,
        false,
        Some("links.rs"),
    );
    assert!(notes.iter().any(|a| a.contains(SELECTS)), "{notes:?}");
    assert!(!notes.iter().any(|a| a.contains(NO_STD)), "{notes:?}");
    assert!(notes.iter().any(|a| a == "exact-apple-shown"), "{notes:?}");
    let imaged = recipe(
        "out",
        "aarch64-apple-ios",
        false,
        "rust-native",
        "inputs",
        true,
        false,
        Some("links.rs"),
    );
    assert!(
        imaged
            .iter()
            .any(|a| a.contains("exact_native") && a.contains("exact_canvas_images")),
        "{imaged:?}"
    );
    let tier2 = recipe(
        "out",
        "aarch64-apple-ios",
        false,
        "rust-typography",
        "shown",
        false,
        true,
        Some("links.rs"),
    );
    assert!(
        tier2.iter().any(|a| a == "exact-apple-session/tier2-text"),
        "{tier2:?}"
    );
    assert!(
        !tier2.iter().any(|a| a.contains("tier2-stress-lab")),
        "auto-promoted Tier-2 recipe must not enable tier2-stress-lab: {tier2:?}"
    );
    assert!(tier2.iter().any(|a| a.contains(TIER2_TEXT)), "{tier2:?}");
    assert!(!tier2.iter().any(|a| a.contains(NO_STD)), "{tier2:?}");

    let stress = recipe_with_options(
        "out",
        "aarch64-apple-ios",
        false,
        "rust-typography",
        "session",
        false,
        false,
        true,
        false,
        false,
        true,
        Some("links.rs"),
    );
    assert!(
        stress.iter().any(|a| a == "tier2-stress-lab"),
        "explicit Tier-2 Stress Lab must enable tier2-stress-lab: {stress:?}"
    );
    let stress_shown = recipe_with_options(
        "out",
        "aarch64-apple-ios",
        false,
        "rust-typography",
        "shown",
        false,
        false,
        true,
        false,
        false,
        true,
        Some("links.rs"),
    );
    assert!(
        stress_shown
            .iter()
            .any(|a| a == "exact-apple-session/tier2-stress-lab"),
        "{stress_shown:?}"
    );

    let vec_tier2 = recipe_with_options(
        "out",
        "aarch64-apple-ios",
        false,
        "rust-vectors-native",
        "session",
        false,
        false,
        true,
        false,
        false,
        false,
        Some("links.rs"),
    );
    assert!(
        vec_tier2.iter().any(|a| {
            a.contains("exact_vectors")
                && a.contains("exact_native")
                && a.contains(TIER2_TEXT)
                && !a.contains("exact_vector_images")
        }),
        "{vec_tier2:?}"
    );

    let vec_img_tier2 = recipe_with_options(
        "out",
        "aarch64-apple-ios",
        false,
        "rust-vectors-admission-images",
        "shown",
        true,
        false,
        true,
        false,
        false,
        false,
        Some("links.rs"),
    );
    assert!(
        vec_img_tier2.iter().any(|a| {
            a.contains("exact_vectors")
                && a.contains("exact_vector_images")
                && a.contains("exact_canvas_images")
                && a.contains("exact_scene_admission")
                && a.contains(TIER2_TEXT)
        }),
        "{vec_img_tier2:?}"
    );
}
