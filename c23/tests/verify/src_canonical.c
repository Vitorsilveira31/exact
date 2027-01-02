#include "src_canonical.h"

#include <dirent.h>
#include <stdio.h>
#include <sys/stat.h>
#include <string.h>
#include <unistd.h>

static struct slice session_verify_src_canonical_trim(struct slice line) {
    while (line.length && (line.at[0] == ' ' || line.at[0] == '\t' || line.at[0] == '\r'))
        line = slice_range(line, 1, line.length);
    while (line.length && (line.at[line.length - 1] == ' ' || line.at[line.length - 1] == '\t'
                           || line.at[line.length - 1] == '\r'))
        line = slice_range(line, 0, line.length - 1);
    return line;
}

static int32_t session_verify_src_canonical_braces(struct slice line) {
    int32_t delta = 0;
    bool in_string = false, escape = false;
    for (uint32_t i = 0; i < line.length; i++) {
        char c = line.at[i];
        if (in_string) {
            if (escape)
                escape = false;
            else if (c == '\\')
                escape = true;
            else if (c == '"')
                in_string = false;
            continue;
        }
        if (c == '"')
            in_string = true;
        else if (c == '{')
            delta++;
        else if (c == '}')
            delta--;
    }
    return delta;
}

static struct slice session_verify_src_canonical_without_comment(struct slice line) {
    for (uint32_t i = 0; i + 1 < line.length; i++)
        if (line.at[i] == '/' && line.at[i + 1] == '/')
            return slice_range(line, 0, i);
    return line;
}

static struct slice session_verify_src_canonical_static_name(struct slice line) {
    static const struct slice visibility[] = {
        TEXT("pub(crate) "), TEXT("pub(super) "), TEXT("pub(self) "), TEXT("pub "),
    };
    for (size_t i = 0; i < sizeof visibility / sizeof visibility[0]; i++)
        if (slice_starts(line, visibility[i])) {
            line = slice_range(line, visibility[i].length, line.length);
            break;
        }
    if (!slice_starts(line, TEXT("static ")))
        return (struct slice){};
    line = session_verify_src_canonical_trim(slice_range(line, 7, line.length));
    if (slice_starts(line, TEXT("mut ")))
        line = session_verify_src_canonical_trim(slice_range(line, 4, line.length));
    uint32_t colon = 0;
    while (colon < line.length && line.at[colon] != ':')
        colon++;
    if (colon == line.length)
        return (struct slice){};
    struct slice name = session_verify_src_canonical_trim(slice_range(line, 0, colon));
    if (!name.length || name.at[0] < 'A' || name.at[0] > 'Z')
        return (struct slice){};
    for (uint32_t i = 0; i < name.length; i++)
        if (!((name.at[i] >= 'A' && name.at[i] <= 'Z') || (name.at[i] >= '0' && name.at[i] <= '9')
              || name.at[i] == '_'))
            return (struct slice){};
    return name;
}

struct session_verify_src_canonical_static_list
session_verify_src_canonical_scan_statics(struct slice path, struct slice source) {
    struct session_verify_src_canonical_static_list found = {};
    bool pending_cfg_test = false;
    bool skipping_test_block = false;
    int32_t brace_depth = 0, skip_depth = 0;
    uint32_t start = 0, line_number = 1;
    for (uint32_t i = 0; i <= source.length; i++) {
        if (i != source.length && source.at[i] != '\n')
            continue;
        struct slice line = session_verify_src_canonical_trim(
            session_verify_src_canonical_without_comment(slice_range(source, start, i)));
        start = i + 1;
        if (skipping_test_block) {
            brace_depth += session_verify_src_canonical_braces(line);
            if (brace_depth <= skip_depth)
                skipping_test_block = false;
            line_number++;
            continue;
        }
        if (slice_starts(line, TEXT("#[cfg(test)]"))) {
            pending_cfg_test = true;
            brace_depth += session_verify_src_canonical_braces(line);
            line_number++;
            continue;
        }
        if (pending_cfg_test) {
            if ((line.length && line.at[0] == '#') || !line.length) {
                brace_depth += session_verify_src_canonical_braces(line);
                line_number++;
                continue;
            }
            int32_t delta = session_verify_src_canonical_braces(line);
            if (delta > 0) {
                skipping_test_block = true;
                skip_depth = brace_depth;
                brace_depth += delta;
                pending_cfg_test = false;
                line_number++;
                continue;
            }
            if (line.length && line.at[line.length - 1] == ';') {
                pending_cfg_test = false;
                line_number++;
                continue;
            }
            pending_cfg_test = false;
        }
        struct slice name = session_verify_src_canonical_static_name(line);
        if (name.length)
            PUSH(&found, ((struct session_verify_src_canonical_static){path, line_number, name}));
        brace_depth += session_verify_src_canonical_braces(line);
        line_number++;
    }
    return found;
}

