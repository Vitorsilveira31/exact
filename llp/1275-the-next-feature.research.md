# LLP 1275: The next feature

**Type:** Research
**Status:** Draft
**Systems:** Android builds, core linking and Contract admission
**Related:** LLP 1273, LLP 1274, LLP 1172 P15

## What had to change together?

Between `0dc1f7a7a2` and `02348f4f69`, 118 changes landed. Count net additions with `git diff` at those endpoints. Eight new plan questions reached Android. They cover drag timelines, exit motion, hover, motion transactions, orientation lock, scroll snapping events, vertical input and video alpha. Each added a query and a variable in separate lists in `android/hybrid/plan-features.sh`, and a help entry and a matching arm in `engine/core-link/src/bin/exact-core-link.rs`.

The four edits contain two decisions. The tool knows how to answer. The build knows which answer it needs and what to call it. With 108 questions a misplaced variable can take another feature's value. The tool already answers `--has-scroll-drags` without listing it in help. The tool also offers `--has-tier2` where the builder asks for `--tier2-text` to get a diagnostic.

In the same interval the compiler gained a check on Android drag timelines. Two callers had to register it. A missed registration previously let saved plans with a runtime dial pass on six unsupported targets (LLP 1274.002).

## What changes for an author

Compare those eight additions with [the build](1275.000-android-plan-answers.plan.md) and [the tool](1275.001-core-link-queries.plan.md). Each takes one predicate row and one build row. Across the eight additions this reduces the 32 registrations to 16. An app file or a nonbinary answer still takes explicit handling in the tool. Implementing the feature itself, selecting native code and testing its behavior remain separate work.

In [the compiler](1275.002-checks-on-plan-rows.plan.md), eight checks in two groups each have one registration. A new rule like the Android drag check takes one call. Five checks still appear in both callers to keep the two orders visible.

The focus, control-update and bidirectional-text probes still choose their own compiler inputs. LLP 1274.001 gives the builder that the other probes share and the cost of its second release build.
