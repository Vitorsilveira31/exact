#ifndef EXACT_C23_TESTS_VERIFY_REGRESSIONS_H
#define EXACT_C23_TESTS_VERIFY_REGRESSIONS_H

// This fixture reproduces the root-request restore pair from Rust's results-stale CLI case.
#define VERIFY_REGRESSIONS_RESTART_APP                                           \
    "routes nav:\n"                                                              \
    "  old \"/\":\n"                                                             \
    "    next \"/next\"\n"                                                       \
    "\n"                                                                         \
    "type Item = {\n"                                                            \
    "  title: string,\n"                                                         \
    "}\n"                                                                         \
    "\n"                                                                         \
    "source load(id: string) -> Item:\n"                                         \
    "  url \"https://fixture.example/{id}\"\n"                                   \
    "\n"                                                                         \
    "component Results:\n"                                                       \
    "  derive route = top(nav).name\n"                                           \
    "  resource item = load(route) as shape Item else empty()\n"                 \
    "  view:\n"                                                                   \
    "    text item.title testId=\"item\"\n"

#define VERIFY_REGRESSIONS_RESTART_EXPECTED                                      \
    "one restore replay refused the old release as StaleGeneration"

#endif
