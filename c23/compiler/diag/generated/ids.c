// exact-diag/out/ids.rs
#include "../diag.h"

// ids.rs:2-2
const struct id CLI_MISSING_VERB = {.name = TEXT("cli.missing-verb"),
                                    .class = DIAG_CLASS_USAGE,
                                    .severity = SEVERITY_ERROR,
                                    .title = TEXT("No verb was given")};

// ids.rs:4-4
const struct id CLI_UNKNOWN_VERB = {.name = TEXT("cli.unknown-verb"),
                                    .class = DIAG_CLASS_USAGE,
                                    .severity = SEVERITY_ERROR,
                                    .title = TEXT("The verb is not in the operation table")};

// ids.rs:6-6
const struct id CLI_HOST_UNSUPPORTED = {.name = TEXT("cli.host-unsupported"),
                                        .class = DIAG_CLASS_USAGE,
                                        .severity = SEVERITY_ERROR,
                                        .title = TEXT("The verb does not run on that host")};

// ids.rs:8-8
const struct id CLI_UNEXPECTED_ARGUMENT = {.name = TEXT("cli.unexpected-argument"),
                                           .class = DIAG_CLASS_USAGE,
                                           .severity = SEVERITY_ERROR,
                                           .title =
                                               TEXT("The command has more arguments than the verb takes")};

// ids.rs:10-10
const struct id CLI_MISSING_ARGUMENT = {.name = TEXT("cli.missing-argument"),
                                        .class = DIAG_CLASS_USAGE,
                                        .severity = SEVERITY_ERROR,
                                        .title = TEXT("The verb needs a host or target that was not given")};

// ids.rs:12-12
const struct id CLI_UNKNOWN_FLAG = {.name = TEXT("cli.unknown-flag"),
                                    .class = DIAG_CLASS_USAGE,
                                    .severity = SEVERITY_ERROR,
                                    .title = TEXT("The flag is not one the verb takes")};

// ids.rs:14-14
const struct id CLI_INTERNAL = {.name = TEXT("cli.internal"),
                                .class = DIAG_CLASS_INTERNAL,
                                .severity = SEVERITY_ERROR,
                                .title = TEXT("exact failed inside itself")};

// ids.rs:16-16
const struct id CLI_ARGUMENT_ENCODING = {.name = TEXT("cli.argument-encoding"),
                                         .class = DIAG_CLASS_USAGE,
                                         .severity = SEVERITY_ERROR,
                                         .title = TEXT("An argument is not UTF-8")};

// ids.rs:18-18
const struct id CLI_OUTPUT_FAILED = {.name = TEXT("cli.output-failed"),
                                     .class = DIAG_CLASS_ENVIRONMENT,
                                     .severity = SEVERITY_ERROR,
                                     .title = TEXT("The result could not be printed")};

// ids.rs:20-20
const struct id EXPLAIN_UNKNOWN_ID = {.name = TEXT("explain.unknown-id"),
                                      .class = DIAG_CLASS_USAGE,
                                      .severity = SEVERITY_ERROR,
                                      .title = TEXT("No diagnostic has that id")};

// ids.rs:22-22
const struct id FIX_IO_FAILED = {.name = TEXT("fix.io-failed"),
                                 .class = DIAG_CLASS_FINDING,
                                 .severity = SEVERITY_ERROR,
                                 .title = TEXT("A file is not replaceable whole, or replacing it failed")};

// ids.rs:24-24
const struct id FIX_RECORDS_MALFORMED = {.name = TEXT("fix.records-malformed"),
                                         .class = DIAG_CLASS_USAGE,
                                         .severity = SEVERITY_ERROR,
                                         .title = TEXT("The records file cannot be read as records")};

// ids.rs:26-26
const struct id FIX_STALE_REVISION = {.name = TEXT("fix.stale-revision"),
                                      .class = DIAG_CLASS_FINDING,
                                      .severity = SEVERITY_ERROR,
                                      .title = TEXT("A file changed after its fix was computed")};

