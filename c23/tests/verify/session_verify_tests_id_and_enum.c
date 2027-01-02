// session/verify/tests/id_and_enum.rs (LLP 1196 D2).
#include "../../compiler/selection/verify/symmetry.h"
#include "../../compiler/selection/verify/authored.h"
#include "session_verify_tests_support_program.h"

#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static bool session_verify_tests_id_and_enum_parse(const char *source, struct ast_file *file) {
    struct syntax_error error = {};
    return parser_parse_source(slice_of(source), 0, file, &error);
}

static bool session_verify_tests_id_and_enum_report_has(
    const struct verify_symmetry_report *report, const char *text) {
    EACH (reason, report->disabled_reasons)
        if (slice_contains(*reason, slice_of(text)))
            return true;
    return false;
}

static bool session_verify_tests_id_and_enum_symmetry_guards(void) {
    static const char eligible_source[] =
        "type Item = {\n"
        "  id: Id<Item>,\n"
        "  label: string,\n"
        "}\n"
        "component App:\n"
        "  state selected: Id<Item> = parseId<Item>(\"one\")\n"
        "  view:\n"
        "    text formatId(selected)\n";
    struct ast_file file = {};
    if (!session_verify_tests_id_and_enum_parse(eligible_source, &file))
        return false;

    struct verify_symmetry_report parsed = verify_symmetry_analyze_file(&file, true, false);
    if (verify_symmetry_report_eligible(&parsed)
        || !session_verify_tests_id_and_enum_report_has(&parsed, "parseId")
        || !session_verify_tests_id_and_enum_report_has(&parsed, "formatId"))
        return false;

    static const char clean_source[] =
        "type Item = { id: Id<Item>, label: string }\n"
        "component App:\n"
        "  view:\n"
        "    text \"ok\"\n";
    struct ast_file clean = {};
    if (!session_verify_tests_id_and_enum_parse(clean_source, &clean))
        return false;
    struct verify_symmetry_report clean_report =
        verify_symmetry_analyze_file(&clean, true, false);
    if (!verify_symmetry_report_eligible(&clean_report))
        return false;

    struct slice send = TEXT("type Item = { id: Id<Item> }\n"
                             "component App:\n"
                             "  mutation archived as shape number parallel\n"
                             "  action remove(id: Id<Item>):\n"
                             "    send archived = archive(id) key=formatId(id)\n"
                             "  view:\n"
                             "    text \"ok\"\n");
    struct ast_file raw = {}, formatted = {};
    struct slice plain = slice_replace(send, TEXT("formatId(id)"), TEXT("id"));
    if (!session_verify_tests_id_and_enum_parse(slice_c(plain), &raw)
        || !session_verify_tests_id_and_enum_parse(slice_c(send), &formatted))
        return false;
    struct verify_symmetry_report direct = verify_symmetry_analyze_file(&raw, true, false);
    struct verify_symmetry_report encoded = verify_symmetry_analyze_file(&formatted, true, false);
    if (!verify_symmetry_report_eligible(&direct)
        || !session_verify_tests_id_and_enum_report_has(&encoded, "formatId"))
        return false;

    struct verify_symmetry_report world_guard =
        verify_symmetry_analyze_file(&clean, false, false);
    if (verify_symmetry_report_eligible(&world_guard)
        || !session_verify_tests_id_and_enum_report_has(&world_guard, "guard (iii)"))
        return false;

    struct verify_symmetry_report collection_guard =
        verify_symmetry_analyze_file(&clean, true, true);
    return !verify_symmetry_report_eligible(&collection_guard)
           && session_verify_tests_id_and_enum_report_has(&collection_guard, "guard (iv)");
}

static struct verify_orbit_value session_verify_tests_id_and_enum_id(struct slice spelling) {
    return (struct verify_orbit_value){
        .kind = VERIFY_ORBIT_ID,
        .entity = TEXT("Item"),
        .spelling = spelling,
    };
}

