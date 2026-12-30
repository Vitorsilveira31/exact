// contract/cli/src/root.rs
#include "driver.h"

thread_local struct slice_option ROOT = {};
static thread_local struct slice_option BUILT_IN = {};

// The core this executable was installed in: its parent is `bin`, and it has the declarations.
static bool root_installed_core(struct slice *core) {
    struct slice exe;
    if (!program_path(&exe, nullptr))
        return false;
    struct slice_option bin = path_parent(exe);
    if (!bin.some)
        return false;
    struct slice_option parent = path_parent(bin.value);
    if (!parent.some)
        return false;
    *core = parent.value;
    return path_ends_with(bin.value, TEXT("bin"))
           && path_is_directory(path_join(*core, TEXT("modules/registry/declarations")));
}

// root.rs:15-30
struct slice root_sdk_root(void) {
    if (!ROOT.some) {
        struct slice root = {};
        struct slice_option named = environment(TEXT("EXACT_TOOLCHAIN_ROOT"));
        if (named.some)
            root = named.value;
        else if (!root_installed_core(&root))
            root = root_checkout();
        clear_at_end(&ROOT, sizeof ROOT);
        ROOT = (struct slice_option){true, root};
    }
    return ROOT.value;
}

// root.rs:47-60
struct slice root_checkout(void) {
    if (BUILT_IN.some)
        return BUILT_IN.value;
    // The `outside_checkout` branch is off: this program is built inside its checkout.
    struct slice from = {};
    struct slice_option named = environment(TEXT("CARGO_MANIFEST_DIR"));
    if (named.some)
        from = named.value;
    else if (!program_path(&from, nullptr))
        return (struct slice){};
    struct slice_list dirs = path_ancestors(from);
    EACH (dir, dirs) {
        if (root_is_checkout(*dir))
            return *dir;
    }
    return (struct slice){};
}

// root.rs:109-111
bool root_is_checkout(struct slice dir) {
    return path_is_file(path_join(dir, TEXT("contract/cli/Cargo.toml")));
}