// ids.rs:28-28
const struct id FIX_EDIT_INVALID = {.name = TEXT("fix.edit-invalid"),
                                    .class = DIAG_CLASS_FINDING,
                                    .severity = SEVERITY_ERROR,
                                    .title = TEXT("An edit does not fit its file")};

// ids.rs:30-30
const struct id FIX_NOT_MACHINE_APPLICABLE = {.name = TEXT("fix.not-machine-applicable"),
                                              .class = DIAG_CLASS_FINDING,
                                              .severity = SEVERITY_ERROR,
                                              .title = TEXT("An edit needs a reader")};

// ids.rs:32-32
const struct id FIX_UNREPAIRED = {.name = TEXT("fix.unrepaired"),
                                  .class = DIAG_CLASS_FINDING,
                                  .severity = SEVERITY_ERROR,
                                  .title = TEXT("An error record has no edit to apply")};

// ids.rs:34-34
const struct id GOVERNS_UNGOVERNED = {.name = TEXT("governs.ungoverned"),
                                      .class = DIAG_CLASS_FINDING,
                                      .severity = SEVERITY_ERROR,
                                      .title = TEXT("No LLP governs the path")};

// ids.rs:36-36
const struct id GOVERNS_UNKNOWN_LLP = {.name = TEXT("governs.unknown-llp"),
                                       .class = DIAG_CLASS_FINDING,
                                       .severity = SEVERITY_ERROR,
                                       .title = TEXT("A citation names an LLP with no document")};

// ids.rs:38-38
const struct id GOVERNS_MALFORMED = {.name = TEXT("governs.malformed"),
                                     .class = DIAG_CLASS_FINDING,
                                     .severity = SEVERITY_ERROR,
                                     .title = TEXT("A file governs reads does not hold to its form")};

// ids.rs:40-40
const struct id GOVERNS_NO_RECORD = {.name = TEXT("governs.no-record"),
                                     .class = DIAG_CLASS_ENVIRONMENT,
                                     .severity = SEVERITY_ERROR,
                                     .title = TEXT("No design record answers here")};

// ids.rs:42-42
const struct id CLI_ARGUMENT_MALFORMED = {.name = TEXT("cli.argument-malformed"),
                                          .class = DIAG_CLASS_USAGE,
                                          .severity = SEVERITY_ERROR,
                                          .title = TEXT("A named argument's value is not of its type")};

// ids.rs:44-44
const struct id SESSION_NO_APP = {.name = TEXT("session.no-app"),
                                  .class = DIAG_CLASS_USAGE,
                                  .severity = SEVERITY_ERROR,
                                  .title = TEXT("No app the session can run")};

// ids.rs:46-46
const struct id SESSION_NOT_RUNNING = {.name = TEXT("session.not-running"),
                                       .class = DIAG_CLASS_USAGE,
                                       .severity = SEVERITY_ERROR,
                                       .title = TEXT("No session runs for this app")};

// ids.rs:48-48
const struct id SESSION_NO_TARGET = {.name = TEXT("session.no-target"),
                                     .class = DIAG_CLASS_FINDING,
                                     .severity = SEVERITY_ERROR,
                                     .title = TEXT("No node carries the test id")};

// ids.rs:50-50
const struct id SESSION_NO_SELECTION = {.name = TEXT("session.no-selection"),
                                        .class = DIAG_CLASS_FINDING,
                                        .severity = SEVERITY_ERROR,
                                        .title = TEXT("No selected node is mounted")};

// ids.rs:52-52
const struct id SESSION_EXPECTATION = {.name = TEXT("session.expectation"),
                                       .class = DIAG_CLASS_FINDING,
                                       .severity = SEVERITY_ERROR,
                                       .title = TEXT("The edit differs from the expectation")};