static struct verify_orbit_representative session_verify_tests_id_and_enum_orbit(
    bool equal_ids, struct slice first, struct slice second) {
    struct verify_orbit_value record_values[] = {
        {.kind = VERIFY_ORBIT_PLAIN, .plain = {.kind = PLAN_VALUE_STR, .str = TEXT("Picked")}},
        session_verify_tests_id_and_enum_id(first),
        session_verify_tests_id_and_enum_id(equal_ids ? first : second),
    };
    struct verify_orbit_value slot = {
        .kind = VERIFY_ORBIT_RECORD,
        .items = &(struct verify_orbit_value_list){.at = record_values, .count = 3},
    };
    struct verify_orbit_value_list slots = {.at = &slot, .count = 1};
    struct verify_orbit_named_value url[] = {
        {.name = TEXT("id"), .value = session_verify_tests_id_and_enum_id(first)},
    };
    struct verify_orbit_value request_args[] = {
        session_verify_tests_id_and_enum_id(equal_ids ? first : second)};
    struct verify_orbit_group requests[] = {
        {.name = TEXT("getItem"),
         .args = {.at = request_args, .count = 1}},
    };
    struct verify_orbit_value event_args[] = {session_verify_tests_id_and_enum_id(first)};
    struct verify_orbit_group events[] = {
        {.name = TEXT("delivered"),
         .args = {.at = event_args, .count = 1}},
    };
    struct verify_orbit_state state = {
        .slots = slots,
        .url_params = {.at = url, .count = 1},
        .requests = {.at = requests, .count = 1},
        .world_events = {.at = events, .count = 1},
    };
    struct verify_orbit_representative representative = {};
    struct slice error = {};
    if (!verify_orbit_encode(&state, &representative, &error))
        return (struct verify_orbit_representative){};
    return representative;
}

static bool session_verify_tests_id_and_enum_orbit_preserves_identity_topology(void) {
    struct verify_orbit_representative first =
        session_verify_tests_id_and_enum_orbit(false, TEXT("alpha"), TEXT("beta"));
    struct verify_orbit_representative renamed =
        session_verify_tests_id_and_enum_orbit(false, TEXT("omega"), TEXT("gamma"));
    struct verify_orbit_representative equal =
        session_verify_tests_id_and_enum_orbit(true, TEXT("alpha"), TEXT("beta"));
    if (!first.bytes.length || !renamed.bytes.length || !equal.bytes.length)
        return false;
    if (!slice_equal(first.bytes, renamed.bytes)
        || memcmp(&first.digest, &renamed.digest, sizeof first.digest) != 0
        || slice_equal(first.bytes, equal.bytes))
        return false;

    struct slice scope = verify_orbit_receipt_scope(&first);
    return slice_contains(scope, TEXT("symmetric in Id<Item> up to k=2, <= 5 stored ids"))
           && slice_contains(scope, TEXT("assumes runner equivariance"));
}

static bool session_verify_tests_id_and_enum_write(struct slice path, struct slice contents) {
    struct file_error error = {};
    return file_write_text(path, contents, &error);
}

static bool session_verify_tests_id_and_enum_temp(struct slice *root) {
    struct slice pattern =
        format("{}/exact-id-enum-{}-XXXXXX", directory_temporary(), process_id());
    char *created = mkdtemp((char *)pattern.at);
    if (!created)
        return false;
    *root = slice_of(created);
    return true;
}

static bool session_verify_tests_id_and_enum_notes_dir(struct slice *out) {
    struct slice current = {};
    if (!directory_current(&current, nullptr))
        return false;
    EACH (ancestor, path_ancestors(current)) {
        struct slice candidate = path_join(*ancestor, TEXT("apps/notes"));
        if (path_is_file(path_join(candidate, TEXT("app.contract")))) {
            *out = candidate;
            return true;
        }
    }
    return false;
}

static bool session_verify_tests_id_and_enum_engine(
    struct slice app_dir, struct core_engine_core_engine **engine) {
    struct verify_app app = {};
    struct verify_collection_engine *collection = nullptr;
    struct slice error = {};
    return verify_prepare(app_dir, nullptr, false, &app, &error)
           && verify_make_engine(&app, engine, &collection, &error) && !collection;
}

