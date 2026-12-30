// exact-diag/out/catalog.rs
#include "../diag.h"

// catalog.rs:5-73
static const struct fixture_file CLI_MISSING_VERB_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact\n", 6, 0}},
};
static const struct fixture_file CLI_MISSING_VERB_REPAIRED[] = {
    {TEXT("command"), {(uint8_t *)"exact help\n", 11, 0}},
};
static const struct fixture_file CLI_UNKNOWN_VERB_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact verison\n", 14, 0}},
};
static const struct fixture_file CLI_UNKNOWN_VERB_REPAIRED[] = {
    {TEXT("command"), {(uint8_t *)"exact help\n", 11, 0}},
};
static const struct fixture_file CLI_HOST_UNSUPPORTED_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact version ios\n", 18, 0}},
};
static const struct fixture_file CLI_HOST_UNSUPPORTED_REPAIRED[] = {
    {TEXT("command"), {(uint8_t *)"exact version\n", 14, 0}},
};
static const struct fixture_file CLI_UNEXPECTED_ARGUMENT_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact version now\n", 18, 0}},
};
static const struct fixture_file CLI_UNEXPECTED_ARGUMENT_REPAIRED[] = {
    {TEXT("command"), {(uint8_t *)"exact version\n", 14, 0}},
};
static const struct fixture_file CLI_MISSING_ARGUMENT_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact fix\n", 10, 0}},
};
static const struct fixture_file CLI_MISSING_ARGUMENT_REPAIRED[] = {
    {TEXT("command"), {(uint8_t *)"exact help fix\n", 15, 0}},
};
static const struct fixture_file CLI_UNKNOWN_FLAG_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact ops --jsn\n", 16, 0}},
};
static const struct fixture_file CLI_UNKNOWN_FLAG_REPAIRED[] = {
    {TEXT("command"), {(uint8_t *)"exact help ops\n", 15, 0}},
};
static const struct fixture_file CLI_INTERNAL_INPUT[] = {
    {TEXT("panic"),
     {(uint8_t *)"index out of bounds: the len is 0 but the index is 0\ncli/src/parse.rs:10:5\n", 75, 0}},
};
static const struct fixture_file CLI_ARGUMENT_ENCODING_INPUT[] = {
    {TEXT("argv"), {(uint8_t *)"explain\ncli.\377id\n", 16, 0}},
};
static const struct fixture_file CLI_OUTPUT_FAILED_INPUT[] = {
    {TEXT("output-error"), {(uint8_t *)"stdout\nNo space left on device (os error 28)\n", 45, 0}},
};
static const struct fixture_file EXPLAIN_UNKNOWN_ID_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact explain cli.unknown-verbb\n", 32, 0}},
};
static const struct fixture_file EXPLAIN_UNKNOWN_ID_REPAIRED[] = {
    {TEXT("command"), {(uint8_t *)"exact explain\n", 14, 0}},
};
static const struct fixture_file FIX_IO_FAILED_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact fix records.json\n", 23, 0}},
    {TEXT("records.json"),
     {(uint8_t *)"[\n  {\n    \"id\": \"example.rename\",\n    \"class\": \"finding\",\n    \"severity\": "
                 "\"error\",\n    \"message\": \"`colour` should be green\",\n    \"range\": { \"file\": "
                 "\"notes.txt\", \"start\": 9, \"end\": 13, \"line\": 1, \"column\": 10 },\n    \"lost\": "
                 "null,\n    \"expected\": \"green\",\n    \"actual\": \"blue\",\n    \"related\": [],\n  "
                 "  \"host_fact\": null,\n    \"fixes\": [\n      {\n        \"title\": \"Make it green\","
                 "\n        \"applicability\": \"machine-applicable\",\n        \"action\": {\n          "
                 "\"kind\": \"edit\",\n          \"files\": [\n            {\n              \"file\": \"no"
                 "tes.txt\",\n              \"revision\": \"sha256:68ecc8d2e9e01116d614b906ab97e88ef3c817e"
                 "6ca4c936a1b233a1b95994251\",\n              \"replacements\": [{ \"start\": 9, \"end\": "
                 "13, \"text\": \"green\" }]\n            }\n          ]\n        }\n      }\n    ],\n    "
                 "\"doc\": \"diag/REFERENCE.md#example.rename\",\n    \"consequences\": []\n  }\n]\n",
      842, 0}},
};
static const struct fixture_file FIX_RECORDS_MALFORMED_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact fix records.json\n", 23, 0}},
    {TEXT("records.json"), {(uint8_t *)"[\n  {\"id\": \"example.rename\", \"class\": \"finding\"\n", 48, 0}},
};
static const struct fixture_file FIX_STALE_REVISION_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact fix records.json\n", 23, 0}},
    {TEXT("notes.txt"), {(uint8_t *)"colour = blue\n", 14, 0}},
    {TEXT("records.json"),
     {(uint8_t *)"[\n  {\n    \"id\": \"example.rename\",\n    \"class\": \"finding\",\n    \"severity\": "
                 "\"error\",\n    \"message\": \"`colour` should be green\",\n    \"range\": { \"file\": "
                 "\"notes.txt\", \"start\": 9, \"end\": 12, \"line\": 1, \"column\": 10 },\n    \"lost\": "
                 "null,\n    \"expected\": \"green\",\n    \"actual\": \"red\",\n    \"related\": [],\n   "
                 " \"host_fact\": null,\n    \"fixes\": [\n      {\n        \"title\": \"Make it green\","
                 "\n        \"applicability\": \"machine-applicable\",\n        \"action\": {\n          "
                 "\"kind\": \"edit\",\n          \"files\": [\n            {\n              \"file\": \"no"
                 "tes.txt\",\n              \"revision\": \"sha256:a1ae346f2f93cb0ef7e2634d7b6e15c7733b8d5"
                 "afd7c82223159e18be8b709bf\",\n              \"replacements\": [{ \"start\": 9, \"end\": "
                 "12, \"text\": \"green\" }]\n            }\n          ]\n        }\n      }\n    ],\n    "
                 "\"doc\": \"diag/REFERENCE.md#example.rename\",\n    \"consequences\": []\n  }\n]\n",
      841, 0}},
};
static const struct fixture_file FIX_EDIT_INVALID_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact fix records.json\n", 23, 0}},
    {TEXT("notes.txt"), {(uint8_t *)"colour = blue\n", 14, 0}},
    {TEXT("records.json"),
     {(uint8_t *)"[\n  {\n    \"id\": \"example.rename\",\n    \"class\": \"finding\",\n    \"severity\": "
                 "\"error\",\n    \"message\": \"`colour` should be green\",\n    \"range\": { \"file\": "
                 "\"notes.txt\", \"start\": 9, \"end\": 13, \"line\": 1, \"column\": 10 },\n    \"lost\": "
                 "null,\n    \"expected\": \"green\",\n    \"actual\": \"blue\",\n    \"related\": [],\n  "
                 "  \"host_fact\": null,\n    \"fixes\": [\n      {\n        \"title\": \"Make it green\","
                 "\n        \"applicability\": \"machine-applicable\",\n        \"action\": {\n          "
                 "\"kind\": \"edit\",\n          \"files\": [\n            {\n              \"file\": \"no"
                 "tes.txt\",\n              \"revision\": \"sha256:68ecc8d2e9e01116d614b906ab97e88ef3c817e"
                 "6ca4c936a1b233a1b95994251\",\n              \"replacements\": [{ \"start\": 9, \"end\": "
                 "40, \"text\": \"green\" }]\n            }\n          ]\n        }\n      }\n    ],\n    "
                 "\"doc\": \"diag/REFERENCE.md#example.rename\",\n    \"consequences\": []\n  }\n]\n",
      842, 0}},
};
static const struct fixture_file FIX_NOT_MACHINE_APPLICABLE_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact fix records.json\n", 23, 0}},
    {TEXT("notes.txt"), {(uint8_t *)"colour = blue\n", 14, 0}},
    {TEXT("records.json"),
     {(uint8_t *)"[\n  {\n    \"id\": \"example.rename\",\n    \"class\": \"finding\",\n    \"severity\": "
                 "\"error\",\n    \"message\": \"`colour` should be green\",\n    \"range\": { \"file\": "
                 "\"notes.txt\", \"start\": 9, \"end\": 13, \"line\": 1, \"column\": 10 },\n    \"lost\": "
                 "null,\n    \"expected\": \"green\",\n    \"actual\": \"blue\",\n    \"related\": [],\n  "
                 "  \"host_fact\": null,\n    \"fixes\": [\n      {\n        \"title\": \"Perhaps make it "
                 "green\",\n        \"applicability\": \"possibly-wrong\",\n        \"action\": {\n       "
                 "   \"kind\": \"edit\",\n          \"files\": [\n            {\n              \"file\": "
                 "\"notes.txt\",\n              \"revision\": \"sha256:68ecc8d2e9e01116d614b906ab97e88ef3c"
                 "817e6ca4c936a1b233a1b95994251\",\n              \"replacements\": [{ \"start\": 9, \"end"
                 "\": 13, \"text\": \"green\" }]\n            }\n          ]\n        }\n      }\n    ],\n"
                 "    \"doc\": \"diag/REFERENCE.md#example.rename\",\n    \"consequences\": []\n  }\n]\n",
      846, 0}},
};
static const struct fixture_file FIX_UNREPAIRED_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact fix records.json\n", 23, 0}},
    {TEXT("records.json"),
     {(uint8_t *)"[\n  {\n    \"id\": \"example.no-help\",\n    \"class\": \"finding\",\n    \"severity\":"
                 " \"error\",\n    \"message\": \"the help was not read\",\n    \"range\": null,\n    \"lo"
                 "st\": null,\n    \"expected\": null,\n    \"actual\": null,\n    \"related\": [],\n    "
                 "\"host_fact\": null,\n    \"fixes\": [\n      {\n        \"title\": \"Read the help\",\n"
                 "        \"applicability\": \"machine-applicable\",\n        \"action\": { \"kind\": \"co"
                 "mmand\", \"argv\": [\"exact\", \"help\"] }\n      },\n      {\n        \"title\": \"Chec"
                 "k the version\",\n        \"applicability\": \"machine-applicable\",\n        \"action\""
                 ": { \"kind\": \"command\", \"argv\": [\"exact\", \"version\"] }\n      }\n    ],\n    \""
                 "doc\": \"diag/REFERENCE.md#example.no-help\",\n    \"consequences\": []\n  }\n]\n",
      680, 0}},
};
static const struct fixture_file FIX_UNREPAIRED_REPAIRED[] = {
    {TEXT("command"), {(uint8_t *)"exact help\nexact version\n", 25, 0}},
    {TEXT("records.json"),
     {(uint8_t *)"[\n  {\n    \"id\": \"example.no-help\",\n    \"class\": \"finding\",\n    \"severity\":"
                 " \"error\",\n    \"message\": \"the help was not read\",\n    \"range\": null,\n    \"lo"
                 "st\": null,\n    \"expected\": null,\n    \"actual\": null,\n    \"related\": [],\n    "
                 "\"host_fact\": null,\n    \"fixes\": [\n      {\n        \"title\": \"Read the help\",\n"
                 "        \"applicability\": \"machine-applicable\",\n        \"action\": { \"kind\": \"co"
                 "mmand\", \"argv\": [\"exact\", \"help\"] }\n      },\n      {\n        \"title\": \"Chec"
                 "k the version\",\n        \"applicability\": \"machine-applicable\",\n        \"action\""
                 ": { \"kind\": \"command\", \"argv\": [\"exact\", \"version\"] }\n      }\n    ],\n    \""
                 "doc\": \"diag/REFERENCE.md#example.no-help\",\n    \"consequences\": []\n  }\n]\n",
      680, 0}},
};
static const struct fixture_file GOVERNS_UNGOVERNED_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact governs tools\n", 20, 0}},
    {TEXT("llp/1177-exact3.rfc.md"),
     {(uint8_t *)"# LLP 1177: exact3\n\n**Type:** RFC\n**Status:** Draft\n**Governs:** `src/`\n", 72, 0}},
    {TEXT("src/lib.rs"), {(uint8_t *)"//! The library (LLP 1177 \302\2472).\n", 32, 0}},
};
static const struct fixture_file GOVERNS_UNKNOWN_LLP_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact governs src\n", 18, 0}},
    {TEXT("llp/1177-exact3.rfc.md"),
     {(uint8_t *)"# LLP 1177: exact3\n\n**Type:** RFC\n**Status:** Draft\n**Governs:** `src/`\n", 72, 0}},
    {TEXT("src/layout.rs"),
     {(uint8_t *)"//! Lays out the tree as the kernel does (LLP 1001 \302\2472).\n", 57, 0}},
    {TEXT("src/lib.rs"), {(uint8_t *)"//! The library (LLP 1177 \302\2472).\n", 32, 0}},
};
static const struct fixture_file GOVERNS_MALFORMED_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact governs src\n", 18, 0}},
    {TEXT("llp/1005-the-plan.spec.md"),
     {(uint8_t *)"# LLP 1005: The plan\n\n**Type:** Spec\n**Status:** Draft\n**Governs:** src\n", 72, 0}},
    {TEXT("llp/1177-exact3.rfc.md"),
     {(uint8_t *)"# LLP 1177: exact3\n\n**Type:** RFC\n**Status:** Draft\n**Governs:** `src/`\n", 72, 0}},
    {TEXT("src/lib.rs"), {(uint8_t *)"//! The library (LLP 1177 \302\2472).\n", 32, 0}},
};
static const struct fixture_file GOVERNS_NO_RECORD_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact governs src\n", 18, 0}},
    {TEXT("llp/README"), {(uint8_t *)"The design record.\n", 19, 0}},
};
static const struct fixture_file CLI_ARGUMENT_MALFORMED_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact wait list --shows Ideas --within soon\n", 44, 0}},
};
static const struct fixture_file CLI_ARGUMENT_MALFORMED_REPAIRED[] = {
    {TEXT("command"), {(uint8_t *)"exact help wait\n", 16, 0}},
};
static const struct fixture_file SESSION_NO_APP_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact show list\n", 16, 0}},
};
static const struct fixture_file SESSION_NOT_RUNNING_INPUT[] = {
    {TEXT("app.contract"),
     {(uint8_t *)"// A list over one declared source, for the session's diagnostic fixtures.\n\nroutes nav"
                 ":\n  home \"/\"\n\ntype Item = {\n  id: number,\n  name: string,\n}\n\nsource items() ->"
                 " Item[]:\n  url \"https://fixture.example/items\"\n\ncomponent Home:\n  state greeting ="
                 " \"hi\"\n  resource list = items() as shape Item[] else empty()\n  view:\n    column tes"
                 "tId=\"list\":\n      text greeting testId=\"greeting\"\n      for i in list key=i.id:\n "
                 "       text i.name testId=`item-${i.id}`\n",
      451, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
    {TEXT("command"), {(uint8_t *)"exact show list\n", 16, 0}},
};
static const struct fixture_file SESSION_NO_TARGET_INPUT[] = {
    {TEXT("app.contract"),
     {(uint8_t *)"// A list over one declared source, for the session's diagnostic fixtures.\n\nroutes nav"
                 ":\n  home \"/\"\n\ntype Item = {\n  id: number,\n  name: string,\n}\n\nsource items() ->"
                 " Item[]:\n  url \"https://fixture.example/items\"\n\ncomponent Home:\n  state greeting ="
                 " \"hi\"\n  resource list = items() as shape Item[] else empty()\n  view:\n    column tes"
                 "tId=\"list\":\n      text greeting testId=\"greeting\"\n      for i in list key=i.id:\n "
                 "       text i.name testId=`item-${i.id}`\n",
      451, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
    {TEXT("command"), {(uint8_t *)"exact open /\nexact press nowhere\n", 33, 0}},
};
static const struct fixture_file SESSION_NO_SELECTION_INPUT[] = {
    {TEXT("app.contract"),
     {(uint8_t *)"component App:\n  view:\n    column padding=12 testId=\"pad\":\n      text \"Pane\"\n", 77,
      0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
    {TEXT("command"), {(uint8_t *)"exact open /\nexact set-style --property padding --value 16\n", 59, 0}},
};
static const struct fixture_file SESSION_EXPECTATION_INPUT[] = {
    {TEXT("app.contract"),
     {(uint8_t *)"component App:\n  view:\n    column padding=12 testId=\"pad\":\n      text \"Pane\"\n", 77,
      0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
    {TEXT("command"),
     {(uint8_t *)"exact open /\nexact set-style pad --property padding --value 16 --expect 11\n", 75, 0}},
};
static const struct fixture_file SESSION_NOTHING_TO_UNDO_INPUT[] = {
    {TEXT("app.contract"),
     {(uint8_t *)"component App:\n  view:\n    column padding=12 testId=\"pad\":\n      text \"Pane\"\n", 77,
      0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
    {TEXT("command"), {(uint8_t *)"exact open /\nexact undo web\n", 28, 0}},
};
static const struct fixture_file SESSION_SOURCE_MOVED_INPUT[] = {
    {TEXT("app.contract"),
     {(uint8_t *)"component App:\n  view:\n    column padding=12 testId=\"pad\":\n      text \"Pane\"\n", 77,
      0}},
    {TEXT("app.json"),
     {(uint8_t *)"{\n  \"name\": \"Spacing\",\n  \"app\": { \"id\": \"dev.exact.spacing\", \"name\": \"Spa"
                 "cing\" }\n}\n",
      83, 0}},
    {TEXT("command"),
     {(uint8_t *)"exact open web /\nexact set-style web pad --property padding --value 16\ncp moved.contra"
                 "ct app.contract\nexact undo web\n",
      117, 0}},
    {TEXT("moved.contract"),
     {(uint8_t *)"component App:\n  view:\n    column padding=12 testId=\"pad\":\n      text \"Saved pane"
                 "\"\n",
      83, 0}},
    {TEXT("moved.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
};
static const struct fixture_file SESSION_REFUSED_INPUT[] = {
    {TEXT("app.contract"),
     {(uint8_t *)"// A list over one declared source, for the session's diagnostic fixtures.\n\nroutes nav"
                 ":\n  home \"/\"\n\ntype Item = {\n  id: number,\n  name: string,\n}\n\nsource items() ->"
                 " Item[]:\n  url \"https://fixture.example/items\"\n\ncomponent Home:\n  state greeting ="
                 " \"hi\"\n  resource list = items() as shape Item[] else empty()\n  view:\n    column tes"
                 "tId=\"list\":\n      text greeting testId=\"greeting\"\n      for i in list key=i.id:\n "
                 "       text i.name testId=`item-${i.id}`\n",
      451, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
    {TEXT("command"), {(uint8_t *)"exact open /nowhere\n", 20, 0}},
};
static const struct fixture_file SESSION_STALE_GENERATION_INPUT[] = {
    {TEXT("app.contract"),
     {(uint8_t *)"type Item = {\n  title: string,\n}\nsource load() -> Item:\n  url \"https://fixture.exam"
                 "ple/item\"\ncomponent App:\n  resource item = load() as shape Item else empty()\n  view:"
                 "\n    text item.title testId=\"item\"\n",
      202, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
    {TEXT("command"),
     {(uint8_t *)"exact open /\n# After answer selects the capability, the fixture restores the checkpoint"
                 "\n# before open, then opens / again to reissue ticket 1 before delivery.\nexact answer 1"
                 " --failed delayed\n",
      191, 0}},
};
static const struct fixture_file SESSION_STALE_GENERATION_REPAIRED[] = {
    {TEXT("app.contract"),
     {(uint8_t *)"type Item = {\n  title: string,\n}\nsource load() -> Item:\n  url \"https://fixture.exam"
                 "ple/item\"\ncomponent App:\n  resource item = load() as shape Item else empty()\n  view:"
                 "\n    text item.title testId=\"item\"\n",
      202, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
    {TEXT("command"), {(uint8_t *)"exact requests\n", 15, 0}},
};
static const struct fixture_file SESSION_CONFLICTING_ARGUMENTS_INPUT[] = {
    {TEXT("app.contract"),
     {(uint8_t *)"// A list over one declared source, for the session's diagnostic fixtures.\n\nroutes nav"
                 ":\n  home \"/\"\n\ntype Item = {\n  id: number,\n  name: string,\n}\n\nsource items() ->"
                 " Item[]:\n  url \"https://fixture.example/items\"\n\ncomponent Home:\n  state greeting ="
                 " \"hi\"\n  resource list = items() as shape Item[] else empty()\n  view:\n    column tes"
                 "tId=\"list\":\n      text greeting testId=\"greeting\"\n      for i in list key=i.id:\n "
                 "       text i.name testId=`item-${i.id}`\n",
      451, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
    {TEXT("command"), {(uint8_t *)"exact answer 1 --body items.json --failed offline\n", 50, 0}},
    {TEXT("items.json"), {(uint8_t *)"[{\"id\":1,\"name\":\"Pears\"}]\n", 26, 0}},
};
static const struct fixture_file SESSION_WAIT_MISSED_INPUT[] = {
    {TEXT("app.contract"),
     {(uint8_t *)"// A list over one declared source, for the session's diagnostic fixtures.\n\nroutes nav"
                 ":\n  home \"/\"\n\ntype Item = {\n  id: number,\n  name: string,\n}\n\nsource items() ->"
                 " Item[]:\n  url \"https://fixture.example/items\"\n\ncomponent Home:\n  state greeting ="
                 " \"hi\"\n  resource list = items() as shape Item[] else empty()\n  view:\n    column tes"
                 "tId=\"list\":\n      text greeting testId=\"greeting\"\n      for i in list key=i.id:\n "
                 "       text i.name testId=`item-${i.id}`\n",
      451, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
    {TEXT("command"), {(uint8_t *)"exact open /\nexact wait list --shows Apples --within 10\n", 56, 0}},
};
static const struct fixture_file SESSION_UNKNOWN_CHECKPOINT_INPUT[] = {
    {TEXT("app.contract"),
     {(uint8_t *)"// A list over one declared source, for the session's diagnostic fixtures.\n\nroutes nav"
                 ":\n  home \"/\"\n\ntype Item = {\n  id: number,\n  name: string,\n}\n\nsource items() ->"
                 " Item[]:\n  url \"https://fixture.example/items\"\n\ncomponent Home:\n  state greeting ="
                 " \"hi\"\n  resource list = items() as shape Item[] else empty()\n  view:\n    column tes"
                 "tId=\"list\":\n      text greeting testId=\"greeting\"\n      for i in list key=i.id:\n "
                 "       text i.name testId=`item-${i.id}`\n",
      451, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
    {TEXT("command"), {(uint8_t *)"exact open /\nexact reopen 7.0000000000000000\n", 45, 0}},
};
static const struct fixture_file SESSION_NOT_REPRODUCED_INPUT[] = {
    {TEXT("app-later.contract"),
     {(uint8_t *)"// A list over one declared source, for the session's diagnostic fixtures.\n\nroutes nav"
                 ":\n  home \"/\"\n\ntype Item = {\n  id: number,\n  name: string,\n}\n\nsource items() ->"
                 " Item[]:\n  url \"https://fixture.example/items\"\n\ncomponent Home:\n  state greeting ="
                 " \"hello\"\n  resource list = items() as shape Item[] else empty()\n  view:\n    column "
                 "testId=\"list\":\n      text greeting testId=\"greeting\"\n      for i in list key=i.id:"
                 "\n        text i.name testId=`item-${i.id}`\n",
      454, 0}},
    {TEXT("app-later.json"),
     {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
    {TEXT("app.contract"),
     {(uint8_t *)"// A list over one declared source, for the session's diagnostic fixtures.\n\nroutes nav"
                 ":\n  home \"/\"\n\ntype Item = {\n  id: number,\n  name: string,\n}\n\nsource items() ->"
                 " Item[]:\n  url \"https://fixture.example/items\"\n\ncomponent Home:\n  state greeting ="
                 " \"hi\"\n  resource list = items() as shape Item[] else empty()\n  view:\n    column tes"
                 "tId=\"list\":\n      text greeting testId=\"greeting\"\n      for i in list key=i.id:\n "
                 "       text i.name testId=`item-${i.id}`\n",
      451, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
    {TEXT("command"),
     {(uint8_t *)"exact open /\ncp app-later.contract app.contract\nexact reopen 1.28d22cfba3fbec81\n", 80,
      0}},
};
static const struct fixture_file SESSION_WHY_UNANSWERED_INPUT[] = {
    {TEXT("app.contract"),
     {(uint8_t *)"// A list over one declared source, for the session's diagnostic fixtures.\n\nroutes nav"
                 ":\n  home \"/\"\n\ntype Item = {\n  id: number,\n  name: string,\n}\n\nsource items() ->"
                 " Item[]:\n  url \"https://fixture.example/items\"\n\ncomponent Home:\n  state greeting ="
                 " \"hi\"\n  resource list = items() as shape Item[] else empty()\n  view:\n    column tes"
                 "tId=\"list\":\n      text greeting testId=\"greeting\"\n      for i in list key=i.id:\n "
                 "       text i.name testId=`item-${i.id}`\n",
      451, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
    {TEXT("command"), {(uint8_t *)"exact open /\nexact why nothing-declares-this\n", 45, 0}},
};
static const struct fixture_file VERIFY_FALSE_INPUT[] = {
    {TEXT("app.contract"),
     {(uint8_t *)"// A control whose name empties at run time: pressing it clears its own label.\nroutes n"
                 "av:\n  home \"/\"\n\ncomponent Unnamed:\n  state label = \"Clear\"\n  action clear:\n   "
                 " label = \"\"\n  view:\n    column:\n      button press=clear testId=\"clear\":\n       "
                 " text label\n",
      257, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
    {TEXT("command"), {(uint8_t *)"exact verify\n", 13, 0}},
};
static const struct fixture_file VERIFY_INCOMPLETE_INPUT[] = {
    {TEXT("app.contract"),
     {(uint8_t *)"// Unbounded list iteration keeps the termination claim open (`unknown`).\nroutes nav:\n"
                 "  home \"/\"\n\ncomponent OpenObligation:\n  state items = [1, 2]\n  state ticks = 0\n  "
                 "action tick:\n    ticks = ticks + 1\n  task poll when items.map(n => n).length > 0:\n   "
                 " every(1000, tick)\n  view:\n    text ticks.toString()\n",
      305, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
    {TEXT("command"), {(uint8_t *)"exact verify --depth 0\n", 23, 0}},
};
static const struct fixture_file ANALYZE_READ_AFTER_ASSIGN_INPUT[] = {
    {TEXT("app.contract"),
     {(uint8_t *)"component App:\n  state count = 0\n  state label = \"\"\n  action go:\n    count = count"
                 " + 1\n    label = `n=${count}`\n  view:\n    text label\n",
      135, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
};
static const struct fixture_file LOWER_CONTROL_UNNAMED_INPUT[] = {
    {TEXT("app.contract"),
     {(uint8_t *)"component App:\n  state email = \"\"\n  view:\n    column:\n      text \"Email\"\n      "
                 "input value=email\n",
      97, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
};
static const struct fixture_file LOWER_CONTROL_IMAGE_UNNAMED_INPUT[] = {
    {TEXT("app.contract"),
     {(uint8_t *)"component App:\n  state count = 0\n  action add:\n    count = count + 1\n  view:\n    ro"
                 "w:\n      text `${count}`\n      button press=add:\n        image \"symbol:add\"\n",
      159, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
};
static const struct fixture_file LOWER_PRESS_NOT_CONTROL_INPUT[] = {
    {TEXT("app.contract"),
     {(uint8_t *)"component App:\n  state count = 0\n  action add:\n    count = count + 1\n  view:\n    co"
                 "lumn press=add:\n      text \"Add one\"\n      text `${count}`\n",
      142, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
};
static const struct fixture_file STUDIO_UNKNOWN_INPUT[] = {
    {TEXT("code"), {(uint8_t *)"unknown\n", 8, 0}},
    {TEXT("command"), {(uint8_t *)"exact studio select absent\n", 27, 0}},
};
static const struct fixture_file STUDIO_DECLARED_INPUT[] = {
    {TEXT("code"), {(uint8_t *)"declared\n", 9, 0}},
    {TEXT("command"), {(uint8_t *)"exact studio declare board.json\n", 32, 0}},
};
static const struct fixture_file STUDIO_NO_HOST_INPUT[] = {
    {TEXT("code"), {(uint8_t *)"no-host\n", 8, 0}},
    {TEXT("command"), {(uint8_t *)"exact studio declare unavailable.json\n", 38, 0}},
};
static const struct fixture_file STUDIO_LIVE_BOUND_INPUT[] = {
    {TEXT("code"), {(uint8_t *)"live-bound\n", 11, 0}},
    {TEXT("command"), {(uint8_t *)"exact studio select third\n", 26, 0}},
};
static const struct fixture_file STUDIO_NOT_REPRODUCED_INPUT[] = {
    {TEXT("code"), {(uint8_t *)"not-reproduced\n", 15, 0}},
    {TEXT("command"), {(uint8_t *)"exact studio select broken\n", 27, 0}},
};
static const struct fixture_file STUDIO_EDIT_INPUT[] = {
    {TEXT("code"), {(uint8_t *)"edit\n", 5, 0}},
    {TEXT("command"), {(uint8_t *)"exact studio edit absent '#B91C1C'\n", 35, 0}},
};
static const struct fixture_file FORMA_INHERIT_COMPUTED_INPUT[] = {
    {TEXT("app.forma"),
     {(uint8_t *)"forma inherited\n\ndials\n  accent: color = inherit\n\ntheme\n  paint = color-mix(in srg"
                 "b, accent, white)\n",
      100, 0}},
};
static const struct fixture_file LOWER_FIELD_INVISIBLE_INPUT[] = {
    {TEXT("app.contract"),
     {(uint8_t *)"component App:\n  state name = \"\"\n  action typeName(value: string):\n    name = value"
                 "\n  view:\n    column gap=12 padding=16:\n      text \"Sign in\" role=\"heading\" aria-l"
                 "evel=1\n      input value=name input=typeName aria-label=\"Name\"\n",
      227, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
    {TEXT("command"), {(uint8_t *)"exact check ios --strict app.contract\n", 38, 0}},
};
static const struct fixture_file LOWER_TERMINATION_BOUND_INPUT[] = {
    {TEXT("app.contract"),
     {(uint8_t *)"type Entry = {\n  id: number,\n}\n\nsource count() -> Entry[]:\n  url \"https://bounds.e"
                 "xample/entries\"\n\ncomponent Bounds:\n  resource size = count() as shape Entry[] else e"
                 "mpty()\n  state result = 0\n  action compute:\n    result = range(size.length).map(x => "
                 "range(size.length).map(y => x + y).length).length\n  view:\n    column:\n      text `${r"
                 "esult}` testId=\"result\"\n      button press=compute testId=\"compute\":\n        text "
                 "\"Compute\"\n",
      428, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
};
static const struct fixture_file DEV_NO_APP_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact dev --once\n", 17, 0}},
};
static const struct fixture_file DEV_REFUSED_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"component Example:\n  view:\n    text \"Hello\"\n", 44, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
    {TEXT("command"), {(uint8_t *)"exact dev ios --pick --once\n", 28, 0}},
};
static const struct fixture_file CHECK_FINDING_INPUT[] = {
    {TEXT("app.contract"),
     {(uint8_t *)"component App:\n  state n = 0\n  action tap:\n    n = 1\n  view:\n    button(\"Go\", onC"
                 "lick=tap)\n",
      91, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
    {TEXT("command"),
     {(uint8_t *)"exact check app.contract\nexact build ios --release --plan\nexact release ios\n", 76, 0}},
};
static const struct fixture_file CHECK_FINDING_REPAIRED[] = {
    {TEXT("app.contract"),
     {(uint8_t *)"component App:\n  state n = 0\n  action tap:\n    n = 1\n  view:\n    button(\"Go\", pre"
                 "ss=tap)\n",
      89, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
    {TEXT("command"),
     {(uint8_t *)"exact check app.contract\nexact build ios --release --plan\nexact release ios\n", 76, 0}},
};
static const struct fixture_file CHECK_WARNING_INPUT[] = {
    {TEXT("app.contract"),
     {(uint8_t *)"component App:\n  view:\n    text(\"Title\", aria-level=2)\n", 55, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
    {TEXT("command"),
     {(uint8_t *)"exact check --strict app.contract\nexact build ios --release --plan --strict\n", 76, 0}},
};
static const struct fixture_file FMT_UNFORMATTED_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"component App:\n    view:\n        text(\"hi\")\n", 44, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
    {TEXT("command"), {(uint8_t *)"exact fmt --check app.contract\n", 31, 0}},
};
static const struct fixture_file FMT_UNFORMATTED_REPAIRED[] = {
    {TEXT("app.contract"), {(uint8_t *)"component App:\n  view:\n    text(\"hi\")\n", 38, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
    {TEXT("command"), {(uint8_t *)"exact fmt --check app.contract\n", 31, 0}},
};
static const struct fixture_file BUILD_RELEASE_REQUIRES_CATALOGUE_LINK_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"component Hello:\n  view:\n    text \"Hello\"\n", 42, 0}},
    {TEXT("app.json"),
     {(uint8_t *)"{\"name\":\"Hello\",\"app\":{\"id\":\"com.exact.hello\",\"name\":\"Hello\"}}\n", 63, 0}},
    {TEXT("command"), {(uint8_t *)"exact build ios --release --unsigned\n", 37, 0}},
};
static const struct fixture_file BUILD_HOST_UNAVAILABLE_INPUT[] = {
    {TEXT("missing-sdk"), {(uint8_t *)"absent\n", 7, 0}},
};
static const struct fixture_file BUILD_SIGNING_UNAVAILABLE_INPUT[] = {
    {TEXT("signing-unavailable"), {(uint8_t *)"x86_64-unknown-linux-gnu\n", 25, 0}},
};
static const struct fixture_file BUILD_STAMP_REFUSED_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"component Hello:\n  view:\n    text \"Hello\"\n", 42, 0}},
    {TEXT("app.json"),
     {(uint8_t *)"{\"name\":\"Hello\",\"app\":{\"id\":\"com.exact.hello\",\"name\":\"Hello\"},\"worlds\":{"
                 "\"w\":\"exact-world\"}}\n",
      92, 0}},
    {TEXT("command"), {(uint8_t *)"exact build ios --unsigned\n", 27, 0}},
};
static const struct fixture_file FEEDBACK_AUDIT_INCOMPLETE_INPUT[] = {
    {TEXT(".exact3/feedback/active-session"), {(uint8_t *)"fix-1\n", 6, 0}},
    {TEXT(".exact3/feedback/sessions/fix-1/meta.json"),
     {(uint8_t *)"{\"sessionId\":\"fix-1\",\"startedAt\":\"2026-12-10T00:00:00Z\",\"startedEpoch\":0,\"las"
                 "tActivityEpoch\":0,\"sealed\":false}\n",
      111, 0}},
    {TEXT(".exact3/feedback/sessions/fix-1/telemetry.jsonl"),
     {(uint8_t *)"{\"id\":\"r-001\",\"ts\":\"2026-12-10T00:00:01Z\",\"epoch\":1,\"source\":\"cli\",\"compo"
                 "nent\":\"exact3\",\"verb\":\"check\",\"target\":null,\"exit\":1,\"ms\":42,\"errorCodes\""
                 ":[\"CHECK_FINDING\"]}\n",
      166, 0}},
    {TEXT("command"), {(uint8_t *)"exact feedback audit\n", 21, 0}},
};
static const struct fixture_file PUSH_UNAVAILABLE_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact push\n", 11, 0}},
};
static const struct fixture_file PUSH_EVOLUTION_REFUSED_INPUT[] = {
    {TEXT("candidate.json"),
     {(uint8_t *)"{\"collections\":{},\"byte_store\":{\"min_reader_version\":1,\"written_version\":2},\"ga"
                 "me_save\":null}\n",
      94, 0}},
    {TEXT("command"),
     {(uint8_t *)"exact push --check --recovery recovery.json --candidate candidate.json\n", 71, 0}},
    {TEXT("recovery.json"),
     {(uint8_t *)"{\"collections\":{},\"byte_store\":{\"min_reader_version\":1,\"written_version\":1},\"ga"
                 "me_save\":null}\n",
      94, 0}},
};
static const struct fixture_file BUILD_ANDROID_REFUSED_INPUT[] = {
    {TEXT("android-stderr"),
     {(uint8_t *)"exact-android-tool: local/scan -> reader.aar!/proguard.txt: unsupported Android library "
                 "contribution. Use a library without consumer shrinker rules.\nlocal/scan -> reader.aar!/"
                 "AndroidManifest.xml: missing approval for android.permission.CAMERA. Approve it in app.j"
                 "son android.permissions or use a library without it.\n",
      316, 0}},
};
static const struct fixture_file BUILD_ENTITLEMENTS_CONFLICT_INPUT[] = {
    {TEXT("app.contract"),
     {(uint8_t *)"use read from \"local/probe\"\ncomponent App:\n  mutation answer as shape string\n  acti"
                 "on start:\n    send answer = read()\n  view:\n    button \"Read\" press=start\n",
      156, 0}},
    {TEXT("app.json"),
     {(uint8_t *)"{\"app\":{\"id\":\"test.probe\",\"name\":\"Probe\"},\"packages\":[\"local/probe\"],\"gra"
                 "nts\":[\"signin.apple\"]}\n",
      96, 0}},
    {TEXT("command"), {(uint8_t *)"exact build macos --unsigned --out out\n", 39, 0}},
    {TEXT("modules/probe/app.json"),
     {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
    {TEXT("modules/probe/macos/Probe.swift"),
     {(uint8_t *)"import ExactAppModules\nimport ExactModules\n\nfinal class ProbeModule: ExactModule {\n "
                 " func read(context: CallContext, args: LocalProbe_ReadArgs) async throws -> String {\n  "
                 "  \"Probe\"\n  }\n}\n",
      187, 0}},
    {TEXT("modules/probe/module.contract"),
     {(uint8_t *)"module:\n  requires signin.apple\n  async read() -> string\n", 57, 0}},
    {TEXT("modules/probe/module.json"),
     {(uint8_t *)"{\"app\":{\"id\":\"dev.exact.fixture\",\"name\":\"Fixture\"}}", 51, 0}},
    {TEXT("out/Probe.entitlements.plist"),
     {(uint8_t *)"<plist version=\"1.0\"><dict><key>com.apple.security.app-sandbox</key><true/></dict></pl"
                 "ist>\n",
      91, 0}},
};
static const struct fixture_file BUILD_PRODUCER_UNAVAILABLE_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"component Hello:\n  view:\n    text \"Hello\"\n", 42, 0}},
    {TEXT("app.json"),
     {(uint8_t *)"{\"name\":\"Hello\",\"app\":{\"id\":\"com.exact.hello\",\"name\":\"Hello\"}}\n", 63, 0}},
    {TEXT("command"),
     {(uint8_t *)"exact build android --release --profile play\nexact release ios --store-input absent --e"
                 "xpect 0000000000000000000000000000000000000000000000000000000000000000\n",
      158, 0}},
};
static const struct fixture_file PUSH_UPDATE_REFUSED_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact push --stage\n", 19, 0}},
};
static const struct fixture_file SIGN_REFUSED_INPUT[] = {
    {TEXT("command"),
     {(uint8_t *)"exact keys config.json --out private\nexact sign config.json --keys private --bootstrap "
                 "config.json --sha256 bad --sequence 1 --commit test\n",
      139, 0}},
    {TEXT("config.json"), {(uint8_t *)"{\"root_version\":1}\n", 19, 0}},
};

static const struct diag_catalog_entry CATALOG_ENTRIES_1[] = {
    // catalog.rs:6
    {.id = {TEXT("cli.missing-verb"), DIAG_CLASS_USAGE, SEVERITY_ERROR, TEXT("No verb was given")},
     .layer = TEXT("cli"),
     .rule = TEXT("Every command is `exact <verb> [host] [target]`. `exact help` lists the verbs."),
     .input = {(void *)CLI_MISSING_VERB_INPUT, 1, 0},
     .record =
         TEXT("{\n  \"id\": \"cli.missing-verb\",\n  \"class\": \"usage\",\n  \"severity\": \"error\",\n  "
              "\"message\": \"no verb was given\",\n  \"range\": {\n    \"file\": \"command\",\n    \"start"
              "\": 5,\n    \"end\": 5,\n    \"line\": 1,\n    \"column\": 6\n  },\n  \"lost\": \"Nothing ra"
              "n.\",\n  \"expected\": \"`exact <verb> [host] [target]`\",\n  \"actual\": \"`exact`\",\n  \""
              "related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"List the v"
              "erbs\",\n      \"applicability\": \"machine-applicable\",\n      \"action\": {\n        \"ki"
              "nd\": \"command\",\n        \"argv\": [\n          \"exact\",\n          \"help\"\n        ]"
              "\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#cli.missing-verb\",\n  \"consequences"
              "\": []\n}\n"),
     .repaired = {(void *)CLI_MISSING_VERB_REPAIRED, 1, 0}},
    // catalog.rs:7
    {.id = {TEXT("cli.unknown-verb"), DIAG_CLASS_USAGE, SEVERITY_ERROR,
            TEXT("The verb is not in the operation table")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("A verb is a row of the operation table; there are no others. `exact help`\nlists them. When "
              "the word is close to a verb, the record suggests it."),
     .input = {(void *)CLI_UNKNOWN_VERB_INPUT, 1, 0},
     .record =
         TEXT("{\n  \"id\": \"cli.unknown-verb\",\n  \"class\": \"usage\",\n  \"severity\": \"error\",\n  "
              "\"message\": \"`verison` is not a verb\",\n  \"range\": {\n    \"file\": \"command\",\n    "
              "\"start\": 6,\n    \"end\": 13,\n    \"line\": 1,\n    \"column\": 7\n  },\n  \"lost\": \"No"
              "thing ran.\",\n  \"expected\": \"one of: help, version, ops, explain, fix, cache, governs, o"
              "pen, press, type, back, show, select, deselect, requests, answer, wait, provenance, lookup, "
              "inspect, set-token, set-style, undo, reopen, style, close, record, why, scroll, clock, studi"
              "o declare, studio select, studio deselect, studio input, studio edit, studio tick, studio sh"
              "ow, checkpoint, leases, handles, test, verify, update, dev, fmt, lsp, check, setup, release,"
              " build, keys, sign, push, symbolicate, migrate, feedback, module\",\n  \"actual\": \"`veriso"
              "n`\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": "
              "\"Did you mean `version`?\",\n      \"applicability\": \"possibly-wrong\",\n      \"action\""
              ": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n          \""
              "version\"\n        ]\n      }\n    },\n    {\n      \"title\": \"List the verbs\",\n      \""
              "applicability\": \"machine-applicable\",\n      \"action\": {\n        \"kind\": \"command\""
              ",\n        \"argv\": [\n          \"exact\",\n          \"help\"\n        ]\n      }\n    }"
              "\n  ],\n  \"doc\": \"diag/REFERENCE.md#cli.unknown-verb\",\n  \"consequences\": []\n}\n"),
     .repaired = {(void *)CLI_UNKNOWN_VERB_REPAIRED, 1, 0}},
    // catalog.rs:8
    {.id = {TEXT("cli.host-unsupported"), DIAG_CLASS_USAGE, SEVERITY_ERROR,
            TEXT("The verb does not run on that host")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("Each row of the operation table names the hosts its verb runs on. A verb asked\nfor another "
              "host refuses by name, naming the host and the verb, rather than\ndoing nothing. A verb that "
              "names no hosts takes none: a host name in the\nsecond place of its command is refused. `exac"
              "t help <verb>` lists its hosts."),
     .input = {(void *)CLI_HOST_UNSUPPORTED_INPUT, 1, 0},
     .record =
         TEXT("{\n  \"id\": \"cli.host-unsupported\",\n  \"class\": \"usage\",\n  \"severity\": \"error\","
              "\n  \"message\": \"`version` takes no host, and `ios` is one\",\n  \"range\": {\n    \"file"
              "\": \"command\",\n    \"start\": 14,\n    \"end\": 17,\n    \"line\": 1,\n    \"column\": 15"
              "\n  },\n  \"lost\": \"Nothing ran.\",\n  \"expected\": \"no host\",\n  \"actual\": \"`ios`\""
              ",\n  \"related\": [],\n  \"host_fact\": {\n    \"host\": \"ios\",\n    \"fact\": \"`version`"
              " takes no host\"\n  },\n  \"fixes\": [\n    {\n      \"title\": \"Run it without the host\","
              "\n      \"applicability\": \"machine-applicable\",\n      \"action\": {\n        \"kind\": "
              "\"command\",\n        \"argv\": [\n          \"exact\",\n          \"version\"\n        ]\n "
              "     }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#cli.host-unsupported\",\n  \"consequence"
              "s\": []\n}\n"),
     .repaired = {(void *)CLI_HOST_UNSUPPORTED_REPAIRED, 1, 0}},
    // catalog.rs:9
    {.id = {TEXT("cli.unexpected-argument"), DIAG_CLASS_USAGE, SEVERITY_ERROR,
            TEXT("The command has more arguments than the verb takes")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("A verb takes at most a host and a target, as its row declares. Extra words\nare refused rath"
              "er than ignored."),
     .input = {(void *)CLI_UNEXPECTED_ARGUMENT_INPUT, 1, 0},
     .record =
         TEXT("{\n  \"id\": \"cli.unexpected-argument\",\n  \"class\": \"usage\",\n  \"severity\": \"error"
              "\",\n  \"message\": \"`version` takes no target, but was given `now`\",\n  \"range\": {\n   "
              " \"file\": \"command\",\n    \"start\": 14,\n    \"end\": 17,\n    \"line\": 1,\n    \"colum"
              "n\": 15\n  },\n  \"lost\": \"Nothing ran.\",\n  \"expected\": \"exact version\",\n  \"actual"
              "\": \"`now`\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"t"
              "itle\": \"Run it without the extra words\",\n      \"applicability\": \"machine-applicable\""
              ",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exa"
              "ct\",\n          \"version\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.m"
              "d#cli.unexpected-argument\",\n  \"consequences\": []\n}\n"),
     .repaired = {(void *)CLI_UNEXPECTED_ARGUMENT_REPAIRED, 1, 0}},
    // catalog.rs:10
    {.id = {TEXT("cli.missing-argument"), DIAG_CLASS_USAGE, SEVERITY_ERROR,
            TEXT("The verb needs a host or target that was not given")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("A verb whose row requires a target, or names hosts, needs it on the command\nline. `exact he"
              "lp <verb>` says what it takes."),
     .input = {(void *)CLI_MISSING_ARGUMENT_INPUT, 1, 0},
     .record =
         TEXT("{\n  \"id\": \"cli.missing-argument\",\n  \"class\": \"usage\",\n  \"severity\": \"error\","
              "\n  \"message\": \"`fix` needs <records>\",\n  \"range\": {\n    \"file\": \"command\",\n   "
              " \"start\": 9,\n    \"end\": 9,\n    \"line\": 1,\n    \"column\": 10\n  },\n  \"lost\": \"N"
              "othing ran.\",\n  \"expected\": \"exact fix <records> [--dry-run]\",\n  \"actual\": \"`exact"
              " fix`\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\""
              ": \"See what `fix` takes\",\n      \"applicability\": \"machine-applicable\",\n      \"actio"
              "n\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n         "
              " \"help\",\n          \"fix\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE."
              "md#cli.missing-argument\",\n  \"consequences\": []\n}\n"),
     .repaired = {(void *)CLI_MISSING_ARGUMENT_REPAIRED, 1, 0}},
    // catalog.rs:11
    {.id = {TEXT("cli.unknown-flag"), DIAG_CLASS_USAGE, SEVERITY_ERROR,
            TEXT("The flag is not one the verb takes")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("A verb takes the global flags (`--json`, `--strict`, `--help`) and the flags\nits row declar"
              "es. Any other flag is refused rather than ignored."),
     .input = {(void *)CLI_UNKNOWN_FLAG_INPUT, 1, 0},
     .record =
         TEXT("{\n  \"id\": \"cli.unknown-flag\",\n  \"class\": \"usage\",\n  \"severity\": \"error\",\n  "
              "\"message\": \"`--jsn` is not a flag of `ops`\",\n  \"range\": {\n    \"file\": \"command\","
              "\n    \"start\": 10,\n    \"end\": 15,\n    \"line\": 1,\n    \"column\": 11\n  },\n  \"lost"
              "\": \"Nothing ran.\",\n  \"expected\": \"one of: --json, --strict, --help\",\n  \"actual\": "
              "\"`--jsn`\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"tit"
              "le\": \"Did you mean `--json`?\",\n      \"applicability\": \"possibly-wrong\",\n      \"act"
              "ion\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n       "
              "   \"ops\",\n          \"--json\"\n        ]\n      }\n    },\n    {\n      \"title\": \"See"
              " what `ops` takes\",\n      \"applicability\": \"machine-applicable\",\n      \"action\": {"
              "\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n          \"hel"
              "p\",\n          \"ops\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#cli"
              ".unknown-flag\",\n  \"consequences\": []\n}\n"),
     .repaired = {(void *)CLI_UNKNOWN_FLAG_REPAIRED, 1, 0}},
    // catalog.rs:12
    {.id = {TEXT("cli.internal"), DIAG_CLASS_INTERNAL, SEVERITY_ERROR, TEXT("exact failed inside itself")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("A panic in exact is reported as this record with exit code 4, so that a crash\nreads as a cr"
              "ash and never as a verdict on your input. It is a defect in\nexact: report it with the comma"
              "nd and the output of `exact version --json`."),
     .input = {(void *)CLI_INTERNAL_INPUT, 1, 0},
     .record =
         TEXT("{\n  \"id\": \"cli.internal\",\n  \"class\": \"internal\",\n  \"severity\": \"error\",\n  \""
              "message\": \"exact panicked: index out of bounds: the len is 0 but the index is 0\",\n  \"ra"
              "nge\": null,\n  \"lost\": \"The command did not finish.\",\n  \"expected\": null,\n  \"actua"
              "l\": \"a panic at cli/src/parse.rs:10:5\",\n  \"related\": [],\n  \"host_fact\": null,\n  \""
              "fixes\": [\n    {\n      \"title\": \"Report this defect with the command and this output\","
              "\n      \"applicability\": \"none\",\n      \"action\": {\n        \"kind\": \"command\",\n "
              "       \"argv\": [\n          \"exact\",\n          \"version\",\n          \"--json\"\n    "
              "    ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#cli.internal\",\n  \"consequence"
              "s\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:13
    {.id = {TEXT("cli.argument-encoding"), DIAG_CLASS_USAGE, SEVERITY_ERROR,
            TEXT("An argument is not UTF-8")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("Every word of a command is read as text. An argument that is not UTF-8, such\nas a file name"
              " in another encoding, is refused by its position, with each byte\nthat is not UTF-8 shown as"
              " U+FFFD; nothing runs. On Windows, an argument with\nan unpaired UTF-16 surrogate is refused"
              " the same way. Give it in UTF-8, for\ninstance through a symbolic link with a UTF-8 name."),
     .input = {(void *)CLI_ARGUMENT_ENCODING_INPUT, 1, 0},
     .record =
         TEXT("{\n  \"id\": \"cli.argument-encoding\",\n  \"class\": \"usage\",\n  \"severity\": \"error\","
              "\n  \"message\": \"argument 2 is not UTF-8\",\n  \"range\": {\n    \"file\": \"command\",\n "
              "   \"start\": 14,\n    \"end\": 23,\n    \"line\": 1,\n    \"column\": 15\n  },\n  \"lost\":"
              " \"Nothing ran.\",\n  \"expected\": \"UTF-8 text\",\n  \"actual\": \"`cli.\357\277\275id`, e"
              "ach byte that is not UTF-8 shown as U+FFFD\",\n  \"related\": [],\n  \"host_fact\": null,\n "
              " \"fixes\": [\n    {\n      \"title\": \"Give it in UTF-8, such as through a symbolic link w"
              "ith a UTF-8 name\",\n      \"applicability\": \"none\",\n      \"action\": {\n        \"kind"
              "\": \"command\",\n        \"argv\": [\n          \"exact\",\n          \"help\"\n        ]\n"
              "      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#cli.argument-encoding\",\n  \"consequen"
              "ces\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:14
    {.id = {TEXT("cli.output-failed"), DIAG_CLASS_ENVIRONMENT, SEVERITY_ERROR,
            TEXT("The result could not be printed")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("A command's result is its envelope; one that cannot be printed whole is not a\npass. When wr"
              "iting to stdout or stderr fails for any reason but a reader that\nhas gone away (`exact help"
              " | head`), the record goes to stderr and the exit\ncode is the environment's. The command it"
              "self ran: what it changed, it changed."),
     .input = {(void *)CLI_OUTPUT_FAILED_INPUT, 1, 0},
     .record =
         TEXT("{\n  \"id\": \"cli.output-failed\",\n  \"class\": \"environment\",\n  \"severity\": \"error"
              "\",\n  \"message\": \"exact could not print its result on stdout\",\n  \"range\": null,\n  "
              "\"lost\": \"The result was not printed whole; the command itself ran.\",\n  \"expected\": \""
              "stdout to accept the result\",\n  \"actual\": \"No space left on device (os error 28)\",\n  "
              "\"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Free the"
              " space, or send the output elsewhere, then run the command again\",\n      \"applicability\""
              ": \"none\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n     "
              "     \"exact\",\n          \"help\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFE"
              "RENCE.md#cli.output-failed\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:15
    {.id = {TEXT("explain.unknown-id"), DIAG_CLASS_USAGE, SEVERITY_ERROR, TEXT("No diagnostic has that id")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("`exact explain <id>` takes an id from the diagnostic table, and `exact explain`\nlists them."
              " When the word is close to an id, the record suggests it.\nIt also takes a compiler id a che"
              "ck finding shows in brackets, such as\n`exact explain type-unknown-name` for `[type-unknown-"
              "name]`."),
     .input = {(void *)EXPLAIN_UNKNOWN_ID_INPUT, 1, 0},
     .record =
         TEXT("{\n  \"id\": \"explain.unknown-id\",\n  \"class\": \"usage\",\n  \"severity\": \"error\",\n "
              " \"message\": \"no diagnostic has the id `cli.unknown-verbb`\",\n  \"range\": {\n    \"file"
              "\": \"command\",\n    \"start\": 14,\n    \"end\": 31,\n    \"line\": 1,\n    \"column\": 15"
              "\n  },\n  \"lost\": \"Nothing ran.\",\n  \"expected\": \"a diagnostic id\",\n  \"actual\": "
              "\"`cli.unknown-verbb`\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {"
              "\n      \"title\": \"Did you mean `cli.unknown-verb`?\",\n      \"applicability\": \"possibl"
              "y-wrong\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n      "
              "    \"exact\",\n          \"explain\",\n          \"cli.unknown-verb\"\n        ]\n      }\n"
              "    },\n    {\n      \"title\": \"List the ids\",\n      \"applicability\": \"machine-applic"
              "able\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n         "
              " \"exact\",\n          \"explain\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFER"
              "ENCE.md#explain.unknown-id\",\n  \"consequences\": []\n}\n"),
     .repaired = {(void *)EXPLAIN_UNKNOWN_ID_REPAIRED, 1, 0}},
    // catalog.rs:16
    {.id = {TEXT("fix.io-failed"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("A file is not replaceable whole, or replacing it failed")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("`exact fix` lists every edit of every record, consequences included, as one\nitem with one o"
              "utcome: applied, would-apply, skipped or failed, with a reason\nthat names a diagnostic id. "
              "An edit that is not machine-applicable is skipped.\nEach file is decided on its own, all its"
              " edits or none: one that is not a\nregular file (a directory, FIFO, socket, device, or nothi"
              "ng) is skipped\nwithout being opened, as is one with a second hard link (Unix only: on\nWind"
              "ows the standard library does not give the count, and there is no\ncheck); one whose content"
              " is not the revision its edits name is skipped as\nstale; one whose edits do not fit or over"
              "lap is skipped. Otherwise the new\ncontent is written into a copy of the file, which keeps i"
              "ts mode (and on\nmacOS its ACLs and extended attributes; the owner only when the process may"
              "\nset it), checked, and renamed over it: interrupted, the file is wholly old or\nwholly new."
              " An I/O error fails the file and leaves it as it was. A dry run\nrehearses every step but th"
              "e rename. The verdict is findings when any item is\nskipped or failed, or when an error reco"
              "rd is left that no applied edit\nrepairs."),
     .input = {(void *)FIX_IO_FAILED_INPUT, 2, 0},
     .record =
         TEXT("{\n  \"id\": \"fix.io-failed\",\n  \"class\": \"finding\",\n  \"severity\": \"error\",\n  \""
              "message\": \"cannot replace `notes.txt`\",\n  \"range\": null,\n  \"lost\": \"`notes.txt` wa"
              "s not changed.\",\n  \"expected\": \"a regular file with one link, in a directory the proces"
              "s may write\",\n  \"actual\": \"there is no file at this path\",\n  \"related\": [],\n  \"ho"
              "st_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Make the file replaceable, or ap"
              "ply the edit by hand\",\n      \"applicability\": \"none\",\n      \"action\": {\n        \""
              "kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n          \"help\",\n      "
              "    \"fix\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#fix.io-failed\""
              ",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:17
    {.id = {TEXT("fix.records-malformed"), DIAG_CLASS_USAGE, SEVERITY_ERROR,
            TEXT("The records file cannot be read as records")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("`exact fix` reads a result envelope (the output of any `exact <verb> --json`)\nor a JSON arr"
              "ay of diagnostic records. A file it cannot read, or that is not\nrecords, refuses the run, a"
              "nd nothing is written; the record points at where\nthe file stops being records."),
     .input = {(void *)FIX_RECORDS_MALFORMED_INPUT, 2, 0},
     .record =
         TEXT("{\n  \"id\": \"fix.records-malformed\",\n  \"class\": \"usage\",\n  \"severity\": \"error\","
              "\n  \"message\": \"`records.json` is not JSON: EOF while parsing an object\",\n  \"range\": "
              "{\n    \"file\": \"records.json\",\n    \"start\": 48,\n    \"end\": 48,\n    \"line\": 3,\n"
              "    \"column\": 1\n  },\n  \"lost\": \"No file was changed.\",\n  \"expected\": \"a result e"
              "nvelope from `exact <verb> --json`, or a JSON array of diagnostic records\",\n  \"actual\": "
              "null,\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": "
              "\"See what `fix` reads\",\n      \"applicability\": \"none\",\n      \"action\": {\n        "
              "\"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n          \"help\",\n    "
              "      \"fix\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#fix.records-m"
              "alformed\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:18
    {.id = {TEXT("fix.stale-revision"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("A file changed after its fix was computed")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("Every edit names the revision (the SHA-256) of the file it was computed\nagainst, and applie"
              "s only to that content. A file whose content is another\nrevision, when `exact fix` reads it"
              " or just before it replaces it, is left as\nit is and skipped, with all its edits; other fil"
              "es are decided on their own.\nRun again the command that produced the records; when they cam"
              "e in an\nenvelope, the record suggests it."),
     .input = {(void *)FIX_STALE_REVISION_INPUT, 3, 0},
     .record =
         TEXT("{\n  \"id\": \"fix.stale-revision\",\n  \"class\": \"finding\",\n  \"severity\": \"error\","
              "\n  \"message\": \"`notes.txt` changed after its fix was computed\",\n  \"range\": null,\n  "
              "\"lost\": \"`notes.txt` was not changed.\",\n  \"expected\": \"sha256:a1ae346f2f93cb0ef7e263"
              "4d7b6e15c7733b8d5afd7c82223159e18be8b709bf\",\n  \"actual\": \"sha256:68ecc8d2e9e01116d614b9"
              "06ab97e88ef3c817e6ca4c936a1b233a1b95994251\",\n  \"related\": [],\n  \"host_fact\": null,\n "
              " \"fixes\": [\n    {\n      \"title\": \"Produce the records again, with the command that ma"
              "de them\",\n      \"applicability\": \"none\",\n      \"action\": {\n        \"kind\": \"com"
              "mand\",\n        \"argv\": [\n          \"exact\",\n          \"help\",\n          \"fix\"\n"
              "        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#fix.stale-revision\",\n  \"c"
              "onsequences\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:19
    {.id = {TEXT("fix.edit-invalid"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("An edit does not fit its file")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("A replacement must lie inside its file, on character boundaries, and must not\noverlap anoth"
              "er replacement to the same file. A file with an edit that does\nnot fit is left as it is and"
              " skipped, with all its edits; other files are\ndecided on their own."),
     .input = {(void *)FIX_EDIT_INVALID_INPUT, 3, 0},
     .record =
         TEXT("{\n  \"id\": \"fix.edit-invalid\",\n  \"class\": \"finding\",\n  \"severity\": \"error\",\n "
              " \"message\": \"the edits to `notes.txt` do not fit it\",\n  \"range\": null,\n  \"lost\": "
              "\"`notes.txt` was not changed.\",\n  \"expected\": \"replacements inside the file, on charac"
              "ter boundaries, that do not overlap\",\n  \"actual\": \"9..40 is outside 0..14 or splits a c"
              "haracter\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"titl"
              "e\": \"Correct the records, or produce them again\",\n      \"applicability\": \"none\",\n  "
              "    \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact\","
              "\n          \"help\",\n          \"fix\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag"
              "/REFERENCE.md#fix.edit-invalid\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:20
    {.id = {TEXT("fix.not-machine-applicable"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("An edit needs a reader")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("`exact fix` applies only machine-applicable edits. An edit that is possibly\nwrong, or a ste"
              "p to complete, is skipped, and comes back as this record's fix\nto read and apply by hand."),
     .input = {(void *)FIX_NOT_MACHINE_APPLICABLE_INPUT, 3, 0},
     .record =
         TEXT("{\n  \"id\": \"fix.not-machine-applicable\",\n  \"class\": \"finding\",\n  \"severity\": \"e"
              "rror\",\n  \"message\": \"1 edit to `notes.txt` needs a reader\",\n  \"range\": null,\n  \"l"
              "ost\": \"It was not applied.\",\n  \"expected\": \"a machine-applicable edit\",\n  \"actual"
              "\": \"possibly wrong: read it first\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixe"
              "s\": [\n    {\n      \"title\": \"Perhaps make it green\",\n      \"applicability\": \"possi"
              "bly-wrong\",\n      \"action\": {\n        \"kind\": \"edit\",\n        \"files\": [\n      "
              "    {\n            \"file\": \"notes.txt\",\n            \"revision\": \"sha256:68ecc8d2e9e0"
              "1116d614b906ab97e88ef3c817e6ca4c936a1b233a1b95994251\",\n            \"replacements\": [\n  "
              "            {\n                \"start\": 9,\n                \"end\": 13,\n                "
              "\"text\": \"green\"\n              }\n            ]\n          }\n        ]\n      }\n    }"
              "\n  ],\n  \"doc\": \"diag/REFERENCE.md#fix.not-machine-applicable\",\n  \"consequences\": []"
              "\n}\n"),
     .repaired = {}},
    // catalog.rs:21
    {.id = {TEXT("fix.unrepaired"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("An error record has no edit to apply")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("`exact fix` repairs a record only by applying its edits. An error record with\nnone remains,"
              " and is reported with the record's own fixes; its commands are\nnext commands, which `fix` d"
              "oes not run."),
     .input = {(void *)FIX_UNREPAIRED_INPUT, 2, 0},
     .record =
         TEXT("{\n  \"id\": \"fix.unrepaired\",\n  \"class\": \"finding\",\n  \"severity\": \"error\",\n  "
              "\"message\": \"`example.no-help` has no edit to apply, and remains\",\n  \"range\": null,\n "
              " \"lost\": \"The problem it reports remains.\",\n  \"expected\": \"a machine-applicable edit"
              "\",\n  \"actual\": \"the help was not read\",\n  \"related\": [],\n  \"host_fact\": null,\n "
              " \"fixes\": [\n    {\n      \"title\": \"Read the help\",\n      \"applicability\": \"machin"
              "e-applicable\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n "
              "         \"exact\",\n          \"help\"\n        ]\n      }\n    },\n    {\n      \"title\":"
              " \"Check the version\",\n      \"applicability\": \"machine-applicable\",\n      \"action\":"
              " {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n          \"v"
              "ersion\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#fix.unrepaired\","
              "\n  \"consequences\": []\n}\n"),
     .repaired = {(void *)FIX_UNREPAIRED_REPAIRED, 2, 0}},
    // catalog.rs:22
    {.id = {TEXT("governs.ungoverned"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("No LLP governs the path")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("Every path in the repository is governed by an LLP whose `**Governs:**` line\ncovers it or s"
              "omething in it (LLP 1172.025 B3). A path nothing covers meets\nno stated property and no che"
              "ck when it changes. Add the path's top-level\ndirectory, or the file at the root, to the `**"
              "Governs:**` line of the LLP\nthat decides it, in the form `llp/AGENTS.md` states; where none"
              " decides it,\nthe nearest honest one."),
     .input = {(void *)GOVERNS_UNGOVERNED_INPUT, 3, 0},
     .record =
         TEXT("{\n  \"id\": \"governs.ungoverned\",\n  \"class\": \"finding\",\n  \"severity\": \"error\","
              "\n  \"message\": \"no LLP governs `tools`\",\n  \"range\": null,\n  \"lost\": \"A change her"
              "e meets no stated property and no check.\",\n  \"expected\": \"a document whose `**Governs:*"
              "*` line covers `tools`\",\n  \"actual\": \"no `**Governs:**` line covers it or anything in i"
              "t\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \""
              "Add `tools` to the `**Governs:**` line of the LLP that decides it\",\n      \"applicability"
              "\": \"none\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n   "
              "       \"exact\",\n          \"explain\",\n          \"governs.ungoverned\"\n        ]\n    "
              "  }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#governs.ungoverned\",\n  \"consequences\": "
              "[]\n}\n"),
     .repaired = {}},
    // catalog.rs:23
    {.id = {TEXT("governs.unknown-llp"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("A citation names an LLP with no document")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("Every number cited as `LLP <number>`, in code, comments, `@ref` annotations\nor another LLP,"
              " has a document in `llp/`, in full or as a stub, so every\ncitation resolves (LLP 1177 \302"
              "\2476). Add a stub for the number (its title, a\nsentence on what it names, and the status "
              "\"Stub; public text pending\") with\nits row in the map, `llp/0000-exact3.explainer.md`; or "
              "correct the citation."),
     .input = {(void *)GOVERNS_UNKNOWN_LLP_INPUT, 4, 0},
     .record =
         TEXT("{\n  \"id\": \"governs.unknown-llp\",\n  \"class\": \"finding\",\n  \"severity\": \"error\","
              "\n  \"message\": \"LLP 1001 is cited once, but the record has no document 1001\",\n  \"range"
              "\": {\n    \"file\": \"src/layout.rs\",\n    \"start\": 46,\n    \"end\": 50,\n    \"line\":"
              " 1,\n    \"column\": 47\n  },\n  \"lost\": null,\n  \"expected\": \"a document `llp/1001-<sl"
              "ug>.<type>.md`, in full or as a stub\",\n  \"actual\": \"no document with that number\",\n  "
              "\"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Add a st"
              "ub for LLP 1001 with its row in the map, or correct the citation\",\n      \"applicability\""
              ": \"none\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n     "
              "     \"exact\",\n          \"explain\",\n          \"governs.unknown-llp\"\n        ]\n     "
              " }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#governs.unknown-llp\",\n  \"consequences\": "
              "[]\n}\n"),
     .repaired = {}},
    // catalog.rs:24
    {.id = {TEXT("governs.malformed"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("A file governs reads does not hold to its form")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("`exact governs` reads every LLP's header, the copy records in `copied/*.toml`\nand the owner"
              "ship map `owners.toml`. A header line, property row or file that\ndoes not hold to its form "
              "is reported at its line, and what it declares is\nnot read. `llp/AGENTS.md` states the heade"
              "r's form: the labels, the\n`**Governs:**` patterns, supersession in both documents, and the "
              "Properties\ntable with its ids, checks and statuses."),
     .input = {(void *)GOVERNS_MALFORMED_INPUT, 4, 0},
     .record =
         TEXT("{\n  \"id\": \"governs.malformed\",\n  \"class\": \"finding\",\n  \"severity\": \"error\",\n"
              "  \"message\": \"`src` is not one backticked item\",\n  \"range\": {\n    \"file\": \"llp/10"
              "05-the-plan.spec.md\",\n    \"start\": 55,\n    \"end\": 71,\n    \"line\": 5,\n    \"column"
              "\": 1\n  },\n  \"lost\": \"What this header declares is not read.\",\n  \"expected\": null,"
              "\n  \"actual\": null,\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n  "
              "    \"title\": \"Write the header in the form llp/AGENTS.md states\",\n      \"applicability"
              "\": \"none\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n   "
              "       \"exact\",\n          \"explain\",\n          \"governs.malformed\"\n        ]\n     "
              " }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#governs.malformed\",\n  \"consequences\": []"
              "\n}\n"),
     .repaired = {}},
    // catalog.rs:25
    {.id = {TEXT("governs.no-record"), DIAG_CLASS_ENVIRONMENT, SEVERITY_ERROR,
            TEXT("No design record answers here")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("`exact governs` reads the record of the nearest directory, at or above the\ncurrent one, tha"
              "t has an entry named `llp`, and answers for paths inside that\ndirectory. With no such direc"
              "tory, with an `llp/` that holds no document\n`NNNN-slug.type.md`, or for a path outside the "
              "repository, nothing runs. Run\nit inside the repository, on a path in it."),
     .input = {(void *)GOVERNS_NO_RECORD_INPUT, 2, 0},
     .record =
         TEXT("{\n  \"id\": \"governs.no-record\",\n  \"class\": \"environment\",\n  \"severity\": \"error"
              "\",\n  \"message\": \"`llp/` holds no design documents\",\n  \"range\": null,\n  \"lost\": "
              "\"Nothing ran.\",\n  \"expected\": \"a directory at or above the current one whose `llp/` ho"
              "lds the design record\",\n  \"actual\": \"no file `llp/NNNN-slug.type.md`\",\n  \"related\":"
              " [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Run it inside the re"
              "pository, on a path in it\",\n      \"applicability\": \"none\",\n      \"action\": {\n     "
              "   \"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n          \"explain\","
              "\n          \"governs.no-record\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERE"
              "NCE.md#governs.no-record\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:26
    {.id = {TEXT("cli.argument-malformed"), DIAG_CLASS_USAGE, SEVERITY_ERROR,
            TEXT("A named argument's value is not of its type")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("A row declares each named argument's type: a string, a path (a file that\nexists, read from "
              "the current directory) or an integer. A value of another\ntype is refused before anything ru"
              "ns. `exact help <verb>` lists the types.\nA target that is a missing file, a folder or not U"
              "TF-8 text is refused the\nsame way."),
     .input = {(void *)CLI_ARGUMENT_MALFORMED_INPUT, 1, 0},
     .record =
         TEXT("{\n  \"id\": \"cli.argument-malformed\",\n  \"class\": \"usage\",\n  \"severity\": \"error\""
              ",\n  \"message\": \"`--within` takes an integer from 0 to 86400000, not `soon`\",\n  \"range"
              "\": {\n    \"file\": \"command\",\n    \"start\": 30,\n    \"end\": 43,\n    \"line\": 1,\n "
              "   \"column\": 31\n  },\n  \"lost\": \"Nothing ran.\",\n  \"expected\": \"an integer from 0 "
              "to 86400000\",\n  \"actual\": \"`--within soon`\",\n  \"related\": [],\n  \"host_fact\": nul"
              "l,\n  \"fixes\": [\n    {\n      \"title\": \"See what `wait` takes\",\n      \"applicabilit"
              "y\": \"machine-applicable\",\n      \"action\": {\n        \"kind\": \"command\",\n        "
              "\"argv\": [\n          \"exact\",\n          \"help\",\n          \"wait\"\n        ]\n     "
              " }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#cli.argument-malformed\",\n  \"consequences"
              "\": []\n}\n"),
     .repaired = {(void *)CLI_ARGUMENT_MALFORMED_REPAIRED, 1, 0}},
    // catalog.rs:27
    {.id = {TEXT("session.no-app"), DIAG_CLASS_USAGE, SEVERITY_ERROR, TEXT("No app the session can run")},
     .layer = TEXT("session"),
     .rule =
         TEXT("A session runs the app whose app.contract is in the current directory. With\nnone there, or "
              "one that does not compile, no session starts and no verb\nreaches one."),
     .input = {(void *)SESSION_NO_APP_INPUT, 1, 0},
     .record =
         TEXT("{\n  \"actual\": null,\n  \"class\": \"usage\",\n  \"consequences\": [],\n  \"doc\": \"diag/"
              "REFERENCE.md#session.no-app\",\n  \"expected\": \"an app directory\",\n  \"fixes\": [\n    {"
              "\n      \"action\": {\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n  "
              "        \"session.no-app\"\n        ],\n        \"kind\": \"command\"\n      },\n      \"app"
              "licability\": \"none\",\n      \"title\": \"Read the rule for session.no-app\"\n    }\n  ],"
              "\n  \"host_fact\": null,\n  \"id\": \"session.no-app\",\n  \"lost\": \"Nothing ran.\",\n  \""
              "message\": \"no app.contract in the current directory\",\n  \"range\": null,\n  \"related\":"
              " [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    // catalog.rs:28
    {.id = {TEXT("session.not-running"), DIAG_CLASS_USAGE, SEVERITY_ERROR,
            TEXT("No session runs for this app")},
     .layer = TEXT("session"),
     .rule =
         TEXT("Every session verb but `open` reaches the session that `exact open` started\nfor the app in "
              "the current directory. With none answering, nothing ran; open\na URL first."),
     .input = {(void *)SESSION_NOT_RUNNING_INPUT, 3, 0},
     .record =
         TEXT("{\n  \"actual\": null,\n  \"class\": \"usage\",\n  \"consequences\": [],\n  \"doc\": \"diag/"
              "REFERENCE.md#session.not-running\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      \"a"
              "ction\": {\n        \"argv\": [\n          \"exact\",\n          \"open\",\n          \"/\""
              "\n        ],\n        \"kind\": \"command\"\n      },\n      \"applicability\": \"possibly-w"
              "rong\",\n      \"title\": \"Open the app's first URL\"\n    }\n  ],\n  \"host_fact\": null,"
              "\n  \"id\": \"session.not-running\",\n  \"lost\": \"Nothing ran.\",\n  \"message\": \"no ses"
              "sion runs for this app\",\n  \"range\": null,\n  \"related\": [],\n  \"severity\": \"error\""
              "\n}\n"),
     .repaired = {}},
    // catalog.rs:29
    {.id = {TEXT("session.no-target"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("No node carries the test id")},
     .layer = TEXT("session"),
     .rule =
         TEXT("A verb that acts on a node finds the first one carrying the test id in what\nthe app shows n"
              "ow. When none does, nothing ran."),
     .input = {(void *)SESSION_NO_TARGET_INPUT, 3, 0},
     .record =
         TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"dia"
              "g/REFERENCE.md#session.no-target\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      \"a"
              "ction\": {\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n          \"s"
              "ession.no-target\"\n        ],\n        \"kind\": \"command\"\n      },\n      \"applicabili"
              "ty\": \"none\",\n      \"title\": \"Read the rule for session.no-target\"\n    }\n  ],\n  \""
              "host_fact\": null,\n  \"id\": \"session.no-target\",\n  \"lost\": \"Nothing ran.\",\n  \"mes"
              "sage\": \"no node has test id `nowhere`\",\n  \"range\": null,\n  \"related\": [],\n  \"seve"
              "rity\": \"error\"\n}\n"),
     .repaired = {}},
    // catalog.rs:30
    {.id = {TEXT("session.no-selection"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("No selected node is mounted")},
     .layer = TEXT("session"),
     .rule =
         TEXT("A typed style edit without a test id needs a held selection that is still\nmounted. Use `exa"
              "ct select <host> <test id | node n | --point x,y>` and retry."),
     .input = {(void *)SESSION_NO_SELECTION_INPUT, 3, 0},
     .record =
         TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"dia"
              "g/REFERENCE.md#session.no-selection\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      "
              "\"action\": {\n        \"argv\": [\n          \"exact\",\n          \"select\",\n          "
              "\"<host>\",\n          \"<test id | node n | --point x,y>\"\n        ],\n        \"kind\": "
              "\"command\"\n      },\n      \"applicability\": \"none\",\n      \"title\": \"Select a mount"
              "ed node\"\n    }\n  ],\n  \"host_fact\": null,\n  \"id\": \"session.no-selection\",\n  \"los"
              "t\": \"Nothing ran.\",\n  \"message\": \"No node is selected. Run exact select <host> <test "
              "id | node n | --point x,y> and retry.\",\n  \"range\": null,\n  \"related\": [],\n  \"severi"
              "ty\": \"error\"\n}\n"),
     .repaired = {}},
    // catalog.rs:31
    {.id = {TEXT("session.expectation"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("The edit differs from the expectation")},
     .layer = TEXT("session"),
     .rule =
         TEXT("For set-style, --expect matches the current authored literal. For undo, it\nmatches the id o"
              "f the next edit to undo. Read the current value and source\nrange in the refusal and retry."),
     .input = {(void *)SESSION_EXPECTATION_INPUT, 3, 0},
     .record =
         TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"dia"
              "g/REFERENCE.md#session.expectation\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      "
              "\"action\": {\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n          "
              "\"session.expectation\"\n        ],\n        \"kind\": \"command\"\n      },\n      \"applic"
              "ability\": \"none\",\n      \"title\": \"Read the rule for session.expectation\"\n    }\n  ]"
              ",\n  \"host_fact\": null,\n  \"id\": \"session.expectation\",\n  \"lost\": \"Nothing ran.\","
              "\n  \"message\": \"The present spelling is \\\"12\\\" at app.contract:42..44. Check the sour"
              "ce and retry with its present spelling.\",\n  \"range\": {\n    \"column\": 20,\n    \"end\""
              ": 44,\n    \"file\": \"app.contract\",\n    \"line\": 3,\n    \"start\": 42\n  },\n  \"relat"
              "ed\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    // catalog.rs:32
    {.id = {TEXT("session.nothing-to-undo"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("The host has no accepted source edit to undo")},
     .layer = TEXT("session"),
     .rule =
         TEXT("Undo takes back the last accepted source edit still on this host's undo stack\nin the curren"
              "t session."),
     .input = {(void *)SESSION_NOTHING_TO_UNDO_INPUT, 3, 0},
     .record =
         TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"dia"
              "g/REFERENCE.md#session.nothing-to-undo\",\n  \"expected\": null,\n  \"fixes\": [],\n  \"host"
              "_fact\": null,\n  \"id\": \"session.nothing-to-undo\",\n  \"lost\": \"Nothing ran.\",\n  \"m"
              "essage\": \"This session has no accepted source edit to undo on `web`.\",\n  \"range\": null"
              ",\n  \"related\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    // catalog.rs:33
    {.id = {TEXT("session.source-moved"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("The source file changed since the edit")},
     .layer = TEXT("session"),
     .rule =
         TEXT("Undo checks that the edited file still has the bytes the edit left. Re-read\nor revert the n"
              "amed file before retrying."),
     .input = {(void *)SESSION_SOURCE_MOVED_INPUT, 5, 0},
     .record =
         TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"dia"
              "g/REFERENCE.md#session.source-moved\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      "
              "\"action\": {\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n          "
              "\"session.source-moved\"\n        ],\n        \"kind\": \"command\"\n      },\n      \"appli"
              "cability\": \"none\",\n      \"title\": \"Re-read the source or revert the intervening chang"
              "e\"\n    }\n  ],\n  \"host_fact\": null,\n  \"id\": \"session.source-moved\",\n  \"lost\": "
              "\"Nothing ran.\",\n  \"message\": \"app.contract changed after host-1; re-read or revert it "
              "before undoing.\",\n  \"range\": null,\n  \"related\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    // catalog.rs:34
    {.id = {TEXT("session.refused"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("The app's engine refused the operation")},
     .layer = TEXT("session"),
     .rule =
         TEXT("The engine answers each input, delivery and question with a verdict, and\nrefuses a URL no r"
              "oute matches. Anything but acceptance is reported with the\nengine's verdict and its fix; a "
              "refused input commits nothing.\n\nPlain `exact test` also reports this id when a test can ru"
              "n without a host\nbut `app.contract` or a file it imports does not compile. One finding give"
              "s\nthe compiler's code, message and source range, and the tests it blocks are\nunknown, not "
              "failed. In an app with an origin collection, an error found\nafter type checking instead fai"
              "ls each of those tests with `verify.false`.\nRun `exact check`, fix the error and run the te"
              "sts again."),
     .input = {(void *)SESSION_REFUSED_INPUT, 3, 0},
     .record =
         TEXT("{\n  \"actual\": \"open a URL the app declares\",\n  \"class\": \"finding\",\n  \"consequenc"
              "es\": [],\n  \"doc\": \"diag/REFERENCE.md#session.refused\",\n  \"expected\": null,\n  \"fix"
              "es\": [\n    {\n      \"action\": {\n        \"argv\": [\n          \"exact\",\n          \""
              "explain\",\n          \"session.refused\"\n        ],\n        \"kind\": \"command\"\n      "
              "},\n      \"applicability\": \"none\",\n      \"title\": \"Read the rule for session.refused"
              "\"\n    }\n  ],\n  \"host_fact\": null,\n  \"id\": \"session.refused\",\n  \"lost\": \"Nothi"
              "ng ran.\",\n  \"message\": \"the engine refused the URL: UnknownRoute: /nowhere\",\n  \"rang"
              "e\": null,\n  \"related\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    // catalog.rs:35
    {.id = {TEXT("session.stale-generation"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("The restore abandoned this request's release")},
     .layer = TEXT("session"),
     .rule =
         TEXT("A host or client holding a request capability across a restore can get this\nfinding when it"
              " delivers a reply for an abandoned release. A restore keeps\nreleases in its replayed prefix"
              ". `exact answer <ticket>` selects the current\ncapability when it runs. The CLI command alon"
              "e cannot produce this refusal.\n\nDiscard the old reply and use `exact requests` to find cur"
              "rent work. A reused\nticket may name a new request with its own reply. `exact why <ticket>` "
              "shows\nthe restore that abandoned the old release."),
     .input = {(void *)SESSION_STALE_GENERATION_INPUT, 3, 0},
     .record =
         TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"dia"
              "g/REFERENCE.md#session.stale-generation\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n  "
              "    \"action\": {\n        \"argv\": [\n          \"exact\",\n          \"requests\"\n      "
              "  ],\n        \"kind\": \"command\"\n      },\n      \"applicability\": \"machine-applicable"
              "\",\n      \"title\": \"Discard the old reply. Find a current request and answer it with its"
              " own reply.\"\n    }\n  ],\n  \"host_fact\": null,\n  \"id\": \"session.stale-generation\","
              "\n  \"lost\": \"Nothing ran.\",\n  \"message\": \"answering 1: the session abandoned this re"
              "lease by restoring a checkpoint\",\n  \"range\": null,\n  \"related\": [],\n  \"severity\": "
              "\"error\"\n}\n"),
     .repaired = {(void *)SESSION_STALE_GENERATION_REPAIRED, 3, 0}},
    // catalog.rs:36
    {.id = {TEXT("session.conflicting-arguments"), DIAG_CLASS_USAGE, SEVERITY_ERROR,
            TEXT("The arguments do not make one request")},
     .layer = TEXT("session"),
     .rule =
         TEXT("An answer is a response (`--body`, with `--status` if not 200) or a failure\n(`--failed`), n"
              "ot both. A wait waits for one condition: a node that shows a\ntext (a test id and `--shows`)"
              ", a request that settles (`--settled`), or a\nlong-work handle."),
     .input = {(void *)SESSION_CONFLICTING_ARGUMENTS_INPUT, 4, 0},
     .record =
         TEXT("{\n  \"actual\": null,\n  \"class\": \"usage\",\n  \"consequences\": [],\n  \"doc\": \"diag/"
              "REFERENCE.md#session.conflicting-arguments\",\n  \"expected\": null,\n  \"fixes\": [\n    {"
              "\n      \"action\": {\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n  "
              "        \"session.conflicting-arguments\"\n        ],\n        \"kind\": \"command\"\n      "
              "},\n      \"applicability\": \"none\",\n      \"title\": \"Read the rule for session.conflic"
              "ting-arguments\"\n    }\n  ],\n  \"host_fact\": null,\n  \"id\": \"session.conflicting-argum"
              "ents\",\n  \"lost\": \"Nothing ran.\",\n  \"message\": \"give `--body` (with `--status` if n"
              "ot 200) or `--failed`\",\n  \"range\": null,\n  \"related\": [],\n  \"severity\": \"error\""
              "\n}\n"),
     .repaired = {}},
    // catalog.rs:37
    {.id = {TEXT("session.wait-missed"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("The wait's condition did not hold within its bound")},
     .layer = TEXT("session"),
     .rule =
         TEXT("The session checks a condition when the wait arrives and after each turn.\nOn a host opened "
              "with `exact open ios <url> --live`, it also polls while\nthe wait is pending. A reading that"
              " finishes after the bound is too late,\nexcept that `--within 0` allows one reading however "
              "long it takes.\nA missed wait reports the last value seen. A missed handle wait reports\nthe"
              " last stage and time spent in it. The work keeps running."),
     .input = {(void *)SESSION_WAIT_MISSED_INPUT, 3, 0},
     .record =
         TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"dia"
              "g/REFERENCE.md#session.wait-missed\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      "
              "\"action\": {\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n          "
              "\"session.wait-missed\"\n        ],\n        \"kind\": \"command\"\n      },\n      \"applic"
              "ability\": \"none\",\n      \"title\": \"Read the rule for session.wait-missed\"\n    }\n  ]"
              ",\n  \"host_fact\": null,\n  \"id\": \"session.wait-missed\",\n  \"lost\": \"Nothing ran.\","
              "\n  \"message\": \"not within the bound; last seen: [\\\"hi\\\"]\",\n  \"range\": null,\n  "
              "\"related\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    // catalog.rs:38
    {.id = {TEXT("session.unknown-checkpoint"), DIAG_CLASS_USAGE, SEVERITY_ERROR,
            TEXT("The checkpoint is not on this session's journal")},
     .layer = TEXT("session"),
     .rule =
         TEXT("A checkpoint id is `<turns>.<digest>`: the journal's first entries, and their\ndigest. Reope"
              "ning a checkpoint truncates the journal there, so an id from a\nlater turn no longer names o"
              "ne, and neither does an id from another session."),
     .input = {(void *)SESSION_UNKNOWN_CHECKPOINT_INPUT, 3, 0},
     .record =
         TEXT("{\n  \"actual\": null,\n  \"class\": \"usage\",\n  \"consequences\": [],\n  \"doc\": \"diag/"
              "REFERENCE.md#session.unknown-checkpoint\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n  "
              "    \"action\": {\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n      "
              "    \"session.unknown-checkpoint\"\n        ],\n        \"kind\": \"command\"\n      },\n   "
              "   \"applicability\": \"none\",\n      \"title\": \"Read the rule for session.unknown-checkp"
              "oint\"\n    }\n  ],\n  \"host_fact\": null,\n  \"id\": \"session.unknown-checkpoint\",\n  \""
              "lost\": \"Nothing ran.\",\n  \"message\": \"no checkpoint 7.0000000000000000 on this session"
              "'s journal\",\n  \"range\": null,\n  \"related\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    // catalog.rs:39
    {.id = {TEXT("session.not-reproduced"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("Replaying the checkpoint gave other turn records")},
     .layer = TEXT("session"),
     .rule =
         TEXT("A reopen builds the app again, replays the journal to the checkpoint and\ncompares each turn"
              " record with the one the journal's turn left. A difference\nmeans the app or the engine chan"
              "ged since; the session keeps its engine and\nnames the first turn that differs."),
     .input = {(void *)SESSION_NOT_REPRODUCED_INPUT, 5, 0},
     .record =
         TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"dia"
              "g/REFERENCE.md#session.not-reproduced\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n    "
              "  \"action\": {\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n        "
              "  \"session.not-reproduced\"\n        ],\n        \"kind\": \"command\"\n      },\n      \"a"
              "pplicability\": \"none\",\n      \"title\": \"Read the rule for session.not-reproduced\"\n  "
              "  }\n  ],\n  \"host_fact\": null,\n  \"id\": \"session.not-reproduced\",\n  \"lost\": \"Noth"
              "ing ran.\",\n  \"message\": \"turn 0 replays as Some(Turn { index: 0, cause: Open(\\\"/\\\")"
              ", reads: [], writes: [Write { slot: \\\"nav\\\", value: \\\"[\\\\\\\"home\\\\\\\",[[\\\\\\\""
              "home\\\\\\\",[[0,\\\\\\\"home\\\\\\\",\\\\\\\"/\\\\\\\",\\\\\\\"home\\\\\\\",[],\\\\\\\"\\\\"
              "\\\"]]]],1]\\\", source: None }, Write { slot: \\\"greeting\\\", value: \\\"\\\\\\\"hello\\"
              "\\\\\"\\\", source: None }], verdict: Accepted, released: [1], cancelled: [], url: \\\"/\\\""
              ", arrival: None }), not Some(Turn { index: 0, cause: Open(\\\"/\\\"), reads: [], writes: [Wr"
              "ite { slot: \\\"nav\\\", value: \\\"[\\\\\\\"home\\\\\\\",[[\\\\\\\"home\\\\\\\",[[0,\\\\\\"
              "\"home\\\\\\\",\\\\\\\"/\\\\\\\",\\\\\\\"home\\\\\\\",[],\\\\\\\"\\\\\\\"]]]],1]\\\", source"
              ": None }, Write { slot: \\\"greeting\\\", value: \\\"\\\\\\\"hi\\\\\\\"\\\", source: None }]"
              ", verdict: Accepted, released: [1], cancelled: [], url: \\\"/\\\", arrival: None }); the app"
              " or the engine changed since\",\n  \"range\": null,\n  \"related\": [],\n  \"severity\": \"e"
              "rror\"\n}\n"),
     .repaired = {}},
    // catalog.rs:40
    {.id = {TEXT("session.why-unanswered"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("The record does not answer for the subject")},
     .layer = TEXT("session"),
     .rule =
         TEXT("`why` answers from the session's record for two kinds of subject: a request,\nby its ticket "
              "(`<n>`, or `<session>/<n>` naming the session that issued it),\nand a state path. A ticket n"
              "o turn of this session issued, a ticket another\nsession issued, and a name that is no state"
              " path are refused, naming what\n`why` answers. Nodes and styles are not answered yet."),
     .input = {(void *)SESSION_WHY_UNANSWERED_INPUT, 3, 0},
     .record =
         TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"dia"
              "g/REFERENCE.md#session.why-unanswered\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n    "
              "  \"action\": {\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n        "
              "  \"session.why-unanswered\"\n        ],\n        \"kind\": \"command\"\n      },\n      \"a"
              "pplicability\": \"none\",\n      \"title\": \"Read the rule for session.why-unanswered\"\n  "
              "  }\n  ],\n  \"host_fact\": null,\n  \"id\": \"session.why-unanswered\",\n  \"lost\": \"Noth"
              "ing ran.\",\n  \"message\": \"`nothing-declares-this` is no request, state path or test id o"
              "f this session; `why` answers a request ticket (`<n>`, or `<session>/<n>`), a state path, or"
              " a node by test id or `node <n>`\",\n  \"range\": null,\n  \"related\": [],\n  \"severity\":"
              " \"error\"\n}\n"),
     .repaired = {}},
    // catalog.rs:41
    {.id = {TEXT("verify.false"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("A fact the app does not hold")},
     .layer = TEXT("verify"),
     .rule =
         TEXT("`exact verify` walks the app hostless and checks the facts every app gets\nwithout writing t"
              "hem. A fact is false only with a\ncounterexample a fresh session replayed to the state the w"
              "alk reached: its\ninputs from launch, and the checkpoint they reach. Replay them in a sessio"
              "n\nthat has no other journal, and change the app so the fact holds there.\n\nFor `exact test"
              "`, each finding names the test and the failed check. The\nfirst finding shows the test's rec"
              "orded inputs and final checkpoint if\nany input ran. The test can continue after a failed ch"
              "eck. Rerun it with\nthe same fixtures and compare the app's state at that step."),
     .input = {(void *)VERIFY_FALSE_INPUT, 3, 0},
     .record =
         TEXT("{\n  \"id\": \"verify.false\",\n  \"class\": \"finding\",\n  \"severity\": \"error\",\n  \"m"
              "essage\": \"controls does not hold: node 2 (button) at / has the name \\\"\\\"\",\n  \"range"
              "\": null,\n  \"lost\": \"The app is not verified, hostless.\",\n  \"expected\": null,\n  \"a"
              "ctual\": \"open /; press clear -> checkpoint 2.4af5ed32ee4634b9\",\n  \"related\": [],\n  \""
              "host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Read the rule for verify.false"
              "\",\n      \"applicability\": \"none\",\n      \"action\": {\n        \"kind\": \"command\","
              "\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n          \"verify.fals"
              "e\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#verify.false\",\n  \"co"
              "nsequences\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:42
    {.id = {TEXT("verify.incomplete"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("Verification coverage is incomplete")},
     .layer = TEXT("verify"),
     .rule =
         TEXT("`exact verify` reports `incomplete` and exits non-zero whenever one or more\nin-scope facts "
              "or authored properties remain `unknown`.\nEach open claim names the obligation that would de"
              "cide it \342\200\224 such as raising\nwalk depth/state bounds or narrowing unbounded state i"
              "terations. Satisfy the\nnamed obligations and rerun `exact verify`. A claim that is `not pro"
              "ven` is\na limit of the analysis that no edit removes, and is not counted here."),
     .input = {(void *)VERIFY_INCOMPLETE_INPUT, 3, 0},
     .record =
         TEXT("{\n  \"actual\": \"termination: main entry `app`: On iOS, macOS, Android, Linux and Windows "
              "the page can stop updating at about 65,000 rows of `items`; a published web page only gets s"
              "low. Carried state `items`: nothing limits the resulting rows or list steps at app.contract:"
              "10:3 timer `poll`. Cap each list before iterating, for example `items.slice(0, 100)`. Or dec"
              "lare a bounded list type on the state slot, for example `state items: Item[256] = ...`.\",\n"
              "  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"diag/REFERENCE.md#verify.in"
              "complete\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      \"action\": {\n        \"ar"
              "gv\": [\n          \"exact\",\n          \"explain\",\n          \"verify.incomplete\"\n    "
              "    ],\n        \"kind\": \"command\"\n      },\n      \"applicability\": \"none\",\n      "
              "\"title\": \"Read the rule for verify.incomplete\"\n    }\n  ],\n  \"host_fact\": null,\n  "
              "\"id\": \"verify.incomplete\",\n  \"lost\": \"The app is not verified until all open obligat"
              "ions are decided.\",\n  \"message\": \"verification coverage is incomplete (1 unknown)\",\n "
              " \"range\": null,\n  \"related\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    // catalog.rs:43
    {.id = {TEXT("analyze-read-after-assign"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("An action reads a state after it assigns that state")},
     .layer = TEXT("analyze"),
     .rule =
         TEXT("An action reads the state before it. A read after an effective assignment to\nthat name is r"
              "efused, directly or through transitive derives and called\nactions in statement order. A con"
              "ditional write counts on every path it can\nreach. An unchanged copied field, an identity as"
              "signment and arms proved\nexclusive by an unchanged discriminator are exempt.\nBind the inte"
              "nded value before assigning and read the binding: for the new\nvalue, ``let next = count + 1"
              "; count = next; label = `n=${next}` ``; for the old\nvalue, ``let was = count; count = count"
              " + 1; label = `n=${was}` ``.\nWhen a called action reads the state, pass the binding to it a"
              "s an argument.\nIntent is ambiguous, so no edit is machine-applicable. Related locations nam"
              "e\nthe write and each call; the message names the derive dependency path.\nSnapshot executio"
              "n, the Lean semantics and proofs retain their meaning."),
     .input = {(void *)ANALYZE_READ_AFTER_ASSIGN_INPUT, 2, 0},
     .record =
         TEXT("{\n  \"id\": \"analyze-read-after-assign\",\n  \"severity\": \"error\",\n  \"class\": \"find"
              "ing\",\n  \"message\": \"`count` is read here after action `go` assigns it at line 5. Every "
              "read sees the value from before the action. For the new value, write `let next = \342\200"
              "\246` and `count = next` in `go`, and read `next` here. For the old value, write `let was = "
              "count` at the start of `go` and read `was` here.\",\n  \"range\": {\n    \"file\": \"app.con"
              "tract\",\n    \"start\": 102,\n    \"end\": 107,\n    \"line\": 6,\n    \"column\": 18\n  },"
              "\n  \"lost\": \"No plan is emitted.\",\n  \"expected\": \"An explicit binding for the intend"
              "ed old or new value.\",\n  \"actual\": \"The action reads count after assigning it.\",\n  \""
              "related\": [\n    {\n      \"range\": {\n        \"file\": \"app.contract\",\n        \"star"
              "t\": 67,\n        \"end\": 72,\n        \"line\": 5,\n        \"column\": 5\n      },\n     "
              " \"note\": \"`count` is assigned here\"\n    }\n  ],\n  \"host_fact\": null,\n  \"fixes\": ["
              "\n    {\n      \"title\": \"For the new value, bind let next = count + 1 before assigning an"
              "d read next.\",\n      \"applicability\": \"none\",\n      \"action\": {\n        \"kind\": "
              "\"command\",\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n          "
              "\"analyze-read-after-assign\"\n        ]\n      }\n    },\n    {\n      \"title\": \"For the"
              " old value, bind let was = count before assigning and read was.\",\n      \"applicability\":"
              " \"none\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n      "
              "    \"exact\",\n          \"explain\",\n          \"analyze-read-after-assign\"\n        ]\n"
              "      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#analyze-read-after-assign\",\n  \"conse"
              "quences\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:44
    {.id = {TEXT("lower-control-unnamed"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("A control has no accessible name")},
     .layer = TEXT("lower"),
     .rule =
         TEXT("A control (a button, link, text field, checkbox or switch, radio button,\nslider, date or ti"
              "me picker, file picker, picker and its rows, or any element\nwith a written widget role) has"
              " a name, or the program does not compile.\nExact looks for a nonempty `aria-labelledby` firs"
              "t, then `aria-label`.\nTo name an `input`, `textarea` or `select` by its visible title, wrap"
              " the\nnonempty `text` title and that one control in a `label`. A button, link,\noption or ro"
              "le named from its content can use the text inside it or an\nimage with nonempty `alt`.\n\nIn"
              " the example below, change `column` to `label` to name the field \"Email\".\nA `placeholder`"
              " cannot name a control. If a name depends on state,\n`exact verify` checks it at run time. A"
              " control hidden by `aria-hidden`\nneeds no name. The name says what the control does or sets"
              ", so no edit\nis machine-applicable."),
     .input = {(void *)LOWER_CONTROL_UNNAMED_INPUT, 2, 0},
     .record =
         TEXT("{\n  \"id\": \"lower-control-unnamed\",\n  \"severity\": \"error\",\n  \"class\": \"finding"
              "\",\n  \"message\": \"this text field has no name: nothing labels it, so VoiceOver reads jus"
              "t \\\"text field\\\" and a person on a screen reader cannot tell what it sets. Give it `aria"
              "-label=\\\"\342\200\246\\\"` saying what it sets (`aria-label=\\\"Email\\\"`), or `aria-labe"
              "lledby` with the `id` of the `text` that labels it\",\n  \"range\": {\n    \"file\": \"app.c"
              "ontract\",\n    \"start\": 79,\n    \"end\": 84,\n    \"line\": 6,\n    \"column\": 7\n  },"
              "\n  \"lost\": null,\n  \"expected\": null,\n  \"actual\": null,\n  \"related\": [],\n  \"hos"
              "t_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Explain `lower-control-unnamed`\""
              ",\n      \"applicability\": \"none\",\n      \"action\": {\n        \"kind\": \"command\",\n"
              "        \"argv\": [\n          \"exact\",\n          \"explain\",\n          \"lower-control"
              "-unnamed\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#lower-control-un"
              "named\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:45
    {.id = {TEXT("lower-control-image-unnamed"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("A control shows only an image with no name")},
     .layer = TEXT("lower"),
     .rule =
         TEXT("A control whose only content is an image with no `alt` (a symbol, an `svg`\nwith no text) is"
              " drawn and has no name: the web reads it by its role alone\nand VoiceOver by the symbol's ow"
              "n name, not by what it does. Write\n`aria-label` on the control, beside its image, saying wh"
              "at it does."),
     .input = {(void *)LOWER_CONTROL_IMAGE_UNNAMED_INPUT, 2, 0},
     .record =
         TEXT("{\n  \"id\": \"lower-control-image-unnamed\",\n  \"severity\": \"error\",\n  \"class\": \"fi"
              "nding\",\n  \"message\": \"this button shows only an image with no name: the web reads it as"
              " just \\\"button\\\", and VoiceOver by the symbol's own name, not what it does. Name it: `ar"
              "ia-label=\\\"Add\\\"` on it, beside its `image`\",\n  \"range\": {\n    \"file\": \"app.cont"
              "ract\",\n    \"start\": 110,\n    \"end\": 116,\n    \"line\": 8,\n    \"column\": 7\n  },\n"
              "  \"lost\": \"No plan is emitted.\",\n  \"expected\": \"A non-empty `aria-label` on the cont"
              "rol, or `alt` on its image.\",\n  \"actual\": \"The control shows an image with no `alt` and"
              " has no other name.\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n "
              "     \"title\": \"Name it by what it does: aria-label=\\\"\342\200\246\\\" on the control, b"
              "eside its image.\",\n      \"applicability\": \"none\",\n      \"action\": {\n        \"kind"
              "\": \"command\",\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n       "
              "   \"lower-control-image-unnamed\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFER"
              "ENCE.md#lower-control-image-unnamed\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:46
    {.id = {TEXT("lower-press-not-control"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("`press` on an element that is no control")},
     .layer = TEXT("lower"),
     .rule =
         TEXT("Use a named `button`, `link` or form control. On another element, give it a\nwidget role tha"
              "t describes its action, such as `role=\"button\"`, `\"option\"`,\n`\"treeitem\"` or `\"row\""
              "`. Each literal arm of a computed role must name a\nwidget or clear the role with `\"\"` or "
              "`\"none\"`, and at least one arm must\nbe able to name a widget.\nA mark with a literal `ari"
              "a-hidden=true` can take `press` as a shortcut\nfor an action available to keyboard and scree"
              "n reader users.\nMove a press on an SVG shape or hidden input to a named button around it.\n"
              "On the web, Enter presses the focused widget. Space also presses it\nunless its role is `lin"
              "k`. Give a composite group one Tab stop."),
     .input = {(void *)LOWER_PRESS_NOT_CONTROL_INPUT, 2, 0},
     .record =
         TEXT("{\n  \"id\": \"lower-press-not-control\",\n  \"severity\": \"error\",\n  \"class\": \"findin"
              "g\",\n  \"message\": \"`press` on a `column`, which is no control: a screen reader is not to"
              "ld it can be pressed. Make it a `button` holding this content, with text inside it or an `ar"
              "ia-label` for its name\",\n  \"range\": {\n    \"file\": \"app.contract\",\n    \"start\": 7"
              "8,\n    \"end\": 84,\n    \"line\": 6,\n    \"column\": 5\n  },\n  \"lost\": \"No plan is em"
              "itted.\",\n  \"expected\": \"`press` on a control: a `button`, or an element with a widget r"
              "ole such as `role=\\\"button\\\"`.\",\n  \"actual\": \"The element writes `press` and is no "
              "control.\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"titl"
              "e\": \"Make it a button holding the same content.\",\n      \"applicability\": \"none\",\n  "
              "    \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact\","
              "\n          \"explain\",\n          \"lower-press-not-control\"\n        ]\n      }\n    }\n"
              "  ],\n  \"doc\": \"diag/REFERENCE.md#lower-press-not-control\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:47
    {.id = {TEXT("studio.unknown"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("Board unknown refusal")},
     .layer = TEXT("studio"),
     .rule =
         TEXT("The Studio interface refuses this operation by name and states its fix. Read the board and r"
              "epair the named scenario, carrier, bound or token before retrying."),
     .input = {(void *)STUDIO_UNKNOWN_INPUT, 2, 0},
     .record =
         TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"dia"
              "g/REFERENCE.md#studio.unknown\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      \"acti"
              "on\": {\n        \"argv\": [\n          \"exact\",\n          \"help\",\n          \"studio "
              "select\"\n        ],\n        \"kind\": \"command\"\n      },\n      \"applicability\": \"no"
              "ne\",\n      \"title\": \"Declare it, or read the board for the names it holds\"\n    }\n  ]"
              ",\n  \"host_fact\": null,\n  \"id\": \"studio.unknown\",\n  \"lost\": \"Nothing ran.\",\n  "
              "\"message\": \"no scenario `absent`\",\n  \"range\": null,\n  \"related\": [],\n  \"severity"
              "\": \"error\"\n}\n"),
     .repaired = {}},
    // catalog.rs:48
    {.id = {TEXT("studio.declared"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("Board declared refusal")},
     .layer = TEXT("studio"),
     .rule =
         TEXT("The Studio interface refuses this operation by name and states its fix. Read the board and r"
              "epair the named scenario, carrier, bound or token before retrying."),
     .input = {(void *)STUDIO_DECLARED_INPUT, 2, 0},
     .record =
         TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"dia"
              "g/REFERENCE.md#studio.declared\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      \"act"
              "ion\": {\n        \"argv\": [\n          \"exact\",\n          \"help\",\n          \"studio"
              " declare\"\n        ],\n        \"kind\": \"command\"\n      },\n      \"applicability\": \""
              "none\",\n      \"title\": \"Give each a unique name\"\n    }\n  ],\n  \"host_fact\": null,\n"
              "  \"id\": \"studio.declared\",\n  \"lost\": \"Nothing ran.\",\n  \"message\": \"`list` is de"
              "clared twice\",\n  \"range\": null,\n  \"related\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    // catalog.rs:49
    {.id = {TEXT("studio.no-host"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("Board no-host refusal")},
     .layer = TEXT("studio"),
     .rule =
         TEXT("The Studio interface refuses this operation by name and states its fix. Read the board and r"
              "epair the named scenario, carrier, bound or token before retrying."),
     .input = {(void *)STUDIO_NO_HOST_INPUT, 2, 0},
     .record =
         TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"dia"
              "g/REFERENCE.md#studio.no-host\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      \"acti"
              "on\": {\n        \"argv\": [\n          \"exact\",\n          \"help\",\n          \"studio "
              "declare\"\n        ],\n        \"kind\": \"command\"\n      },\n      \"applicability\": \"n"
              "one\",\n      \"title\": \"Name a host the board's launcher carries\"\n    }\n  ],\n  \"host"
              "_fact\": null,\n  \"id\": \"studio.no-host\",\n  \"lost\": \"Nothing ran.\",\n  \"message\":"
              " \"`unavailable` runs on `absent`, which no launcher carries\",\n  \"range\": null,\n  \"rel"
              "ated\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    // catalog.rs:50
    {.id = {TEXT("studio.live-bound"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("Board live-bound refusal")},
     .layer = TEXT("studio"),
     .rule =
         TEXT("The Studio interface refuses this operation by name and states its fix. Read the board and r"
              "epair the named scenario, carrier, bound or token before retrying."),
     .input = {(void *)STUDIO_LIVE_BOUND_INPUT, 2, 0},
     .record =
         TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"dia"
              "g/REFERENCE.md#studio.live-bound\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      \"a"
              "ction\": {\n        \"argv\": [\n          \"exact\",\n          \"help\",\n          \"stud"
              "io select\"\n        ],\n        \"kind\": \"command\"\n      },\n      \"applicability\": "
              "\"none\",\n      \"title\": \"Deselect one of `list`, `detail`, then select `third`\"\n    }"
              "\n  ],\n  \"host_fact\": null,\n  \"id\": \"studio.live-bound\",\n  \"lost\": \"Nothing ran."
              "\",\n  \"message\": \"2 copies are live, the bound\",\n  \"range\": null,\n  \"related\": []"
              ",\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    // catalog.rs:51
    {.id = {TEXT("studio.not-reproduced"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("Board not-reproduced refusal")},
     .layer = TEXT("studio"),
     .rule =
         TEXT("The Studio interface refuses this operation by name and states its fix. Read the board and r"
              "epair the named scenario, carrier, bound or token before retrying."),
     .input = {(void *)STUDIO_NOT_REPRODUCED_INPUT, 2, 0},
     .record =
         TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"dia"
              "g/REFERENCE.md#studio.not-reproduced\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n     "
              " \"action\": {\n        \"argv\": [\n          \"exact\",\n          \"help\",\n          \""
              "studio select\"\n        ],\n        \"kind\": \"command\"\n      },\n      \"applicability"
              "\": \"none\",\n      \"title\": \"Open its URL and replay its prefix by hand to see where it"
              " differs\"\n    }\n  ],\n  \"host_fact\": null,\n  \"id\": \"studio.not-reproduced\",\n  \"l"
              "ost\": \"Nothing ran.\",\n  \"message\": \"`broken` did not reproduce: Press(\\\"absent\\\")"
              ": no node has test id `absent`\",\n  \"range\": null,\n  \"related\": [],\n  \"severity\": "
              "\"error\"\n}\n"),
     .repaired = {}},
    // catalog.rs:52
    {.id = {TEXT("studio.edit"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("Board edit refusal")},
     .layer = TEXT("studio"),
     .rule =
         TEXT("The Studio interface refuses this operation by name and states its fix. Read the board and r"
              "epair the named scenario, carrier, bound or token before retrying."),
     .input = {(void *)STUDIO_EDIT_INPUT, 2, 0},
     .record =
         TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"dia"
              "g/REFERENCE.md#studio.edit\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      \"action"
              "\": {\n        \"argv\": [\n          \"exact\",\n          \"help\",\n          \"studio ed"
              "it\"\n        ],\n        \"kind\": \"command\"\n      },\n      \"applicability\": \"none\""
              ",\n      \"title\": \"Name a token the design declares, with a value of its kind\"\n    }\n "
              " ],\n  \"host_fact\": null,\n  \"id\": \"studio.edit\",\n  \"lost\": \"Nothing ran.\",\n  \""
              "message\": \"Design([Diagnostic { id: \\\"forma-edit\\\", message: \\\"no token or dial `abs"
              "ent`; use its declared name\\\", line: 1, col: 1 }])\",\n  \"range\": null,\n  \"related\": "
              "[],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    // catalog.rs:53
    {.id = {TEXT("forma.inherit-computed"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("An inherited dial supplies no value to compute with")},
     .layer = TEXT("forma"),
     .rule =
         TEXT("An inherited dial leaves presentation unsaid. An expression cannot compute with a platform-o"
              "wned value: author the dial, or use it directly."),
     .input = {(void *)FORMA_INHERIT_COMPUTED_INPUT, 1, 0},
     .record =
         TEXT("{\n  \"id\": \"forma.inherit-computed\",\n  \"class\": \"finding\",\n  \"severity\": \"error"
              "\",\n  \"message\": \"`accent` inherits the platform's value, which cannot be computed from:"
              " author the dial, or use it directly\",\n  \"range\": {\n    \"file\": \"app.forma\",\n    "
              "\"start\": 66,\n    \"end\": 99,\n    \"line\": 7,\n    \"column\": 11\n  },\n  \"lost\": \""
              "No plan is emitted.\",\n  \"expected\": \"An authored literal dial value or a direct token r"
              "ead.\",\n  \"actual\": \"An expression computes from an inherited dial.\",\n  \"related\": ["
              "],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Author the dial, or us"
              "e it directly\",\n      \"applicability\": \"none\",\n      \"action\": {\n        \"kind\":"
              " \"command\",\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n          "
              "\"forma.inherit-computed\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#"
              "forma.inherit-computed\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:54
    {.id = {TEXT("lower-field-invisible"), DIAG_CLASS_FINDING, SEVERITY_WARNING,
            TEXT("A text field shows nothing on iOS")},
     .layer = TEXT("lower"),
     .rule =
         TEXT("UIKit draws no border, background or label for a plain text field, so one that\nstarts empty"
              " with no `placeholder` leaves a blank space on the screen. The\nother hosts draw a box for i"
              "t. A check for iOS warns when the field has no\nbackground, border or shadow of its own and "
              "nothing around it shows one. A\ngrouped list, a card or a bar counts. A page background does"
              " not. Add a\n`placeholder` or draw the field's box."),
     .input = {(void *)LOWER_FIELD_INVISIBLE_INPUT, 3, 0},
     .record =
         TEXT("{\n  \"id\": \"lower-field-invisible\",\n  \"class\": \"finding\",\n  \"severity\": \"warnin"
              "g\",\n  \"message\": \"on iOS, nothing shows where the `input` \\\"Name\\\" is until it has "
              "focus or text: UIKit draws no border, background or label for a plain text field. Add `place"
              "holder=\\\"Name\\\"`, or draw its box with a background, border or shadow\",\n  \"range\": {"
              "\n    \"file\": \"app.contract\",\n    \"start\": 177,\n    \"end\": 182,\n    \"line\": 8,"
              "\n    \"column\": 7\n  },\n  \"lost\": null,\n  \"expected\": null,\n  \"actual\": null,\n  "
              "\"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Explain "
              "`lower-field-invisible`\",\n      \"applicability\": \"none\",\n      \"action\": {\n       "
              " \"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n"
              "          \"lower-field-invisible\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFE"
              "RENCE.md#lower-field-invisible\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:55
    {.id = {TEXT("lower-termination-bound"), DIAG_CLASS_FINDING, SEVERITY_WARNING,
            TEXT("An evaluation may exceed the list-step limit")},
     .layer = TEXT("lower"),
     .rule =
         TEXT("An action, derive or render evaluation with work that may exceed 65,536 list\nsteps gets a w"
              "arning. Past that limit iOS, macOS, Android, Linux and Windows\nrefuse the update, and the p"
              "age keeps what it showed. A published web page\nusually only gets slow. A development page o"
              "n the web stops at the same limit.\nA check gives one warning for each input whose size has "
              "no established bound,\nwith the places it reaches and, where the plan shows it, about how ma"
              "ny rows\nit takes. Where every list has a maximum, one warning gives the worst place\nand it"
              "s list steps, then the other places. It names a derive that is charged\nagain for each item "
              "of a list, or again at each reading in one expression:\npass its value as an argument of a `"
              "fn`, so that it is charged once. Other\nwarnings name the analysis limit that prevented a bo"
              "und. Apply the named caps\ntogether when an evaluation combines several kinds of work. The p"
              "lan is still\nemitted."),
     .input = {(void *)LOWER_TERMINATION_BOUND_INPUT, 2, 0},
     .record =
         TEXT("{\n  \"id\": \"lower-termination-bound\",\n  \"severity\": \"warning\",\n  \"class\": \"find"
              "ing\",\n  \"message\": \"On iOS, macOS, Android, Linux and Windows an action can stop and un"
              "do its changes at about 180 rows of `size`; a published web page only gets slow. The reply t"
              "o `size`: nothing limits the resulting rows or list steps at app.contract:11:3 action `compu"
              "te`. Cap a range count with `range(min(count, 1))`. Cap each list before iterating, for exam"
              "ple `items.slice(0, 100)`.\",\n  \"range\": {\n    \"file\": \"app.contract\",\n    \"start"
              "\": 194,\n    \"end\": 200,\n    \"line\": 11,\n    \"column\": 3\n  },\n  \"lost\": \"The c"
              "ompiler cannot establish a bound on this evaluation.\",\n  \"expected\": \"At most 65,536 li"
              "st steps in one evaluation.\",\n  \"actual\": \"The number of steps depends on the length of"
              " the reply to size.\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n "
              "     \"title\": \"Apply the caps named for this evaluation\",\n      \"applicability\": \"no"
              "ne\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          "
              "\"exact\",\n          \"explain\",\n          \"lower-termination-bound\"\n        ]\n      "
              "}\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#lower-termination-bound\",\n  \"consequences"
              "\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:56
    {.id = {TEXT("dev.no-app"), DIAG_CLASS_USAGE, SEVERITY_ERROR,
            TEXT("No app.contract in the current directory")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("`exact dev` serves the app in the current directory, which must hold\n`app.contract`. Change"
              " to an app directory before starting it."),
     .input = {(void *)DEV_NO_APP_INPUT, 1, 0},
     .record =
         TEXT("{\n  \"id\": \"dev.no-app\",\n  \"class\": \"usage\",\n  \"severity\": \"error\",\n  \"messa"
              "ge\": \"no `app.contract` in the current directory\",\n  \"range\": null,\n  \"lost\": \"The"
              " development launcher did not start.\",\n  \"expected\": \"a directory containing `app.contr"
              "act`\",\n  \"actual\": null,\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n  "
              "  {\n      \"title\": \"See `exact dev` usage\",\n      \"applicability\": \"none\",\n      "
              "\"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n  "
              "        \"help\",\n          \"dev\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REF"
              "ERENCE.md#dev.no-app\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:57
    {.id = {TEXT("dev.refused"), DIAG_CLASS_ENVIRONMENT, SEVERITY_ERROR,
            TEXT("`exact dev` could not build or launch the app")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("`exact dev` could not bind its local port, build the app, resolve an eligible\nsimulator, or"
              " launch the requested host. Read the message and fix, then retry."),
     .input = {(void *)DEV_REFUSED_INPUT, 3, 0},
     .record =
         TEXT("{\n  \"id\": \"dev.refused\",\n  \"class\": \"environment\",\n  \"severity\": \"error\",\n  "
              "\"message\": \"`--pick` requires an interactive terminal (cannot be used with `--once`, `--j"
              "son`, `--no-interactive`, or non-TTY stdio)\",\n  \"range\": null,\n  \"lost\": \"The develo"
              "pment launcher did not complete.\",\n  \"expected\": \"--sim <udid|name>\",\n  \"actual\": n"
              "ull,\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \""
              "See `exact dev` options\",\n      \"applicability\": \"none\",\n      \"action\": {\n       "
              " \"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n          \"help\",\n   "
              "       \"dev\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#dev.refused"
              "\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:58
    {.id = {TEXT("check.finding"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("Contract compiler check reported an error")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("`exact check` runs the full multi-file Contract compiler (`parse`, `types`,\n`analyze`, `ass"
              "ert`, `lower`) and reports every error with its authored range\nand structured fixes. Explai"
              "n the compiler id in brackets, such as\n`[type-unknown-name]`, with `exact explain type-unkn"
              "own-name`.\nMachine-applicable edits apply directly with\n`exact check app.contract --json |"
              " exact fix -`."),
     .input = {(void *)CHECK_FINDING_INPUT, 3, 0},
     .record =
         TEXT("{\n  \"id\": \"check.finding\",\n  \"class\": \"finding\",\n  \"severity\": \"error\",\n  \""
              "message\": \"[lower-unknown-attr] `button` has no attribute `onClick`; `onClick` is `press` "
              "here: a handler is named for its event\",\n  \"range\": {\n    \"file\": \"app.contract\",\n"
              "    \"start\": 78,\n    \"end\": 85,\n    \"line\": 6,\n    \"column\": 18\n  },\n  \"lost\""
              ": null,\n  \"expected\": null,\n  \"actual\": \"[lower-unknown-attr]\",\n  \"related\": [],"
              "\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Rename `onClick` to `pre"
              "ss`\",\n      \"applicability\": \"machine-applicable\",\n      \"action\": {\n        \"kin"
              "d\": \"edit\",\n        \"files\": [\n          {\n            \"file\": \"app.contract\",\n"
              "            \"revision\": \"sha256:6bc2b327d25e9aeed465fd4313255ba0518c1435690bef994cb963d19"
              "d4446aa\",\n            \"replacements\": [\n              {\n                \"start\": 78,"
              "\n                \"end\": 85,\n                \"text\": \"press\"\n              }\n      "
              "      ]\n          }\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#check."
              "finding\",\n  \"consequences\": []\n}\n"),
     .repaired = {(void *)CHECK_FINDING_REPAIRED, 3, 0}},
    // catalog.rs:59
    {.id = {TEXT("check.warning"), DIAG_CLASS_FINDING, SEVERITY_WARNING,
            TEXT("Contract compiler check reported a warning")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("`exact check` reported a non-fatal compiler warning that does not block a Plan\nunless `--st"
              "rict` is set. The message preserves the compiler's\nwarning id and authored range. Explain t"
              "he warning id in brackets, such as\n`[lower-level-without-heading]`, with `exact explain low"
              "er-level-without-heading`."),
     .input = {(void *)CHECK_WARNING_INPUT, 3, 0},
     .record =
         TEXT("{\n  \"id\": \"check.warning\",\n  \"class\": \"finding\",\n  \"severity\": \"warning\",\n  "
              "\"message\": \"[lower-level-without-heading] `aria-level` on a `text` with no `role=\\\"head"
              "ing\\\"` does not make a heading: a screen reader is not told it is one on any platform, it "
              "gets no heading style, and the iOS navigation bar does not take it for the screen's title. W"
              "rite the role beside it: `text \\\"Results\\\" role=\\\"heading\\\" aria-level=2`\",\n  \"ra"
              "nge\": {\n    \"file\": \"app.contract\",\n    \"start\": 41,\n    \"end\": 51,\n    \"line"
              "\": 3,\n    \"column\": 19\n  },\n  \"lost\": null,\n  \"expected\": null,\n  \"actual\": \""
              "[lower-level-without-heading]\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": ["
              "\n    {\n      \"title\": \"Mark this element as a heading\",\n      \"applicability\": \"po"
              "ssibly-wrong\",\n      \"action\": {\n        \"kind\": \"edit\",\n        \"files\": [\n   "
              "       {\n            \"file\": \"app.contract\",\n            \"revision\": \"sha256:d6bcf1"
              "df962b37bdea2f060a2837dc943077b1f6a7dcc512d71c29ae3eff318b\",\n            \"replacements\":"
              " [\n              {\n                \"start\": 41,\n                \"end\": 41,\n         "
              "       \"text\": \"role=\\\"heading\\\", \"\n              }\n            ]\n          }\n  "
              "      ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#check.warning\",\n  \"conseque"
              "nces\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:60
    {.id = {TEXT("fmt.unformatted"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("Contract source file is not formatted")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("`exact fmt --check` found that the source differs from the formatter's output.\nRun `exact f"
              "mt` or apply the machine-applicable edit fix with `exact fix -`."),
     .input = {(void *)FMT_UNFORMATTED_INPUT, 3, 0},
     .record =
         TEXT("{\n  \"id\": \"fmt.unformatted\",\n  \"class\": \"finding\",\n  \"severity\": \"error\",\n  "
              "\"message\": \"`app.contract` is not formatted; run `exact fmt app.contract`\",\n  \"range\""
              ": {\n    \"file\": \"app.contract\",\n    \"start\": 0,\n    \"end\": 44,\n    \"line\": 1,"
              "\n    \"column\": 1\n  },\n  \"lost\": null,\n  \"expected\": null,\n  \"actual\": null,\n  "
              "\"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Format `"
              "app.contract`\",\n      \"applicability\": \"machine-applicable\",\n      \"action\": {\n   "
              "     \"kind\": \"edit\",\n        \"files\": [\n          {\n            \"file\": \"app.con"
              "tract\",\n            \"revision\": \"sha256:338fa59a5ca76a7c670a6661951ee8fbfd0f037905050bc"
              "ef72c8405bbdbb3ef\",\n            \"replacements\": [\n              {\n                \"st"
              "art\": 0,\n                \"end\": 44,\n                \"text\": \"component App:\\n  view"
              ":\\n    text(\\\"hi\\\")\\n\"\n              }\n            ]\n          }\n        ]\n     "
              " }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#fmt.unformatted\",\n  \"consequences\": []\n"
              "}\n"),
     .repaired = {(void *)FMT_UNFORMATTED_REPAIRED, 3, 0}},
    // catalog.rs:61
    {.id = {TEXT("build.release-requires-catalogue-link"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("Release iOS builds require per-app catalogue linking")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("Prebuilt iOS development hosts (`ios-dev-host`, `ios-sim-host`) serve\ndevelopment-flavor bu"
              "ilds only. Every `--release` build across all five\ndistribution profiles uses per-app dead-"
              "stripped catalogue linking on macOS\nwith Xcode. On Windows, EXACT_REMOTE_IOS_HOST affects p"
              "lanning only."),
     .input = {(void *)BUILD_RELEASE_REQUIRES_CATALOGUE_LINK_INPUT, 3, 0},
     .record =
         TEXT("{\n  \"id\": \"build.release-requires-catalogue-link\",\n  \"class\": \"finding\",\n  \"seve"
              "rity\": \"error\",\n  \"message\": \"Building an iOS release from source for this profile re"
              "quires a per-app catalogue link on macOS with Xcode.\",\n  \"range\": null,\n  \"lost\": \"N"
              "o package or symbol archive was produced.\",\n  \"expected\": null,\n  \"actual\": null,\n  "
              "\"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Inspect "
              "the build plan\",\n      \"applicability\": \"none\",\n      \"action\": {\n        \"kind\""
              ": \"command\",\n        \"argv\": [\n          \"exact\",\n          \"build\",\n          "
              "\"ios\",\n          \"--plan\",\n          \"--json\",\n          \"--release\",\n          "
              "\"--profile\",\n          \"direct\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REF"
              "ERENCE.md#build.release-requires-catalogue-link\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:62
    {.id = {TEXT("build.host-unavailable"), DIAG_CLASS_ENVIRONMENT, SEVERITY_ERROR,
            TEXT("The developer host is missing a build prerequisite")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("The host cannot build the requested target with its installed tools.\nThe finding identifies"
              " the host-matrix refusal and the prerequisite to supply.\nRun `exact setup --check --json` t"
              "o inspect `result.targets`."),
     .input = {(void *)BUILD_HOST_UNAVAILABLE_INPUT, 1, 0},
     .record =
         TEXT("{\n  \"id\": \"build.host-unavailable\",\n  \"class\": \"environment\",\n  \"severity\": \"e"
              "rror\",\n  \"message\": \"Install Android SDK Platform 36 or later and set ANDROID_HOME to t"
              "he SDK directory\",\n  \"range\": null,\n  \"lost\": null,\n  \"expected\": null,\n  \"actua"
              "l\": \"setup.missing-android-sdk\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\""
              ": [\n    {\n      \"title\": \"Check build prerequisites on this host\",\n      \"applicabil"
              "ity\": \"possibly-wrong\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"a"
              "rgv\": [\n          \"exact\",\n          \"setup\",\n          \"--check\",\n          \"--"
              "json\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#build.host-unavailab"
              "le\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:63
    {.id = {TEXT("build.signing-unavailable"), DIAG_CLASS_ENVIRONMENT, SEVERITY_ERROR,
            TEXT("Code signing is unavailable on this host")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("For iOS devices, pass `--unsigned` on macOS or Linux and sign a copy\nexternally with a prov"
              "isioning profile and the inputs in `product.json`.\nWindows builds no iOS bundle. Use a Mac "
              "with Xcode.\nFor Simulator, macOS uses `/usr/bin/codesign`. On Linux set\n`EXACT_IOS_SIGNER`"
              " to the path of `rcodesign` or install it on `PATH`."),
     .input = {(void *)BUILD_SIGNING_UNAVAILABLE_INPUT, 1, 0},
     .record =
         TEXT("{\n  \"id\": \"build.signing-unavailable\",\n  \"class\": \"environment\",\n  \"severity\": "
              "\"error\",\n  \"message\": \"Apple codesign is unavailable on `x86_64-unknown-linux-gnu`; pa"
              "ss `--unsigned` to emit an unsigned .app bundle and entitlements.plist\",\n  \"range\": null"
              ",\n  \"lost\": \"No iOS app bundle was produced.\",\n  \"expected\": null,\n  \"actual\": nu"
              "ll,\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"S"
              "tamp an unsigned development .app bundle\",\n      \"applicability\": \"possibly-wrong\",\n "
              "     \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact\""
              ",\n          \"build\",\n          \"ios\",\n          \"--unsigned\"\n        ]\n      }\n "
              "   }\n  ],\n  \"doc\": \"diag/REFERENCE.md#build.signing-unavailable\",\n  \"consequences\":"
              " []\n}\n"),
     .repaired = {}},
    // catalog.rs:64
    {.id = {TEXT("build.stamp-refused"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("The app cannot be stamped onto the prebuilt iOS development host")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("Prebuilt development-host stamping refused the app because it requires a\nper-app native iOS"
              " binary, failed Contract/ABI admission, or lacked a valid\nhost pack. Run `exact build ios -"
              "-plan --json` to inspect each blocker."),
     .input = {(void *)BUILD_STAMP_REFUSED_INPUT, 3, 0},
     .record =
         TEXT("{\n  \"id\": \"build.stamp-refused\",\n  \"class\": \"finding\",\n  \"severity\": \"error\","
              "\n  \"message\": \"app is not stampable onto prebuilt iOS development host: world_unlinked: "
              "build a standalone app on macOS to link the Rust crates in `worlds`\",\n  \"range\": null,\n"
              "  \"lost\": \"No iOS development bundle was stamped.\",\n  \"expected\": null,\n  \"actual\""
              ": null,\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\":"
              " \"Inspect structured blockers with --plan --json\",\n      \"applicability\": \"none\",\n  "
              "    \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact\","
              "\n          \"build\",\n          \"ios\",\n          \"--plan\",\n          \"--json\"\n   "
              "     ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#build.stamp-refused\",\n  \"con"
              "sequences\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:65
    {.id = {TEXT("feedback.audit-incomplete"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("Feedback session has unexplained blocking receipts")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("`exact feedback audit` found one or more blocking CLI receipts or an unexamined\nlocal code "
              "diff without a linked note or explicit acknowledgement. Record a note\nwith `exact feedback "
              "note --for <id> --kind workaround --summary \"...\"` or clear\nwith `exact feedback ack --re"
              "ceipt <id> --reason \"...\"`."),
     .input = {(void *)FEEDBACK_AUDIT_INCOMPLETE_INPUT, 4, 0},
     .record =
         TEXT("{\n  \"id\": \"feedback.audit-incomplete\",\n  \"class\": \"finding\",\n  \"severity\": \"er"
              "ror\",\n  \"message\": \"1 blocking feedback receipt(s) still unexplained\",\n  \"range\": n"
              "ull,\n  \"lost\": null,\n  \"expected\": null,\n  \"actual\": null,\n  \"related\": [],\n  "
              "\"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Record a workaround note or "
              "acknowledge each receipt\",\n      \"applicability\": \"none\",\n      \"action\": {\n      "
              "  \"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n          \"feedback\","
              "\n          \"audit\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#feedb"
              "ack.audit-incomplete\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:66
    {.id = {TEXT("push.unavailable"), DIAG_CLASS_ENVIRONMENT, SEVERITY_ERROR,
            TEXT("This CLI cannot publish an OTA update")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("A local distribution check cannot confirm publication. Use `exact push --check`\nfor profile"
              " validation. Supply both --recovery and --candidate to check\npersisted-state compatibility."
              " This command never signs or uploads an update."),
     .input = {(void *)PUSH_UNAVAILABLE_INPUT, 1, 0},
     .record =
         TEXT("{\n  \"id\": \"push.unavailable\",\n  \"class\": \"environment\",\n  \"severity\": \"error\""
              ",\n  \"message\": \"This CLI cannot publish over-the-air updates. No update was uploaded.\","
              "\n  \"range\": null,\n  \"lost\": null,\n  \"expected\": null,\n  \"actual\": null,\n  \"rel"
              "ated\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Check the dis"
              "tribution profile locally without publishing\",\n      \"applicability\": \"possibly-wrong\""
              ",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exa"
              "ct\",\n          \"push\",\n          \"--check\",\n          \"--profile\",\n          \"ap"
              "p-store\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#push.unavailable"
              "\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:67
    {.id = {TEXT("push.evolution-refused"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("The candidate fails OTA persisted-state compatibility")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("The recovery generation must be able to read the candidate's state.\nThe finding identifies "
              "the incompatible surface."),
     .input = {(void *)PUSH_EVOLUTION_REFUSED_INPUT, 3, 0},
     .record =
         TEXT("{\n  \"id\": \"push.evolution-refused\",\n  \"class\": \"finding\",\n  \"severity\": \"error"
              "\",\n  \"message\": \"The candidate failed the compatibility check: RequiresStagedRecovery {"
              " surface: \\\"byte_store\\\", recovery_max_reader: 1, candidate_written: 2 }\",\n  \"range\""
              ": null,\n  \"lost\": null,\n  \"expected\": null,\n  \"actual\": null,\n  \"related\": [],\n"
              "  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Show OTA check options\","
              "\n      \"applicability\": \"none\",\n      \"action\": {\n        \"kind\": \"command\",\n "
              "       \"argv\": [\n          \"exact\",\n          \"help\",\n          \"push\"\n        ]"
              "\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#push.evolution-refused\",\n  \"conseq"
              "uences\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:68
    {.id = {TEXT("build.android-refused"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("The Android builder could not package the app")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("Check the builder's report. For an app-owned module, use libraries with\nsupported contribut"
              "ions and list only permissions the app approves in\n`app.json` under `android.permissions`."),
     .input = {(void *)BUILD_ANDROID_REFUSED_INPUT, 1, 0},
     .record =
         TEXT("{\n  \"id\": \"build.android-refused\",\n  \"class\": \"finding\",\n  \"severity\": \"error"
              "\",\n  \"message\": \"local/scan -> reader.aar!/proguard.txt: unsupported Android library co"
              "ntribution. Use a library without consumer shrinker rules.\\nlocal/scan -> reader.aar!/Andro"
              "idManifest.xml: missing approval for android.permission.CAMERA. Approve it in app.json andro"
              "id.permissions or use a library without it.\",\n  \"range\": null,\n  \"lost\": \"No new And"
              "roid APK was published.\",\n  \"expected\": null,\n  \"actual\": null,\n  \"related\": [],\n"
              "  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Retry after resolving the "
              "build errors\",\n      \"applicability\": \"none\",\n      \"action\": {\n        \"kind\": "
              "\"command\",\n        \"argv\": [\n          \"exact\",\n          \"build\",\n          \"a"
              "ndroid\",\n          \"--json\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENC"
              "E.md#build.android-refused\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:69
    {.id = {TEXT("build.entitlements-conflict"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("The Mac build cannot safely publish the entitlements plist")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("An unsigned Mac build with Sign in with Apple writes a plist beside the app\nfor external si"
              "gning. If the plist differs from its recorded digest or the\nrecord is missing or invalid, m"
              "ove the plist aside. If a directory, symlink\nor other non-regular entry occupies the digest"
              " path, also move that entry\naside. Rebuild to regenerate both files, or choose a fresh dire"
              "ctory with\n`--out`."),
     .input = {(void *)BUILD_ENTITLEMENTS_CONFLICT_INPUT, 8, 0},
     .record =
         TEXT("{\n  \"id\": \"build.entitlements-conflict\",\n  \"class\": \"finding\",\n  \"severity\": \""
              "error\",\n  \"message\": \"Exact preserved `out/Probe.entitlements.plist` because its digest"
              " record is missing. Move the plist aside and rebuild to regenerate it, or choose another `--"
              "out` directory.\",\n  \"range\": null,\n  \"lost\": null,\n  \"expected\": null,\n  \"actual"
              "\": null,\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title"
              "\": \"Rebuild after moving the conflicting entries\",\n      \"applicability\": \"none\",\n "
              "     \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact\""
              ",\n          \"build\",\n          \"macos\",\n          \"--unsigned\",\n          \"--out"
              "\",\n          \"out\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#buil"
              "d.entitlements-conflict\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:70
    {.id = {TEXT("build.producer-unavailable"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("No package producer is installed")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("A successful plan can have blockers. A build requires the requested platform packager. Run `"
              "exact build <host> --plan` with the same target and profile to inspect the prerequisites."),
     .input = {(void *)BUILD_PRODUCER_UNAVAILABLE_INPUT, 3, 0},
     .record =
         TEXT("{\n  \"id\": \"build.producer-unavailable\",\n  \"class\": \"finding\",\n  \"severity\": \"e"
              "rror\",\n  \"message\": \"Supply a Play module with --store-input and --expect.\",\n  \"rang"
              "e\": null,\n  \"lost\": \"No package or symbol archive was produced.\",\n  \"expected\": nul"
              "l,\n  \"actual\": null,\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n"
              "      \"title\": \"Inspect the build plan\",\n      \"applicability\": \"none\",\n      \"ac"
              "tion\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n      "
              "    \"build\",\n          \"android\",\n          \"--plan\",\n          \"--json\",\n      "
              "    \"--release\",\n          \"--profile\",\n          \"play\"\n        ]\n      }\n    }"
              "\n  ],\n  \"doc\": \"diag/REFERENCE.md#build.producer-unavailable\",\n  \"consequences\": []"
              "\n}\n"),
     .repaired = {}},
    // catalog.rs:71
    {.id = {TEXT("push.update-refused"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("The update comparison could not complete")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("Check the proposed manifest against a signed predecessor and a supplied bootstrap. Stage the"
              " same comparison with the signed candidate in a fresh directory."),
     .input = {(void *)PUSH_UPDATE_REFUSED_INPUT, 1, 0},
     .record =
         TEXT("{\n  \"id\": \"push.update-refused\",\n  \"class\": \"finding\",\n  \"severity\": \"error\","
              "\n  \"message\": \"Supply --bootstrap, --recovery and --candidate for --check or --stage.\","
              "\n  \"range\": null,\n  \"lost\": \"No update was staged or published.\",\n  \"expected\": n"
              "ull,\n  \"actual\": null,\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {"
              "\n      \"title\": \"Inspect the check and stage inputs\",\n      \"applicability\": \"none"
              "\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"e"
              "xact\",\n          \"help\",\n          \"push\"\n        ]\n      }\n    }\n  ],\n  \"doc\""
              ": \"diag/REFERENCE.md#push.update-refused\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    // catalog.rs:72
    {.id = {TEXT("sign.refused"), DIAG_CLASS_FINDING, SEVERITY_ERROR,
            TEXT("Offline update signing could not complete")},
     .layer = TEXT("cli"),
     .rule =
         TEXT("Use a new private directory for key generation. Sign the approved manifest with the matching"
              " release keys, bootstrap and a fresh sequence."),
     .input = {(void *)SIGN_REFUSED_INPUT, 2, 0},
     .record =
         TEXT("{\n  \"id\": \"sign.refused\",\n  \"class\": \"finding\",\n  \"severity\": \"error\",\n  \"m"
              "essage\": \"supply a fresh bootstrap without root_text or root_version\",\n  \"range\": null"
              ",\n  \"lost\": \"Nothing was published. Check the output directory before retrying.\",\n  \""
              "expected\": null,\n  \"actual\": null,\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixe"
              "s\": [\n    {\n      \"title\": \"Review the signing inputs\",\n      \"applicability\": \"n"
              "one\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          "
              "\"exact\",\n          \"help\",\n          \"keys\"\n        ]\n      }\n    }\n  ],\n  \"do"
              "c\": \"diag/REFERENCE.md#sign.refused\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
};
const struct diag_catalog_entry_list CATALOG_ENTRIES = {(void *)CATALOG_ENTRIES_1, 67, 0};
