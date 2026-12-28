//! TextMeasurement.swift: stretch, optical, family, ligatures, variations, features.

use super::*;

const TEXT_MEASURE_HARNESS: &str = r#"
import CoreText
import Foundation
import UIKit

struct ExactSceneMetrics: Equatable {
  var width: Float = 0
  var height: Float = 0
  var baseline: Float = 0
}
struct ExactSceneResolvedStyle {
  var size: Float = 17
  var weight: UInt32 = 400
  var slant: UInt32 = 0
  var stretch: Float = 100
  var optical: UInt32 = 0
  var family: UInt32 = 0
  var line_height_set: UInt32 = 0
  var line_height: Float = 0
  var spacing: Float = 0
  var numeric: UInt32 = 0
  var ligatures: UInt32 = 0
  var bold: UInt32 = 0
  var variations_offset: UInt32 = 0
  var variations_count: UInt32 = 0
  var features_offset: UInt32 = 0
  var features_count: UInt32 = 0
}
struct ExactSceneMeasureRun {
  var style: ExactSceneResolvedStyle = ExactSceneResolvedStyle()
  var text_offset: UInt32 = 0
  var text_count: UInt32 = 0
}
struct ExactSceneMeasureParagraph {
  var strut: ExactSceneResolvedStyle = ExactSceneResolvedStyle()
  var markup: UInt32 = 0
  var direction: UInt32 = 0
  var alignment: UInt32 = 0
  var clamp: UInt32 = 0
  var overflow: UInt32 = 0
  var wrap: UInt32 = 0
  var whitespace: UInt32 = 0
  var wrap_style: UInt32 = 0
  var indent: Float = 0
  var hyphens: UInt32 = 0
  var trim: UInt32 = 0
  var edge: UInt32 = 0
  var field: UInt32 = 0
}
enum SceneKernelDirection: UInt32 { case ltr = 0, rtl = 1 }
enum SceneKernelFontStyle: UInt32 { case normal = 0, italic = 1 }
enum SceneKernelFontVariantNumeric: UInt32 { case normal = 0, tabularnums = 1 }
enum SceneKernelHyphens: UInt32 { case none, manual, auto }
enum SceneKernelWhiteSpace: UInt32 { case normal = 0, prewrap = 1, nowrap = 2, preline = 3, pre = 4 }
enum SceneKernelTextOverflow: UInt32 { case clip = 0, ellipsis = 1 }
func textAlignment(_ raw: UInt32) -> NSTextAlignment { .natural }
func textDecoration(_ raw: UInt32) -> [NSAttributedString.Key: Any] { [:] }
func clampBaseline(_ baseline: CGFloat, height: Float) -> Float {
  let b = Float(baseline)
  guard b.isFinite, height.isFinite, height > 0 else { return 0 }
  return min(max(0, b), height)
}
enum SceneTable { case textstyle }
enum SceneKind: UInt32 { case box, text, button, field, select }
struct ExactSceneNode { var kind: UInt32 = 0 }
final class Snapshot {
  func parent(_ id: UInt32) -> Int32 { -1 }
  func parent(_ id: Int32) -> Int32 { -1 }
  func node(_ id: Int32) -> ExactSceneNode? { nil }
  func row<T>(_ id: UInt32, _ table: SceneTable) -> T? { nil }
  func text(_ id: UInt32) -> String { "" }
}
final class SessionView: UIView {
  var snapshot: Snapshot? = Snapshot()
  var views: [UInt32: UIView] = [:]
  var typographyCache: AnyObject?
  func platformFont(_ id: UInt32) -> UIFont { .systemFont(ofSize: 17) }
}
struct ExactSceneTextStyle {
  var hyphens: UInt32 = 1
  var weight: UInt32 = 0; var slant: UInt32 = 0; var numeric: UInt32 = 0
  var alignment: UInt32 = 0; var line_height_set: UInt32 = 0; var line_height: Float = 0
  var whitespace: UInt32 = 0; var clamp: UInt32 = 0; var overflow: UInt32 = 0
  var spacing: Float = 0; var direction: UInt32 = 0; var decoration: UInt32 = 0
  var trim: UInt32 = 0
}