static bool session_verify_tests_id_and_enum_find_node(
    struct core_engine_core_engine *engine, struct slice id, uint32_t *node) {
    struct api_question question = {.kind = API_QUESTION_FIND, .find = {.test_id = id}};
    struct answered answer = {};
    enum verdict error = VERDICT_ACCEPTED;
    if (!core_engine_core_engine_sync(engine, question, &answer, &error)
        || answer.kind != ANSWERED_NODE || !answer.node.some)
        return false;
    *node = answer.node.value;
    return true;
}

static struct api_work_data_capability *session_verify_tests_id_and_enum_http(
    struct api_work_data_capability_list *work, struct slice url, struct slice method) {
    EACH (item, *work)
        if (slice_is(item->url, slice_c(url))
            && (!method.length || slice_is(item->method, slice_c(method))))
            return item;
    return nullptr;
}

static bool session_verify_tests_id_and_enum_deliver_json(
    struct core_engine_core_engine *engine, struct api_work_data_capability *work,
    uint16_t status, struct slice body) {
    struct api_reply reply = {
        .kind = API_REPLY_RESPONSE,
        .response = {
            .status = status,
            .body = {.at = (uint8_t *)body.at, .count = (uint32_t)body.length},
        },
    };
    if (core_engine_core_engine_deliver(engine, &work->capability, reply) != VERDICT_ACCEPTED)
        return false;
    return core_engine_core_engine_run(engine) == VERDICT_ACCEPTED;
}

static bool session_verify_tests_id_and_enum_press(
    struct core_engine_core_engine *engine, uint32_t node) {
    struct api_event event = {.kind = API_EVENT_PRESS, .press = {.node = node}};
    return core_engine_core_engine_post(engine, event) == VERDICT_QUEUED
           && core_engine_core_engine_run(engine) == VERDICT_ACCEPTED;
}

