use super::{Face, Measurer, Runs, WhiteSpace};
use exact_scene::text::ResolvedStyle;
use exact_windows_editor::tsf::FontList;
use windows::{core::Result, Win32::Graphics::DirectWrite::*};

#[path = "../../editor/src/tsf/format.rs"]
mod format;

#[test]
fn spaced_labels_and_fields_keep_only_required_ligatures() -> Result<()> {
    let measure = Measurer::new()?;
    let factory = &measure.factory;
    let mut face = Face::styled(&ResolvedStyle::initial());
    face.spacing = 0.25;
    unsafe {
        let mut field = format::Format::plain(factory.CreateTextFormat(
            face.family(),
            None,
            DWRITE_FONT_WEIGHT_NORMAL,
            face.slant(),
            DWRITE_FONT_STRETCH_NORMAL,
            16.,
            windows::core::w!(""),
        )?);
        field.spacing = face.spacing;
        for (text, tabular, expected) in
            [("office", false, 6), ("office", true, 6), ("لا", false, 1)]
        {
            face.tabular = tabular;
            field.tabular = tabular;
            let mut runs = Runs::default();
            runs.push(text, WhiteSpace::PreWrap, face, None, Default::default());
            let layout = || factory.CreateTextLayout(&runs.chars, &field.text, 300., 60.);
            let label = layout()?;
            runs.apply(&measure, &label, &face)?;
            let edit = layout()?;
            field.finish(factory, &edit, &runs.chars)?;
            for (kind, layout) in [("label", label), ("field", edit)] {
                let mut typography = None;
                layout.GetTypography(0, &mut typography, None)?;
                let typography = typography.expect("spaced text needs explicit typography");
                let mut features = Vec::new();
                for i in 0..typography.GetFontFeatureCount() {
                    let feature = typography.GetFontFeature(i)?;
                    features.push((feature.nameTag, feature.parameter));
                }
                assert!(features.contains(&(DWRITE_FONT_FEATURE_TAG_STANDARD_LIGATURES, 0)));
                assert!(features.contains(&(DWRITE_FONT_FEATURE_TAG_CONTEXTUAL_LIGATURES, 0)));
                assert_eq!(
                    features.contains(&(DWRITE_FONT_FEATURE_TAG_TABULAR_FIGURES, 1)),
                    tabular
                );
                let mut clusters = [DWRITE_CLUSTER_METRICS::default(); 6];
                let mut count = 0;
                layout.GetClusterMetrics(Some(&mut clusters), &mut count)?;
                assert_eq!(count, expected, "{kind} {text}");
            }
        }
    }
    Ok(())
}