// ids.rs:54-54
const struct id SESSION_NOTHING_TO_UNDO = {.name = TEXT("session.nothing-to-undo"),
                                           .class = DIAG_CLASS_FINDING,
                                           .severity = SEVERITY_ERROR,
                                           .title = TEXT("The host has no accepted source edit to undo")};

// ids.rs:56-56
const struct id SESSION_SOURCE_MOVED = {.name = TEXT("session.source-moved"),
                                        .class = DIAG_CLASS_FINDING,
                                        .severity = SEVERITY_ERROR,
                                        .title = TEXT("The source file changed since the edit")};

// ids.rs:58-58
const struct id SESSION_REFUSED = {.name = TEXT("session.refused"),
                                   .class = DIAG_CLASS_FINDING,
                                   .severity = SEVERITY_ERROR,
                                   .title = TEXT("The app's engine refused the operation")};

// ids.rs:60-60
const struct id SESSION_STALE_GENERATION = {.name = TEXT("session.stale-generation"),
                                            .class = DIAG_CLASS_FINDING,
                                            .severity = SEVERITY_ERROR,
                                            .title = TEXT("The restore abandoned this request's release")};

// ids.rs:62-62
const struct id SESSION_CONFLICTING_ARGUMENTS = {.name = TEXT("session.conflicting-arguments"),
                                                 .class = DIAG_CLASS_USAGE,
                                                 .severity = SEVERITY_ERROR,
                                                 .title = TEXT("The arguments do not make one request")};

// ids.rs:64-64
const struct id SESSION_WAIT_MISSED = {.name = TEXT("session.wait-missed"),
                                       .class = DIAG_CLASS_FINDING,
                                       .severity = SEVERITY_ERROR,
                                       .title = TEXT("The wait's condition did not hold within its bound")};

// ids.rs:66-66
const struct id SESSION_UNKNOWN_CHECKPOINT = {.name = TEXT("session.unknown-checkpoint"),
                                              .class = DIAG_CLASS_USAGE,
                                              .severity = SEVERITY_ERROR,
                                              .title =
                                                  TEXT("The checkpoint is not on this session's journal")};

// ids.rs:68-68
const struct id SESSION_NOT_REPRODUCED = {.name = TEXT("session.not-reproduced"),
                                          .class = DIAG_CLASS_FINDING,
                                          .severity = SEVERITY_ERROR,
                                          .title = TEXT("Replaying the checkpoint gave other turn records")};

// ids.rs:70-70
const struct id SESSION_WHY_UNANSWERED = {.name = TEXT("session.why-unanswered"),
                                          .class = DIAG_CLASS_FINDING,
                                          .severity = SEVERITY_ERROR,
                                          .title = TEXT("The record does not answer for the subject")};

// ids.rs:72-72
const struct id VERIFY_FALSE = {.name = TEXT("verify.false"),
                                .class = DIAG_CLASS_FINDING,
                                .severity = SEVERITY_ERROR,
                                .title = TEXT("A fact the app does not hold")};

// ids.rs:74-74
const struct id VERIFY_INCOMPLETE = {.name = TEXT("verify.incomplete"),
                                     .class = DIAG_CLASS_FINDING,
                                     .severity = SEVERITY_ERROR,
                                     .title = TEXT("Verification coverage is incomplete")};

// ids.rs:76-76
const struct id ANALYZE_READ_AFTER_ASSIGN = {.name = TEXT("analyze-read-after-assign"),
                                             .class = DIAG_CLASS_FINDING,
                                             .severity = SEVERITY_ERROR,
                                             .title =
                                                 TEXT("An action reads a state after it assigns that state")};

// ids.rs:78-78
const struct id LOWER_CONTROL_UNNAMED = {.name = TEXT("lower-control-unnamed"),
                                         .class = DIAG_CLASS_FINDING,
                                         .severity = SEVERITY_ERROR,
                                         .title = TEXT("A control has no accessible name")};