@main
@MainActor
struct TextMeasureMain {
  static func check(_ cond: Bool, _ msg: String) {
    if !cond {
      fputs("FAIL: \(msg)\n", stderr)
      exit(2)
    }
  }

  static func measureOne(
    _ text: String, _ configure: (inout ExactSceneResolvedStyle, inout [UInt8]) -> Void
  ) -> ExactSceneMetrics {
    var arena = Array(text.utf8)
    var style = ExactSceneResolvedStyle()
    style.size = 24
    style.weight = 400
    configure(&style, &arena)
    var run = ExactSceneMeasureRun(style: style, text_offset: 0, text_count: UInt32(text.utf8.count))
    var p = ExactSceneMeasureParagraph()
    p.strut = style
    var out = ExactSceneMetrics()
    arena.withUnsafeBufferPointer { buf in
      measureStyledText(&run, 1, &p, buf.baseAddress, buf.count, .infinity, &out)
    }
    return out
  }

  static func main() {
    let sample = "iiiii WWW 0123456789"
    // 1. Monospace family (family = 5/6) MUST measure wider than proportional system-ui (family = 0)
    //    for narrow characters like "iiiiiiiii"!
    let narrowText = "iiiiiiiiiiii"
    let propMetrics = measureOne(narrowText) { s, _ in s.family = 0 }
    let monoMetrics = measureOne(narrowText) { s, _ in s.family = 5 }
    check(
      monoMetrics.width > propMetrics.width + 20,
      "monospace family=5 must measure significantly wider than system-ui for 'i's: mono=\(monoMetrics.width) prop=\(propMetrics.width)"
    )

    // 2. Serif family (family = 4) resolves a distinct font descriptor from default sans-serif.
    var serifStyle = ExactSceneResolvedStyle()
    serifStyle.size = 24
    serifStyle.weight = 400
    serifStyle.family = 4
    let emptyBytes: [UInt8] = [0]
    let serifFont = emptyBytes.withUnsafeBufferPointer { MeasurementFont(serifStyle, $0).resolve() }
    var sansStyle = serifStyle
    sansStyle.family = 0
    let sansFont = emptyBytes.withUnsafeBufferPointer { MeasurementFont(sansStyle, $0).resolve() }
    check(
      serifFont.fontName != sansFont.fontName,
      "serif family=4 must resolve a different face from sans-serif: serif=\(serifFont.fontName) sans=\(sansFont.fontName)"
    )

    // 3. font-stretch (50% condensed vs 150% expanded) MUST change measured width on SF Pro!
    let normalStretch = measureOne(sample) { s, _ in s.stretch = 100 }
    let condensed = measureOne(sample) { s, _ in s.stretch = 50 }
    let expanded = measureOne(sample) { s, _ in s.stretch = 150 }
    check(
      condensed.width < normalStretch.width && expanded.width > normalStretch.width,
      "font-stretch must affect measured width: condensed=\(condensed.width) normal=\(normalStretch.width) expanded=\(expanded.width)"
    )

    // 4. font-variation-settings ("wdth" 60 vs "wdth" 140) MUST change measured width.
    let varNarrow = measureOne(sample) { s, arena in
      let v = Array("\"wdth\" 60".utf8)
      s.variations_offset = UInt32(arena.count)
      s.variations_count = UInt32(v.count)
      arena.append(contentsOf: v)
    }
    let varWide = measureOne(sample) { s, arena in
      let v = Array("\"wdth\" 140".utf8)
      s.variations_offset = UInt32(arena.count)
      s.variations_count = UInt32(v.count)
      arena.append(contentsOf: v)
    }
    check(
      varWide.width > varNarrow.width + 10,
      "font-variation-settings wdth must affect measured width: narrow=\(varNarrow.width) wide=\(varWide.width)"
    )

    // 5. font-feature-settings ("tnum" 1 vs "pnum" 1) and ligatures resolve distinct CTFont feature attributes.
    let featBytes = Array("\"tnum\" 1".utf8)
    var featStyle = ExactSceneResolvedStyle()
    featStyle.size = 24
    featStyle.weight = 400
    featStyle.ligatures = 2 // no-common-ligatures
    featStyle.features_offset = 0
    featStyle.features_count = UInt32(featBytes.count)
    let featFont = featBytes.withUnsafeBufferPointer { MeasurementFont(featStyle, $0).resolve() }
    let ctFeatures = CTFontDescriptorCopyAttribute(
      CTFontCopyFontDescriptor(featFont as CTFont), kCTFontFeatureSettingsAttribute
    ) as? [[CFString: Any]] ?? []
    check(
      !ctFeatures.isEmpty,
      "ligatures + font-feature-settings must be attached to resolved CTFont descriptor"
    )

    // 5b. font-optical-sizing: none (optical = 1) disables optical size variation on SF Pro.
    var optStyle = ExactSceneResolvedStyle()
    optStyle.size = 24
    optStyle.weight = 400
    optStyle.optical = 1
    let optFont = emptyBytes.withUnsafeBufferPointer { MeasurementFont(optStyle, $0).resolve() }
    let optAttr = CTFontDescriptorCopyAttribute(
      CTFontCopyFontDescriptor(optFont as CTFont), kCTFontOpticalSizeAttribute
    ) as? String
    check(
      optAttr == "none",
      "optical=1 must set kCTFontOpticalSizeAttribute to \"none\"; got \(String(describing: optAttr))"
    )

    // 6. Plain system tabular-nums ASCII fast path still matches NSString exact width!
    let digits = "$1,234.56"
    let tabMetrics = measureOne(digits) { s, _ in s.numeric = 1 }
    let refFont = typographyFont(UIFont.systemFont(ofSize: 24, weight: .regular), 0, 1)
    let refWidth = Float(ceil((digits as NSString).size(withAttributes: [.font: refFont]).width))
    check(
      tabMetrics.width == refWidth,
      "plain tabular-nums ASCII fast path must match NSString width: got=\(tabMetrics.width) ref=\(refWidth)"
    )

    print("TEXT_MEASUREMENT_FULL_TYPOGRAPHY_PASSED")
    exit(0)
  }
}
"#;

