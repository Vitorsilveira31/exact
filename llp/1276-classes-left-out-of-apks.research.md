# LLP 1276: Classes left out of APKs

**Type:** Research
**Status:** Draft
**Systems:** Android packaging and host tests
**Related:** LLP 1275, LLP 1172 P9 and P15, LLP 1172.008.002 D3

## How often does a class need three edits?

The first seven commits after LLP 1275 changed none of its registration points. To find the next cost, take the 210 commits from `bbb808c645` exclusive to `521d7e503c` inclusive. Count a path once per commit with `git log --name-only`. Thirteen touch all three of `android/hybrid/build.sh`, `android/tool/src/hybrid_verify/package.rs` and `android/hybrid/tests/jvm_regressions.rs`. A feature can legitimately need code in all three.

Compare the class names themselves at the endpoints. At the end of the sample the shell builder leaves 104 classes out of every host archive where they appear. The Rust packager lists the same 104 plus five that the shell omits conditionally. Twelve of the 104 are new. Each new name entered both builders. Six also entered the plain JVM test as required deletions. Four more entered a later list of optional deletions.

## Does the test exercise the shipping class set?

At the same revision, compile the plain Kotlin inputs selected by `jvm_regressions.rs` with Android 36. Of 349 classes under `exact/android`, 101 belong to the 104. The test removes 57 before its first scan for unwanted symbols, then 17 when present, then two before an image check. That leaves 25 available to satisfy calls that a packaged app cannot make. This is a difference in coverage. A call that actually depends on one of those classes would need a failing example.

Use [one list for both builders](1276.000-compile-only-classes.plan.md), [shipping and caching that list](1276.001-the-android-host-recipe.plan.md) and [running the plain host without those classes](1276.002-the-plain-host-classpath.plan.md). Keep the set in each shipping archive unchanged. Preserve failures for missing expected test classes and independent checks on runtime code. For the twelve additions, this would reduce registrations from 34 to 18. The builders need twelve shared entries in place of 24 separate ones. The test keeps six independent expectations out of its ten entries. This counts only the names in these three places.

## Which classes survive?

On the sample tree, run the shell recipe against 118 class paths including five runtime controls. All 64 combinations of the six shell flags preserve the previous membership. The Rust tool gives the same omissions as its predecessor across 16 combinations of four optional source files. On the compiled plain input, the installed shell recipe and JVM setup each keep the same 239 files as the original shell builder, with identical SHA-256 digests. In addition to the 25 common omissions, the test now removes the two image size stubs.

The bound dash feature at `44c9609032` illustrates the cost outside the sample. It adds the same class to both builders. With that feature the shared list has 105 entries. A new Kotlin source can still emit an unexpected helper. Inspect the compiled output when adding one.