// ids.rs:80-80
const struct id LOWER_CONTROL_IMAGE_UNNAMED = {.name = TEXT("lower-control-image-unnamed"),
                                               .class = DIAG_CLASS_FINDING,
                                               .severity = SEVERITY_ERROR,
                                               .title = TEXT("A control shows only an image with no name")};

// ids.rs:82-82
const struct id LOWER_PRESS_NOT_CONTROL = {.name = TEXT("lower-press-not-control"),
                                           .class = DIAG_CLASS_FINDING,
                                           .severity = SEVERITY_ERROR,
                                           .title = TEXT("`press` on an element that is no control")};

// ids.rs:84-84
const struct id STUDIO_UNKNOWN = {.name = TEXT("studio.unknown"),
                                  .class = DIAG_CLASS_FINDING,
                                  .severity = SEVERITY_ERROR,
                                  .title = TEXT("Board unknown refusal")};

// ids.rs:86-86
const struct id STUDIO_DECLARED = {.name = TEXT("studio.declared"),
                                   .class = DIAG_CLASS_FINDING,
                                   .severity = SEVERITY_ERROR,
                                   .title = TEXT("Board declared refusal")};

// ids.rs:88-88
const struct id STUDIO_NO_HOST = {.name = TEXT("studio.no-host"),
                                  .class = DIAG_CLASS_FINDING,
                                  .severity = SEVERITY_ERROR,
                                  .title = TEXT("Board no-host refusal")};

// ids.rs:90-90
const struct id STUDIO_LIVE_BOUND = {.name = TEXT("studio.live-bound"),
                                     .class = DIAG_CLASS_FINDING,
                                     .severity = SEVERITY_ERROR,
                                     .title = TEXT("Board live-bound refusal")};

// ids.rs:92-92
const struct id STUDIO_NOT_REPRODUCED = {.name = TEXT("studio.not-reproduced"),
                                         .class = DIAG_CLASS_FINDING,
                                         .severity = SEVERITY_ERROR,
                                         .title = TEXT("Board not-reproduced refusal")};

// ids.rs:94-94
const struct id STUDIO_EDIT = {.name = TEXT("studio.edit"),
                               .class = DIAG_CLASS_FINDING,
                               .severity = SEVERITY_ERROR,
                               .title = TEXT("Board edit refusal")};

// ids.rs:96-96
const struct id FORMA_INHERIT_COMPUTED = {.name = TEXT("forma.inherit-computed"),
                                          .class = DIAG_CLASS_FINDING,
                                          .severity = SEVERITY_ERROR,
                                          .title =
                                              TEXT("An inherited dial supplies no value to compute with")};

// ids.rs:98-98
const struct id LOWER_FIELD_INVISIBLE = {.name = TEXT("lower-field-invisible"),
                                         .class = DIAG_CLASS_FINDING,
                                         .severity = SEVERITY_WARNING,
                                         .title = TEXT("A text field shows nothing on iOS")};

// ids.rs:100-100
const struct id LOWER_TERMINATION_BOUND = {.name = TEXT("lower-termination-bound"),
                                           .class = DIAG_CLASS_FINDING,
                                           .severity = SEVERITY_WARNING,
                                           .title = TEXT("An evaluation may exceed the list-step limit")};

// ids.rs:102-102
const struct id DEV_NO_APP = {.name = TEXT("dev.no-app"),
                              .class = DIAG_CLASS_USAGE,
                              .severity = SEVERITY_ERROR,
                              .title = TEXT("No app.contract in the current directory")};

// ids.rs:104-104
const struct id DEV_REFUSED = {.name = TEXT("dev.refused"),
                               .class = DIAG_CLASS_ENVIRONMENT,
                               .severity = SEVERITY_ERROR,
                               .title = TEXT("`exact dev` could not build or launch the app")};

// ids.rs:106-106
const struct id CHECK_FINDING = {.name = TEXT("check.finding"),
                                 .class = DIAG_CLASS_FINDING,
                                 .severity = SEVERITY_ERROR,
                                 .title = TEXT("Contract compiler check reported an error")};

