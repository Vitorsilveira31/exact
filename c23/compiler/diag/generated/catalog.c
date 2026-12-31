// exact-diag/out/catalog.rs
#include "../diag.h"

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
    {TEXT("panic"), {(uint8_t *)"index out of bounds: the len is 0 but the index is 0\ncli/src/parse.rs:10:5\n", 75, 0}},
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
    {TEXT("records.json"), {(uint8_t *)"[\n  {\n    \"id\": \"example.rename\",\n    \"class\": \"finding\",\n    \"severity\": \"error\",\n" "    \"message\": \"`colour` should be green\",\n    \"range\": { \"file\": \"notes.txt\", \"start\":" " 9, \"end\": 13, \"line\": 1, \"column\": 10 },\n    \"lost\": null,\n    \"expected\": \"green\",\n" "    \"actual\": \"blue\",\n    \"related\": [],\n    \"host_fact\": null,\n    \"fixes\": [\n      {" "\n        \"title\": \"Make it green\",\n        \"applicability\": \"machine-applicable\",\n       " " \"action\": {\n          \"kind\": \"edit\",\n          \"files\": [\n            {\n              " "\"file\": \"notes.txt\",\n              \"revision\": \"sha256:68ecc8d2e9e01116d614b906ab97e88ef3c81" "7e6ca4c936a1b233a1b95994251\",\n              \"replacements\": [{ \"start\": 9, \"end\": 13, \"text" "\": \"green\" }]\n            }\n          ]\n        }\n      }\n    ],\n    \"doc\": \"diag/REFERE" "NCE.md#example.rename\",\n    \"consequences\": []\n  }\n]\n", 842, 0}},
};
static const struct fixture_file FIX_RECORDS_MALFORMED_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact fix records.json\n", 23, 0}},
    {TEXT("records.json"), {(uint8_t *)"[\n  {\"id\": \"example.rename\", \"class\": \"finding\"\n", 48, 0}},
};
static const struct fixture_file FIX_STALE_REVISION_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact fix records.json\n", 23, 0}},
    {TEXT("notes.txt"), {(uint8_t *)"colour = blue\n", 14, 0}},
    {TEXT("records.json"), {(uint8_t *)"[\n  {\n    \"id\": \"example.rename\",\n    \"class\": \"finding\",\n    \"severity\": \"error\",\n" "    \"message\": \"`colour` should be green\",\n    \"range\": { \"file\": \"notes.txt\", \"start\":" " 9, \"end\": 12, \"line\": 1, \"column\": 10 },\n    \"lost\": null,\n    \"expected\": \"green\",\n" "    \"actual\": \"red\",\n    \"related\": [],\n    \"host_fact\": null,\n    \"fixes\": [\n      {" "\n        \"title\": \"Make it green\",\n        \"applicability\": \"machine-applicable\",\n       " " \"action\": {\n          \"kind\": \"edit\",\n          \"files\": [\n            {\n              " "\"file\": \"notes.txt\",\n              \"revision\": \"sha256:a1ae346f2f93cb0ef7e2634d7b6e15c7733b8" "d5afd7c82223159e18be8b709bf\",\n              \"replacements\": [{ \"start\": 9, \"end\": 12, \"text" "\": \"green\" }]\n            }\n          ]\n        }\n      }\n    ],\n    \"doc\": \"diag/REFERE" "NCE.md#example.rename\",\n    \"consequences\": []\n  }\n]\n", 841, 0}},
};
static const struct fixture_file FIX_EDIT_INVALID_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact fix records.json\n", 23, 0}},
    {TEXT("notes.txt"), {(uint8_t *)"colour = blue\n", 14, 0}},
    {TEXT("records.json"), {(uint8_t *)"[\n  {\n    \"id\": \"example.rename\",\n    \"class\": \"finding\",\n    \"severity\": \"error\",\n" "    \"message\": \"`colour` should be green\",\n    \"range\": { \"file\": \"notes.txt\", \"start\":" " 9, \"end\": 13, \"line\": 1, \"column\": 10 },\n    \"lost\": null,\n    \"expected\": \"green\",\n" "    \"actual\": \"blue\",\n    \"related\": [],\n    \"host_fact\": null,\n    \"fixes\": [\n      {" "\n        \"title\": \"Make it green\",\n        \"applicability\": \"machine-applicable\",\n       " " \"action\": {\n          \"kind\": \"edit\",\n          \"files\": [\n            {\n              " "\"file\": \"notes.txt\",\n              \"revision\": \"sha256:68ecc8d2e9e01116d614b906ab97e88ef3c81" "7e6ca4c936a1b233a1b95994251\",\n              \"replacements\": [{ \"start\": 9, \"end\": 40, \"text" "\": \"green\" }]\n            }\n          ]\n        }\n      }\n    ],\n    \"doc\": \"diag/REFERE" "NCE.md#example.rename\",\n    \"consequences\": []\n  }\n]\n", 842, 0}},
};
static const struct fixture_file FIX_NOT_MACHINE_APPLICABLE_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact fix records.json\n", 23, 0}},
    {TEXT("notes.txt"), {(uint8_t *)"colour = blue\n", 14, 0}},
    {TEXT("records.json"), {(uint8_t *)"[\n  {\n    \"id\": \"example.rename\",\n    \"class\": \"finding\",\n    \"severity\": \"error\",\n" "    \"message\": \"`colour` should be green\",\n    \"range\": { \"file\": \"notes.txt\", \"start\":" " 9, \"end\": 13, \"line\": 1, \"column\": 10 },\n    \"lost\": null,\n    \"expected\": \"green\",\n" "    \"actual\": \"blue\",\n    \"related\": [],\n    \"host_fact\": null,\n    \"fixes\": [\n      {" "\n        \"title\": \"Perhaps make it green\",\n        \"applicability\": \"possibly-wrong\",\n   " "     \"action\": {\n          \"kind\": \"edit\",\n          \"files\": [\n            {\n          " "    \"file\": \"notes.txt\",\n              \"revision\": \"sha256:68ecc8d2e9e01116d614b906ab97e88ef" "3c817e6ca4c936a1b233a1b95994251\",\n              \"replacements\": [{ \"start\": 9, \"end\": 13, \"" "text\": \"green\" }]\n            }\n          ]\n        }\n      }\n    ],\n    \"doc\": \"diag/RE" "FERENCE.md#example.rename\",\n    \"consequences\": []\n  }\n]\n", 846, 0}},
};
static const struct fixture_file FIX_UNREPAIRED_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact fix records.json\n", 23, 0}},
    {TEXT("records.json"), {(uint8_t *)"[\n  {\n    \"id\": \"example.no-help\",\n    \"class\": \"finding\",\n    \"severity\": \"error\"," "\n    \"message\": \"the help was not read\",\n    \"range\": null,\n    \"lost\": null,\n    \"expe" "cted\": null,\n    \"actual\": null,\n    \"related\": [],\n    \"host_fact\": null,\n    \"fixes\":" " [\n      {\n        \"title\": \"Read the help\",\n        \"applicability\": \"machine-applicable" "\",\n        \"action\": { \"kind\": \"command\", \"argv\": [\"exact\", \"help\"] }\n      },\n     " " {\n        \"title\": \"Check the version\",\n        \"applicability\": \"machine-applicable\",\n " "       \"action\": { \"kind\": \"command\", \"argv\": [\"exact\", \"version\"] }\n      }\n    ],\n " "   \"doc\": \"diag/REFERENCE.md#example.no-help\",\n    \"consequences\": []\n  }\n]\n", 680, 0}},
};
static const struct fixture_file FIX_UNREPAIRED_REPAIRED[] = {
    {TEXT("command"), {(uint8_t *)"exact help\nexact version\n", 25, 0}},
    {TEXT("records.json"), {(uint8_t *)"[\n  {\n    \"id\": \"example.no-help\",\n    \"class\": \"finding\",\n    \"severity\": \"error\"," "\n    \"message\": \"the help was not read\",\n    \"range\": null,\n    \"lost\": null,\n    \"expe" "cted\": null,\n    \"actual\": null,\n    \"related\": [],\n    \"host_fact\": null,\n    \"fixes\":" " [\n      {\n        \"title\": \"Read the help\",\n        \"applicability\": \"machine-applicable" "\",\n        \"action\": { \"kind\": \"command\", \"argv\": [\"exact\", \"help\"] }\n      },\n     " " {\n        \"title\": \"Check the version\",\n        \"applicability\": \"machine-applicable\",\n " "       \"action\": { \"kind\": \"command\", \"argv\": [\"exact\", \"version\"] }\n      }\n    ],\n " "   \"doc\": \"diag/REFERENCE.md#example.no-help\",\n    \"consequences\": []\n  }\n]\n", 680, 0}},
};
static const struct fixture_file GOVERNS_UNGOVERNED_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact governs tools\n", 20, 0}},
    {TEXT("llp/1177-exact3.rfc.md"), {(uint8_t *)"# LLP 1177: exact3\n\n**Type:** RFC\n**Status:** Draft\n**Governs:** `src/`\n", 72, 0}},
    {TEXT("src/lib.rs"), {(uint8_t *)"//! The library (LLP 1177 \302\2472).\n", 32, 0}},
};
static const struct fixture_file GOVERNS_UNKNOWN_LLP_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact governs src\n", 18, 0}},
    {TEXT("llp/1177-exact3.rfc.md"), {(uint8_t *)"# LLP 1177: exact3\n\n**Type:** RFC\n**Status:** Draft\n**Governs:** `src/`\n", 72, 0}},
    {TEXT("src/layout.rs"), {(uint8_t *)"//! Lays out the tree as the kernel does (LLP 1001 \302\2472).\n", 57, 0}},
    {TEXT("src/lib.rs"), {(uint8_t *)"//! The library (LLP 1177 \302\2472).\n", 32, 0}},
};
static const struct fixture_file GOVERNS_MALFORMED_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact governs src\n", 18, 0}},
    {TEXT("llp/1005-the-plan.spec.md"), {(uint8_t *)"# LLP 1005: The plan\n\n**Type:** Spec\n**Status:** Draft\n**Governs:** src\n", 72, 0}},
    {TEXT("llp/1177-exact3.rfc.md"), {(uint8_t *)"# LLP 1177: exact3\n\n**Type:** RFC\n**Status:** Draft\n**Governs:** `src/`\n", 72, 0}},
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
    {TEXT("app.contract"), {(uint8_t *)"// A list over one declared source, for the session's diagnostic fixtures.\n\nroutes nav:\n  home \"" "/\"\n\ntype Item = {\n  id: number,\n  name: string,\n}\n\nsource items() -> Item[]:\n  url \"https:" "//fixture.example/items\"\n\ncomponent Home:\n  state greeting = \"hi\"\n  resource list = items() a" "s shape Item[] else empty()\n  view:\n    column testId=\"list\":\n      text greeting testId=\"gree" "ting\"\n      for i in list key=i.id:\n        text i.name testId=`item-${i.id}`\n", 451, 0}},
    {TEXT("command"), {(uint8_t *)"exact show list\n", 16, 0}},
};
static const struct fixture_file SESSION_NO_TARGET_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"// A list over one declared source, for the session's diagnostic fixtures.\n\nroutes nav:\n  home \"" "/\"\n\ntype Item = {\n  id: number,\n  name: string,\n}\n\nsource items() -> Item[]:\n  url \"https:" "//fixture.example/items\"\n\ncomponent Home:\n  state greeting = \"hi\"\n  resource list = items() a" "s shape Item[] else empty()\n  view:\n    column testId=\"list\":\n      text greeting testId=\"gree" "ting\"\n      for i in list key=i.id:\n        text i.name testId=`item-${i.id}`\n", 451, 0}},
    {TEXT("command"), {(uint8_t *)"exact open /\nexact press nowhere\n", 33, 0}},
};
static const struct fixture_file SESSION_NO_SELECTION_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"component App:\n  view:\n    column padding=12 testId=\"pad\":\n      text \"Pane\"\n", 77, 0}},
    {TEXT("command"), {(uint8_t *)"exact open /\nexact set-style --property padding --value 16\n", 59, 0}},
};
static const struct fixture_file SESSION_EXPECTATION_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"component App:\n  view:\n    column padding=12 testId=\"pad\":\n      text \"Pane\"\n", 77, 0}},
    {TEXT("command"), {(uint8_t *)"exact open /\nexact set-style pad --property padding --value 16 --expect 11\n", 75, 0}},
};
static const struct fixture_file SESSION_NOTHING_TO_UNDO_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"component App:\n  view:\n    column padding=12 testId=\"pad\":\n      text \"Pane\"\n", 77, 0}},
    {TEXT("command"), {(uint8_t *)"exact open /\nexact undo web\n", 28, 0}},
};
static const struct fixture_file SESSION_SOURCE_MOVED_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"component App:\n  view:\n    column padding=12 testId=\"pad\":\n      text \"Pane\"\n", 77, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\n  \"name\": \"Spacing\",\n  \"app\": { \"id\": \"dev.exact.spacing\", \"name\": \"Spacing\" }\n}" "\n", 83, 0}},
    {TEXT("command"), {(uint8_t *)"exact open web /\nexact set-style web pad --property padding --value 16\ncp moved.contract app.contr" "act\nexact undo web\n", 117, 0}},
    {TEXT("moved.contract"), {(uint8_t *)"component App:\n  view:\n    column padding=12 testId=\"pad\":\n      text \"Saved pane\"\n", 83, 0}},
};
static const struct fixture_file SESSION_REFUSED_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"// A list over one declared source, for the session's diagnostic fixtures.\n\nroutes nav:\n  home \"" "/\"\n\ntype Item = {\n  id: number,\n  name: string,\n}\n\nsource items() -> Item[]:\n  url \"https:" "//fixture.example/items\"\n\ncomponent Home:\n  state greeting = \"hi\"\n  resource list = items() a" "s shape Item[] else empty()\n  view:\n    column testId=\"list\":\n      text greeting testId=\"gree" "ting\"\n      for i in list key=i.id:\n        text i.name testId=`item-${i.id}`\n", 451, 0}},
    {TEXT("command"), {(uint8_t *)"exact open /nowhere\n", 20, 0}},
};
static const struct fixture_file SESSION_STALE_GENERATION_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"type Item = {\n  title: string,\n}\nsource load() -> Item:\n  url \"https://fixture.example/item\"\n" "component App:\n  resource item = load() as shape Item else empty()\n  view:\n    text item.title te" "stId=\"item\"\n", 202, 0}},
    {TEXT("command"), {(uint8_t *)"exact open /\n# After answer selects the capability, the fixture restores the checkpoint\n# before o" "pen, then opens / again to reissue ticket 1 before delivery.\nexact answer 1 --failed delayed\n", 191, 0}},
};
static const struct fixture_file SESSION_STALE_GENERATION_REPAIRED[] = {
    {TEXT("app.contract"), {(uint8_t *)"type Item = {\n  title: string,\n}\nsource load() -> Item:\n  url \"https://fixture.example/item\"\n" "component App:\n  resource item = load() as shape Item else empty()\n  view:\n    text item.title te" "stId=\"item\"\n", 202, 0}},
    {TEXT("command"), {(uint8_t *)"exact requests\n", 15, 0}},
};
static const struct fixture_file SESSION_CONFLICTING_ARGUMENTS_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"// A list over one declared source, for the session's diagnostic fixtures.\n\nroutes nav:\n  home \"" "/\"\n\ntype Item = {\n  id: number,\n  name: string,\n}\n\nsource items() -> Item[]:\n  url \"https:" "//fixture.example/items\"\n\ncomponent Home:\n  state greeting = \"hi\"\n  resource list = items() a" "s shape Item[] else empty()\n  view:\n    column testId=\"list\":\n      text greeting testId=\"gree" "ting\"\n      for i in list key=i.id:\n        text i.name testId=`item-${i.id}`\n", 451, 0}},
    {TEXT("command"), {(uint8_t *)"exact answer 1 --body items.json --failed offline\n", 50, 0}},
    {TEXT("items.json"), {(uint8_t *)"[{\"id\":1,\"name\":\"Pears\"}]\n", 26, 0}},
};
static const struct fixture_file SESSION_WAIT_MISSED_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"// A list over one declared source, for the session's diagnostic fixtures.\n\nroutes nav:\n  home \"" "/\"\n\ntype Item = {\n  id: number,\n  name: string,\n}\n\nsource items() -> Item[]:\n  url \"https:" "//fixture.example/items\"\n\ncomponent Home:\n  state greeting = \"hi\"\n  resource list = items() a" "s shape Item[] else empty()\n  view:\n    column testId=\"list\":\n      text greeting testId=\"gree" "ting\"\n      for i in list key=i.id:\n        text i.name testId=`item-${i.id}`\n", 451, 0}},
    {TEXT("command"), {(uint8_t *)"exact open /\nexact wait list --shows Apples --within 10\n", 56, 0}},
};
static const struct fixture_file SESSION_UNKNOWN_CHECKPOINT_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"// A list over one declared source, for the session's diagnostic fixtures.\n\nroutes nav:\n  home \"" "/\"\n\ntype Item = {\n  id: number,\n  name: string,\n}\n\nsource items() -> Item[]:\n  url \"https:" "//fixture.example/items\"\n\ncomponent Home:\n  state greeting = \"hi\"\n  resource list = items() a" "s shape Item[] else empty()\n  view:\n    column testId=\"list\":\n      text greeting testId=\"gree" "ting\"\n      for i in list key=i.id:\n        text i.name testId=`item-${i.id}`\n", 451, 0}},
    {TEXT("command"), {(uint8_t *)"exact open /\nexact reopen 7.0000000000000000\n", 45, 0}},
};
static const struct fixture_file SESSION_NOT_REPRODUCED_INPUT[] = {
    {TEXT("app-later.contract"), {(uint8_t *)"// A list over one declared source, for the session's diagnostic fixtures.\n\nroutes nav:\n  home \"" "/\"\n\ntype Item = {\n  id: number,\n  name: string,\n}\n\nsource items() -> Item[]:\n  url \"https:" "//fixture.example/items\"\n\ncomponent Home:\n  state greeting = \"hello\"\n  resource list = items(" ") as shape Item[] else empty()\n  view:\n    column testId=\"list\":\n      text greeting testId=\"g" "reeting\"\n      for i in list key=i.id:\n        text i.name testId=`item-${i.id}`\n", 454, 0}},
    {TEXT("app.contract"), {(uint8_t *)"// A list over one declared source, for the session's diagnostic fixtures.\n\nroutes nav:\n  home \"" "/\"\n\ntype Item = {\n  id: number,\n  name: string,\n}\n\nsource items() -> Item[]:\n  url \"https:" "//fixture.example/items\"\n\ncomponent Home:\n  state greeting = \"hi\"\n  resource list = items() a" "s shape Item[] else empty()\n  view:\n    column testId=\"list\":\n      text greeting testId=\"gree" "ting\"\n      for i in list key=i.id:\n        text i.name testId=`item-${i.id}`\n", 451, 0}},
    {TEXT("command"), {(uint8_t *)"exact open /\ncp app-later.contract app.contract\nexact reopen 1.28d22cfba3fbec81\n", 80, 0}},
};
static const struct fixture_file SESSION_WHY_UNANSWERED_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"// A list over one declared source, for the session's diagnostic fixtures.\n\nroutes nav:\n  home \"" "/\"\n\ntype Item = {\n  id: number,\n  name: string,\n}\n\nsource items() -> Item[]:\n  url \"https:" "//fixture.example/items\"\n\ncomponent Home:\n  state greeting = \"hi\"\n  resource list = items() a" "s shape Item[] else empty()\n  view:\n    column testId=\"list\":\n      text greeting testId=\"gree" "ting\"\n      for i in list key=i.id:\n        text i.name testId=`item-${i.id}`\n", 451, 0}},
    {TEXT("command"), {(uint8_t *)"exact open /\nexact why nothing-declares-this\n", 45, 0}},
};
static const struct fixture_file VERIFY_FALSE_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"// A control whose name empties at run time: pressing it clears its own label.\nroutes nav:\n  home " "\"/\"\n\ncomponent Unnamed:\n  state label = \"Clear\"\n  action clear:\n    label = \"\"\n  view:\n" "    column:\n      button press=clear testId=\"clear\":\n        text label\n", 257, 0}},
    {TEXT("command"), {(uint8_t *)"exact verify\n", 13, 0}},
};
static const struct fixture_file VERIFY_INCOMPLETE_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"// Unbounded list iteration keeps the termination claim open (`unknown`).\nroutes nav:\n  home \"/\"" "\n\ncomponent OpenObligation:\n  state items = [1, 2]\n  state ticks = 0\n  action tick:\n    ticks " "= ticks + 1\n  task poll when items.map(n => n).length > 0:\n    every(1000, tick)\n  view:\n    tex" "t ticks.toString()\n", 305, 0}},
    {TEXT("command"), {(uint8_t *)"exact verify --depth 0\n", 23, 0}},
};
static const struct fixture_file ANALYZE_READ_AFTER_ASSIGN_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"component App:\n  state count = 0\n  state label = \"\"\n  action go:\n    count = count + 1\n    la" "bel = `n=${count}`\n  view:\n    text label\n", 135, 0}},
};
static const struct fixture_file LOWER_CONTROL_UNNAMED_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"component App:\n  state email = \"\"\n  view:\n    column:\n      text \"Email\"\n      input value=" "email\n", 97, 0}},
};
static const struct fixture_file LOWER_CONTROL_IMAGE_UNNAMED_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"component App:\n  state count = 0\n  action add:\n    count = count + 1\n  view:\n    row:\n      te" "xt `${count}`\n      button press=add:\n        image \"symbol:add\"\n", 159, 0}},
};
static const struct fixture_file LOWER_PRESS_NOT_CONTROL_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"component App:\n  state count = 0\n  action add:\n    count = count + 1\n  view:\n    column press=a" "dd:\n      text \"Add one\"\n      text `${count}`\n", 142, 0}},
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
    {TEXT("app.forma"), {(uint8_t *)"forma inherited\n\ndials\n  accent: color = inherit\n\ntheme\n  paint = color-mix(in srgb, accent, w" "hite)\n", 100, 0}},
};
static const struct fixture_file LOWER_FIELD_INVISIBLE_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"component App:\n  state name = \"\"\n  action typeName(value: string):\n    name = value\n  view:\n " "   column gap=12 padding=16:\n      text \"Sign in\" role=\"heading\" aria-level=1\n      input valu" "e=name input=typeName aria-label=\"Name\"\n", 227, 0}},
    {TEXT("command"), {(uint8_t *)"exact check ios --strict app.contract\n", 38, 0}},
};
static const struct fixture_file LOWER_TERMINATION_BOUND_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"type Entry = {\n  id: number,\n}\n\nsource count() -> Entry[]:\n  url \"https://bounds.example/entri" "es\"\n\ncomponent Bounds:\n  resource size = count() as shape Entry[] else empty()\n  state result =" " 0\n  action compute:\n    result = range(size.length).map(x => range(size.length).map(y => x + y).l" "ength).length\n  view:\n    column:\n      text `${result}` testId=\"result\"\n      button press=co" "mpute testId=\"compute\":\n        text \"Compute\"\n", 428, 0}},
};
static const struct fixture_file DEV_NO_APP_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact dev --once\n", 17, 0}},
};
static const struct fixture_file DEV_REFUSED_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"component Example:\n  view:\n    text \"Hello\"\n", 44, 0}},
    {TEXT("command"), {(uint8_t *)"exact dev ios --pick --once\n", 28, 0}},
};
static const struct fixture_file CHECK_FINDING_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"component App:\n  state n = 0\n  action tap:\n    n = 1\n  view:\n    button(\"Go\", onClick=tap)\n", 91, 0}},
    {TEXT("command"), {(uint8_t *)"exact check app.contract\nexact build ios --release --plan\nexact release ios\n", 76, 0}},
};
static const struct fixture_file CHECK_FINDING_REPAIRED[] = {
    {TEXT("app.contract"), {(uint8_t *)"component App:\n  state n = 0\n  action tap:\n    n = 1\n  view:\n    button(\"Go\", press=tap)\n", 89, 0}},
    {TEXT("command"), {(uint8_t *)"exact check app.contract\nexact build ios --release --plan\nexact release ios\n", 76, 0}},
};
static const struct fixture_file CHECK_WARNING_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"component App:\n  view:\n    text(\"Title\", aria-level=2)\n", 55, 0}},
    {TEXT("command"), {(uint8_t *)"exact check --strict app.contract\nexact build ios --release --plan --strict\n", 76, 0}},
};
static const struct fixture_file FMT_UNFORMATTED_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"component App:\n    view:\n        text(\"hi\")\n", 44, 0}},
    {TEXT("command"), {(uint8_t *)"exact fmt --check app.contract\n", 31, 0}},
};
static const struct fixture_file FMT_UNFORMATTED_REPAIRED[] = {
    {TEXT("app.contract"), {(uint8_t *)"component App:\n  view:\n    text(\"hi\")\n", 38, 0}},
    {TEXT("command"), {(uint8_t *)"exact fmt --check app.contract\n", 31, 0}},
};
static const struct fixture_file BUILD_RELEASE_REQUIRES_CATALOGUE_LINK_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"component Hello:\n  view:\n    text \"Hello\"\n", 42, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"name\":\"Hello\",\"app\":{\"id\":\"com.exact.hello\",\"name\":\"Hello\"}}\n", 63, 0}},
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
    {TEXT("app.json"), {(uint8_t *)"{\"name\":\"Hello\",\"app\":{\"id\":\"com.exact.hello\",\"name\":\"Hello\"},\"worlds\":{\"w\":\"exac" "t-world\"}}\n", 92, 0}},
    {TEXT("command"), {(uint8_t *)"exact build ios --unsigned\n", 27, 0}},
};
static const struct fixture_file FEEDBACK_AUDIT_INCOMPLETE_INPUT[] = {
    {TEXT(".exact3/feedback/active-session"), {(uint8_t *)"fix-1\n", 6, 0}},
    {TEXT(".exact3/feedback/sessions/fix-1/meta.json"), {(uint8_t *)"{\"sessionId\":\"fix-1\",\"startedAt\":\"2026-12-10T00:00:00Z\",\"startedEpoch\":0,\"lastActivityEpo" "ch\":0,\"sealed\":false}\n", 111, 0}},
    {TEXT(".exact3/feedback/sessions/fix-1/telemetry.jsonl"), {(uint8_t *)"{\"id\":\"r-001\",\"ts\":\"2026-12-10T00:00:01Z\",\"epoch\":1,\"source\":\"cli\",\"component\":\"exa" "ct3\",\"verb\":\"check\",\"target\":null,\"exit\":1,\"ms\":42,\"errorCodes\":[\"CHECK_FINDING\"]}\n", 166, 0}},
    {TEXT("command"), {(uint8_t *)"exact feedback audit\n", 21, 0}},
};
static const struct fixture_file PUSH_UNAVAILABLE_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact push\n", 11, 0}},
};
static const struct fixture_file PUSH_EVOLUTION_REFUSED_INPUT[] = {
    {TEXT("candidate.json"), {(uint8_t *)"{\"collections\":{},\"byte_store\":{\"min_reader_version\":1,\"written_version\":2},\"game_save\":nu" "ll}\n", 94, 0}},
    {TEXT("command"), {(uint8_t *)"exact push --check --recovery recovery.json --candidate candidate.json\n", 71, 0}},
    {TEXT("recovery.json"), {(uint8_t *)"{\"collections\":{},\"byte_store\":{\"min_reader_version\":1,\"written_version\":1},\"game_save\":nu" "ll}\n", 94, 0}},
};
static const struct fixture_file BUILD_ANDROID_REFUSED_INPUT[] = {
    {TEXT("android-stderr"), {(uint8_t *)"exact-android-tool: local/scan -> reader.aar!/proguard.txt: unsupported Android library contribution" ". Use a library without consumer shrinker rules.\nlocal/scan -> reader.aar!/AndroidManifest.xml: mis" "sing approval for android.permission.CAMERA. Approve it in app.json android.permissions or use a lib" "rary without it.\n", 316, 0}},
};
static const struct fixture_file BUILD_ENTITLEMENTS_CONFLICT_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"use read from \"local/probe\"\ncomponent App:\n  mutation answer as shape string\n  action start:\n " "   send answer = read()\n  view:\n    button \"Read\" press=start\n", 156, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"app\":{\"id\":\"test.probe\",\"name\":\"Probe\"},\"packages\":[\"local/probe\"],\"grants\":[\"sig" "nin.apple\"]}\n", 96, 0}},
    {TEXT("command"), {(uint8_t *)"exact build macos --unsigned --out out\n", 39, 0}},
    {TEXT("modules/probe/macos/Probe.swift"), {(uint8_t *)"import ExactAppModules\nimport ExactModules\n\nfinal class ProbeModule: ExactModule {\n  func read(c" "ontext: CallContext, args: LocalProbe_ReadArgs) async throws -> String {\n    \"Probe\"\n  }\n}\n", 187, 0}},
    {TEXT("modules/probe/module.contract"), {(uint8_t *)"module:\n  requires signin.apple\n  async read() -> string\n", 57, 0}},
    {TEXT("out/Probe.entitlements.plist"), {(uint8_t *)"<plist version=\"1.0\"><dict><key>com.apple.security.app-sandbox</key><true/></dict></plist>\n", 91, 0}},
};
static const struct fixture_file BUILD_PRODUCER_UNAVAILABLE_INPUT[] = {
    {TEXT("app.contract"), {(uint8_t *)"component Hello:\n  view:\n    text \"Hello\"\n", 42, 0}},
    {TEXT("app.json"), {(uint8_t *)"{\"name\":\"Hello\",\"app\":{\"id\":\"com.exact.hello\",\"name\":\"Hello\"}}\n", 63, 0}},
    {TEXT("command"), {(uint8_t *)"exact build android --release --profile play\nexact release ios --store-input absent --expect 000000" "0000000000000000000000000000000000000000000000000000000000\n", 158, 0}},
};
static const struct fixture_file PUSH_UPDATE_REFUSED_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact push --stage\n", 19, 0}},
};
static const struct fixture_file SIGN_REFUSED_INPUT[] = {
    {TEXT("command"), {(uint8_t *)"exact keys config.json --out private\nexact sign config.json --keys private --bootstrap config.json " "--sha256 bad --sequence 1 --commit test\n", 139, 0}},
    {TEXT("config.json"), {(uint8_t *)"{\"root_version\":1}\n", 19, 0}},
};
static const struct diag_catalog_entry CATALOG_ENTRIES_1[] = {
    {.id = {TEXT("cli.missing-verb"), DIAG_CLASS_USAGE, SEVERITY_ERROR, TEXT("No verb was given")},
     .layer = TEXT("cli"),
     .rule = TEXT("Every command is `exact <verb> [host] [target]`. `exact help` lists the verbs."),
     .input = {(void *)CLI_MISSING_VERB_INPUT, 1, 0},
     .record = TEXT("{\n  \"id\": \"cli.missing-verb\",\n  \"class\": \"usage\",\n  \"severity\": \"error\",\n  \"message" "\": \"no verb was given\",\n  \"range\": {\n    \"file\": \"command\",\n    \"start\": 5,\n    \"end" "\": 5,\n    \"line\": 1,\n    \"column\": 6\n  },\n  \"lost\": \"Nothing ran.\",\n  \"expected\": \"" "`exact <verb> [host] [target]`\",\n  \"actual\": \"`exact`\",\n  \"related\": [],\n  \"host_fact\": " "null,\n  \"fixes\": [\n    {\n      \"title\": \"List the verbs\",\n      \"applicability\": \"machi" "ne-applicable\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n        " "  \"exact\",\n          \"help\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#cl" "i.missing-verb\",\n  \"consequences\": []\n}\n"),
     .repaired = {(void *)CLI_MISSING_VERB_REPAIRED, 1, 0}},
    {.id = {TEXT("cli.unknown-verb"), DIAG_CLASS_USAGE, SEVERITY_ERROR, TEXT("The verb is not in the operation table")},
     .layer = TEXT("cli"),
     .rule = TEXT("A verb is a row of the operation table; there are no others. `exact help`\nlists them. When the word" " is close to a verb, the record suggests it."),
     .input = {(void *)CLI_UNKNOWN_VERB_INPUT, 1, 0},
     .record = TEXT("{\n  \"id\": \"cli.unknown-verb\",\n  \"class\": \"usage\",\n  \"severity\": \"error\",\n  \"message" "\": \"`verison` is not a verb\",\n  \"range\": {\n    \"file\": \"command\",\n    \"start\": 6,\n   " " \"end\": 13,\n    \"line\": 1,\n    \"column\": 7\n  },\n  \"lost\": \"Nothing ran.\",\n  \"expecte" "d\": \"one of: help, version, ops, explain, fix, cache, governs, open, press, type, back, show, sele" "ct, deselect, requests, answer, wait, provenance, lookup, inspect, set-token, set-style, undo, reope" "n, style, close, record, why, scroll, clock, studio declare, studio select, studio deselect, studio " "input, studio edit, studio tick, studio show, checkpoint, leases, handles, test, verify, update, dev" ", fmt, lsp, check, setup, release, build, keys, sign, push, symbolicate, migrate, feedback, module\"" ",\n  \"actual\": \"`verison`\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n" "      \"title\": \"Did you mean `version`?\",\n      \"applicability\": \"possibly-wrong\",\n      " "\"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n          " "\"version\"\n        ]\n      }\n    },\n    {\n      \"title\": \"List the verbs\",\n      \"applic" "ability\": \"machine-applicable\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"a" "rgv\": [\n          \"exact\",\n          \"help\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"di" "ag/REFERENCE.md#cli.unknown-verb\",\n  \"consequences\": []\n}\n"),
     .repaired = {(void *)CLI_UNKNOWN_VERB_REPAIRED, 1, 0}},
    {.id = {TEXT("cli.host-unsupported"), DIAG_CLASS_USAGE, SEVERITY_ERROR, TEXT("The verb does not run on that host")},
     .layer = TEXT("cli"),
     .rule = TEXT("Each row of the operation table names the hosts its verb runs on. A verb asked\nfor another host ref" "uses by name, naming the host and the verb, rather than\ndoing nothing. A verb that names no hosts t" "akes none: a host name in the\nsecond place of its command is refused. `exact help <verb>` lists its" " hosts."),
     .input = {(void *)CLI_HOST_UNSUPPORTED_INPUT, 1, 0},
     .record = TEXT("{\n  \"id\": \"cli.host-unsupported\",\n  \"class\": \"usage\",\n  \"severity\": \"error\",\n  \"mes" "sage\": \"`version` takes no host, and `ios` is one\",\n  \"range\": {\n    \"file\": \"command\",\n" "    \"start\": 14,\n    \"end\": 17,\n    \"line\": 1,\n    \"column\": 15\n  },\n  \"lost\": \"Noth" "ing ran.\",\n  \"expected\": \"no host\",\n  \"actual\": \"`ios`\",\n  \"related\": [],\n  \"host_fa" "ct\": {\n    \"host\": \"ios\",\n    \"fact\": \"`version` takes no host\"\n  },\n  \"fixes\": [\n  " "  {\n      \"title\": \"Run it without the host\",\n      \"applicability\": \"machine-applicable\"," "\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n  " "        \"version\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#cli.host-unsupp" "orted\",\n  \"consequences\": []\n}\n"),
     .repaired = {(void *)CLI_HOST_UNSUPPORTED_REPAIRED, 1, 0}},
    {.id = {TEXT("cli.unexpected-argument"), DIAG_CLASS_USAGE, SEVERITY_ERROR, TEXT("The command has more arguments than the verb takes")},
     .layer = TEXT("cli"),
     .rule = TEXT("A verb takes at most a host and a target, as its row declares. Extra words\nare refused rather than " "ignored."),
     .input = {(void *)CLI_UNEXPECTED_ARGUMENT_INPUT, 1, 0},
     .record = TEXT("{\n  \"id\": \"cli.unexpected-argument\",\n  \"class\": \"usage\",\n  \"severity\": \"error\",\n  \"" "message\": \"`version` takes no target, but was given `now`\",\n  \"range\": {\n    \"file\": \"comm" "and\",\n    \"start\": 14,\n    \"end\": 17,\n    \"line\": 1,\n    \"column\": 15\n  },\n  \"lost\"" ": \"Nothing ran.\",\n  \"expected\": \"exact version\",\n  \"actual\": \"`now`\",\n  \"related\": []" ",\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Run it without the extra words" "\",\n      \"applicability\": \"machine-applicable\",\n      \"action\": {\n        \"kind\": \"comm" "and\",\n        \"argv\": [\n          \"exact\",\n          \"version\"\n        ]\n      }\n    }" "\n  ],\n  \"doc\": \"diag/REFERENCE.md#cli.unexpected-argument\",\n  \"consequences\": []\n}\n"),
     .repaired = {(void *)CLI_UNEXPECTED_ARGUMENT_REPAIRED, 1, 0}},
    {.id = {TEXT("cli.missing-argument"), DIAG_CLASS_USAGE, SEVERITY_ERROR, TEXT("The verb needs a host or target that was not given")},
     .layer = TEXT("cli"),
     .rule = TEXT("A verb whose row requires a target, or names hosts, needs it on the command\nline. `exact help <verb" ">` says what it takes."),
     .input = {(void *)CLI_MISSING_ARGUMENT_INPUT, 1, 0},
     .record = TEXT("{\n  \"id\": \"cli.missing-argument\",\n  \"class\": \"usage\",\n  \"severity\": \"error\",\n  \"mes" "sage\": \"`fix` needs <records>\",\n  \"range\": {\n    \"file\": \"command\",\n    \"start\": 9,\n " "   \"end\": 9,\n    \"line\": 1,\n    \"column\": 10\n  },\n  \"lost\": \"Nothing ran.\",\n  \"expec" "ted\": \"exact fix <records> [--dry-run]\",\n  \"actual\": \"`exact fix`\",\n  \"related\": [],\n  " "\"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"See what `fix` takes\",\n      \"app" "licability\": \"machine-applicable\",\n      \"action\": {\n        \"kind\": \"command\",\n        " "\"argv\": [\n          \"exact\",\n          \"help\",\n          \"fix\"\n        ]\n      }\n    }" "\n  ],\n  \"doc\": \"diag/REFERENCE.md#cli.missing-argument\",\n  \"consequences\": []\n}\n"),
     .repaired = {(void *)CLI_MISSING_ARGUMENT_REPAIRED, 1, 0}},
    {.id = {TEXT("cli.unknown-flag"), DIAG_CLASS_USAGE, SEVERITY_ERROR, TEXT("The flag is not one the verb takes")},
     .layer = TEXT("cli"),
     .rule = TEXT("A verb takes the global flags (`--json`, `--strict`, `--help`) and the flags\nits row declares. Any " "other flag is refused rather than ignored."),
     .input = {(void *)CLI_UNKNOWN_FLAG_INPUT, 1, 0},
     .record = TEXT("{\n  \"id\": \"cli.unknown-flag\",\n  \"class\": \"usage\",\n  \"severity\": \"error\",\n  \"message" "\": \"`--jsn` is not a flag of `ops`\",\n  \"range\": {\n    \"file\": \"command\",\n    \"start\": " "10,\n    \"end\": 15,\n    \"line\": 1,\n    \"column\": 11\n  },\n  \"lost\": \"Nothing ran.\",\n  " "\"expected\": \"one of: --json, --strict, --help\",\n  \"actual\": \"`--jsn`\",\n  \"related\": []," "\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Did you mean `--json`?\",\n     " " \"applicability\": \"possibly-wrong\",\n      \"action\": {\n        \"kind\": \"command\",\n      " "  \"argv\": [\n          \"exact\",\n          \"ops\",\n          \"--json\"\n        ]\n      }\n " "   },\n    {\n      \"title\": \"See what `ops` takes\",\n      \"applicability\": \"machine-applica" "ble\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact" "\",\n          \"help\",\n          \"ops\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFE" "RENCE.md#cli.unknown-flag\",\n  \"consequences\": []\n}\n"),
     .repaired = {(void *)CLI_UNKNOWN_FLAG_REPAIRED, 1, 0}},
    {.id = {TEXT("cli.internal"), DIAG_CLASS_INTERNAL, SEVERITY_ERROR, TEXT("exact failed inside itself")},
     .layer = TEXT("cli"),
     .rule = TEXT("A panic in exact is reported as this record with exit code 4, so that a crash\nreads as a crash and " "never as a verdict on your input. It is a defect in\nexact: report it with the command and the outpu" "t of `exact version --json`."),
     .input = {(void *)CLI_INTERNAL_INPUT, 1, 0},
     .record = TEXT("{\n  \"id\": \"cli.internal\",\n  \"class\": \"internal\",\n  \"severity\": \"error\",\n  \"message" "\": \"exact panicked: index out of bounds: the len is 0 but the index is 0\",\n  \"range\": null,\n " " \"lost\": \"The command did not finish.\",\n  \"expected\": null,\n  \"actual\": \"a panic at cli/s" "rc/parse.rs:10:5\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"titl" "e\": \"Report this defect with the command and this output\",\n      \"applicability\": \"none\",\n " "     \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n     " "     \"version\",\n          \"--json\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENC" "E.md#cli.internal\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("cli.argument-encoding"), DIAG_CLASS_USAGE, SEVERITY_ERROR, TEXT("An argument is not UTF-8")},
     .layer = TEXT("cli"),
     .rule = TEXT("Every word of a command is read as text. An argument that is not UTF-8, such\nas a file name in anot" "her encoding, is refused by its position, with each byte\nthat is not UTF-8 shown as U+FFFD; nothing" " runs. On Windows, an argument with\nan unpaired UTF-16 surrogate is refused the same way. Give it i" "n UTF-8, for\ninstance through a symbolic link with a UTF-8 name."),
     .input = {(void *)CLI_ARGUMENT_ENCODING_INPUT, 1, 0},
     .record = TEXT("{\n  \"id\": \"cli.argument-encoding\",\n  \"class\": \"usage\",\n  \"severity\": \"error\",\n  \"me" "ssage\": \"argument 2 is not UTF-8\",\n  \"range\": {\n    \"file\": \"command\",\n    \"start\": 14" ",\n    \"end\": 23,\n    \"line\": 1,\n    \"column\": 15\n  },\n  \"lost\": \"Nothing ran.\",\n  \"" "expected\": \"UTF-8 text\",\n  \"actual\": \"`cli.\357\277\275id`, each byte that is not UTF-8 shown" " as U+FFFD\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": " "\"Give it in UTF-8, such as through a symbolic link with a UTF-8 name\",\n      \"applicability\": " "\"none\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exa" "ct\",\n          \"help\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#cli.argum" "ent-encoding\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("cli.output-failed"), DIAG_CLASS_ENVIRONMENT, SEVERITY_ERROR, TEXT("The result could not be printed")},
     .layer = TEXT("cli"),
     .rule = TEXT("A command's result is its envelope; one that cannot be printed whole is not a\npass. When writing to" " stdout or stderr fails for any reason but a reader that\nhas gone away (`exact help | head`), the r" "ecord goes to stderr and the exit\ncode is the environment's. The command itself ran: what it change" "d, it changed."),
     .input = {(void *)CLI_OUTPUT_FAILED_INPUT, 1, 0},
     .record = TEXT("{\n  \"id\": \"cli.output-failed\",\n  \"class\": \"environment\",\n  \"severity\": \"error\",\n  \"" "message\": \"exact could not print its result on stdout\",\n  \"range\": null,\n  \"lost\": \"The re" "sult was not printed whole; the command itself ran.\",\n  \"expected\": \"stdout to accept the resul" "t\",\n  \"actual\": \"No space left on device (os error 28)\",\n  \"related\": [],\n  \"host_fact\":" " null,\n  \"fixes\": [\n    {\n      \"title\": \"Free the space, or send the output elsewhere, then" " run the command again\",\n      \"applicability\": \"none\",\n      \"action\": {\n        \"kind\"" ": \"command\",\n        \"argv\": [\n          \"exact\",\n          \"help\"\n        ]\n      }\n " "   }\n  ],\n  \"doc\": \"diag/REFERENCE.md#cli.output-failed\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("explain.unknown-id"), DIAG_CLASS_USAGE, SEVERITY_ERROR, TEXT("No diagnostic has that id")},
     .layer = TEXT("cli"),
     .rule = TEXT("`exact explain <id>` takes an id from the diagnostic table, and `exact explain`\nlists them. When th" "e word is close to an id, the record suggests it.\nIt also takes a compiler id a check finding shows" " in brackets, such as\n`exact explain type-unknown-name` for `[type-unknown-name]`."),
     .input = {(void *)EXPLAIN_UNKNOWN_ID_INPUT, 1, 0},
     .record = TEXT("{\n  \"id\": \"explain.unknown-id\",\n  \"class\": \"usage\",\n  \"severity\": \"error\",\n  \"messa" "ge\": \"no diagnostic has the id `cli.unknown-verbb`\",\n  \"range\": {\n    \"file\": \"command\"," "\n    \"start\": 14,\n    \"end\": 31,\n    \"line\": 1,\n    \"column\": 15\n  },\n  \"lost\": \"No" "thing ran.\",\n  \"expected\": \"a diagnostic id\",\n  \"actual\": \"`cli.unknown-verbb`\",\n  \"rel" "ated\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Did you mean `cli.unk" "nown-verb`?\",\n      \"applicability\": \"possibly-wrong\",\n      \"action\": {\n        \"kind\":" " \"command\",\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n          \"cli.un" "known-verb\"\n        ]\n      }\n    },\n    {\n      \"title\": \"List the ids\",\n      \"applica" "bility\": \"machine-applicable\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"ar" "gv\": [\n          \"exact\",\n          \"explain\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"" "diag/REFERENCE.md#explain.unknown-id\",\n  \"consequences\": []\n}\n"),
     .repaired = {(void *)EXPLAIN_UNKNOWN_ID_REPAIRED, 1, 0}},
    {.id = {TEXT("fix.io-failed"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("A file is not replaceable whole, or replacing it failed")},
     .layer = TEXT("cli"),
     .rule = TEXT("`exact fix` lists every edit of every record, consequences included, as one\nitem with one outcome: " "applied, would-apply, skipped or failed, with a reason\nthat names a diagnostic id. An edit that is " "not machine-applicable is skipped.\nEach file is decided on its own, all its edits or none: one that" " is not a\nregular file (a directory, FIFO, socket, device, or nothing) is skipped\nwithout being op" "ened, as is one with a second hard link (Unix only: on\nWindows the standard library does not give t" "he count, and there is no\ncheck); one whose content is not the revision its edits name is skipped a" "s\nstale; one whose edits do not fit or overlap is skipped. Otherwise the new\ncontent is written in" "to a copy of the file, which keeps its mode (and on\nmacOS its ACLs and extended attributes; the own" "er only when the process may\nset it), checked, and renamed over it: interrupted, the file is wholly" " old or\nwholly new. An I/O error fails the file and leaves it as it was. A dry run\nrehearses every" " step but the rename. The verdict is findings when any item is\nskipped or failed, or when an error " "record is left that no applied edit\nrepairs."),
     .input = {(void *)FIX_IO_FAILED_INPUT, 2, 0},
     .record = TEXT("{\n  \"id\": \"fix.io-failed\",\n  \"class\": \"finding\",\n  \"severity\": \"error\",\n  \"message" "\": \"cannot replace `notes.txt`\",\n  \"range\": null,\n  \"lost\": \"`notes.txt` was not changed." "\",\n  \"expected\": \"a regular file with one link, in a directory the process may write\",\n  \"ac" "tual\": \"there is no file at this path\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\":" " [\n    {\n      \"title\": \"Make the file replaceable, or apply the edit by hand\",\n      \"appli" "cability\": \"none\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n   " "       \"exact\",\n          \"help\",\n          \"fix\"\n        ]\n      }\n    }\n  ],\n  \"doc" "\": \"diag/REFERENCE.md#fix.io-failed\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("fix.records-malformed"), DIAG_CLASS_USAGE, SEVERITY_ERROR, TEXT("The records file cannot be read as records")},
     .layer = TEXT("cli"),
     .rule = TEXT("`exact fix` reads a result envelope (the output of any `exact <verb> --json`)\nor a JSON array of di" "agnostic records. A file it cannot read, or that is not\nrecords, refuses the run, and nothing is wr" "itten; the record points at where\nthe file stops being records."),
     .input = {(void *)FIX_RECORDS_MALFORMED_INPUT, 2, 0},
     .record = TEXT("{\n  \"id\": \"fix.records-malformed\",\n  \"class\": \"usage\",\n  \"severity\": \"error\",\n  \"me" "ssage\": \"`records.json` is not JSON: EOF while parsing an object\",\n  \"range\": {\n    \"file\":" " \"records.json\",\n    \"start\": 48,\n    \"end\": 48,\n    \"line\": 3,\n    \"column\": 1\n  }," "\n  \"lost\": \"No file was changed.\",\n  \"expected\": \"a result envelope from `exact <verb> --js" "on`, or a JSON array of diagnostic records\",\n  \"actual\": null,\n  \"related\": [],\n  \"host_fac" "t\": null,\n  \"fixes\": [\n    {\n      \"title\": \"See what `fix` reads\",\n      \"applicability" "\": \"none\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          " "\"exact\",\n          \"help\",\n          \"fix\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"di" "ag/REFERENCE.md#fix.records-malformed\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("fix.stale-revision"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("A file changed after its fix was computed")},
     .layer = TEXT("cli"),
     .rule = TEXT("Every edit names the revision (the SHA-256) of the file it was computed\nagainst, and applies only t" "o that content. A file whose content is another\nrevision, when `exact fix` reads it or just before " "it replaces it, is left as\nit is and skipped, with all its edits; other files are decided on their " "own.\nRun again the command that produced the records; when they came in an\nenvelope, the record su" "ggests it."),
     .input = {(void *)FIX_STALE_REVISION_INPUT, 3, 0},
     .record = TEXT("{\n  \"id\": \"fix.stale-revision\",\n  \"class\": \"finding\",\n  \"severity\": \"error\",\n  \"mes" "sage\": \"`notes.txt` changed after its fix was computed\",\n  \"range\": null,\n  \"lost\": \"`note" "s.txt` was not changed.\",\n  \"expected\": \"sha256:a1ae346f2f93cb0ef7e2634d7b6e15c7733b8d5afd7c822" "23159e18be8b709bf\",\n  \"actual\": \"sha256:68ecc8d2e9e01116d614b906ab97e88ef3c817e6ca4c936a1b233a1" "b95994251\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"" "Produce the records again, with the command that made them\",\n      \"applicability\": \"none\",\n " "     \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n     " "     \"help\",\n          \"fix\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#f" "ix.stale-revision\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("fix.edit-invalid"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("An edit does not fit its file")},
     .layer = TEXT("cli"),
     .rule = TEXT("A replacement must lie inside its file, on character boundaries, and must not\noverlap another repla" "cement to the same file. A file with an edit that does\nnot fit is left as it is and skipped, with a" "ll its edits; other files are\ndecided on their own."),
     .input = {(void *)FIX_EDIT_INVALID_INPUT, 3, 0},
     .record = TEXT("{\n  \"id\": \"fix.edit-invalid\",\n  \"class\": \"finding\",\n  \"severity\": \"error\",\n  \"messa" "ge\": \"the edits to `notes.txt` do not fit it\",\n  \"range\": null,\n  \"lost\": \"`notes.txt` was" " not changed.\",\n  \"expected\": \"replacements inside the file, on character boundaries, that do n" "ot overlap\",\n  \"actual\": \"9..40 is outside 0..14 or splits a character\",\n  \"related\": [],\n" "  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Correct the records, or produce th" "em again\",\n      \"applicability\": \"none\",\n      \"action\": {\n        \"kind\": \"command\"," "\n        \"argv\": [\n          \"exact\",\n          \"help\",\n          \"fix\"\n        ]\n    " "  }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#fix.edit-invalid\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("fix.not-machine-applicable"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("An edit needs a reader")},
     .layer = TEXT("cli"),
     .rule = TEXT("`exact fix` applies only machine-applicable edits. An edit that is possibly\nwrong, or a step to com" "plete, is skipped, and comes back as this record's fix\nto read and apply by hand."),
     .input = {(void *)FIX_NOT_MACHINE_APPLICABLE_INPUT, 3, 0},
     .record = TEXT("{\n  \"id\": \"fix.not-machine-applicable\",\n  \"class\": \"finding\",\n  \"severity\": \"error\"," "\n  \"message\": \"1 edit to `notes.txt` needs a reader\",\n  \"range\": null,\n  \"lost\": \"It was" " not applied.\",\n  \"expected\": \"a machine-applicable edit\",\n  \"actual\": \"possibly wrong: re" "ad it first\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": " "\"Perhaps make it green\",\n      \"applicability\": \"possibly-wrong\",\n      \"action\": {\n     " "   \"kind\": \"edit\",\n        \"files\": [\n          {\n            \"file\": \"notes.txt\",\n   " "         \"revision\": \"sha256:68ecc8d2e9e01116d614b906ab97e88ef3c817e6ca4c936a1b233a1b95994251\"," "\n            \"replacements\": [\n              {\n                \"start\": 9,\n                " "\"end\": 13,\n                \"text\": \"green\"\n              }\n            ]\n          }\n    " "    ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#fix.not-machine-applicable\",\n  \"conse" "quences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("fix.unrepaired"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("An error record has no edit to apply")},
     .layer = TEXT("cli"),
     .rule = TEXT("`exact fix` repairs a record only by applying its edits. An error record with\nnone remains, and is " "reported with the record's own fixes; its commands are\nnext commands, which `fix` does not run."),
     .input = {(void *)FIX_UNREPAIRED_INPUT, 2, 0},
     .record = TEXT("{\n  \"id\": \"fix.unrepaired\",\n  \"class\": \"finding\",\n  \"severity\": \"error\",\n  \"message" "\": \"`example.no-help` has no edit to apply, and remains\",\n  \"range\": null,\n  \"lost\": \"The " "problem it reports remains.\",\n  \"expected\": \"a machine-applicable edit\",\n  \"actual\": \"the " "help was not read\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"tit" "le\": \"Read the help\",\n      \"applicability\": \"machine-applicable\",\n      \"action\": {\n   " "     \"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n          \"help\"\n        " "]\n      }\n    },\n    {\n      \"title\": \"Check the version\",\n      \"applicability\": \"machi" "ne-applicable\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n        " "  \"exact\",\n          \"version\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md" "#fix.unrepaired\",\n  \"consequences\": []\n}\n"),
     .repaired = {(void *)FIX_UNREPAIRED_REPAIRED, 2, 0}},
    {.id = {TEXT("governs.ungoverned"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("No LLP governs the path")},
     .layer = TEXT("cli"),
     .rule = TEXT("Every path in the repository is governed by an LLP whose `**Governs:**` line\ncovers it or something" " in it (LLP 1172.025 B3). A path nothing covers meets\nno stated property and no check when it chang" "es. Add the path's top-level\ndirectory, or the file at the root, to the `**Governs:**` line of the " "LLP\nthat decides it, in the form `llp/AGENTS.md` states; where none decides it,\nthe nearest honest" " one."),
     .input = {(void *)GOVERNS_UNGOVERNED_INPUT, 3, 0},
     .record = TEXT("{\n  \"id\": \"governs.ungoverned\",\n  \"class\": \"finding\",\n  \"severity\": \"error\",\n  \"mes" "sage\": \"no LLP governs `tools`\",\n  \"range\": null,\n  \"lost\": \"A change here meets no stated" " property and no check.\",\n  \"expected\": \"a document whose `**Governs:**` line covers `tools`\"," "\n  \"actual\": \"no `**Governs:**` line covers it or anything in it\",\n  \"related\": [],\n  \"hos" "t_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Add `tools` to the `**Governs:**` line of" " the LLP that decides it\",\n      \"applicability\": \"none\",\n      \"action\": {\n        \"kind" "\": \"command\",\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n          \"gov" "erns.ungoverned\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#governs.ungoverne" "d\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("governs.unknown-llp"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("A citation names an LLP with no document")},
     .layer = TEXT("cli"),
     .rule = TEXT("Every number cited as `LLP <number>`, in code, comments, `@ref` annotations\nor another LLP, has a d" "ocument in `llp/`, in full or as a stub, so every\ncitation resolves (LLP 1177 \302\2476). Add a stu" "b for the number (its title, a\nsentence on what it names, and the status \"Stub; public text pendin" "g\") with\nits row in the map, `llp/0000-exact3.explainer.md`; or correct the citation."),
     .input = {(void *)GOVERNS_UNKNOWN_LLP_INPUT, 4, 0},
     .record = TEXT("{\n  \"id\": \"governs.unknown-llp\",\n  \"class\": \"finding\",\n  \"severity\": \"error\",\n  \"me" "ssage\": \"LLP 1001 is cited once, but the record has no document 1001\",\n  \"range\": {\n    \"fil" "e\": \"src/layout.rs\",\n    \"start\": 46,\n    \"end\": 50,\n    \"line\": 1,\n    \"column\": 47" "\n  },\n  \"lost\": null,\n  \"expected\": \"a document `llp/1001-<slug>.<type>.md`, in full or as a" " stub\",\n  \"actual\": \"no document with that number\",\n  \"related\": [],\n  \"host_fact\": null" ",\n  \"fixes\": [\n    {\n      \"title\": \"Add a stub for LLP 1001 with its row in the map, or cor" "rect the citation\",\n      \"applicability\": \"none\",\n      \"action\": {\n        \"kind\": \"c" "ommand\",\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n          \"governs.un" "known-llp\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#governs.unknown-llp\"," "\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("governs.malformed"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("A file governs reads does not hold to its form")},
     .layer = TEXT("cli"),
     .rule = TEXT("`exact governs` reads every LLP's header, the copy records in `copied/*.toml`\nand the ownership map" " `owners.toml`. A header line, property row or file that\ndoes not hold to its form is reported at i" "ts line, and what it declares is\nnot read. `llp/AGENTS.md` states the header's form: the labels, th" "e\n`**Governs:**` patterns, supersession in both documents, and the Properties\ntable with its ids, " "checks and statuses."),
     .input = {(void *)GOVERNS_MALFORMED_INPUT, 4, 0},
     .record = TEXT("{\n  \"id\": \"governs.malformed\",\n  \"class\": \"finding\",\n  \"severity\": \"error\",\n  \"mess" "age\": \"`src` is not one backticked item\",\n  \"range\": {\n    \"file\": \"llp/1005-the-plan.spec" ".md\",\n    \"start\": 55,\n    \"end\": 71,\n    \"line\": 5,\n    \"column\": 1\n  },\n  \"lost\":" " \"What this header declares is not read.\",\n  \"expected\": null,\n  \"actual\": null,\n  \"relate" "d\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Write the header in the " "form llp/AGENTS.md states\",\n      \"applicability\": \"none\",\n      \"action\": {\n        \"kin" "d\": \"command\",\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n          \"go" "verns.malformed\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#governs.malformed" "\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("governs.no-record"), DIAG_CLASS_ENVIRONMENT, SEVERITY_ERROR, TEXT("No design record answers here")},
     .layer = TEXT("cli"),
     .rule = TEXT("`exact governs` reads the record of the nearest directory, at or above the\ncurrent one, that has an" " entry named `llp`, and answers for paths inside that\ndirectory. With no such directory, with an `l" "lp/` that holds no document\n`NNNN-slug.type.md`, or for a path outside the repository, nothing runs" ". Run\nit inside the repository, on a path in it."),
     .input = {(void *)GOVERNS_NO_RECORD_INPUT, 2, 0},
     .record = TEXT("{\n  \"id\": \"governs.no-record\",\n  \"class\": \"environment\",\n  \"severity\": \"error\",\n  \"" "message\": \"`llp/` holds no design documents\",\n  \"range\": null,\n  \"lost\": \"Nothing ran.\"," "\n  \"expected\": \"a directory at or above the current one whose `llp/` holds the design record\"," "\n  \"actual\": \"no file `llp/NNNN-slug.type.md`\",\n  \"related\": [],\n  \"host_fact\": null,\n  " "\"fixes\": [\n    {\n      \"title\": \"Run it inside the repository, on a path in it\",\n      \"ap" "plicability\": \"none\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n" "          \"exact\",\n          \"explain\",\n          \"governs.no-record\"\n        ]\n      }\n " "   }\n  ],\n  \"doc\": \"diag/REFERENCE.md#governs.no-record\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("cli.argument-malformed"), DIAG_CLASS_USAGE, SEVERITY_ERROR, TEXT("A named argument's value is not of its type")},
     .layer = TEXT("cli"),
     .rule = TEXT("A row declares each named argument's type: a string, a path (a file that\nexists, read from the curr" "ent directory) or an integer. A value of another\ntype is refused before anything runs. `exact help " "<verb>` lists the types.\nA target that is a missing file, a folder or not UTF-8 text is refused the" "\nsame way."),
     .input = {(void *)CLI_ARGUMENT_MALFORMED_INPUT, 1, 0},
     .record = TEXT("{\n  \"id\": \"cli.argument-malformed\",\n  \"class\": \"usage\",\n  \"severity\": \"error\",\n  \"m" "essage\": \"`--within` takes an integer from 0 to 86400000, not `soon`\",\n  \"range\": {\n    \"fil" "e\": \"command\",\n    \"start\": 30,\n    \"end\": 43,\n    \"line\": 1,\n    \"column\": 31\n  }," "\n  \"lost\": \"Nothing ran.\",\n  \"expected\": \"an integer from 0 to 86400000\",\n  \"actual\": " "\"`--within soon`\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"tit" "le\": \"See what `wait` takes\",\n      \"applicability\": \"machine-applicable\",\n      \"action\"" ": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n          \"help\"," "\n          \"wait\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#cli.argument-m" "alformed\",\n  \"consequences\": []\n}\n"),
     .repaired = {(void *)CLI_ARGUMENT_MALFORMED_REPAIRED, 1, 0}},
    {.id = {TEXT("session.no-app"), DIAG_CLASS_USAGE, SEVERITY_ERROR, TEXT("No app the session can run")},
     .layer = TEXT("session"),
     .rule = TEXT("A session runs the app whose app.contract is in the current directory. With\nnone there, or one that" " does not compile, no session starts and no verb\nreaches one."),
     .input = {(void *)SESSION_NO_APP_INPUT, 1, 0},
     .record = TEXT("{\n  \"actual\": null,\n  \"class\": \"usage\",\n  \"consequences\": [],\n  \"doc\": \"diag/REFERENC" "E.md#session.no-app\",\n  \"expected\": \"an app directory\",\n  \"fixes\": [\n    {\n      \"action" "\": {\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n          \"session.no-app" "\"\n        ],\n        \"kind\": \"command\"\n      },\n      \"applicability\": \"none\",\n      " "\"title\": \"Read the rule for session.no-app\"\n    }\n  ],\n  \"host_fact\": null,\n  \"id\": \"se" "ssion.no-app\",\n  \"lost\": \"Nothing ran.\",\n  \"message\": \"no app.contract in the current dire" "ctory\",\n  \"range\": null,\n  \"related\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    {.id = {TEXT("session.not-running"), DIAG_CLASS_USAGE, SEVERITY_ERROR, TEXT("No session runs for this app")},
     .layer = TEXT("session"),
     .rule = TEXT("Every session verb but `open` reaches the session that `exact open` started\nfor the app in the curr" "ent directory. With none answering, nothing ran; open\na URL first."),
     .input = {(void *)SESSION_NOT_RUNNING_INPUT, 2, 0},
     .record = TEXT("{\n  \"actual\": null,\n  \"class\": \"usage\",\n  \"consequences\": [],\n  \"doc\": \"diag/REFERENC" "E.md#session.not-running\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      \"action\": {\n    " "    \"argv\": [\n          \"exact\",\n          \"open\",\n          \"/\"\n        ],\n        \"k" "ind\": \"command\"\n      },\n      \"applicability\": \"possibly-wrong\",\n      \"title\": \"Open " "the app's first URL\"\n    }\n  ],\n  \"host_fact\": null,\n  \"id\": \"session.not-running\",\n  \"" "lost\": \"Nothing ran.\",\n  \"message\": \"no session runs for this app\",\n  \"range\": null,\n  " "\"related\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    {.id = {TEXT("session.no-target"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("No node carries the test id")},
     .layer = TEXT("session"),
     .rule = TEXT("A verb that acts on a node finds the first one carrying the test id in what\nthe app shows now. When" " none does, nothing ran."),
     .input = {(void *)SESSION_NO_TARGET_INPUT, 2, 0},
     .record = TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"diag/REFERE" "NCE.md#session.no-target\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      \"action\": {\n    " "    \"argv\": [\n          \"exact\",\n          \"explain\",\n          \"session.no-target\"\n    " "    ],\n        \"kind\": \"command\"\n      },\n      \"applicability\": \"none\",\n      \"title\"" ": \"Read the rule for session.no-target\"\n    }\n  ],\n  \"host_fact\": null,\n  \"id\": \"session." "no-target\",\n  \"lost\": \"Nothing ran.\",\n  \"message\": \"no node has test id `nowhere`\",\n  \"" "range\": null,\n  \"related\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    {.id = {TEXT("session.no-selection"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("No selected node is mounted")},
     .layer = TEXT("session"),
     .rule = TEXT("A typed style edit without a test id needs a held selection that is still\nmounted. Use `exact selec" "t <host> <test id | node n | --point x,y>` and retry."),
     .input = {(void *)SESSION_NO_SELECTION_INPUT, 2, 0},
     .record = TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"diag/REFERE" "NCE.md#session.no-selection\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      \"action\": {\n " "       \"argv\": [\n          \"exact\",\n          \"select\",\n          \"<host>\",\n          \"" "<test id | node n | --point x,y>\"\n        ],\n        \"kind\": \"command\"\n      },\n      \"app" "licability\": \"none\",\n      \"title\": \"Select a mounted node\"\n    }\n  ],\n  \"host_fact\": n" "ull,\n  \"id\": \"session.no-selection\",\n  \"lost\": \"Nothing ran.\",\n  \"message\": \"No node i" "s selected. Run exact select <host> <test id | node n | --point x,y> and retry.\",\n  \"range\": nul" "l,\n  \"related\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    {.id = {TEXT("session.expectation"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("The edit differs from the expectation")},
     .layer = TEXT("session"),
     .rule = TEXT("For set-style, --expect matches the current authored literal. For undo, it\nmatches the id of the ne" "xt edit to undo. Read the current value and source\nrange in the refusal and retry."),
     .input = {(void *)SESSION_EXPECTATION_INPUT, 2, 0},
     .record = TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"diag/REFERE" "NCE.md#session.expectation\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      \"action\": {\n  " "      \"argv\": [\n          \"exact\",\n          \"explain\",\n          \"session.expectation\"\n" "        ],\n        \"kind\": \"command\"\n      },\n      \"applicability\": \"none\",\n      \"tit" "le\": \"Read the rule for session.expectation\"\n    }\n  ],\n  \"host_fact\": null,\n  \"id\": \"se" "ssion.expectation\",\n  \"lost\": \"Nothing ran.\",\n  \"message\": \"The present spelling is \\\"12" "\\\" at app.contract:42..44. Check the source and retry with its present spelling.\",\n  \"range\": " "{\n    \"column\": 20,\n    \"end\": 44,\n    \"file\": \"app.contract\",\n    \"line\": 3,\n    \"s" "tart\": 42\n  },\n  \"related\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    {.id = {TEXT("session.nothing-to-undo"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("The host has no accepted source edit to undo")},
     .layer = TEXT("session"),
     .rule = TEXT("Undo takes back the last accepted source edit still on this host's undo stack\nin the current sessio" "n."),
     .input = {(void *)SESSION_NOTHING_TO_UNDO_INPUT, 2, 0},
     .record = TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"diag/REFERE" "NCE.md#session.nothing-to-undo\",\n  \"expected\": null,\n  \"fixes\": [],\n  \"host_fact\": null,\n" "  \"id\": \"session.nothing-to-undo\",\n  \"lost\": \"Nothing ran.\",\n  \"message\": \"This session" " has no accepted source edit to undo on `web`.\",\n  \"range\": null,\n  \"related\": [],\n  \"sever" "ity\": \"error\"\n}\n"),
     .repaired = {}},
    {.id = {TEXT("session.source-moved"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("The source file changed since the edit")},
     .layer = TEXT("session"),
     .rule = TEXT("Undo checks that the edited file still has the bytes the edit left. Re-read\nor revert the named fil" "e before retrying."),
     .input = {(void *)SESSION_SOURCE_MOVED_INPUT, 4, 0},
     .record = TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"diag/REFERE" "NCE.md#session.source-moved\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      \"action\": {\n " "       \"argv\": [\n          \"exact\",\n          \"explain\",\n          \"session.source-moved\"" "\n        ],\n        \"kind\": \"command\"\n      },\n      \"applicability\": \"none\",\n      \"t" "itle\": \"Re-read the source or revert the intervening change\"\n    }\n  ],\n  \"host_fact\": null," "\n  \"id\": \"session.source-moved\",\n  \"lost\": \"Nothing ran.\",\n  \"message\": \"app.contract " "changed after host-1; re-read or revert it before undoing.\",\n  \"range\": null,\n  \"related\": []" ",\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    {.id = {TEXT("session.refused"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("The app's engine refused the operation")},
     .layer = TEXT("session"),
     .rule = TEXT("The engine answers each input, delivery and question with a verdict, and\nrefuses a URL no route mat" "ches. Anything but acceptance is reported with the\nengine's verdict and its fix; a refused input co" "mmits nothing.\n\nPlain `exact test` also reports this id when a test can run without a host\nbut `a" "pp.contract` or a file it imports does not compile. One finding gives\nthe compiler's code, message " "and source range, and the tests it blocks are\nunknown, not failed. In an app with an origin collect" "ion, an error found\nafter type checking instead fails each of those tests with `verify.false`.\nRun" " `exact check`, fix the error and run the tests again."),
     .input = {(void *)SESSION_REFUSED_INPUT, 2, 0},
     .record = TEXT("{\n  \"actual\": \"open a URL the app declares\",\n  \"class\": \"finding\",\n  \"consequences\": []" ",\n  \"doc\": \"diag/REFERENCE.md#session.refused\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n" "      \"action\": {\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n          \"" "session.refused\"\n        ],\n        \"kind\": \"command\"\n      },\n      \"applicability\": \"n" "one\",\n      \"title\": \"Read the rule for session.refused\"\n    }\n  ],\n  \"host_fact\": null," "\n  \"id\": \"session.refused\",\n  \"lost\": \"Nothing ran.\",\n  \"message\": \"the engine refused" " the URL: UnknownRoute: /nowhere\",\n  \"range\": null,\n  \"related\": [],\n  \"severity\": \"error" "\"\n}\n"),
     .repaired = {}},
    {.id = {TEXT("session.stale-generation"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("The restore abandoned this request's release")},
     .layer = TEXT("session"),
     .rule = TEXT("A host or client holding a request capability across a restore can get this\nfinding when it deliver" "s a reply for an abandoned release. A restore keeps\nreleases in its replayed prefix. `exact answer " "<ticket>` selects the current\ncapability when it runs. The CLI command alone cannot produce this re" "fusal.\n\nDiscard the old reply and use `exact requests` to find current work. A reused\nticket may " "name a new request with its own reply. `exact why <ticket>` shows\nthe restore that abandoned the ol" "d release."),
     .input = {(void *)SESSION_STALE_GENERATION_INPUT, 2, 0},
     .record = TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"diag/REFERE" "NCE.md#session.stale-generation\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      \"action\": " "{\n        \"argv\": [\n          \"exact\",\n          \"requests\"\n        ],\n        \"kind\": " "\"command\"\n      },\n      \"applicability\": \"machine-applicable\",\n      \"title\": \"Discard " "the old reply. Find a current request and answer it with its own reply.\"\n    }\n  ],\n  \"host_fac" "t\": null,\n  \"id\": \"session.stale-generation\",\n  \"lost\": \"Nothing ran.\",\n  \"message\": " "\"answering 1: the session abandoned this release by restoring a checkpoint\",\n  \"range\": null,\n" "  \"related\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {(void *)SESSION_STALE_GENERATION_REPAIRED, 2, 0}},
    {.id = {TEXT("session.conflicting-arguments"), DIAG_CLASS_USAGE, SEVERITY_ERROR, TEXT("The arguments do not make one request")},
     .layer = TEXT("session"),
     .rule = TEXT("An answer is a response (`--body`, with `--status` if not 200) or a failure\n(`--failed`), not both." " A wait waits for one condition: a node that shows a\ntext (a test id and `--shows`), a request that" " settles (`--settled`), or a\nlong-work handle."),
     .input = {(void *)SESSION_CONFLICTING_ARGUMENTS_INPUT, 3, 0},
     .record = TEXT("{\n  \"actual\": null,\n  \"class\": \"usage\",\n  \"consequences\": [],\n  \"doc\": \"diag/REFERENC" "E.md#session.conflicting-arguments\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      \"action" "\": {\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n          \"session.confli" "cting-arguments\"\n        ],\n        \"kind\": \"command\"\n      },\n      \"applicability\": \"n" "one\",\n      \"title\": \"Read the rule for session.conflicting-arguments\"\n    }\n  ],\n  \"host_" "fact\": null,\n  \"id\": \"session.conflicting-arguments\",\n  \"lost\": \"Nothing ran.\",\n  \"mess" "age\": \"give `--body` (with `--status` if not 200) or `--failed`\",\n  \"range\": null,\n  \"relate" "d\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    {.id = {TEXT("session.wait-missed"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("The wait's condition did not hold within its bound")},
     .layer = TEXT("session"),
     .rule = TEXT("The session checks a condition when the wait arrives and after each turn.\nOn a host opened with `ex" "act open ios <url> --live`, it also polls while\nthe wait is pending. A reading that finishes after " "the bound is too late,\nexcept that `--within 0` allows one reading however long it takes.\nA missed" " wait reports the last value seen. A missed handle wait reports\nthe last stage and time spent in it" ". The work keeps running."),
     .input = {(void *)SESSION_WAIT_MISSED_INPUT, 2, 0},
     .record = TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"diag/REFERE" "NCE.md#session.wait-missed\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      \"action\": {\n  " "      \"argv\": [\n          \"exact\",\n          \"explain\",\n          \"session.wait-missed\"\n" "        ],\n        \"kind\": \"command\"\n      },\n      \"applicability\": \"none\",\n      \"tit" "le\": \"Read the rule for session.wait-missed\"\n    }\n  ],\n  \"host_fact\": null,\n  \"id\": \"se" "ssion.wait-missed\",\n  \"lost\": \"Nothing ran.\",\n  \"message\": \"not within the bound; last see" "n: [\\\"hi\\\"]\",\n  \"range\": null,\n  \"related\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    {.id = {TEXT("session.unknown-checkpoint"), DIAG_CLASS_USAGE, SEVERITY_ERROR, TEXT("The checkpoint is not on this session's journal")},
     .layer = TEXT("session"),
     .rule = TEXT("A checkpoint id is `<turns>.<digest>`: the journal's first entries, and their\ndigest. Reopening a c" "heckpoint truncates the journal there, so an id from a\nlater turn no longer names one, and neither " "does an id from another session."),
     .input = {(void *)SESSION_UNKNOWN_CHECKPOINT_INPUT, 2, 0},
     .record = TEXT("{\n  \"actual\": null,\n  \"class\": \"usage\",\n  \"consequences\": [],\n  \"doc\": \"diag/REFERENC" "E.md#session.unknown-checkpoint\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      \"action\": " "{\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n          \"session.unknown-ch" "eckpoint\"\n        ],\n        \"kind\": \"command\"\n      },\n      \"applicability\": \"none\"," "\n      \"title\": \"Read the rule for session.unknown-checkpoint\"\n    }\n  ],\n  \"host_fact\": n" "ull,\n  \"id\": \"session.unknown-checkpoint\",\n  \"lost\": \"Nothing ran.\",\n  \"message\": \"no " "checkpoint 7.0000000000000000 on this session's journal\",\n  \"range\": null,\n  \"related\": [],\n" "  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    {.id = {TEXT("session.not-reproduced"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("Replaying the checkpoint gave other turn records")},
     .layer = TEXT("session"),
     .rule = TEXT("A reopen builds the app again, replays the journal to the checkpoint and\ncompares each turn record " "with the one the journal's turn left. A difference\nmeans the app or the engine changed since; the s" "ession keeps its engine and\nnames the first turn that differs."),
     .input = {(void *)SESSION_NOT_REPRODUCED_INPUT, 3, 0},
     .record = TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"diag/REFERE" "NCE.md#session.not-reproduced\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      \"action\": {" "\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n          \"session.not-reprodu" "ced\"\n        ],\n        \"kind\": \"command\"\n      },\n      \"applicability\": \"none\",\n    " "  \"title\": \"Read the rule for session.not-reproduced\"\n    }\n  ],\n  \"host_fact\": null,\n  \"" "id\": \"session.not-reproduced\",\n  \"lost\": \"Nothing ran.\",\n  \"message\": \"turn 0 replays as" " Some(Turn { index: 0, cause: Open(\\\"/\\\"), reads: [], writes: [Write { slot: \\\"nav\\\", value:" " \\\"[\\\\\\\"home\\\\\\\",[[\\\\\\\"home\\\\\\\",[[0,\\\\\\\"home\\\\\\\",\\\\\\\"/\\\\\\\",\\\\\\" "\"home\\\\\\\",[],\\\\\\\"\\\\\\\"]]]],1]\\\", source: None }, Write { slot: \\\"greeting\\\", value" ": \\\"\\\\\\\"hello\\\\\\\"\\\", source: None }], verdict: Accepted, released: [1], cancelled: [], u" "rl: \\\"/\\\", arrival: None }), not Some(Turn { index: 0, cause: Open(\\\"/\\\"), reads: [], writes" ": [Write { slot: \\\"nav\\\", value: \\\"[\\\\\\\"home\\\\\\\",[[\\\\\\\"home\\\\\\\",[[0,\\\\\\\"ho" "me\\\\\\\",\\\\\\\"/\\\\\\\",\\\\\\\"home\\\\\\\",[],\\\\\\\"\\\\\\\"]]]],1]\\\", source: None }, Wr" "ite { slot: \\\"greeting\\\", value: \\\"\\\\\\\"hi\\\\\\\"\\\", source: None }], verdict: Accepted," " released: [1], cancelled: [], url: \\\"/\\\", arrival: None }); the app or the engine changed since" "\",\n  \"range\": null,\n  \"related\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    {.id = {TEXT("session.why-unanswered"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("The record does not answer for the subject")},
     .layer = TEXT("session"),
     .rule = TEXT("`why` answers from the session's record for two kinds of subject: a request,\nby its ticket (`<n>`, " "or `<session>/<n>` naming the session that issued it),\nand a state path. A ticket no turn of this s" "ession issued, a ticket another\nsession issued, and a name that is no state path are refused, namin" "g what\n`why` answers. Nodes and styles are not answered yet."),
     .input = {(void *)SESSION_WHY_UNANSWERED_INPUT, 2, 0},
     .record = TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"diag/REFERE" "NCE.md#session.why-unanswered\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      \"action\": {" "\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n          \"session.why-unanswe" "red\"\n        ],\n        \"kind\": \"command\"\n      },\n      \"applicability\": \"none\",\n    " "  \"title\": \"Read the rule for session.why-unanswered\"\n    }\n  ],\n  \"host_fact\": null,\n  \"" "id\": \"session.why-unanswered\",\n  \"lost\": \"Nothing ran.\",\n  \"message\": \"`nothing-declares" "-this` is no request, state path or test id of this session; `why` answers a request ticket (`<n>`, " "or `<session>/<n>`), a state path, or a node by test id or `node <n>`\",\n  \"range\": null,\n  \"re" "lated\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    {.id = {TEXT("verify.false"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("A fact the app does not hold")},
     .layer = TEXT("verify"),
     .rule = TEXT("`exact verify` walks the app hostless and checks the facts every app gets\nwithout writing them. A f" "act is false only with a\ncounterexample a fresh session replayed to the state the walk reached: its" "\ninputs from launch, and the checkpoint they reach. Replay them in a session\nthat has no other jou" "rnal, and change the app so the fact holds there.\n\nFor `exact test`, each finding names the test a" "nd the failed check. The\nfirst finding shows the test's recorded inputs and final checkpoint if\nan" "y input ran. The test can continue after a failed check. Rerun it with\nthe same fixtures and compar" "e the app's state at that step."),
     .input = {(void *)VERIFY_FALSE_INPUT, 2, 0},
     .record = TEXT("{\n  \"id\": \"verify.false\",\n  \"class\": \"finding\",\n  \"severity\": \"error\",\n  \"message\"" ": \"controls does not hold: node 2 (button) at / has the name \\\"\\\"\",\n  \"range\": null,\n  \"l" "ost\": \"The app is not verified, hostless.\",\n  \"expected\": null,\n  \"actual\": \"open /; press" " clear -> checkpoint 2.4af5ed32ee4634b9\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\":" " [\n    {\n      \"title\": \"Read the rule for verify.false\",\n      \"applicability\": \"none\"," "\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n  " "        \"explain\",\n          \"verify.false\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag" "/REFERENCE.md#verify.false\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("verify.incomplete"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("Verification coverage is incomplete")},
     .layer = TEXT("verify"),
     .rule = TEXT("`exact verify` reports `incomplete` and exits non-zero whenever one or more\nin-scope facts or autho" "red properties remain `unknown`.\nEach open claim names the obligation that would decide it \342\200" "\224 such as raising\nwalk depth/state bounds or narrowing unbounded state iterations. Satisfy the\n" "named obligations and rerun `exact verify`. A claim that is `not proven` is\na limit of the analysis" " that no edit removes, and is not counted here."),
     .input = {(void *)VERIFY_INCOMPLETE_INPUT, 2, 0},
     .record = TEXT("{\n  \"actual\": \"termination: main entry `app`: On iOS, macOS, Android, Linux and Windows the page" " can stop updating at about 65,000 rows of `items`; a published web page only gets slow. Carried sta" "te `items`: nothing limits the resulting rows or list steps at app.contract:10:3 timer `poll`. Cap e" "ach list before iterating, for example `items.slice(0, 100)`. Or declare a bounded list type on the " "state slot, for example `state items: Item[256] = ...`.\",\n  \"class\": \"finding\",\n  \"consequen" "ces\": [],\n  \"doc\": \"diag/REFERENCE.md#verify.incomplete\",\n  \"expected\": null,\n  \"fixes\":" " [\n    {\n      \"action\": {\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n " "         \"verify.incomplete\"\n        ],\n        \"kind\": \"command\"\n      },\n      \"applica" "bility\": \"none\",\n      \"title\": \"Read the rule for verify.incomplete\"\n    }\n  ],\n  \"host" "_fact\": null,\n  \"id\": \"verify.incomplete\",\n  \"lost\": \"The app is not verified until all op" "en obligations are decided.\",\n  \"message\": \"verification coverage is incomplete (1 unknown)\"," "\n  \"range\": null,\n  \"related\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    {.id = {TEXT("analyze-read-after-assign"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("An action reads a state after it assigns that state")},
     .layer = TEXT("analyze"),
     .rule = TEXT("An action reads the state before it. A read after an effective assignment to\nthat name is refused, " "directly or through transitive derives and called\nactions in statement order. A conditional write c" "ounts on every path it can\nreach. An unchanged copied field, an identity assignment and arms proved" "\nexclusive by an unchanged discriminator are exempt.\nBind the intended value before assigning and " "read the binding: for the new\nvalue, ``let next = count + 1; count = next; label = `n=${next}` ``; " "for the old\nvalue, ``let was = count; count = count + 1; label = `n=${was}` ``.\nWhen a called acti" "on reads the state, pass the binding to it as an argument.\nIntent is ambiguous, so no edit is machi" "ne-applicable. Related locations name\nthe write and each call; the message names the derive depende" "ncy path.\nSnapshot execution, the Lean semantics and proofs retain their meaning."),
     .input = {(void *)ANALYZE_READ_AFTER_ASSIGN_INPUT, 1, 0},
     .record = TEXT("{\n  \"id\": \"analyze-read-after-assign\",\n  \"severity\": \"error\",\n  \"class\": \"finding\",\n" "  \"message\": \"`count` is read here after action `go` assigns it at line 5. Every read sees the va" "lue from before the action. For the new value, write `let next = \342\200\246` and `count = next` in" " `go`, and read `next` here. For the old value, write `let was = count` at the start of `go` and rea" "d `was` here.\",\n  \"range\": {\n    \"file\": \"app.contract\",\n    \"start\": 102,\n    \"end\":" " 107,\n    \"line\": 6,\n    \"column\": 18\n  },\n  \"lost\": \"No plan is emitted.\",\n  \"expecte" "d\": \"An explicit binding for the intended old or new value.\",\n  \"actual\": \"The action reads c" "ount after assigning it.\",\n  \"related\": [\n    {\n      \"range\": {\n        \"file\": \"app.co" "ntract\",\n        \"start\": 67,\n        \"end\": 72,\n        \"line\": 5,\n        \"column\": 5" "\n      },\n      \"note\": \"`count` is assigned here\"\n    }\n  ],\n  \"host_fact\": null,\n  \"f" "ixes\": [\n    {\n      \"title\": \"For the new value, bind let next = count + 1 before assigning a" "nd read next.\",\n      \"applicability\": \"none\",\n      \"action\": {\n        \"kind\": \"comma" "nd\",\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n          \"analyze-read-a" "fter-assign\"\n        ]\n      }\n    },\n    {\n      \"title\": \"For the old value, bind let was" " = count before assigning and read was.\",\n      \"applicability\": \"none\",\n      \"action\": {" "\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n          \"explain\"," "\n          \"analyze-read-after-assign\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERE" "NCE.md#analyze-read-after-assign\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("lower-control-unnamed"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("A control has no accessible name")},
     .layer = TEXT("lower"),
     .rule = TEXT("A control (a button, link, text field, checkbox or switch, radio button,\nslider, date or time picke" "r, file picker, picker and its rows, or any element\nwith a written widget role) has a name, or the " "program does not compile.\nExact looks for a nonempty `aria-labelledby` first, then `aria-label`.\nT" "o name an `input`, `textarea` or `select` by its visible title, wrap the\nnonempty `text` title and " "that one control in a `label`. A button, link,\noption or role named from its content can use the te" "xt inside it or an\nimage with nonempty `alt`.\n\nIn the example below, change `column` to `label` t" "o name the field \"Email\".\nA `placeholder` cannot name a control. If a name depends on state,\n`ex" "act verify` checks it at run time. A control hidden by `aria-hidden`\nneeds no name. The name says w" "hat the control does or sets, so no edit\nis machine-applicable."),
     .input = {(void *)LOWER_CONTROL_UNNAMED_INPUT, 1, 0},
     .record = TEXT("{\n  \"id\": \"lower-control-unnamed\",\n  \"severity\": \"error\",\n  \"class\": \"finding\",\n  \"" "message\": \"this text field has no name: nothing labels it, so VoiceOver reads just \\\"text field" "\\\" and a person on a screen reader cannot tell what it sets. Give it `aria-label=\\\"\342\200\246" "\\\"` saying what it sets (`aria-label=\\\"Email\\\"`), or `aria-labelledby` with the `id` of the `t" "ext` that labels it\",\n  \"range\": {\n    \"file\": \"app.contract\",\n    \"start\": 79,\n    \"e" "nd\": 84,\n    \"line\": 6,\n    \"column\": 7\n  },\n  \"lost\": null,\n  \"expected\": null,\n  \"" "actual\": null,\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\":" " \"Explain `lower-control-unnamed`\",\n      \"applicability\": \"none\",\n      \"action\": {\n    " "    \"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n          \"explain\",\n     " "     \"lower-control-unnamed\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#lowe" "r-control-unnamed\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("lower-control-image-unnamed"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("A control shows only an image with no name")},
     .layer = TEXT("lower"),
     .rule = TEXT("A control whose only content is an image with no `alt` (a symbol, an `svg`\nwith no text) is drawn a" "nd has no name: the web reads it by its role alone\nand VoiceOver by the symbol's own name, not by w" "hat it does. Write\n`aria-label` on the control, beside its image, saying what it does."),
     .input = {(void *)LOWER_CONTROL_IMAGE_UNNAMED_INPUT, 1, 0},
     .record = TEXT("{\n  \"id\": \"lower-control-image-unnamed\",\n  \"severity\": \"error\",\n  \"class\": \"finding\"," "\n  \"message\": \"this button shows only an image with no name: the web reads it as just \\\"button" "\\\", and VoiceOver by the symbol's own name, not what it does. Name it: `aria-label=\\\"Add\\\"` on" " it, beside its `image`\",\n  \"range\": {\n    \"file\": \"app.contract\",\n    \"start\": 110,\n  " "  \"end\": 116,\n    \"line\": 8,\n    \"column\": 7\n  },\n  \"lost\": \"No plan is emitted.\",\n  " "\"expected\": \"A non-empty `aria-label` on the control, or `alt` on its image.\",\n  \"actual\": \"" "The control shows an image with no `alt` and has no other name.\",\n  \"related\": [],\n  \"host_fac" "t\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Name it by what it does: aria-label=\\\"\342" "\200\246\\\" on the control, beside its image.\",\n      \"applicability\": \"none\",\n      \"actio" "n\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n          \"expla" "in\",\n          \"lower-control-image-unnamed\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag" "/REFERENCE.md#lower-control-image-unnamed\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("lower-press-not-control"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("`press` on an element that is no control")},
     .layer = TEXT("lower"),
     .rule = TEXT("Use a named `button`, `link` or form control. On another element, give it a\nwidget role that descri" "bes its action, such as `role=\"button\"`, `\"option\"`,\n`\"treeitem\"` or `\"row\"`. Each literal " "arm of a computed role must name a\nwidget or clear the role with `\"\"` or `\"none\"`, and at least" " one arm must\nbe able to name a widget.\nA mark with a literal `aria-hidden=true` can take `press` " "as a shortcut\nfor an action available to keyboard and screen reader users.\nMove a press on an SVG " "shape or hidden input to a named button around it.\nOn the web, Enter presses the focused widget. Sp" "ace also presses it\nunless its role is `link`. Give a composite group one Tab stop."),
     .input = {(void *)LOWER_PRESS_NOT_CONTROL_INPUT, 1, 0},
     .record = TEXT("{\n  \"id\": \"lower-press-not-control\",\n  \"severity\": \"error\",\n  \"class\": \"finding\",\n  " "\"message\": \"`press` on a `column`, which is no control: a screen reader is not told it can be pre" "ssed. Make it a `button` holding this content, with text inside it or an `aria-label` for its name\"" ",\n  \"range\": {\n    \"file\": \"app.contract\",\n    \"start\": 78,\n    \"end\": 84,\n    \"line" "\": 6,\n    \"column\": 5\n  },\n  \"lost\": \"No plan is emitted.\",\n  \"expected\": \"`press` on " "a control: a `button`, or an element with a widget role such as `role=\\\"button\\\"`.\",\n  \"actua" "l\": \"The element writes `press` and is no control.\",\n  \"related\": [],\n  \"host_fact\": null," "\n  \"fixes\": [\n    {\n      \"title\": \"Make it a button holding the same content.\",\n      \"a" "pplicability\": \"none\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [" "\n          \"exact\",\n          \"explain\",\n          \"lower-press-not-control\"\n        ]\n  " "    }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#lower-press-not-control\",\n  \"consequences\": [" "]\n}\n"),
     .repaired = {}},
    {.id = {TEXT("studio.unknown"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("Board unknown refusal")},
     .layer = TEXT("studio"),
     .rule = TEXT("The Studio interface refuses this operation by name and states its fix. Read the board and repair th" "e named scenario, carrier, bound or token before retrying."),
     .input = {(void *)STUDIO_UNKNOWN_INPUT, 2, 0},
     .record = TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"diag/REFERE" "NCE.md#studio.unknown\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      \"action\": {\n       " " \"argv\": [\n          \"exact\",\n          \"help\",\n          \"studio select\"\n        ],\n  " "      \"kind\": \"command\"\n      },\n      \"applicability\": \"none\",\n      \"title\": \"Declar" "e it, or read the board for the names it holds\"\n    }\n  ],\n  \"host_fact\": null,\n  \"id\": \"s" "tudio.unknown\",\n  \"lost\": \"Nothing ran.\",\n  \"message\": \"no scenario `absent`\",\n  \"range" "\": null,\n  \"related\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    {.id = {TEXT("studio.declared"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("Board declared refusal")},
     .layer = TEXT("studio"),
     .rule = TEXT("The Studio interface refuses this operation by name and states its fix. Read the board and repair th" "e named scenario, carrier, bound or token before retrying."),
     .input = {(void *)STUDIO_DECLARED_INPUT, 2, 0},
     .record = TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"diag/REFERE" "NCE.md#studio.declared\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      \"action\": {\n      " "  \"argv\": [\n          \"exact\",\n          \"help\",\n          \"studio declare\"\n        ],\n" "        \"kind\": \"command\"\n      },\n      \"applicability\": \"none\",\n      \"title\": \"Give" " each a unique name\"\n    }\n  ],\n  \"host_fact\": null,\n  \"id\": \"studio.declared\",\n  \"lost" "\": \"Nothing ran.\",\n  \"message\": \"`list` is declared twice\",\n  \"range\": null,\n  \"related" "\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    {.id = {TEXT("studio.no-host"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("Board no-host refusal")},
     .layer = TEXT("studio"),
     .rule = TEXT("The Studio interface refuses this operation by name and states its fix. Read the board and repair th" "e named scenario, carrier, bound or token before retrying."),
     .input = {(void *)STUDIO_NO_HOST_INPUT, 2, 0},
     .record = TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"diag/REFERE" "NCE.md#studio.no-host\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      \"action\": {\n       " " \"argv\": [\n          \"exact\",\n          \"help\",\n          \"studio declare\"\n        ],\n " "       \"kind\": \"command\"\n      },\n      \"applicability\": \"none\",\n      \"title\": \"Name " "a host the board's launcher carries\"\n    }\n  ],\n  \"host_fact\": null,\n  \"id\": \"studio.no-ho" "st\",\n  \"lost\": \"Nothing ran.\",\n  \"message\": \"`unavailable` runs on `absent`, which no laun" "cher carries\",\n  \"range\": null,\n  \"related\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    {.id = {TEXT("studio.live-bound"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("Board live-bound refusal")},
     .layer = TEXT("studio"),
     .rule = TEXT("The Studio interface refuses this operation by name and states its fix. Read the board and repair th" "e named scenario, carrier, bound or token before retrying."),
     .input = {(void *)STUDIO_LIVE_BOUND_INPUT, 2, 0},
     .record = TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"diag/REFERE" "NCE.md#studio.live-bound\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      \"action\": {\n    " "    \"argv\": [\n          \"exact\",\n          \"help\",\n          \"studio select\"\n        ]," "\n        \"kind\": \"command\"\n      },\n      \"applicability\": \"none\",\n      \"title\": \"De" "select one of `list`, `detail`, then select `third`\"\n    }\n  ],\n  \"host_fact\": null,\n  \"id\"" ": \"studio.live-bound\",\n  \"lost\": \"Nothing ran.\",\n  \"message\": \"2 copies are live, the bou" "nd\",\n  \"range\": null,\n  \"related\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    {.id = {TEXT("studio.not-reproduced"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("Board not-reproduced refusal")},
     .layer = TEXT("studio"),
     .rule = TEXT("The Studio interface refuses this operation by name and states its fix. Read the board and repair th" "e named scenario, carrier, bound or token before retrying."),
     .input = {(void *)STUDIO_NOT_REPRODUCED_INPUT, 2, 0},
     .record = TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"diag/REFERE" "NCE.md#studio.not-reproduced\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      \"action\": {\n" "        \"argv\": [\n          \"exact\",\n          \"help\",\n          \"studio select\"\n       " " ],\n        \"kind\": \"command\"\n      },\n      \"applicability\": \"none\",\n      \"title\": " "\"Open its URL and replay its prefix by hand to see where it differs\"\n    }\n  ],\n  \"host_fact\"" ": null,\n  \"id\": \"studio.not-reproduced\",\n  \"lost\": \"Nothing ran.\",\n  \"message\": \"`brok" "en` did not reproduce: Press(\\\"absent\\\"): no node has test id `absent`\",\n  \"range\": null,\n " " \"related\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    {.id = {TEXT("studio.edit"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("Board edit refusal")},
     .layer = TEXT("studio"),
     .rule = TEXT("The Studio interface refuses this operation by name and states its fix. Read the board and repair th" "e named scenario, carrier, bound or token before retrying."),
     .input = {(void *)STUDIO_EDIT_INPUT, 2, 0},
     .record = TEXT("{\n  \"actual\": null,\n  \"class\": \"finding\",\n  \"consequences\": [],\n  \"doc\": \"diag/REFERE" "NCE.md#studio.edit\",\n  \"expected\": null,\n  \"fixes\": [\n    {\n      \"action\": {\n        \"" "argv\": [\n          \"exact\",\n          \"help\",\n          \"studio edit\"\n        ],\n       " " \"kind\": \"command\"\n      },\n      \"applicability\": \"none\",\n      \"title\": \"Name a toke" "n the design declares, with a value of its kind\"\n    }\n  ],\n  \"host_fact\": null,\n  \"id\": \"" "studio.edit\",\n  \"lost\": \"Nothing ran.\",\n  \"message\": \"Design([Diagnostic { id: \\\"forma-e" "dit\\\", message: \\\"no token or dial `absent`; use its declared name\\\", line: 1, col: 1 }])\",\n" "  \"range\": null,\n  \"related\": [],\n  \"severity\": \"error\"\n}\n"),
     .repaired = {}},
    {.id = {TEXT("forma.inherit-computed"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("An inherited dial supplies no value to compute with")},
     .layer = TEXT("forma"),
     .rule = TEXT("An inherited dial leaves presentation unsaid. An expression cannot compute with a platform-owned val" "ue: author the dial, or use it directly."),
     .input = {(void *)FORMA_INHERIT_COMPUTED_INPUT, 1, 0},
     .record = TEXT("{\n  \"id\": \"forma.inherit-computed\",\n  \"class\": \"finding\",\n  \"severity\": \"error\",\n  " "\"message\": \"`accent` inherits the platform's value, which cannot be computed from: author the dia" "l, or use it directly\",\n  \"range\": {\n    \"file\": \"app.forma\",\n    \"start\": 66,\n    \"en" "d\": 99,\n    \"line\": 7,\n    \"column\": 11\n  },\n  \"lost\": \"No plan is emitted.\",\n  \"expe" "cted\": \"An authored literal dial value or a direct token read.\",\n  \"actual\": \"An expression c" "omputes from an inherited dial.\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    " "{\n      \"title\": \"Author the dial, or use it directly\",\n      \"applicability\": \"none\",\n  " "    \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n      " "    \"explain\",\n          \"forma.inherit-computed\"\n        ]\n      }\n    }\n  ],\n  \"doc\": " "\"diag/REFERENCE.md#forma.inherit-computed\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("lower-field-invisible"), DIAG_CLASS_FINDING, SEVERITY_WARNING, TEXT("A text field shows nothing on iOS")},
     .layer = TEXT("lower"),
     .rule = TEXT("UIKit draws no border, background or label for a plain text field, so one that\nstarts empty with no" " `placeholder` leaves a blank space on the screen. The\nother hosts draw a box for it. A check for i" "OS warns when the field has no\nbackground, border or shadow of its own and nothing around it shows " "one. A\ngrouped list, a card or a bar counts. A page background does not. Add a\n`placeholder` or dr" "aw the field's box."),
     .input = {(void *)LOWER_FIELD_INVISIBLE_INPUT, 2, 0},
     .record = TEXT("{\n  \"id\": \"lower-field-invisible\",\n  \"class\": \"finding\",\n  \"severity\": \"warning\",\n  " "\"message\": \"on iOS, nothing shows where the `input` \\\"Name\\\" is until it has focus or text: U" "IKit draws no border, background or label for a plain text field. Add `placeholder=\\\"Name\\\"`, or" " draw its box with a background, border or shadow\",\n  \"range\": {\n    \"file\": \"app.contract\"" ",\n    \"start\": 177,\n    \"end\": 182,\n    \"line\": 8,\n    \"column\": 7\n  },\n  \"lost\": nu" "ll,\n  \"expected\": null,\n  \"actual\": null,\n  \"related\": [],\n  \"host_fact\": null,\n  \"fix" "es\": [\n    {\n      \"title\": \"Explain `lower-field-invisible`\",\n      \"applicability\": \"no" "ne\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact\"" ",\n          \"explain\",\n          \"lower-field-invisible\"\n        ]\n      }\n    }\n  ],\n  " "\"doc\": \"diag/REFERENCE.md#lower-field-invisible\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("lower-termination-bound"), DIAG_CLASS_FINDING, SEVERITY_WARNING, TEXT("An evaluation may exceed the list-step limit")},
     .layer = TEXT("lower"),
     .rule = TEXT("An action, derive or render evaluation with work that may exceed 65,536 list\nsteps gets a warning. " "Past that limit iOS, macOS, Android, Linux and Windows\nrefuse the update, and the page keeps what i" "t showed. A published web page\nusually only gets slow. A development page on the web stops at the s" "ame limit.\nA check gives one warning for each input whose size has no established bound,\nwith the " "places it reaches and, where the plan shows it, about how many rows\nit takes. Where every list has " "a maximum, one warning gives the worst place\nand its list steps, then the other places. It names a " "derive that is charged\nagain for each item of a list, or again at each reading in one expression:\n" "pass its value as an argument of a `fn`, so that it is charged once. Other\nwarnings name the analys" "is limit that prevented a bound. Apply the named caps\ntogether when an evaluation combines several " "kinds of work. The plan is still\nemitted."),
     .input = {(void *)LOWER_TERMINATION_BOUND_INPUT, 1, 0},
     .record = TEXT("{\n  \"id\": \"lower-termination-bound\",\n  \"severity\": \"warning\",\n  \"class\": \"finding\",\n" "  \"message\": \"On iOS, macOS, Android, Linux and Windows an action can stop and undo its changes a" "t about 180 rows of `size`; a published web page only gets slow. The reply to `size`: nothing limits" " the resulting rows or list steps at app.contract:11:3 action `compute`. Cap a range count with `ran" "ge(min(count, 1))`. Cap each list before iterating, for example `items.slice(0, 100)`.\",\n  \"range" "\": {\n    \"file\": \"app.contract\",\n    \"start\": 194,\n    \"end\": 200,\n    \"line\": 11,\n " "   \"column\": 3\n  },\n  \"lost\": \"The compiler cannot establish a bound on this evaluation.\",\n" "  \"expected\": \"At most 65,536 list steps in one evaluation.\",\n  \"actual\": \"The number of ste" "ps depends on the length of the reply to size.\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"f" "ixes\": [\n    {\n      \"title\": \"Apply the caps named for this evaluation\",\n      \"applicabil" "ity\": \"none\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n        " "  \"exact\",\n          \"explain\",\n          \"lower-termination-bound\"\n        ]\n      }\n   " " }\n  ],\n  \"doc\": \"diag/REFERENCE.md#lower-termination-bound\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("dev.no-app"), DIAG_CLASS_USAGE, SEVERITY_ERROR, TEXT("No app.contract in the current directory")},
     .layer = TEXT("cli"),
     .rule = TEXT("`exact dev` serves the app in the current directory, which must hold\n`app.contract`. Change to an a" "pp directory before starting it."),
     .input = {(void *)DEV_NO_APP_INPUT, 1, 0},
     .record = TEXT("{\n  \"id\": \"dev.no-app\",\n  \"class\": \"usage\",\n  \"severity\": \"error\",\n  \"message\": \"" "no `app.contract` in the current directory\",\n  \"range\": null,\n  \"lost\": \"The development lau" "ncher did not start.\",\n  \"expected\": \"a directory containing `app.contract`\",\n  \"actual\": n" "ull,\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"See `exa" "ct dev` usage\",\n      \"applicability\": \"none\",\n      \"action\": {\n        \"kind\": \"comma" "nd\",\n        \"argv\": [\n          \"exact\",\n          \"help\",\n          \"dev\"\n        ]" "\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#dev.no-app\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("dev.refused"), DIAG_CLASS_ENVIRONMENT, SEVERITY_ERROR, TEXT("`exact dev` could not build or launch the app")},
     .layer = TEXT("cli"),
     .rule = TEXT("`exact dev` could not bind its local port, build the app, resolve an eligible\nsimulator, or launch " "the requested host. Read the message and fix, then retry."),
     .input = {(void *)DEV_REFUSED_INPUT, 2, 0},
     .record = TEXT("{\n  \"id\": \"dev.refused\",\n  \"class\": \"environment\",\n  \"severity\": \"error\",\n  \"messag" "e\": \"`--pick` requires an interactive terminal (cannot be used with `--once`, `--json`, `--no-inte" "ractive`, or non-TTY stdio)\",\n  \"range\": null,\n  \"lost\": \"The development launcher did not c" "omplete.\",\n  \"expected\": \"--sim <udid|name>\",\n  \"actual\": null,\n  \"related\": [],\n  \"ho" "st_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"See `exact dev` options\",\n      \"appl" "icability\": \"none\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n  " "        \"exact\",\n          \"help\",\n          \"dev\"\n        ]\n      }\n    }\n  ],\n  \"doc" "\": \"diag/REFERENCE.md#dev.refused\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("check.finding"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("Contract compiler check reported an error")},
     .layer = TEXT("cli"),
     .rule = TEXT("`exact check` runs the full multi-file Contract compiler (`parse`, `types`,\n`analyze`, `assert`, `l" "ower`) and reports every error with its authored range\nand structured fixes. Explain the compiler i" "d in brackets, such as\n`[type-unknown-name]`, with `exact explain type-unknown-name`.\nMachine-appl" "icable edits apply directly with\n`exact check app.contract --json | exact fix -`."),
     .input = {(void *)CHECK_FINDING_INPUT, 2, 0},
     .record = TEXT("{\n  \"id\": \"check.finding\",\n  \"class\": \"finding\",\n  \"severity\": \"error\",\n  \"message" "\": \"[lower-unknown-attr] `button` has no attribute `onClick`; `onClick` is `press` here: a handler" " is named for its event\",\n  \"range\": {\n    \"file\": \"app.contract\",\n    \"start\": 78,\n   " " \"end\": 85,\n    \"line\": 6,\n    \"column\": 18\n  },\n  \"lost\": null,\n  \"expected\": null," "\n  \"actual\": \"[lower-unknown-attr]\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": " "[\n    {\n      \"title\": \"Rename `onClick` to `press`\",\n      \"applicability\": \"machine-appl" "icable\",\n      \"action\": {\n        \"kind\": \"edit\",\n        \"files\": [\n          {\n    " "        \"file\": \"app.contract\",\n            \"revision\": \"sha256:6bc2b327d25e9aeed465fd431325" "5ba0518c1435690bef994cb963d19d4446aa\",\n            \"replacements\": [\n              {\n         " "       \"start\": 78,\n                \"end\": 85,\n                \"text\": \"press\"\n          " "    }\n            ]\n          }\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#c" "heck.finding\",\n  \"consequences\": []\n}\n"),
     .repaired = {(void *)CHECK_FINDING_REPAIRED, 2, 0}},
    {.id = {TEXT("check.warning"), DIAG_CLASS_FINDING, SEVERITY_WARNING, TEXT("Contract compiler check reported a warning")},
     .layer = TEXT("cli"),
     .rule = TEXT("`exact check` reported a non-fatal compiler warning that does not block a Plan\nunless `--strict` is" " set. The message preserves the compiler's\nwarning id and authored range. Explain the warning id in" " brackets, such as\n`[lower-level-without-heading]`, with `exact explain lower-level-without-heading" "`."),
     .input = {(void *)CHECK_WARNING_INPUT, 2, 0},
     .record = TEXT("{\n  \"id\": \"check.warning\",\n  \"class\": \"finding\",\n  \"severity\": \"warning\",\n  \"messag" "e\": \"[lower-level-without-heading] `aria-level` on a `text` with no `role=\\\"heading\\\"` does no" "t make a heading: a screen reader is not told it is one on any platform, it gets no heading style, a" "nd the iOS navigation bar does not take it for the screen's title. Write the role beside it: `text " "\\\"Results\\\" role=\\\"heading\\\" aria-level=2`\",\n  \"range\": {\n    \"file\": \"app.contract" "\",\n    \"start\": 41,\n    \"end\": 51,\n    \"line\": 3,\n    \"column\": 19\n  },\n  \"lost\": n" "ull,\n  \"expected\": null,\n  \"actual\": \"[lower-level-without-heading]\",\n  \"related\": [],\n " " \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Mark this element as a heading\",\n" "      \"applicability\": \"possibly-wrong\",\n      \"action\": {\n        \"kind\": \"edit\",\n    " "    \"files\": [\n          {\n            \"file\": \"app.contract\",\n            \"revision\": \"" "sha256:d6bcf1df962b37bdea2f060a2837dc943077b1f6a7dcc512d71c29ae3eff318b\",\n            \"replacemen" "ts\": [\n              {\n                \"start\": 41,\n                \"end\": 41,\n            " "    \"text\": \"role=\\\"heading\\\", \"\n              }\n            ]\n          }\n        ]\n  " "    }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#check.warning\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("fmt.unformatted"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("Contract source file is not formatted")},
     .layer = TEXT("cli"),
     .rule = TEXT("`exact fmt --check` found that the source differs from the formatter's output.\nRun `exact fmt` or a" "pply the machine-applicable edit fix with `exact fix -`."),
     .input = {(void *)FMT_UNFORMATTED_INPUT, 2, 0},
     .record = TEXT("{\n  \"id\": \"fmt.unformatted\",\n  \"class\": \"finding\",\n  \"severity\": \"error\",\n  \"messag" "e\": \"`app.contract` is not formatted; run `exact fmt app.contract`\",\n  \"range\": {\n    \"file" "\": \"app.contract\",\n    \"start\": 0,\n    \"end\": 44,\n    \"line\": 1,\n    \"column\": 1\n  }" ",\n  \"lost\": null,\n  \"expected\": null,\n  \"actual\": null,\n  \"related\": [],\n  \"host_fact" "\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Format `app.contract`\",\n      \"applicability" "\": \"machine-applicable\",\n      \"action\": {\n        \"kind\": \"edit\",\n        \"files\": [" "\n          {\n            \"file\": \"app.contract\",\n            \"revision\": \"sha256:338fa59a5" "ca76a7c670a6661951ee8fbfd0f037905050bcef72c8405bbdbb3ef\",\n            \"replacements\": [\n       " "       {\n                \"start\": 0,\n                \"end\": 44,\n                \"text\": \"c" "omponent App:\\n  view:\\n    text(\\\"hi\\\")\\n\"\n              }\n            ]\n          }\n  " "      ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#fmt.unformatted\",\n  \"consequences\"" ": []\n}\n"),
     .repaired = {(void *)FMT_UNFORMATTED_REPAIRED, 2, 0}},
    {.id = {TEXT("build.release-requires-catalogue-link"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("Release iOS builds require per-app catalogue linking")},
     .layer = TEXT("cli"),
     .rule = TEXT("Prebuilt iOS development hosts (`ios-dev-host`, `ios-sim-host`) serve\ndevelopment-flavor builds onl" "y. Every `--release` build across all five\ndistribution profiles uses per-app dead-stripped catalog" "ue linking on macOS\nwith Xcode. On Windows, EXACT_REMOTE_IOS_HOST affects planning only."),
     .input = {(void *)BUILD_RELEASE_REQUIRES_CATALOGUE_LINK_INPUT, 3, 0},
     .record = TEXT("{\n  \"id\": \"build.release-requires-catalogue-link\",\n  \"class\": \"finding\",\n  \"severity\": " "\"error\",\n  \"message\": \"Building an iOS release from source for this profile requires a per-app" " catalogue link on macOS with Xcode.\",\n  \"range\": null,\n  \"lost\": \"No package or symbol arch" "ive was produced.\",\n  \"expected\": null,\n  \"actual\": null,\n  \"related\": [],\n  \"host_fact" "\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Inspect the build plan\",\n      \"applicabilit" "y\": \"none\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          " "\"exact\",\n          \"build\",\n          \"ios\",\n          \"--plan\",\n          \"--json\",\n" "          \"--release\",\n          \"--profile\",\n          \"direct\"\n        ]\n      }\n    }" "\n  ],\n  \"doc\": \"diag/REFERENCE.md#build.release-requires-catalogue-link\",\n  \"consequences\":" " []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("build.host-unavailable"), DIAG_CLASS_ENVIRONMENT, SEVERITY_ERROR, TEXT("The developer host is missing a build prerequisite")},
     .layer = TEXT("cli"),
     .rule = TEXT("The host cannot build the requested target with its installed tools.\nThe finding identifies the hos" "t-matrix refusal and the prerequisite to supply.\nRun `exact setup --check --json` to inspect `resul" "t.targets`."),
     .input = {(void *)BUILD_HOST_UNAVAILABLE_INPUT, 1, 0},
     .record = TEXT("{\n  \"id\": \"build.host-unavailable\",\n  \"class\": \"environment\",\n  \"severity\": \"error\"," "\n  \"message\": \"Install Android SDK Platform 36 or later and set ANDROID_HOME to the SDK director" "y\",\n  \"range\": null,\n  \"lost\": null,\n  \"expected\": null,\n  \"actual\": \"setup.missing-an" "droid-sdk\",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"" "Check build prerequisites on this host\",\n      \"applicability\": \"possibly-wrong\",\n      \"act" "ion\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n          \"set" "up\",\n          \"--check\",\n          \"--json\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"d" "iag/REFERENCE.md#build.host-unavailable\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("build.signing-unavailable"), DIAG_CLASS_ENVIRONMENT, SEVERITY_ERROR, TEXT("Code signing is unavailable on this host")},
     .layer = TEXT("cli"),
     .rule = TEXT("For iOS devices, pass `--unsigned` on macOS or Linux and sign a copy\nexternally with a provisioning" " profile and the inputs in `product.json`.\nWindows builds no iOS bundle. Use a Mac with Xcode.\nFor" " Simulator, macOS uses `/usr/bin/codesign`. On Linux set\n`EXACT_IOS_SIGNER` to the path of `rcodesi" "gn` or install it on `PATH`."),
     .input = {(void *)BUILD_SIGNING_UNAVAILABLE_INPUT, 1, 0},
     .record = TEXT("{\n  \"id\": \"build.signing-unavailable\",\n  \"class\": \"environment\",\n  \"severity\": \"error" "\",\n  \"message\": \"Apple codesign is unavailable on `x86_64-unknown-linux-gnu`; pass `--unsigned`" " to emit an unsigned .app bundle and entitlements.plist\",\n  \"range\": null,\n  \"lost\": \"No iOS" " app bundle was produced.\",\n  \"expected\": null,\n  \"actual\": null,\n  \"related\": [],\n  \"ho" "st_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Stamp an unsigned development .app bundl" "e\",\n      \"applicability\": \"possibly-wrong\",\n      \"action\": {\n        \"kind\": \"command" "\",\n        \"argv\": [\n          \"exact\",\n          \"build\",\n          \"ios\",\n          " "\"--unsigned\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#build.signing-unavai" "lable\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("build.stamp-refused"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("The app cannot be stamped onto the prebuilt iOS development host")},
     .layer = TEXT("cli"),
     .rule = TEXT("Prebuilt development-host stamping refused the app because it requires a\nper-app native iOS binary," " failed Contract/ABI admission, or lacked a valid\nhost pack. Run `exact build ios --plan --json` to" " inspect each blocker."),
     .input = {(void *)BUILD_STAMP_REFUSED_INPUT, 3, 0},
     .record = TEXT("{\n  \"id\": \"build.stamp-refused\",\n  \"class\": \"finding\",\n  \"severity\": \"error\",\n  \"me" "ssage\": \"app is not stampable onto prebuilt iOS development host: world_unlinked: build a standalo" "ne app on macOS to link the Rust crates in `worlds`\",\n  \"range\": null,\n  \"lost\": \"No iOS dev" "elopment bundle was stamped.\",\n  \"expected\": null,\n  \"actual\": null,\n  \"related\": [],\n  " "\"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Inspect structured blockers with --p" "lan --json\",\n      \"applicability\": \"none\",\n      \"action\": {\n        \"kind\": \"command" "\",\n        \"argv\": [\n          \"exact\",\n          \"build\",\n          \"ios\",\n          " "\"--plan\",\n          \"--json\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#b" "uild.stamp-refused\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("feedback.audit-incomplete"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("Feedback session has unexplained blocking receipts")},
     .layer = TEXT("cli"),
     .rule = TEXT("`exact feedback audit` found one or more blocking CLI receipts or an unexamined\nlocal code diff wit" "hout a linked note or explicit acknowledgement. Record a note\nwith `exact feedback note --for <id> " "--kind workaround --summary \"...\"` or clear\nwith `exact feedback ack --receipt <id> --reason \".." ".\"`."),
     .input = {(void *)FEEDBACK_AUDIT_INCOMPLETE_INPUT, 4, 0},
     .record = TEXT("{\n  \"id\": \"feedback.audit-incomplete\",\n  \"class\": \"finding\",\n  \"severity\": \"error\",\n" "  \"message\": \"1 blocking feedback receipt(s) still unexplained\",\n  \"range\": null,\n  \"lost\"" ": null,\n  \"expected\": null,\n  \"actual\": null,\n  \"related\": [],\n  \"host_fact\": null,\n  " "\"fixes\": [\n    {\n      \"title\": \"Record a workaround note or acknowledge each receipt\",\n   " "   \"applicability\": \"none\",\n      \"action\": {\n        \"kind\": \"command\",\n        \"argv" "\": [\n          \"exact\",\n          \"feedback\",\n          \"audit\"\n        ]\n      }\n    }" "\n  ],\n  \"doc\": \"diag/REFERENCE.md#feedback.audit-incomplete\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("push.unavailable"), DIAG_CLASS_ENVIRONMENT, SEVERITY_ERROR, TEXT("This CLI cannot publish an OTA update")},
     .layer = TEXT("cli"),
     .rule = TEXT("A local distribution check cannot confirm publication. Use `exact push --check`\nfor profile validat" "ion. Supply both --recovery and --candidate to check\npersisted-state compatibility. This command ne" "ver signs or uploads an update."),
     .input = {(void *)PUSH_UNAVAILABLE_INPUT, 1, 0},
     .record = TEXT("{\n  \"id\": \"push.unavailable\",\n  \"class\": \"environment\",\n  \"severity\": \"error\",\n  \"m" "essage\": \"This CLI cannot publish over-the-air updates. No update was uploaded.\",\n  \"range\": n" "ull,\n  \"lost\": null,\n  \"expected\": null,\n  \"actual\": null,\n  \"related\": [],\n  \"host_fa" "ct\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Check the distribution profile locally withou" "t publishing\",\n      \"applicability\": \"possibly-wrong\",\n      \"action\": {\n        \"kind\"" ": \"command\",\n        \"argv\": [\n          \"exact\",\n          \"push\",\n          \"--check" "\",\n          \"--profile\",\n          \"app-store\"\n        ]\n      }\n    }\n  ],\n  \"doc\": " "\"diag/REFERENCE.md#push.unavailable\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("push.evolution-refused"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("The candidate fails OTA persisted-state compatibility")},
     .layer = TEXT("cli"),
     .rule = TEXT("The recovery generation must be able to read the candidate's state.\nThe finding identifies the inco" "mpatible surface."),
     .input = {(void *)PUSH_EVOLUTION_REFUSED_INPUT, 3, 0},
     .record = TEXT("{\n  \"id\": \"push.evolution-refused\",\n  \"class\": \"finding\",\n  \"severity\": \"error\",\n  " "\"message\": \"The candidate failed the compatibility check: RequiresStagedRecovery { surface: \\\"b" "yte_store\\\", recovery_max_reader: 1, candidate_written: 2 }\",\n  \"range\": null,\n  \"lost\": nu" "ll,\n  \"expected\": null,\n  \"actual\": null,\n  \"related\": [],\n  \"host_fact\": null,\n  \"fix" "es\": [\n    {\n      \"title\": \"Show OTA check options\",\n      \"applicability\": \"none\",\n  " "    \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n      " "    \"help\",\n          \"push\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#p" "ush.evolution-refused\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("build.android-refused"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("The Android builder could not package the app")},
     .layer = TEXT("cli"),
     .rule = TEXT("Check the builder's report. For an app-owned module, use libraries with\nsupported contributions and" " list only permissions the app approves in\n`app.json` under `android.permissions`."),
     .input = {(void *)BUILD_ANDROID_REFUSED_INPUT, 1, 0},
     .record = TEXT("{\n  \"id\": \"build.android-refused\",\n  \"class\": \"finding\",\n  \"severity\": \"error\",\n  \"" "message\": \"local/scan -> reader.aar!/proguard.txt: unsupported Android library contribution. Use a" " library without consumer shrinker rules.\\nlocal/scan -> reader.aar!/AndroidManifest.xml: missing a" "pproval for android.permission.CAMERA. Approve it in app.json android.permissions or use a library w" "ithout it.\",\n  \"range\": null,\n  \"lost\": \"No new Android APK was published.\",\n  \"expected" "\": null,\n  \"actual\": null,\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n " "     \"title\": \"Retry after resolving the build errors\",\n      \"applicability\": \"none\",\n   " "   \"action\": {\n        \"kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n       " "   \"build\",\n          \"android\",\n          \"--json\"\n        ]\n      }\n    }\n  ],\n  \"do" "c\": \"diag/REFERENCE.md#build.android-refused\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("build.entitlements-conflict"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("The Mac build cannot safely publish the entitlements plist")},
     .layer = TEXT("cli"),
     .rule = TEXT("An unsigned Mac build with Sign in with Apple writes a plist beside the app\nfor external signing. I" "f the plist differs from its recorded digest or the\nrecord is missing or invalid, move the plist as" "ide. If a directory, symlink\nor other non-regular entry occupies the digest path, also move that en" "try\naside. Rebuild to regenerate both files, or choose a fresh directory with\n`--out`."),
     .input = {(void *)BUILD_ENTITLEMENTS_CONFLICT_INPUT, 6, 0},
     .record = TEXT("{\n  \"id\": \"build.entitlements-conflict\",\n  \"class\": \"finding\",\n  \"severity\": \"error\"," "\n  \"message\": \"Exact preserved `out/Probe.entitlements.plist` because its digest record is missi" "ng. Move the plist aside and rebuild to regenerate it, or choose another `--out` directory.\",\n  \"" "range\": null,\n  \"lost\": null,\n  \"expected\": null,\n  \"actual\": null,\n  \"related\": [],\n " " \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Rebuild after moving the conflictin" "g entries\",\n      \"applicability\": \"none\",\n      \"action\": {\n        \"kind\": \"command\"" ",\n        \"argv\": [\n          \"exact\",\n          \"build\",\n          \"macos\",\n          " "\"--unsigned\",\n          \"--out\",\n          \"out\"\n        ]\n      }\n    }\n  ],\n  \"doc\"" ": \"diag/REFERENCE.md#build.entitlements-conflict\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("build.producer-unavailable"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("No package producer is installed")},
     .layer = TEXT("cli"),
     .rule = TEXT("A successful plan can have blockers. A build requires the requested platform packager. Run `exact bu" "ild <host> --plan` with the same target and profile to inspect the prerequisites."),
     .input = {(void *)BUILD_PRODUCER_UNAVAILABLE_INPUT, 3, 0},
     .record = TEXT("{\n  \"id\": \"build.producer-unavailable\",\n  \"class\": \"finding\",\n  \"severity\": \"error\"," "\n  \"message\": \"Supply a Play module with --store-input and --expect.\",\n  \"range\": null,\n  " "\"lost\": \"No package or symbol archive was produced.\",\n  \"expected\": null,\n  \"actual\": null" ",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Inspect the" " build plan\",\n      \"applicability\": \"none\",\n      \"action\": {\n        \"kind\": \"command" "\",\n        \"argv\": [\n          \"exact\",\n          \"build\",\n          \"android\",\n      " "    \"--plan\",\n          \"--json\",\n          \"--release\",\n          \"--profile\",\n        " "  \"play\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#build.producer-unavailab" "le\",\n  \"consequences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("push.update-refused"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("The update comparison could not complete")},
     .layer = TEXT("cli"),
     .rule = TEXT("Check the proposed manifest against a signed predecessor and a supplied bootstrap. Stage the same co" "mparison with the signed candidate in a fresh directory."),
     .input = {(void *)PUSH_UPDATE_REFUSED_INPUT, 1, 0},
     .record = TEXT("{\n  \"id\": \"push.update-refused\",\n  \"class\": \"finding\",\n  \"severity\": \"error\",\n  \"me" "ssage\": \"Supply --bootstrap, --recovery and --candidate for --check or --stage.\",\n  \"range\": n" "ull,\n  \"lost\": \"No update was staged or published.\",\n  \"expected\": null,\n  \"actual\": null" ",\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\": \"Inspect the" " check and stage inputs\",\n      \"applicability\": \"none\",\n      \"action\": {\n        \"kind" "\": \"command\",\n        \"argv\": [\n          \"exact\",\n          \"help\",\n          \"push\"" "\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#push.update-refused\",\n  \"conseq" "uences\": []\n}\n"),
     .repaired = {}},
    {.id = {TEXT("sign.refused"), DIAG_CLASS_FINDING, SEVERITY_ERROR, TEXT("Offline update signing could not complete")},
     .layer = TEXT("cli"),
     .rule = TEXT("Use a new private directory for key generation. Sign the approved manifest with the matching release" " keys, bootstrap and a fresh sequence."),
     .input = {(void *)SIGN_REFUSED_INPUT, 2, 0},
     .record = TEXT("{\n  \"id\": \"sign.refused\",\n  \"class\": \"finding\",\n  \"severity\": \"error\",\n  \"message\"" ": \"supply a fresh bootstrap without root_text or root_version\",\n  \"range\": null,\n  \"lost\": " "\"Nothing was published. Check the output directory before retrying.\",\n  \"expected\": null,\n  \"" "actual\": null,\n  \"related\": [],\n  \"host_fact\": null,\n  \"fixes\": [\n    {\n      \"title\":" " \"Review the signing inputs\",\n      \"applicability\": \"none\",\n      \"action\": {\n        \"" "kind\": \"command\",\n        \"argv\": [\n          \"exact\",\n          \"help\",\n          \"ke" "ys\"\n        ]\n      }\n    }\n  ],\n  \"doc\": \"diag/REFERENCE.md#sign.refused\",\n  \"consequen" "ces\": []\n}\n"),
     .repaired = {}},
};
const struct diag_catalog_entry_list CATALOG_ENTRIES = {(void *)CATALOG_ENTRIES_1, 67, 0};