static bool session_verify_tests_id_and_enum_wire_parity(void) {
    struct slice notes = {};
    struct core_engine_core_engine *engine = nullptr;
    if (!session_verify_tests_id_and_enum_notes_dir(&notes)
        || !session_verify_tests_id_and_enum_engine(notes, &engine))
        return false;
    struct slice opened = {};
    struct model_refusal refusal = {};
    if (!core_engine_core_engine_open(engine, TEXT("/notes/1"), &opened, &refusal))
        return false;
    struct api_work_data_capability_list work = core_engine_core_engine_take_work(engine);
    struct api_work_data_capability *detail = session_verify_tests_id_and_enum_http(
        &work, TEXT("https://notes.example/notes/1"), (struct slice){});
    if (!detail
        || !session_verify_tests_id_and_enum_deliver_json(
            engine, detail, 200, TEXT("{\"id\":1,\"title\":\"Groceries\"}")))
        return false;
    uint32_t save = 0;
    if (!session_verify_tests_id_and_enum_find_node(engine, TEXT("save"), &save)
        || !session_verify_tests_id_and_enum_press(engine, save))
        return false;
    struct api_work_data_capability_list patch_work = core_engine_core_engine_take_work(engine);
    struct api_work_data_capability *patch = session_verify_tests_id_and_enum_http(
        &patch_work, TEXT("https://notes.example/notes/1"), TEXT("PATCH"));
    if (!patch
        || !slice_equal((struct slice){(const char *)patch->body.at, patch->body.count},
                        TEXT("{\"id\":\"1\",\"title\":\"Groceries\"}")))
        return false;

    engine = nullptr;
    if (!session_verify_tests_id_and_enum_engine(notes, &engine)
        || !core_engine_core_engine_open(engine, TEXT("/notes/01"), &opened, &refusal))
        return false;
    work = core_engine_core_engine_take_work(engine);
    detail = session_verify_tests_id_and_enum_http(
        &work, TEXT("https://notes.example/notes/01"), (struct slice){});
    if (!detail
        || !session_verify_tests_id_and_enum_deliver_json(
            engine, detail, 200, TEXT("{\"id\":1,\"title\":\"Groceries\"}"))
        || !session_verify_tests_id_and_enum_find_node(engine, TEXT("save"), &save)
        || !session_verify_tests_id_and_enum_press(engine, save))
        return false;
    patch_work = core_engine_core_engine_take_work(engine);
    EACH (item, patch_work)
        if (slice_is(item->method, "PATCH"))
            return false;
    uint32_t title = 0;
    if (!session_verify_tests_id_and_enum_find_node(engine, TEXT("title"), &title))
        return false;
    struct api_event edit = {.kind = API_EVENT_TEXT, .text = {.node = title, .text = TEXT("Edited")}};
    if (core_engine_core_engine_post(engine, edit) != VERDICT_QUEUED
        || core_engine_core_engine_run(engine) != VERDICT_ACCEPTED
        || !session_verify_tests_id_and_enum_press(engine, save))
        return false;
    patch_work = core_engine_core_engine_take_work(engine);
    patch = session_verify_tests_id_and_enum_http(
        &patch_work, TEXT("https://notes.example/notes/01"), TEXT("PATCH"));
    if (!patch
        || !slice_equal((struct slice){(const char *)patch->body.at, patch->body.count},
                        TEXT("{\"id\":\"01\",\"title\":\"Edited\"}")))
        return false;

    engine = nullptr;
    if (!session_verify_tests_id_and_enum_engine(notes, &engine)
        || !core_engine_core_engine_open(engine, TEXT("/notes/1"), &opened, &refusal))
        return false;
    work = core_engine_core_engine_take_work(engine);
    detail = session_verify_tests_id_and_enum_http(
        &work, TEXT("https://notes.example/notes/1"), (struct slice){});
    if (!detail)
        return false;
    struct slice non_finite = TEXT("{\"id\":1e400,\"title\":\"Bad\"}");
    struct api_reply rejected = {
        .kind = API_REPLY_RESPONSE,
        .response = {
            .status = 200,
            .body = {.at = (uint8_t *)non_finite.at, .count = (uint32_t)non_finite.length},
        },
    };
    (void)core_engine_core_engine_deliver(engine, &detail->capability, rejected);
    (void)core_engine_core_engine_run(engine);
    if (!session_verify_tests_id_and_enum_find_node(engine, TEXT("save"), &save)
        || !session_verify_tests_id_and_enum_press(engine, save))
        return false;
    patch_work = core_engine_core_engine_take_work(engine);
    EACH (item, patch_work)
        if (slice_is(item->method, "PATCH"))
            return false;
    return true;
}

static bool session_verify_tests_id_and_enum_guard_run(
    struct slice root, struct slice contract, struct slice forma, struct slice test_source,
    uint32_t expected_assertions) {
    struct slice app_contract = path_join(root, TEXT("app.contract"));
    struct slice app_forma = path_join(root, TEXT("app.forma"));
    struct slice app_tests = path_join(root, TEXT("app.test.contract"));
    if (!session_verify_tests_id_and_enum_write(app_contract, contract)
        || !session_verify_tests_id_and_enum_write(app_forma, forma)
        || !session_verify_tests_id_and_enum_write(app_tests, test_source))
        return false;
    struct verify_app app = {};
    struct slice error = {};
    if (!verify_prepare(root, nullptr, false, &app, &error))
        return false;
    struct ast_file file = {};
    struct slice streams = {};
    bool present = false;
    if (!verify_authored_read(app.app, app.plan, app.map, &file, &streams, &present, &error)
        || !present || file.tests.count != 1)
        return false;
    struct contract_test_result result = {.report = true};
    struct syntax_span span = {};
    return contract_test_run(app.plan, app.map, app.collection, streams, &file,
                             &file.tests.at[0], &result, &span, &error)
           && result.assertions.count == expected_assertions;
}