// ids.rs:108-108
const struct id CHECK_WARNING = {.name = TEXT("check.warning"),
                                 .class = DIAG_CLASS_FINDING,
                                 .severity = SEVERITY_WARNING,
                                 .title = TEXT("Contract compiler check reported a warning")};

// ids.rs:110-110
const struct id FMT_UNFORMATTED = {.name = TEXT("fmt.unformatted"),
                                   .class = DIAG_CLASS_FINDING,
                                   .severity = SEVERITY_ERROR,
                                   .title = TEXT("Contract source file is not formatted")};

// ids.rs:112-112
const struct id BUILD_RELEASE_REQUIRES_CATALOGUE_LINK = {
    .name = TEXT("build.release-requires-catalogue-link"),
    .class = DIAG_CLASS_FINDING,
    .severity = SEVERITY_ERROR,
    .title = TEXT("Release iOS builds require per-app catalogu"
                  "e linking")};

// ids.rs:114-114
const struct id BUILD_HOST_UNAVAILABLE = {.name = TEXT("build.host-unavailable"),
                                          .class = DIAG_CLASS_ENVIRONMENT,
                                          .severity = SEVERITY_ERROR,
                                          .title =
                                              TEXT("The developer host is missing a build prerequisite")};

// ids.rs:116-116
const struct id BUILD_SIGNING_UNAVAILABLE = {.name = TEXT("build.signing-unavailable"),
                                             .class = DIAG_CLASS_ENVIRONMENT,
                                             .severity = SEVERITY_ERROR,
                                             .title = TEXT("Code signing is unavailable on this host")};

// ids.rs:118-118
const struct id BUILD_STAMP_REFUSED = {
    .name = TEXT("build.stamp-refused"),
    .class = DIAG_CLASS_FINDING,
    .severity = SEVERITY_ERROR,
    .title = TEXT("The app cannot be stamped onto the prebuilt iOS development h"
                  "ost")};

// ids.rs:120-120
const struct id FEEDBACK_AUDIT_INCOMPLETE = {.name = TEXT("feedback.audit-incomplete"),
                                             .class = DIAG_CLASS_FINDING,
                                             .severity = SEVERITY_ERROR,
                                             .title =
                                                 TEXT("Feedback session has unexplained blocking receipts")};

// ids.rs:122-122
const struct id PUSH_UNAVAILABLE = {.name = TEXT("push.unavailable"),
                                    .class = DIAG_CLASS_ENVIRONMENT,
                                    .severity = SEVERITY_ERROR,
                                    .title = TEXT("This CLI cannot publish an OTA update")};

// ids.rs:124-124
const struct id PUSH_EVOLUTION_REFUSED = {.name = TEXT("push.evolution-refused"),
                                          .class = DIAG_CLASS_FINDING,
                                          .severity = SEVERITY_ERROR,
                                          .title =
                                              TEXT("The candidate fails OTA persisted-state compatibility")};

// ids.rs:126-126
const struct id BUILD_ANDROID_REFUSED = {.name = TEXT("build.android-refused"),
                                         .class = DIAG_CLASS_FINDING,
                                         .severity = SEVERITY_ERROR,
                                         .title = TEXT("The Android builder could not package the app")};

// ids.rs:128-128
const struct id BUILD_ENTITLEMENTS_CONFLICT = {
    .name = TEXT("build.entitlements-conflict"),
    .class = DIAG_CLASS_FINDING,
    .severity = SEVERITY_ERROR,
    .title = TEXT("The Mac build cannot safely publish the entitlements "
                  "plist")};

// ids.rs:130-130
const struct id BUILD_PRODUCER_UNAVAILABLE = {.name = TEXT("build.producer-unavailable"),
                                              .class = DIAG_CLASS_FINDING,
                                              .severity = SEVERITY_ERROR,
                                              .title = TEXT("No package producer is installed")};

