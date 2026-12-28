# LLP 1274: Where tests repeat the product

**Type:** Research
**Status:** Draft
**Systems:** Android device tests and Contract admission
**Related:** LLP 1273, LLP 1207 D7, LLP 1177.010 W5 and W6

## Which lines cost another edit?

Test paths gained 601,796 lines in the week measured by LLP 1273. Of those, 65,234 were under `apple/tool/tests`, 37,068 under `android/hybrid/tests` and 33,983 under `contract/cli/tests`. These are net changes including fixtures. A target of 10,000 deletions would reward removing examples even when the decisions they exercise differ.

At `c2682339de`, scan tracked Rust, Swift, Kotlin, JavaScript, TypeScript and Contract files under the same test naming rule. Strip surrounding whitespace, blank lines and lines starting with `//`. Count each line covered by a repeated run of nine lines once at the later occurrence. This finds about 53,000 lines across the checkout, including vendored examples. This is a search aid. Read each candidate against the rule that might change.

| Candidate | Cost of the next edit |
|---|---|
| Android device selection | Eight copies decide when a device is busy. A fix must reach all eight. |
| Android APKs | Five probes choose Kotlin inputs separately from the release builder. A new optional source can break all five. The history mutation already misses its anchor because startup does more work before the first drain. |
| Contract | Eleven checks appear in both paths. One more, for a runtime dial, is missing from saved plan admission on six targets. |
| Apple | The rows in `apple/tool/tests/navigation/fold_seeds.rs` look alike. Each supplies its own change and observed failure. Keep the cases. |
| Web and packages | Selected pages use the same runtime predicates. Four packages use the same lease traversal. Their different page inputs and reply formats still need separate decisions. |

## What earns its place

Keep a change when it removes a repeated decision and its callers still catch the same defects. Count lines in source and tests separately from this record. Preserve selectable tests and diagnostic order. A change in target behavior needs a failing example and a governing rule. A failed build, a missing device or a mutation that missed its target cannot count as catching a defect.

## Results

Measure physical lines with `git diff --numstat` from `c2682339de`. Count the new helper and compiler tests. Keep the design record separate.

| Files | Before | After | Decision |
|---|---:|---:|---|
| Android tests | 7,479 | 6,520 | Share [device setup](1274.000-android-probe-lifetime.plan.md) and use the [release builder for history](1274.001-android-seeded-builds.plan.md). |
| Contract tests | 458 | 502 | Reopen an encoded plan and check all seven targets. |
| Contract compiler | 1,579 | 1,584 | Use [one rule for runtime dials](1274.002-contract-host-checks.plan.md). Keep distinct diagnostic orders. |

The 13 files lose 910 lines. The scan gives no basis for cutting 10,000 safely. The history check still depends on one line of the build recipe and costs a second release build.