#[test]
fn text_measurement_resolves_family_stretch_optical_variations_and_features() {
    let tm_src = ["TextMeasurement", "FittingWidth"]
        .map(|name| {
            fs::read_to_string(repo_root().join(format!("apple/swift/{name}.swift"))).unwrap()
        })
        .join("\n");
    let tmt_src =
        fs::read_to_string(repo_root().join("apple/swift/TextMeasureTypography.swift")).unwrap();
    let typo_src = ["swift/Typography", "fonts/FaceOptionsStub"]
        .map(|name| fs::read_to_string(repo_root().join(format!("apple/{name}.swift"))).unwrap())
        .join("\n");
    let ts_src = fs::read_to_string(repo_root().join("apple/swift/TextStyle.swift")).unwrap();
    let tmp = tempfile::tempdir().unwrap();
    let tm_path = tmp.path().join("TextMeasurement.swift");
    let tmt_path = tmp.path().join("TextMeasureTypography.swift");
    let typo_path = tmp.path().join("Typography.swift");
    let ts_path = tmp.path().join("TextStyle.swift");
    let harness_path = tmp.path().join("Harness.swift");
    let bin = tmp.path().join("text_measure_fix");

    fs::write(&tm_path, &tm_src).unwrap();
    fs::write(&tmt_path, &tmt_src).unwrap();
    fs::write(&typo_path, &typo_src).unwrap();
    fs::write(&ts_path, &ts_src).unwrap();
    fs::write(&harness_path, TEXT_MEASURE_HARNESS).unwrap();
    let defines = ["TYPOGRAPHY"];
    compile_swift(
        &[&tm_path, &tmt_path, &typo_path, &ts_path, &harness_path],
        &defines,
        &bin,
    );

    // W1 seed: dropping applyMeasurementTypography + family resolution must fail!
    let seeded_tm = tm_src
        .replacen("switch family {", "switch UInt32(0) {", 1)
        .replacen(
            "guard !key.usesPlainSystemFont else { return font }",
            "guard false else { return base }",
            1,
        );
    assert_ne!(
        seeded_tm, tm_src,
        "W1 TextMeasurement seed anchor must exist"
    );
    let seeded_tm_path = tmp.path().join("TextMeasurementSeed.swift");
    let seeded_bin = tmp.path().join("text_measure_seed");
    fs::write(&seeded_tm_path, &seeded_tm).unwrap();
    compile_swift(
        &[
            &seeded_tm_path,
            &tmt_path,
            &typo_path,
            &ts_path,
            &harness_path,
        ],
        &defines,
        &seeded_bin,
    );

    let Some(sim) = acquire_simulator() else {
        eprintln!("no simulator runtime; verified compilation only");
        return;
    };
    let res = run_on_sim(&sim, &bin);
    let stdout = String::from_utf8_lossy(&res.stdout);
    let stderr = String::from_utf8_lossy(&res.stderr);
    assert!(
        res.status.success() && stdout.contains("TEXT_MEASUREMENT_FULL_TYPOGRAPHY_PASSED"),
        "TextMeasurement test failed:\nstdout:\n{stdout}\nstderr:\n{stderr}"
    );
    let seeded_res = run_on_sim(&sim, &seeded_bin);
    assert!(
        !seeded_res.status.success(),
        "W1 seeded TextMeasurement dropping family/stretch/variations MUST fail"
    );

    // Also verify TextMeasurement.swift compiles cleanly against TextMeasureLabel.swift
    // (the non-TYPOGRAPHY build configuration used by apps without typography rows).
    let tml_src =
        fs::read_to_string(repo_root().join("apple/swift/TextMeasureLabel.swift")).unwrap();
    let tml_path = tmp.path().join("TextMeasureLabel.swift");
    let label_harness_path = tmp.path().join("LabelHarness.swift");
    let label_bin = tmp.path().join("text_measure_label_check");
    fs::write(&tml_path, &tml_src).unwrap();
    fs::write(
        &label_harness_path,
        concat!(
            include_str!("LabelWidths.swift"),
            "\n",
            include_str!("../../../fonts/FaceOptionsStub.swift")
        ),
    )
    .unwrap();
    compile_swift(
        &[&tm_path, &tml_path, &ts_path, &label_harness_path],
        &[],
        &label_bin,
    );
    let widths = run_on_sim(&sim, &label_bin);
    let widths = String::from_utf8_lossy(&widths.stdout);
    assert!(widths.contains("LABEL_WIDTHS PASSED"), "{widths}");
}