static bool session_verify_tests_id_and_enum_save_guards(void) {
    struct slice notes = {}, contract = {}, forma = {}, root = {};
    if (!session_verify_tests_id_and_enum_notes_dir(&notes)
        || !file_read_text(path_join(notes, TEXT("app.contract")), &contract, nullptr)
        || !file_read_text(path_join(notes, TEXT("app.forma")), &forma, nullptr)
        || !session_verify_tests_id_and_enum_temp(&root))
        return false;
    struct slice guard =
        TEXT("let loaded = !pending(detail) && !failed(detail) && detail.id == openId");
    if (!slice_contains(contract, guard))
        return false;
    struct slice mutant_pending = TEXT("let loaded = !failed(detail)");
    struct slice mutant_failed = TEXT("let loaded = !pending(detail)");
    struct slice mutant_id = TEXT("let loaded = !pending(detail) && !failed(detail)");
    struct builder output = {};
    bool ok = true;
    const struct {
        struct slice replacement;
        struct slice test_source;
        uint32_t expected_assertions;
    } cases[] = {
        {guard, TEXT("test \"baseline pending\":\n"
                     "  at \"/notes/1\"\n"
                     "  before data\n"
                     "  tap \"save\"\n"
                     "  expect fetch \"https://notes.example/notes/1\" method PATCH times == 0\n"),
         0},
        {guard, TEXT("test \"baseline failed\":\n"
                     "  at \"/notes/1\"\n"
                     "  before data\n"
                     "  answer fetch \"https://notes.example/notes/1\" with 500 {\"id\":1,\"title\":\"Other\"}\n"
                     "  clock data\n"
                     "  tap \"save\"\n"
                     "  expect fetch \"https://notes.example/notes/1\" method PATCH times == 0\n"),
         0},
        {guard, TEXT("test \"baseline wrong id\":\n"
                     "  at \"/notes/1\"\n"
                     "  before data\n"
                     "  answer fetch \"https://notes.example/notes/1\" with 200 {\"id\":99,\"title\":\"Other\"}\n"
                     "  clock data\n"
                     "  tap \"save\"\n"
                     "  expect fetch \"https://notes.example/notes/1\" method PATCH times == 0\n"),
         0},
        {mutant_pending, TEXT("test \"dropped pending guard\":\n"
                              "  at \"/notes/1\"\n"
                              "  before data\n"
                              "  tap \"save\"\n"
                              "  expect fetch \"https://notes.example/notes/1\" method PATCH times == 1\n"),
         0},
        {mutant_failed, TEXT("test \"dropped failed guard\":\n"
                             "  at \"/notes/1\"\n"
                             "  before data\n"
                             "  answer fetch \"https://notes.example/notes/1\" with 500 {\"id\":1,\"title\":\"Other\"}\n"
                             "  clock data\n"
                             "  tap \"save\"\n"
                             "  expect fetch \"https://notes.example/notes/1\" method PATCH times == 1\n"),
         0},
        {mutant_id, TEXT("test \"dropped id guard\":\n"
                         "  at \"/notes/1\"\n"
                         "  before data\n"
                         "  answer fetch \"https://notes.example/notes/1\" with 200 {\"id\":99,\"title\":\"Other\"}\n"
                         "  clock data\n"
                         "  tap \"save\"\n"
                         "  expect fetch \"https://notes.example/notes/1\" method PATCH times == 1\n"),
         0},
    };
    for (uint32_t i = 0; ok && i < sizeof cases / sizeof cases[0]; i++) {
        output = (struct builder){};
        const char *at = strstr(contract.at, guard.at);
        if (!at) {
            ok = false;
            break;
        }
        size_t offset = (size_t)(at - contract.at);
        put(&output, (struct slice){contract.at, offset});
        put(&output, cases[i].replacement);
        put(&output, (struct slice){at + guard.length,
                                    contract.length - offset - guard.length});
        ok = session_verify_tests_id_and_enum_guard_run(
            root, built(&output), forma, cases[i].test_source, cases[i].expected_assertions);
    }
    struct file_error ignored = {};
    directory_remove_all(root, &ignored);
    return ok;
}

