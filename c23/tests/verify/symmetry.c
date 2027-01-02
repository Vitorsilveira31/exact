// session/verify/src/symmetry.rs (LLP 1196 D2a).
#include "../../compiler/selection/verify/symmetry.h"

#include <stdbool.h>
static bool symmetry_test_report_guards(void) {
    static const char source[] =
        "type Item = { id: Id<Item> }\n"
        "component App:\n"
        "  state picked = parseId<Item>(\"literal-1\")\n"
        "  action remove(id: Id<Item>):\n"
        "    let key = formatId(id)\n"
        "  view:\n"
        "    text \"ok\"\n";
    struct ast_file file = {};
    struct syntax_error syntax = {};
    if (!parser_parse_source(slice_of(source), 0, &file, &syntax))
        return false;

    struct verify_symmetry_report report = verify_symmetry_analyze_file(&file, false, true);
    if (verify_symmetry_report_eligible(&report) || report.entity_count != 1
        || !slice_equal(report.entities[0], TEXT("Item")))
        return false;

    bool parse_id = false, format_id = false, world = false, collection = false;
    EACH (reason, report.disabled_reasons) {
        parse_id |= slice_contains(*reason, TEXT("parseId"));
        format_id |= slice_contains(*reason, TEXT("formatId"));
        world |= slice_contains(*reason, TEXT("guard (iii)"));
        collection |= slice_contains(*reason, TEXT("guard (iv)"));
    }
    if (!parse_id || !format_id || !world || !collection)
        return false;

    static const char route_source[] =
        "routes nav:\n"
        "  home \"/\"\n"
        "  item \"/items/:id\"\n"
        "  notfound\n"
        "type Item = { id: Id<Item> }\n"
        "component App:\n"
        "  derive longUrl = top(nav).url.length > 10\n"
        "  action jump:\n"
        "    nav = push(nav, \"/items/1\")\n"
        "  view:\n"
        "    text \"ok\"\n";
    struct ast_file route_file = {};
    if (!parser_parse_source(slice_of(route_source), 0, &route_file, &syntax))
        return false;
    report = verify_symmetry_analyze_file(&route_file, true, false);
    bool literal_route = false, raw_url = false;
    EACH (reason, report.disabled_reasons) {
        literal_route |= slice_contains(*reason, TEXT("literal route ID"));
        raw_url |= slice_contains(*reason, TEXT(".url"));
    }
    return literal_route && raw_url;
}

static bool symmetry_test_orbit_renaming(void) {
    struct verify_orbit_value left_slots[] = {
        {.kind = VERIFY_ORBIT_ID, .entity = TEXT("Item"), .spelling = TEXT("alpha")},
        {.kind = VERIFY_ORBIT_ID, .entity = TEXT("Item"), .spelling = TEXT("beta")},
    };
    struct verify_orbit_value renamed_slots[] = {
        {.kind = VERIFY_ORBIT_ID, .entity = TEXT("Item"), .spelling = TEXT("omega")},
        {.kind = VERIFY_ORBIT_ID, .entity = TEXT("Item"), .spelling = TEXT("gamma")},
    };
    struct verify_orbit_value equal_slots[] = {
        {.kind = VERIFY_ORBIT_ID, .entity = TEXT("Item"), .spelling = TEXT("alpha")},
        {.kind = VERIFY_ORBIT_ID, .entity = TEXT("Item"), .spelling = TEXT("alpha")},
    };
    struct verify_orbit_state states[] = {
        {.slots = {.at = left_slots, .count = 2}},
        {.slots = {.at = renamed_slots, .count = 2}},
        {.slots = {.at = equal_slots, .count = 2}},
    };
    struct verify_orbit_representative reps[3] = {};
    struct slice error = {};
    for (size_t i = 0; i < 3; i++)
        if (!verify_orbit_encode(&states[i], &reps[i], &error))
            return false;

    struct slice scope = verify_orbit_receipt_scope(&reps[0]);
    return slice_equal(reps[0].bytes, reps[1].bytes)
           && !slice_equal(reps[0].bytes, reps[2].bytes)
           && reps[0].entity_count == 1
           && reps[0].entities[0].distinct == 2
           && reps[0].stored_ids == 2
           && slice_contains(scope, TEXT("symmetric in Id<Item> up to k=2, <= 2 stored ids"))
           && slice_contains(scope, TEXT("assumes runner equivariance"));
}

bool verify_test_symmetry(void) {
    return symmetry_test_report_guards() && symmetry_test_orbit_renaming();
}
