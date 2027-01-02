// cli/src/ops/dev.rs and dev/ios.rs: Apple development builds and launches.
#include "dev-apple.h"
#include "dev-apple-build.h"
#include "dev-apple-ios.h"
#include "dev-desktop-process.h"
#include "../base/command.h"
#include "../base/file.h"
#include "../delivery/delivery.h"
#include "../diag/diag.h"
#include <stdio.h>
#include <string.h>
#if !defined(_WIN32)
#include <unistd.h>
#endif

struct apple_simulator {
    struct slice udid, name, runtime, state, device_type;
    uint32_t major, minor, patch;
};
LIST(apple_simulator_list, struct apple_simulator);
static bool apple_process(struct slice_list words, struct slice directory,
                          struct process_result *result, struct slice *error);
static struct slice apple_text_arg(const struct cli_session_params *params, struct slice name);
static bool apple_flag(const struct cli_session_params *params, struct slice name);
static bool apple_same_name_matches(const struct apple_simulator_list *items, struct slice wanted,
                                    struct slice name);

static bool apple_refuse(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

static struct slice apple_member_text(const struct json *object, struct slice key) {
    const struct json *value = json_get(object, key);
    return value && value->kind == JSON_STRING ? value->string : (struct slice){};
}

static uint32_t apple_version_part(struct slice text) {
    uint32_t value = 0;
    if (!text.length)
        return 0;
    for (uint32_t i = 0; i < text.length; i++) {
        if (text.at[i] < '0' || text.at[i] > '9')
            return 0;
        value = value * 10 + (uint32_t)(text.at[i] - '0');
    }
    return value;
}

static void apple_version(struct slice runtime, uint32_t *major, uint32_t *minor,
                          uint32_t *patch) {
    struct slice rest = {};
    *major = *minor = *patch = 0;
    if (!slice_strip_prefix(runtime, TEXT("com.apple.CoreSimulator.SimRuntime.iOS-"), &rest))
        return;
    struct slice first = {}, tail = {}, second = {}, last = {};
    if (!slice_split_once(rest, TEXT("-"), &first, &tail))
        return;
    *major = apple_version_part(first);
    if (!slice_split_once(tail, TEXT("-"), &second, &last)) {
        *minor = apple_version_part(tail);
        return;
    }
    *minor = apple_version_part(second);
    *patch = apple_version_part(last);
}

static bool apple_simulator_order(const struct apple_simulator *a,
                                  const struct apple_simulator *b,
                                  struct slice remembered) {
    bool a_booted = slice_equal(a->state, TEXT("Booted"));
    bool b_booted = slice_equal(b->state, TEXT("Booted"));
    if (a_booted != b_booted)
        return a_booted;
    bool a_remembered = slice_equal(a->udid, remembered);
    bool b_remembered = slice_equal(b->udid, remembered);
    if (a_remembered != b_remembered)
        return a_remembered;
    if (a->major != b->major)
        return a->major > b->major;
    if (a->minor != b->minor)
        return a->minor > b->minor;
    if (a->patch != b->patch)
        return a->patch > b->patch;
    uint32_t common = a->name.length < b->name.length ? a->name.length : b->name.length;
    int order = memcmp(a->name.at, b->name.at, common);
    return order ? order < 0 : a->name.length < b->name.length;
}

static void apple_sort_simulators(struct apple_simulator_list *items, struct slice remembered) {
    for (uint32_t i = 1; i < items->count; i++) {
        struct apple_simulator item = items->at[i];
        uint32_t j = i;
        while (j && apple_simulator_order(&item, &items->at[j - 1], remembered)) {
            items->at[j] = items->at[j - 1];
            j--;
        }
        items->at[j] = item;
    }
}

static struct slice apple_remembered(struct slice app) {
    struct slice path = path_join(path_join(app, TEXT(".exact")), TEXT("simulator"));
    struct slice text = {};
    return file_read_text(path, &text, nullptr) ? slice_trim(text) : (struct slice){};
}

static bool apple_remember(struct slice app, struct slice udid, struct slice *error) {
    struct slice directory = path_join(app, TEXT(".exact"));
    struct slice path = path_join(directory, TEXT("simulator"));
    struct slice temporary = path_join(directory, format(".simulator.tmp.{}", process_id()));
    struct file_error io = {};
    if (!directory_make_all(directory, &io)) {
        *error = format("create `{}`: {}", directory, io.text);
        return false;
    }
    if (!file_write_text(temporary, format("{}\n", udid), &io)) {
        *error = format("write `{}`: {}", temporary, io.text);
        return false;
    }
    if (!file_rename(temporary, path, &io)) {
        *error = format("remember simulator in `{}`: {}", path, io.text);
        return false;
    }
    return true;
}

static bool apple_inventory(struct apple_simulator_list *items, struct slice *error) {
    struct slice_list words = TEXTS(TEXT("xcrun"), TEXT("simctl"), TEXT("list"), TEXT("devices"),
                                    TEXT("available"), TEXT("-j"));
    struct process_result result = {};
    if (!apple_process(words, (struct slice){}, &result, error))
        return false;
    if (result.code != 0) {
        *error = format("cannot enumerate available iOS simulators: {}", result.errors);
        return false;
    }
    struct json root = {};
    if (!delivery_parse_json(result.output, &root, error))
        return false;
    const struct json *devices = json_get(&root, TEXT("devices"));
    if (!devices || devices->kind != JSON_OBJECT) {
        *error = TEXT("simctl device inventory has no devices object");
        return false;
    }
    EACH (runtime, devices->object) {
        uint32_t major, minor, patch;
        apple_version(runtime->key, &major, &minor, &patch);
        if (major < 16)
            continue;
        if (runtime->value.kind != JSON_ARRAY)
            continue;
        EACH (row, runtime->value.array) {
            if (row->kind != JSON_OBJECT)
                continue;
            bool available = true;
            const struct json *available_value = json_get(row, TEXT("isAvailable"));
            if (available_value && available_value->kind == JSON_BOOL)
                available = available_value->boolean;
            struct slice udid = apple_member_text(row, TEXT("udid"));
            struct slice name = apple_member_text(row, TEXT("name"));
            if (!available || !udid.length || !name.length || slice_starts(name, TEXT("exact3-")))
                continue;
            PUSH(items, ((struct apple_simulator){
                            .udid = udid,
                            .name = name,
                            .runtime = runtime->key,
                            .state = apple_member_text(row, TEXT("state")),
                            .device_type = apple_member_text(row, TEXT("deviceTypeIdentifier")),
                            .major = major,
                            .minor = minor,
                            .patch = patch,
                        }));
        }
    }
    return true;
}

static bool apple_tty(void) {
#if !defined(_WIN32)
    return isatty(STDIN_FILENO) && isatty(STDOUT_FILENO);
#else
    return false;
#endif
}

static bool apple_pick(const struct apple_simulator_list *items, struct slice remembered,
                       uint32_t *selected, struct slice *error) {
    if (!items->count) {
        *error = TEXT("no available iOS 16+ simulator was found; install an iOS Simulator runtime in Xcode");
        return false;
    }
    fprintf(stderr, "\nSelect an iOS Simulator:\n");
    for (uint32_t i = 0; i < items->count; i++) {
        const struct apple_simulator *item = &items->at[i];
        fprintf(stderr, "  %u) %.*s (%.*s, %.*s)%s%s\n", i + 1,
                (int)item->name.length, item->name.at, (int)item->runtime.length, item->runtime.at,
                (int)item->udid.length, item->udid.at,
                slice_equal(item->state, TEXT("Booted")) ? " [booted]" : "",
                slice_equal(item->udid, remembered) ? " [last]" : "");
    }
    fprintf(stderr, "Enter 1-%u (default 1, q to cancel): ", items->count);
    fflush(stderr);
    struct slice line = {};
    struct file_error io = {};
    if (!input_read_line(&line, &io)) {
        *error = format("cannot read simulator selection: {}", io.text);
        return false;
    }
    line = slice_trim(line);
    if (slice_is_ignore_case(line, "q")) {
        *error = TEXT("simulator selection cancelled");
        return false;
    }
    if (!line.length) {
        *selected = 0;
        return true;
    }
    uint32_t number = 0;
    for (uint32_t i = 0; i < line.length; i++) {
        if (line.at[i] < '0' || line.at[i] > '9') {
            *error = format("invalid simulator selection `{}`", line);
            return false;
        }
        number = number * 10 + (uint32_t)(line.at[i] - '0');
    }
    if (!number || number > items->count) {
        *error = format("selection {} is out of range 1..={}", number, items->count);
        return false;
    }
    *selected = number - 1;
    return true;
}

static const struct json *apple_arg(const struct cli_session_params *params, struct slice name) {
    const struct json *value = json_get(&params->args, name);
    return value && value->kind != JSON_NULL ? value : nullptr;
}

static struct slice apple_text_arg(const struct cli_session_params *params, struct slice name) {
    const struct json *value = apple_arg(params, name);
    return value && value->kind == JSON_STRING ? value->string : (struct slice){};
}

static bool apple_flag(const struct cli_session_params *params, struct slice name) {
    EACH (arg, params->argv)
        if (slice_equal(*arg, name))
            return true;
    return false;
}

static bool apple_process(struct slice_list words, struct slice directory,
                          struct process_result *result, struct slice *error) {
    struct file_error io = {};
    if (process_run(&(struct process){.words = words,
                                      .directory = directory,
                                      .output = PROCESS_CAPTURED,
                                      .errors = PROCESS_CAPTURED},
                    result, &io))
        return true;
    *error = format("could not start {}: {}", words.count ? words.at[0] : TEXT("process"), io.text);
    return false;
}

static bool apple_sign_simulator(struct slice bundle, struct slice directory,
                                 struct slice *error) {
    struct slice_list words =
        TEXTS(TEXT("/usr/bin/codesign"), TEXT("--force"), TEXT("--sign"), TEXT("-"));
    PUSH(&words, bundle);
    struct process_result result = {};
    if (!apple_process(words, directory, &result, error))
        return false;
    if (result.code != 0)
        return apple_refuse(error, format("ad-hoc sign iOS development bundle `{}`: {}",
                                          bundle, result.errors));
    return true;
}

static bool apple_simulator(const struct cli_session_params *params, struct slice *udid,
                            struct slice *error) {
#if !defined(__APPLE__)
    (void)params;
    (void)udid;
    *error = TEXT("iOS development requires macOS with Xcode command-line tools.");
    return false;
#else
    struct apple_simulator_list items = {};
    if (!apple_inventory(&items, error))
        return false;
    struct slice remembered = apple_remembered(params->cwd);
    apple_sort_simulators(&items, remembered);
    struct slice wanted = apple_text_arg(params, TEXT("sim"));
    if (!wanted.length)
        wanted = environment(TEXT("EXACT_SIM")).value;
    bool force_pick = apple_flag(params, TEXT("--pick"));
    uint32_t chosen = 0;
    if (force_pick) {
        if (!apple_tty()) {
            *error = TEXT("`--pick` requires an interactive terminal (it cannot be used with --once or redirected stdio)");
            return false;
        }
        if (!apple_pick(&items, remembered, &chosen, error))
            return false;
    } else if (wanted.length) {
        uint32_t exact = UINT32_MAX, substring = UINT32_MAX, matches = 0;
        for (uint32_t i = 0; i < items.count; i++) {
            if (slice_equal(items.at[i].udid, wanted) || slice_equal(items.at[i].name, wanted)) {
                exact = i;
                break;
            }
            if (slice_contains(slice_lower(items.at[i].name), slice_lower(wanted))) {
                substring = i;
                matches++;
            }
        }
        if (exact != UINT32_MAX)
            chosen = exact;
        else if (substring != UINT32_MAX
                 && (matches == 1 || apple_same_name_matches(&items, wanted,
                                                             items.at[substring].name)))
            chosen = substring;
        else if (substring != UINT32_MAX && apple_tty()) {
            if (!apple_pick(&items, remembered, &chosen, error))
                return false;
        } else if (substring != UINT32_MAX) {
            *error = format("multiple iOS Simulators match `{}`; pass an exact UDID or name, or use --pick on a TTY", wanted);
            return false;
        } else {
            *error = format("no available iOS Simulator matches `{}`", wanted);
            return false;
        }
    } else {
        bool any_iphone = false;
        for (uint32_t i = 0; i < items.count; i++)
            any_iphone |= slice_starts(items.at[i].name, TEXT("iPhone"))
                          || slice_contains(items.at[i].device_type, TEXT("iPhone"));
        uint32_t booted = UINT32_MAX, booted_count = 0, remembered_index = UINT32_MAX,
                 first_eligible = UINT32_MAX;
        for (uint32_t i = 0; i < items.count; i++) {
            bool iphone = slice_starts(items.at[i].name, TEXT("iPhone"))
                          || slice_contains(items.at[i].device_type, TEXT("iPhone"));
            if (any_iphone && !iphone)
                continue;
            if (first_eligible == UINT32_MAX)
                first_eligible = i;
            if (slice_equal(items.at[i].udid, remembered))
                remembered_index = i;
            if (slice_equal(items.at[i].state, TEXT("Booted"))) {
                booted = i;
                booted_count++;
            }
        }
        if (booted_count == 1)
            chosen = booted;
        else if (booted_count > 1 && remembered_index != UINT32_MAX
                 && slice_equal(items.at[remembered_index].state, TEXT("Booted")))
            chosen = remembered_index;
        else if (booted_count > 1 && apple_tty()) {
            if (!apple_pick(&items, remembered, &chosen, error))
                return false;
        } else if (booted_count > 1) {
            *error = TEXT("multiple iOS Simulators are booted; pass --sim <udid|name> or use --pick on a TTY");
            return false;
        } else if (remembered_index != UINT32_MAX)
            chosen = remembered_index;
        else if (first_eligible != UINT32_MAX) {
            chosen = first_eligible;
            for (uint32_t i = 0; i < items.count; i++) {
                bool iphone = slice_starts(items.at[i].name, TEXT("iPhone"))
                              || slice_contains(items.at[i].device_type, TEXT("iPhone"));
                bool pro = slice_ends(items.at[i].device_type, TEXT("-Pro"))
                           || slice_ends(items.at[i].name, TEXT(" Pro"));
                if ((!any_iphone || iphone) && pro) {
                    chosen = i;
                    break;
                }
            }
        }
        else {
            *error = TEXT("no eligible iOS Simulator was found");
            return false;
        }
    }
    *udid = items.at[chosen].udid;
    return apple_remember(params->cwd, *udid, error);
#endif
}

static bool apple_same_name_matches(const struct apple_simulator_list *items, struct slice wanted,
                                    struct slice name) {
    struct slice needle = slice_lower(wanted);
    for (uint32_t i = 0; i < items->count; i++)
        if (slice_contains(slice_lower(items->at[i].name), needle)
            && !slice_equal(items->at[i].name, name))
            return false;
    return true;
}

struct dev_apple_session {
    struct cli_session_params params;
    struct slice platform;
    struct dev_apple_macos_product product;
    struct dev_apple_ios_product ios_product;
    struct slice simulator;
    struct dev_desktop_process process;
    uint64_t generation;
    bool started, ended;
};

struct dev_apple_session *dev_apple_session_open(const struct cli_session_params *params,
                                                 struct slice platform, struct slice *error) {
    if (error)
        *error = (struct slice){};
    if (!params || !error || !slice_in(platform, "ios", "macos")) {
        if (error)
            *error = TEXT("Apple development session requires an iOS or macOS platform.");
        return nullptr;
    }
    struct dev_apple_session *session = allocate(sizeof *session);
    *session = (struct dev_apple_session){.params = *params,
                                          .platform = slice_copy(platform),
                                          .generation = 1};
    return session;
}

bool dev_apple_session_select_simulator(struct dev_apple_session *session, struct slice *udid,
                                        struct slice *error) {
    if (!session || !udid || !error)
        return false;
    *udid = (struct slice){};
    *error = (struct slice){};
    if (session->ended)
        return apple_refuse(error, TEXT("Apple development session is closed."));
    if (!slice_equal(session->platform, TEXT("ios")))
        return apple_refuse(error, TEXT("simulator selection is available only to an iOS development session."));
    if (!apple_simulator(&session->params, &session->simulator, error))
        return false;
    *udid = session->simulator;
    return true;
}

bool dev_apple_session_start(struct dev_apple_session *session, struct slice *error) {
    if (!session || !error)
        return false;
    *error = (struct slice){};
    if (session->ended)
        return apple_refuse(error, TEXT("Apple development session is closed."));
    if (session->started)
        return true;
    if (slice_equal(session->platform, TEXT("ios"))) {
        if (!dev_apple_build_ios(&session->params, session->generation, &session->ios_product, error))
            return false;
        if (apple_flag(&session->params, TEXT("--once")))
            return true;
        if (!session->simulator.length
            && !apple_simulator(&session->params, &session->simulator, error))
            return false;
        if (!apple_sign_simulator(session->ios_product.bundle, session->params.cwd, error))
            return false;
        struct slice_list boot = TEXTS(TEXT("xcrun"), TEXT("simctl"), TEXT("boot"));
        PUSH(&boot, session->simulator);
        struct process_result result = {};
        if (!apple_process(boot, session->params.cwd, &result, error))
            return false;
        struct slice_list wait = TEXTS(TEXT("xcrun"), TEXT("simctl"), TEXT("bootstatus"));
        PUSH(&wait, session->simulator);
        PUSH(&wait, TEXT("-b"));
        if (!apple_process(wait, session->params.cwd, &result, error))
            return false;
        if (result.code != 0)
            return apple_refuse(error, format("wait for iOS Simulator {} to boot: {}",
                                              session->simulator, result.errors));
        struct slice_list install = TEXTS(TEXT("xcrun"), TEXT("simctl"), TEXT("install"));
        PUSH(&install, session->simulator);
        PUSH(&install, session->ios_product.bundle);
        if (!apple_process(install, session->params.cwd, &result, error))
            return false;
        if (result.code != 0)
            return apple_refuse(error, format("install iOS development bundle on Simulator {}: {}",
                                               session->simulator, result.errors));
        struct slice_list launch = TEXTS(TEXT("xcrun"), TEXT("simctl"), TEXT("launch"));
        PUSH(&launch, session->simulator);
        PUSH(&launch, session->ios_product.identifier);
        if (!apple_process(launch, session->params.cwd, &result, error))
            return false;
        if (result.code != 0)
            return apple_refuse(error, format("launch iOS development app {} on Simulator {}: {}",
                                               session->ios_product.identifier, session->simulator,
                                               result.errors));
        session->started = true;
        return true;
    }
    if (!dev_apple_build_macos(&session->params, session->generation, &session->product, error))
        return false;
    if (!apple_flag(&session->params, TEXT("--once"))) {
        struct file_error io = {};
        if (!dev_desktop_process_start(&session->process, session->product.executable,
                                       (struct slice_list){}, session->params.cwd, &io))
            return apple_refuse(error, format("start macOS app `{}`: {}", session->product.bundle, io.text));
    }
    session->started = true;
    return true;
}

bool dev_apple_session_reload(struct dev_apple_session *session, struct slice *error) {
    if (!session || !error)
        return false;
    *error = (struct slice){};
    if (session->ended)
        return apple_refuse(error, TEXT("Apple development session is closed."));
    if (slice_equal(session->platform, TEXT("ios"))) {
        if (!session->started)
            return apple_refuse(error, TEXT("start the iOS development app before reloading it."));
        struct dev_apple_ios_product next = {};
        uint64_t next_generation = session->generation + 1;
        if (!dev_apple_build_ios(&session->params, next_generation, &next, error))
            return false;
        if (!apple_sign_simulator(next.bundle, session->params.cwd, error))
            goto discard;
        struct process_result result = {};
        struct slice_list install = TEXTS(TEXT("xcrun"), TEXT("simctl"), TEXT("install"));
        PUSH(&install, session->simulator);
        PUSH(&install, next.bundle);
        if (!apple_process(install, session->params.cwd, &result, error))
            goto discard;
        if (result.code != 0) {
            apple_refuse(error, format("install reloaded iOS bundle on Simulator {}: {}",
                                       session->simulator, result.errors));
            goto discard;
        }
        struct slice_list launch =
            TEXTS(TEXT("xcrun"), TEXT("simctl"), TEXT("launch"),
                  TEXT("--terminate-running-process"));
        PUSH(&launch, session->simulator);
        PUSH(&launch, next.identifier);
        if (!apple_process(launch, session->params.cwd, &result, error))
            goto discard;
        if (result.code != 0) {
            apple_refuse(error, format("launch reloaded iOS app on Simulator {}: {}",
                                       session->simulator, result.errors));
            goto discard;
        }
        session->generation = next_generation;
        session->ios_product = next;
        return true;

    discard: {
        struct file_error cleanup = {};
        if (!directory_remove_all(next.bundle, &cleanup))
            *error = format("{}; cannot remove failed staged iOS reload `{}`: {}",
                            *error, next.bundle, cleanup.text);
        return false;
    }
    }
    struct dev_apple_macos_product prior = session->product;
    struct dev_apple_macos_product next = {};
    uint64_t next_generation = session->generation + 1;
    if (!dev_apple_build_macos(&session->params, next_generation, &next, error))
        return false;
    if (session->process.owned) {
        struct file_error io = {};
        if (!dev_desktop_process_terminate(&session->process, &io))
            return apple_refuse(error, format("stop prior macOS app process: {}", io.text));
    }
    if (!apple_flag(&session->params, TEXT("--once"))) {
        struct file_error io = {};
        if (!dev_desktop_process_start(&session->process, next.executable,
                                       (struct slice_list){}, session->params.cwd, &io)) {
            struct file_error restore = {};
            if (!dev_desktop_process_start(&session->process, prior.executable,
                                           (struct slice_list){}, session->params.cwd, &restore))
                return apple_refuse(error, format("new macOS app failed to start: {}; prior app restore failed: {}",
                                                  io.text, restore.text));
            return apple_refuse(error, format("new macOS app failed to start; prior app restored: {}",
                                              io.text));
        }
    }
    session->generation = next_generation;
    session->product = next;
    session->started = true;
    return true;
}

bool dev_apple_session_logs(struct dev_apple_session *session, struct slice *logs,
                            struct slice *error) {
    if (!session || !logs || !error)
        return false;
    *logs = (struct slice){};
    *error = (struct slice){};
    if (session->ended)
        return apple_refuse(error, TEXT("Apple development session is closed."));
    if (!session->started || !session->product.executable.length)
        return apple_refuse(error, TEXT("launch the macOS development app before reading its logs."));
    if (!session->process.owned)
        return apple_refuse(error, TEXT("this Apple session has no owned running process."));
    struct slice predicate = format("processIdentifier == {}", (int64_t)session->process.native);
    struct slice_list words = TEXTS(TEXT("/usr/bin/log"), TEXT("show"), TEXT("--last"), TEXT("5m"),
                                    TEXT("--style"), TEXT("compact"), TEXT("--predicate"));
    PUSH(&words, predicate);
    struct process_result result = {};
    struct file_error io = {};
    if (!process_run(&(struct process){.words = words,
                                       .output = PROCESS_CAPTURED,
                                       .errors = PROCESS_CAPTURED},
                     &result, &io))
        return apple_refuse(error, format("read macOS development logs: {}", io.text));
    if (result.code != 0) {
        *error = result.errors.length ? result.errors : TEXT("macOS log show failed");
        return false;
    }
    *logs = result.output;
    return true;
}

bool dev_apple_session_end(struct dev_apple_session *session, struct slice *error) {
    if (!session || !error)
        return false;
    *error = (struct slice){};
    if (session->ended)
        return true;
    if (session->started && slice_equal(session->platform, TEXT("ios"))) {
        struct slice_list stop = TEXTS(TEXT("xcrun"), TEXT("simctl"), TEXT("terminate"));
        PUSH(&stop, session->simulator);
        PUSH(&stop, session->ios_product.identifier);
        struct process_result result = {};
        if (!apple_process(stop, session->params.cwd, &result, error))
            return false;
        if (result.code != 0)
            return apple_refuse(error, format("stop iOS development app on Simulator {}: {}",
                                               session->simulator, result.errors));
    }
    if (session->process.owned) {
        struct file_error io = {};
        if (!dev_desktop_process_terminate(&session->process, &io))
            return apple_refuse(error, format("stop owned macOS app process: {}", io.text));
        if (!dev_desktop_process_dispose(&session->process, &io))
            return apple_refuse(error, format("dispose owned macOS app process: {}", io.text));
    }
    session->ended = true;
    return true;
}

bool dev_apple_session_key_run(struct dev_apple_session *session, enum dev_apple_key key,
                               struct slice *error) {
    if (!session || !error)
        return false;
    *error = (struct slice){};
    switch (key) {
    case DEV_APPLE_RELOAD:
        return dev_apple_session_reload(session, error);
    case DEV_APPLE_ONCE:
        if (slice_equal(session->platform, TEXT("ios"))) {
            struct dev_apple_ios_product next = {};
            uint64_t generation = session->generation + 1;
            if (!dev_apple_build_ios(&session->params, generation, &next, error))
                return false;
            session->generation = generation;
            session->ios_product = next;
            return true;
        }
        {
            struct dev_apple_macos_product next = {};
            uint64_t generation = session->generation + 1;
            if (!dev_apple_build_macos(&session->params, generation, &next, error))
                return false;
            session->generation = generation;
            session->product = next;
            return true;
        }
    case DEV_APPLE_QUIT:
        return dev_apple_session_end(session, error);
    }
    return apple_refuse(error, TEXT("unknown Apple development key"));
}

bool dev_apple_run(const struct cli_session_params *params, struct slice platform,
                  struct slice *error) {
    if (!params || !error)
        return false;
    *error = (struct slice){};
    if (!slice_in(platform, "ios", "macos")) {
        *error = format("unsupported Apple development platform `{}`", platform);
        return false;
    }
    if (!path_is_file(path_join(params->cwd, TEXT("app.contract")))) {
        *error = TEXT("no `app.contract` in the current directory");
        return false;
    }
    struct dev_apple_session *session = dev_apple_session_open(params, platform, error);
    if (!session)
        return false;
    if (!dev_apple_session_start(session, error))
        return false;
    return !apple_flag(params, TEXT("--once")) || dev_apple_session_end(session, error);
}

bool dev_apple_select_simulator(const struct cli_session_params *params, struct slice *udid,
                                struct slice *error) {
    if (error)
        *error = (struct slice){};
    if (!params || !udid || !error) {
        if (error)
            *error = TEXT("simulator selection requires session parameters and output pointers");
        return false;
    }
#if !defined(__APPLE__)
    *error = TEXT("iOS Simulator selection requires macOS with Xcode command-line tools.");
    return false;
#endif
    return apple_simulator(params, udid, error);
}

bool dev_apple_key_run(const struct cli_session_params *params, struct slice platform,
                       enum dev_apple_key key, struct slice *error) {
    if (key == DEV_APPLE_QUIT)
        return true;
    if (key == DEV_APPLE_RELOAD)
        return dev_apple_run(params, platform, error);
    if (key == DEV_APPLE_ONCE)
        return dev_apple_run(params, platform, error);
    *error = TEXT("unknown Apple development key");
    return false;
}