static const struct json *session_verify_tests_id_and_enum_envelope(
    struct json *document, const struct process_result *process, struct slice *error) {
    return verify_session_verify_tests_support_program_envelope(
        document, process->output, format("exit {}", process->code), process->errors, error);
}

static bool session_verify_tests_id_and_enum_run(
    struct slice binary, struct slice directory, const struct slice *args, uint32_t arg_count,
    struct process_result *out) {
    struct slice *words = allocate((arg_count + 1) * sizeof *words);
    words[0] = binary;
    for (uint32_t i = 0; i < arg_count; i++)
        words[i + 1] = args[i];
    struct process process = {
        .words = {.at = words, .count = arg_count + 1, .room = arg_count + 1},
        .directory = directory,
        .output = PROCESS_CAPTURED,
        .errors = PROCESS_CAPTURED,
    };
    struct file_error error = {};
    return process_run(&process, out, &error);
}

static const struct json *session_verify_tests_id_and_enum_finding(
    const struct json *envelope, struct slice id) {
    if (!envelope)
        return nullptr;
    const struct json *findings = json_get(envelope, TEXT("findings"));
    if (!findings || findings->kind != JSON_ARRAY)
        return nullptr;
    struct slice code = format("[{}]", id);
    for (uint32_t i = 0; i < findings->array.count; i++) {
        const struct json *finding = &findings->array.at[i];
        const struct json *found_id = json_get(finding, TEXT("id"));
        const struct json *actual = json_get(finding, TEXT("actual"));
        if (found_id && found_id->kind == JSON_STRING && slice_is(found_id->string, "check.finding")
            && actual && actual->kind == JSON_STRING && slice_equal(actual->string, code))
            return finding;
    }
    return nullptr;
}

static bool session_verify_tests_id_and_enum_compile_case(
    struct slice binary, struct slice root, struct slice source, struct slice expected_id,
    struct slice expected_message, struct slice second_message) {
    struct slice file = path_join(root, TEXT("app.contract"));
    if (!session_verify_tests_id_and_enum_write(file, source))
        return false;
    const struct slice args[] = {TEXT("check"), TEXT("linux"), TEXT("app.contract"), TEXT("--json")};
    struct process_result process = {};
    if (!session_verify_tests_id_and_enum_run(binary, root, args, 4, &process) || process.code == 0)
        return false;

    struct json document = {};
    struct slice error = {};
    const struct json *envelope =
        session_verify_tests_id_and_enum_envelope(&document, &process, &error);
    if (!envelope)
        return false;
    const struct json *finding = session_verify_tests_id_and_enum_finding(envelope, expected_id);
    const struct json *message = finding ? json_get(finding, TEXT("message")) : nullptr;
    struct slice message_text = {};
    bool matched = message && json_is_text(message, &message_text)
           && (!expected_message.length
               || slice_contains(message_text, expected_message))
           && (!second_message.length
               || slice_contains(message_text, second_message));
    if (!matched)
        print_error(format("expected {}: {}\n", expected_id, json_print(json_member(envelope, TEXT("findings")))));
    return matched;
}