#[test]
fn variable_font_weights_match_in_the_label_and_worker() {
    let root = repo_root();
    let tmp = tempfile::tempdir().unwrap();
    let bin = tmp.path().join("weights");
    // Inter with the drawing for titles as its default. A named instance then holds the optical size of small text.
    let mut font = fs::read(root.join("web/tests/fixtures/InterVariable.ttf")).unwrap();
    let mut tables = font[12..].chunks(16);
    let fvar = tables.find(|table| table.starts_with(b"fvar")).unwrap();
    let axis = u32::from_be_bytes(fvar[8..12].try_into().unwrap()) as usize + 16;
    assert_eq!(font[axis..axis + 4], *b"opsz");
    font.copy_within(axis + 12..axis + 16, axis + 8);
    fs::write(tmp.path().join("InterVariable.ttf"), font).unwrap();
    fs::write(
        tmp.path().join("font-stacks.json"),
        r#"{
          "stacks":{"8":["Brand"],"9":["Brand","system-ui"],"10":["Pinned"],"11":["Georgia"]},
          "faces":{
            "Brand":[{"source":"InterVariable.ttf","weight":350,"weightMax":650}],
            "Pinned":[{"source":"InterVariable.ttf","weight":525}]
          }
        }"#,
    )
    .unwrap();
    let source = root.join("apple/fonts/FontsHost.swift");
    let probe = root.join("apple/tool/tests/typography/VariableWeight.swift");
    let options = root.join("apple/fonts/FaceOptionsStub.swift");
    compile_swift(&[&source, &options, &probe], &[], &bin);
    let sim = acquire_simulator().expect("an iOS simulator for font resolution");
    let result = run_on_sim(&sim, &bin);
    assert!(result.status.success(), "{result:?}");
    assert!(String::from_utf8_lossy(&result.stdout).contains("Variable weights passed"));
}