static const struct session_verify_src_canonical_inventory_entry
    session_verify_src_canonical_inventory[] = {
        {TEXT("engine/core-engine/src/routing.rs"), TEXT("LAST_ROUTER_REFUSAL"), SESSION_VERIFY_SRC_CANONICAL_DIAGNOSTIC},
        {TEXT("engine/core-link/src/development.rs"), TEXT("ACCOUNT_SOURCES"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("engine/core-link/src/math.rs"), TEXT("SEGMENTS_LINKED"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("engine/core-link/src/math.rs"), TEXT("TABLE"), SESSION_VERIFY_SRC_CANONICAL_INTERN_TABLE},
        {TEXT("engine/core-link/src/theme_batch.rs"), TEXT("ACTIVE"), SESSION_VERIFY_SRC_CANONICAL_DIAGNOSTIC},
        {TEXT("plan/kernel-helpers/src/bridge.rs"), TEXT("THEME_TABLES"), SESSION_VERIFY_SRC_CANONICAL_DIAGNOSTIC},
        {TEXT("plan/kernel-helpers/src/bridge.rs"), TEXT("TUPLE"), SESSION_VERIFY_SRC_CANONICAL_DIAGNOSTIC},
        {TEXT("kernel/style/src/corner.rs"), TEXT("LINKED"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/gradient.rs"), TEXT("LINKED"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/mono_text.rs"), TEXT("TEXT_ROWS_MASK"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/mono_text.rs"), TEXT("PARAGRAPH_ROWS_MASK"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style/backdrop.rs"), TEXT("LINKED"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style/border.rs"), TEXT("SRGB_LINEAR"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style/calc/mod.rs"), TEXT("TABLE"), SESSION_VERIFY_SRC_CANONICAL_INTERN_TABLE},
        {TEXT("kernel/style/src/style/effects.rs"), TEXT("LINKED"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style/env.rs"), TEXT("DIMENSION_MASK"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style/env.rs"), TEXT("ROOT_FONT_READER_MASK"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style/env.rs"), TEXT("LINKED"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style/env.rs"), TEXT("STRICT"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style/env.rs"), TEXT("WARNED"), SESSION_VERIFY_SRC_CANONICAL_DIAGNOSTIC},
        {TEXT("kernel/style/src/style/grid.rs"), TEXT("LINKED"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style/metrics.rs"), TEXT("COLUMN"), SESSION_VERIFY_SRC_CANONICAL_DIAGNOSTIC},
        {TEXT("kernel/style/src/style/profiled.rs"), TEXT("DECLARED"), SESSION_VERIFY_SRC_CANONICAL_DIAGNOSTIC},
        {TEXT("kernel/style/src/style/profiled.rs"), TEXT("PROFILED"), SESSION_VERIFY_SRC_CANONICAL_INTERN_TABLE},
        {TEXT("kernel/style/src/style/roles.rs"), TEXT("AUTHORED"), SESSION_VERIFY_SRC_CANONICAL_DIAGNOSTIC},
        {TEXT("kernel/style/src/style/roles.rs"), TEXT("GENERATION"), SESSION_VERIFY_SRC_CANONICAL_CROSS_SESSION_COUNTER},
        {TEXT("kernel/style/src/style/roles.rs"), TEXT("ID"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style/roles.rs"), TEXT("LIVE_PROPERTIES"), SESSION_VERIFY_SRC_CANONICAL_DIAGNOSTIC},
        {TEXT("kernel/style/src/style/roles.rs"), TEXT("NEUTRAL"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style/roles.rs"), TEXT("PLATFORM"), SESSION_VERIFY_SRC_CANONICAL_INTERN_TABLE},
        {TEXT("kernel/style/src/style/roles.rs"), TEXT("REPORTED"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style/roles/session.rs"), TEXT("BOUND"), SESSION_VERIFY_SRC_CANONICAL_DIAGNOSTIC},
        {TEXT("kernel/style/src/style/roles/session.rs"), TEXT("HELD"), SESSION_VERIFY_SRC_CANONICAL_DIAGNOSTIC},
        {TEXT("kernel/style/src/style/roles/session.rs"), TEXT("INSTALLED"), SESSION_VERIFY_SRC_CANONICAL_DIAGNOSTIC},
        {TEXT("kernel/style/src/style/roles/session.rs"), TEXT("ROLES_MADE"), SESSION_VERIFY_SRC_CANONICAL_CROSS_SESSION_COUNTER},
        {TEXT("kernel/style/src/style/roles/session.rs"), TEXT("SEEN"), SESSION_VERIFY_SRC_CANONICAL_DIAGNOSTIC},
        {TEXT("kernel/style/src/style/shadow.rs"), TEXT("LINKED"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style/space.rs"), TEXT("LINKED"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style/stroke.rs"), TEXT("LINKED"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style/symbols.rs"), TEXT("LINKED"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style/theme.rs"), TEXT("ENTRIES"), SESSION_VERIFY_SRC_CANONICAL_DIAGNOSTIC},
        {TEXT("kernel/style/src/style/theme.rs"), TEXT("INSIDE"), SESSION_VERIFY_SRC_CANONICAL_DIAGNOSTIC},
        {TEXT("kernel/style/src/style/theme.rs"), TEXT("NAMED"), SESSION_VERIFY_SRC_CANONICAL_DIAGNOSTIC},
        {TEXT("kernel/style/src/style/theme.rs"), TEXT("RECORD"), SESSION_VERIFY_SRC_CANONICAL_DIAGNOSTIC},
        {TEXT("kernel/style/src/style/wide.rs"), TEXT("AVAILABLE"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style/wide/marks.rs"), TEXT("COLOURED"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style/wide/reclaim.rs"), TEXT("SEEN"), SESSION_VERIFY_SRC_CANONICAL_DIAGNOSTIC},
        {TEXT("kernel/style/src/style/wide/reclaim.rs"), TEXT("TABLE"), SESSION_VERIFY_SRC_CANONICAL_INTERN_TABLE},
        {TEXT("kernel/style/src/style/wide/reclaim.rs"), TEXT("THREAD"), SESSION_VERIFY_SRC_CANONICAL_DIAGNOSTIC},
        {TEXT("kernel/style/src/style_tree.rs"), TEXT("HEADER_START"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style_tree.rs"), TEXT("TAB_BAR_START"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style_tree.rs"), TEXT("SEGMENTED_START"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style_tree.rs"), TEXT("TEXT_STYLE_STARTS"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style_tree.rs"), TEXT("NEUTRAL_CONTROL_STARTS"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style_tree.rs"), TEXT("WEB_CONTROL_START"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style_tree.rs"), TEXT("WEB_BUTTON_START"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style_tree.rs"), TEXT("WEB_PROJECTED_BUTTON_START"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/style_tree.rs"), TEXT("START_MASKS"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
        {TEXT("kernel/style/src/timeline.rs"), TEXT("LINKED"), SESSION_VERIFY_SRC_CANONICAL_FIXED},
    };

bool session_verify_src_canonical_inventory_contains(struct slice path, struct slice name) {
    for (size_t i = 0; i < sizeof session_verify_src_canonical_inventory
                            / sizeof session_verify_src_canonical_inventory[0]; i++) {
        const struct session_verify_src_canonical_inventory_entry *entry =
            &session_verify_src_canonical_inventory[i];
        if (slice_equal(path, entry->path) && slice_equal(name, entry->name))
            return true;
    }
    return false;
}

bool session_verify_src_canonical_classify(
    struct slice path, struct slice name, enum session_verify_src_canonical_class *class) {
    for (size_t i = 0; i < sizeof session_verify_src_canonical_inventory
                            / sizeof session_verify_src_canonical_inventory[0]; i++) {
        const struct session_verify_src_canonical_inventory_entry *entry =
            &session_verify_src_canonical_inventory[i];
        if (slice_equal(path, entry->path) && slice_equal(name, entry->name)) {
            if (class)
                *class = entry->class;
            return true;
        }
    }
    return false;
}

static struct slice session_verify_src_canonical_file_name(struct slice path) {
    uint32_t start = path.length;
    while (start && path.at[start - 1] != '/')
        start--;
    return slice_range(path, start, path.length);
}

static bool session_verify_src_canonical_walk(struct slice root, struct slice relative,
                                              uint32_t *count) {
    struct slice full = relative.length ? format("{}/{}", root, relative) : root;
    DIR *dir = opendir(slice_c(full));
    if (!dir)
        return false;
    bool ok = true;
    for (struct dirent *entry = readdir(dir); entry && ok; entry = readdir(dir)) {
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, ".."))
            continue;
        struct slice child = relative.length ? format("{}/{}", relative, slice_of(entry->d_name))
                                             : slice_of(entry->d_name);
        struct slice child_full = format("{}/{}", root, child);
        struct stat info = {};
        if (stat(slice_c(child_full), &info)) {
            ok = false;
        } else if (S_ISDIR(info.st_mode)) {
            ok = session_verify_src_canonical_walk(root, child, count);
        } else if (S_ISREG(info.st_mode) && slice_ends(child, TEXT(".rs"))) {
            struct slice filename = session_verify_src_canonical_file_name(child);
            if (slice_equal(filename, TEXT("tests.rs")) || slice_ends(filename, TEXT("_tests.rs"))
                || slice_contains(child, TEXT("_tests/")))
                continue;
            FILE *file = fopen(slice_c(child_full), "rb");
            if (!file) {
                ok = false;
                continue;
            }
            if (fseek(file, 0, SEEK_END)) {
                fclose(file);
                ok = false;
                continue;
            }
            long length = ftell(file);
            if (length < 0 || fseek(file, 0, SEEK_SET)) {
                fclose(file);
                ok = false;
                continue;
            }
            char *bytes = allocate((size_t)length + 1);
            size_t read = fread(bytes, 1, (size_t)length, file);
            bool closed = fclose(file) == 0;
            if (read != (size_t)length || !closed) {
                ok = false;
                continue;
            }
            struct session_verify_src_canonical_static_list found =
                session_verify_src_canonical_scan_statics(child, (struct slice){bytes, (uint32_t)length});
            for (uint32_t i = 0; i < found.count; i++) {
                (*count)++;
                if (!session_verify_src_canonical_inventory_contains(found.at[i].path,
                                                                       found.at[i].name)) {
                    ok = false;
                    break;
                }
            }
        }
    }
    closedir(dir);
    return ok;
}

bool session_verify_src_canonical_verify_inventory(struct slice root, uint32_t *count) {
    static const char *const roots[] = {
        "engine/core/src", "engine/core-eval/src", "engine/core-data/src",
        "engine/core-plan/src", "engine/core-layout/src", "engine/core-route/src",
        "engine/core-regions/src", "engine/core-engine/src", "engine/core-link/src",
        "scene/src", "kernel/style/src",
    };
    if (!count)
        return false;
    *count = 0;
    for (size_t i = 0; i < sizeof roots / sizeof roots[0]; i++)
        if (!session_verify_src_canonical_walk(root, slice_of(roots[i]), count))
            return false;
    return true;
}

static struct slice session_verify_src_canonical_root(void) {
    char cwd[4096];
    if (!getcwd(cwd, sizeof cwd))
        return (struct slice){};
    struct slice root = slice_of(cwd);
    for (;;) {
        struct slice probe = format("{}/engine/core/src", root);
        struct stat info = {};
        if (!stat(slice_c(probe), &info) && S_ISDIR(info.st_mode))
            return root;
        if (slice_is(root, TEXT("/")))
            return (struct slice){};
        uint32_t end = root.length;
        while (end > 1 && root.at[end - 1] != '/')
            end--;
        root = slice_range(root, 0, end > 1 ? end - 1 : 1);
    }
}

bool verify_test_session_verify_src_canonical(void) {
    static const char source[] =
        "static FIRST: u8 = 0; // retained\n"
        "pub(crate) static mut SECOND_2: bool = false;\n"
        "#[cfg(test)]\n"
        "mod tests {\n"
        "  static IGNORED: u8 = 1;\n"
        "}\n"
        "static LOWER: u8 = 0;\n"
        "static { NOT_A_DECL }\n";
    struct session_verify_src_canonical_static_list found =
        session_verify_src_canonical_scan_statics(TEXT("fixture.rs"), slice_of(source));
    uint32_t inventory_count = 0;
    enum session_verify_src_canonical_class class = SESSION_VERIFY_SRC_CANONICAL_FIXED;
    struct slice root = session_verify_src_canonical_root();
    return found.count == 2
           && slice_equal(found.at[0].path, TEXT("fixture.rs"))
           && found.at[0].line == 1 && slice_equal(found.at[0].name, TEXT("FIRST"))
           && found.at[1].line == 2 && slice_equal(found.at[1].name, TEXT("SECOND_2"))
           && session_verify_src_canonical_inventory_contains(
               TEXT("kernel/style/src/style/roles.rs"), TEXT("GENERATION"))
           && session_verify_src_canonical_classify(
               TEXT("kernel/style/src/style/roles.rs"), TEXT("GENERATION"), &class)
           && class == SESSION_VERIFY_SRC_CANONICAL_CROSS_SESSION_COUNTER
           && !session_verify_src_canonical_inventory_contains(
               TEXT("runner/src/synthetic_seed.rs"), TEXT("UNLISTED_MUTABLE_CACHE"))
           && root.length
           && session_verify_src_canonical_verify_inventory(root, &inventory_count)
           && inventory_count >= 50;
}