static bool session_verify_tests_id_and_enum_compile_diagnostics(struct slice binary) {
    struct slice root = {};
    if (!session_verify_tests_id_and_enum_temp(&root))
        return false;
    static const struct {
        struct slice source;
        struct slice diagnostic;
        struct slice message;
        struct slice second_message;
    } cases[] = {
        {
            TEXT("type User = { id: Id<User> }\n"
                 "type Note = { id: Id<Note> }\n"
                 "fn sameNote(a: Id<Note>, b: Id<Note>) -> bool = a == b\n"
                 "component App:\n"
                 "  state user: User = User(id=parseId<User>(\"u\"))\n"
                 "  state note: Note = Note(id=parseId<Note>(\"n\"))\n"
                 "  derive bad = sameNote(user.id, note.id)\n"
                 "  view:\n"
                 "    text `${bad}`\n"),
            TEXT("type-id-mismatch"), TEXT("User"), TEXT("Note"),
        },
        {
            TEXT("type Note = { id: Id<Note, number> }\n"
                 "fn takesNum(id: Id<Note, number>) -> bool = id == id\n"
                 "component App:\n"
                 "  state s = parseId<Note, string>(\"1\")\n"
                 "  derive bad = takesNum(s)\n"
                 "  view:\n"
                 "    text `${bad}`\n"),
            TEXT("type-id-mismatch"), TEXT("number"), TEXT("string"),
        },
        {
            TEXT("component App:\n"
                 "  state a = parseId<Note, number>(1)\n"
                 "  state b = parseId<Note, number>(2)\n"
                 "  derive bad = a < b\n"
                 "  view:\n"
                 "    text `${bad}`\n"),
            TEXT("type-id-op"), (struct slice){}, (struct slice){},
        },
        {
            TEXT("component App:\n"
                 "  state a = parseId<Note, number>(1)\n"
                 "  derive bad = a + 1\n"
                 "  view:\n"
                 "    text `${bad}`\n"),
            TEXT("type-id-op"), (struct slice){}, (struct slice){},
        },
        {
            TEXT("component App:\n"
                 "  state a = parseId<Note, string>(\"abc\")\n"
                 "  view:\n"
                 "    text a.length\n"),
            TEXT("type-id-op"), TEXT("formatId"), (struct slice){},
        },
        {
            TEXT("component App:\n"
                 "  state a = parseId<Note, string>(\"abc\")\n"
                 "  view:\n"
                 "    text `${a}`\n"),
            TEXT("type-template-part"), TEXT("formatId"), (struct slice){},
        },
        {
            TEXT("type Note = { id: Id<Note>, title: string }\n"
                 "source allNotes() -> Note[]:\n"
                 "  url \"https://notes.example/notes\"\n"
                 "component App:\n"
                 "  resource notes = allNotes() as shape Note[] else empty()\n"
                 "  derive bad = sortBy(notes, n => n.id)\n"
                 "  view:\n"
                 "    text `${bad.length}`\n"),
            TEXT("type-id-op"), (struct slice){}, (struct slice){},
        },
        {
            TEXT("component App:\n"
                 "  state a = parseId<Note, string>(\"1\")\n"
                 "  derive bad = a == \"1\"\n"
                 "  view:\n"
                 "    text `${bad}`\n"),
            TEXT("type-id-raw"), (struct slice){}, (struct slice){},
        },
    };
    bool ok = true;
    for (uint32_t i = 0; ok && i < sizeof cases / sizeof cases[0]; i++)
        ok = session_verify_tests_id_and_enum_compile_case(
            binary, root, cases[i].source, cases[i].diagnostic, cases[i].message,
            cases[i].second_message);
    struct file_error ignored = {};
    directory_remove_all(root, &ignored);
    return ok;
}

static bool session_verify_tests_id_and_enum_enum_diagnostic(struct slice binary) {
    struct slice root = {};
    if (!session_verify_tests_id_and_enum_temp(&root))
        return false;
    bool ok = session_verify_tests_id_and_enum_compile_case(
        binary, root,
        TEXT("enum Draft = Clean | Editing(noteId: Id<Note, string>, text: string)\n"
             "component App:\n"
             "  state draft = Draft.Clean\n"
             "  derive label = match draft { case Clean => \"ok\" }\n"
             "  view:\n"
             "    text label\n"),
        TEXT("type-match-nonexhaustive"), TEXT("Editing"), (struct slice){});
    struct file_error ignored = {};
    directory_remove_all(root, &ignored);
    return ok;
}