// ids.rs:132-132
const struct id PUSH_UPDATE_REFUSED = {.name = TEXT("push.update-refused"),
                                       .class = DIAG_CLASS_FINDING,
                                       .severity = SEVERITY_ERROR,
                                       .title = TEXT("The update comparison could not complete")};

// ids.rs:134-134
const struct id SIGN_REFUSED = {.name = TEXT("sign.refused"),
                                .class = DIAG_CLASS_FINDING,
                                .severity = SEVERITY_ERROR,
                                .title = TEXT("Offline update signing could not complete")};

// ids.rs:136-136
static const struct id IDS_ALL_1[] = {
    CLI_MISSING_VERB,
    CLI_UNKNOWN_VERB,
    CLI_HOST_UNSUPPORTED,
    CLI_UNEXPECTED_ARGUMENT,
    CLI_MISSING_ARGUMENT,
    CLI_UNKNOWN_FLAG,
    CLI_INTERNAL,
    CLI_ARGUMENT_ENCODING,
    CLI_OUTPUT_FAILED,
    EXPLAIN_UNKNOWN_ID,
    FIX_IO_FAILED,
    FIX_RECORDS_MALFORMED,
    FIX_STALE_REVISION,
    FIX_EDIT_INVALID,
    FIX_NOT_MACHINE_APPLICABLE,
    FIX_UNREPAIRED,
    GOVERNS_UNGOVERNED,
    GOVERNS_UNKNOWN_LLP,
    GOVERNS_MALFORMED,
    GOVERNS_NO_RECORD,
    CLI_ARGUMENT_MALFORMED,
    SESSION_NO_APP,
    SESSION_NOT_RUNNING,
    SESSION_NO_TARGET,
    SESSION_NO_SELECTION,
    SESSION_EXPECTATION,
    SESSION_NOTHING_TO_UNDO,
    SESSION_SOURCE_MOVED,
    SESSION_REFUSED,
    SESSION_STALE_GENERATION,
    SESSION_CONFLICTING_ARGUMENTS,
    SESSION_WAIT_MISSED,
    SESSION_UNKNOWN_CHECKPOINT,
    SESSION_NOT_REPRODUCED,
    SESSION_WHY_UNANSWERED,
    VERIFY_FALSE,
    VERIFY_INCOMPLETE,
    ANALYZE_READ_AFTER_ASSIGN,
    LOWER_CONTROL_UNNAMED,
    LOWER_CONTROL_IMAGE_UNNAMED,
    LOWER_PRESS_NOT_CONTROL,
    STUDIO_UNKNOWN,
    STUDIO_DECLARED,
    STUDIO_NO_HOST,
    STUDIO_LIVE_BOUND,
    STUDIO_NOT_REPRODUCED,
    STUDIO_EDIT,
    FORMA_INHERIT_COMPUTED,
    LOWER_FIELD_INVISIBLE,
    LOWER_TERMINATION_BOUND,
    DEV_NO_APP,
    DEV_REFUSED,
    CHECK_FINDING,
    CHECK_WARNING,
    FMT_UNFORMATTED,
    BUILD_RELEASE_REQUIRES_CATALOGUE_LINK,
    BUILD_HOST_UNAVAILABLE,
    BUILD_SIGNING_UNAVAILABLE,
    BUILD_STAMP_REFUSED,
    FEEDBACK_AUDIT_INCOMPLETE,
    PUSH_UNAVAILABLE,
    PUSH_EVOLUTION_REFUSED,
    BUILD_ANDROID_REFUSED,
    BUILD_ENTITLEMENTS_CONFLICT,
    BUILD_PRODUCER_UNAVAILABLE,
    PUSH_UPDATE_REFUSED,
    SIGN_REFUSED,
};
const struct id_list IDS_ALL = {(void *)IDS_ALL_1, 67, 0};
