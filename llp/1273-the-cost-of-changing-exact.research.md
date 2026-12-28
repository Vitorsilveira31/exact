# LLP 1273: The cost of changing Exact

**Type:** Research
**Status:** Draft
**Systems:** Compiler, hosts, module runtime and app tests
**Related:** LLP 1177.010.000, LLP 1172 P9, P11 and P15, LLP 1207 D5

## Where a change spreads

An author who adds an iOS tab icon has to decide something about a Mac build. That decision is useful. Writing the same decision into several files gives a later edit several ways to get it wrong.

The sample runs from `fd35a621a9` to `54d2a87465` on December 19–26, 2026. Count each of the 3,877 commits once per path with `git log --no-renames --name-only`. Count a pair only when the same commit edits both. A pair tells us where to read the patch. It cannot tell us whether either edit was unnecessary.

| Pair | Commits together | What to inspect |
|---|---:|---|
| `apple/tool/src/build/core_product.rs` and `host/macos/src/select.rs` | 73 | In 23 the Mac diff only added rows of the form `name: false,` |
| `web/src/projection.rs` and `web/src/resource.rs` | 50 | Which plan decides whether a page changes after publication |
| `contract/cli/src/admission_sites.rs` and `contract/lower/src/sites.rs` | 40 | Who decides what an operation means and who locates its source |

Apply `piece-table/src/source.rs` from the second revision to tracked files of both. Counted source grew from 1,495,278 to 1,743,848 lines, including tools and some inline tests. Files excluded by the test naming rule gained 601,796 physical lines, including fixtures. These costs differ from download size. For the same earlier Shop source, the total uncompressed static publication fell from 393,704 to 384,642 bytes. A directory total includes files a visit may never fetch.

## What to preserve

Try all 29 earlier top-level app entries plus `apps/notes/release` with both CLIs. Run `exact check HOST app.contract --json` for web, iOS, Android, macOS and Linux in each directory. Of 150 pairs, 118 passed twice, two began passing and seven stopped. Of the other 23, four web pairs lacked inputs. Several examples target a single host. Two new refusals found real accessibility faults. These figures describe compatibility of checks. Only executing the journey can show it works.

The five remaining new refusals include two for Duo Lab. The later iOS source passes. On Android the earlier computed padding and later missing native module fail different checks. Caltrain's iframe message handler on Android and Fieldbook's TypeScript check at `checkpointDraft` on iOS and Android also fail on the later sources. Keep these as compatibility questions until the relevant host behavior is established.

## What the trials bought

Count physical lines with `git diff --numstat` from `c5c3588780` over the changed source and tests. The 39 files go from 30,178 to 30,188 lines, with 509 additions and 499 removals. Files outside the test naming convention lose 67 lines. These include inline tests. The design record is separate. These local changes leave the week's overall source growth an open question.

| Trial | Before | After | Reason to keep it |
|---|---:|---:|---|
| [Apple](1273.000-apple-feature-selection.plan.md) | 12,087 | 12,087 | The Mac selector loses 27 constant rows and still refuses a missing shared field. |
| [Contract](1273.001-contract-checks.plan.md) | 5,478 | 5,462 | An optional source site loses its second initializer. One reader resolves a shadowed clipboard command. |
| [Web](1273.002-web-runtime-selection.plan.md) | 4,046 | 4,059 | Three live decisions and two turn decisions have one definition each. All 26 published files agree. |
| [Notes](1273.003-one-notes-journey.plan.md) | 1,440 | 1,451 | Six journeys run on both drivers. A separate case preserves their different direct-entry behavior. |
| [Packages](1273.004-optional-package-boundaries.plan.md) | 7,127 | 7,129 | One lease check protects four hosts. A stale grant and a refused reply expose distinct failures. |

Withdraw the terminal summary. Shop's repeated color warnings include different repairs. Keep the narrower source and admission changes. The structured Shop check has the same 108 findings and differs only in receipt time.

## How to decide

For the next comparable change, count the decisions an author must repeat and identify the working example that catches a mistake. Include adapters, tests, build inputs and any new dependency. Keep a change that removes a repeated rule or restores a broken journey without losing a refusal. Review the shared foundation, hosts and optional packages separately under LLP 1177.010.000.

The historical edits give a way to test the effect of today's design. Repeat the counts on actual future edits before attributing a lower rate of joint changes to these trials.