static bool session_verify_tests_id_and_enum_verify_notes(struct slice binary) {
    struct slice app = {};
    if (!session_verify_tests_id_and_enum_notes_dir(&app))
        return false;
    const struct slice compile_args[] = {
        TEXT("check"), TEXT("linux"), TEXT("app.contract"), TEXT("--json"),
    };
    struct process_result compile = {};
    if (!session_verify_tests_id_and_enum_run(binary, app, compile_args, 4, &compile)
        || compile.code != 0)
        return false;
    struct json compile_document = {};
    struct slice compile_error = {};
    const struct json *compile_envelope =
        session_verify_tests_id_and_enum_envelope(&compile_document, &compile, &compile_error);
    if (!compile_envelope)
        return false;
    const struct json *compile_result = json_get(compile_envelope, TEXT("result"));
    const struct json *compile_ok =
        compile_result ? json_get(compile_result, TEXT("ok")) : nullptr;
    bool is_compile_ok = false;
    if (!compile_ok || !json_is_bool(compile_ok, &is_compile_ok) || !is_compile_ok)
        return false;

    struct slice path = path_join(app, TEXT("app.contract")), source = {};
    struct verify_symmetry_report report = {};
    struct compile_error_list errors = {};
    if (!file_read_text(path, &source, nullptr)
        || !verify_symmetry_analyze_source(path, source, app, true, false, &report, &errors)
        || verify_symmetry_report_eligible(&report)
        || !session_verify_tests_id_and_enum_report_has(&report, "guard (i)")
        || !session_verify_tests_id_and_enum_report_has(&report, "guard (ii)"))
        return false;

    struct json args = OBJECT({TEXT("merge"), json_text(TEXT("exact-state"))});
    struct cli_outcome receipt = verify_lib_run_with_prepared(app, &args, nullptr, nullptr, nullptr);
    if (receipt.findings.count)
        return false;
    const struct json *claims = json_get(&receipt.result, TEXT("claims"));
    if (!claims || claims->kind != JSON_ARRAY)
        return false;
    for (uint32_t i = 0; i < claims->array.count; i++) {
        const struct json *claim = &claims->array.at[i];
        const struct json *fact = json_get(claim, TEXT("fact"));
        struct slice fact_text = {};
        if (!fact || !json_is_text(fact, &fact_text)
            || !slice_is(fact_text, "no-runtime-error"))
            continue;
        const struct json *verdict = json_get(claim, TEXT("verdict"));
        const struct json *evidence = json_get(claim, TEXT("evidence"));
        const struct json *kind = evidence ? json_get(evidence, TEXT("kind")) : nullptr;
        const struct json *walk = evidence ? json_get(evidence, TEXT("walk")) : nullptr;
        const struct json *cut = walk ? json_get(walk, TEXT("cut")) : nullptr;
        const struct json *degraded = walk ? json_get(walk, TEXT("exact_degraded")) : nullptr;
        struct slice verdict_text = {}, kind_text = {};
        uint64_t cut_value = 0;
        if (!verdict || !json_is_text(verdict, &verdict_text) || !slice_is(verdict_text, "held")
            || !kind || !json_is_text(kind, &kind_text) || !cut || !json_is_u64(cut, &cut_value)
            || cut_value != 0)
            return false;
#if EXACT_NATIVE
        return slice_is(kind_text, "tested") && degraded && degraded->kind == JSON_ARRAY
               && degraded->array.count == 2
               && slice_is(degraded->array.at[0].string, "canonical projection is degraded")
               && slice_is(degraded->array.at[1].string, "CoreEngine.native is opaque");
#else
        return slice_is(kind_text, "exhaustive")
               && (!degraded || (degraded->kind == JSON_ARRAY && degraded->array.count == 0));
#endif
    }
    return false;
}

bool verify_test_session_verify_tests_id_and_enum(void) {
    struct slice executable = {}, binary = {};
    struct file_error ignored = {};
    if (!program_path(&executable, &ignored)
        || !verify_session_verify_tests_support_program_exact(executable, &binary))
        return false;
    bool ok = true;
#define ID_CASE(call) \
    if (!session_verify_tests_id_and_enum_##call) { \
        fprintf(stderr, "ID/enum failed: %s\n", #call); \
        ok = false; \
    }
    ID_CASE(symmetry_guards())
    ID_CASE(orbit_preserves_identity_topology())
    ID_CASE(compile_diagnostics(binary))
    ID_CASE(enum_diagnostic(binary))
    ID_CASE(verify_notes(binary))
    ID_CASE(wire_parity())
    ID_CASE(save_guards())
#undef ID_CASE
    return ok;
}
