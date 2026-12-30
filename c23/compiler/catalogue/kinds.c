// scene/images/generator/build.rs
#include "catalogue.h"

static bool enabled(const struct json *row, struct slice key) {
    struct json flag = json_member(row, key);
    return flag.kind == JSON_BOOL && flag.boolean;
}

static bool matches(const struct json *row, struct slice key, struct slice text) {
    struct json value = json_member(row, key);
    return value.kind == JSON_STRING && slice_equal(value.string, text);
}

static struct slice traits(struct json values) {
    struct slice_list names = {};
    if (values.kind == JSON_ARRAY)
        EACH (value, values.array)
            PUSH(&names, format(".{}", cat_name(value)));
    return format("[{}]", slice_join(names, TEXT(", ")));
}

static struct slice role_traits(const struct json *role, struct slice_set implicit) {
    struct json uikit = json_member(role, TEXT("uikit"));
    // An implicit role also works in apps that omit the accessibility presenter.
    if (enabled(&uikit, TEXT("implicit")) && slice_set_has(implicit, cat_name(role)))
        return traits(json_member(&uikit, TEXT("traits")));
    if (uikit.kind != JSON_STRING || !uikit.string.length)
        return TEXT("[]");
    struct json extra = json_member(role, TEXT("uikit_text_trait"));
    if (extra.kind == JSON_STRING)
        return format("kind() == SceneKind.text.rawValue ? [.{}, .{}] : .{}", uikit.string, extra.string,
                      uikit.string);
    return format(".{}", uikit.string);
}

void cat_kinds(struct catalogue *cat) {
    struct builder *swift = &cat->swift;
    struct json kinds = json_member(&cat->table, TEXT("kinds"));
    struct json roles = json_member(&cat->table, TEXT("roles"));
    struct json hosts = json_member(&cat->table, TEXT("hosts"));
    struct slice floor = slice_lower(cat_name(json_get(&hosts.array.at[0], TEXT("focusable"))));
    struct slice_set implicit = {};
    put(swift, TEXT("extension SceneKind {\n"
                    "    @inline(__always)\n"
                    "    func tier(_ flags: UInt32) -> SceneTier {\n"
                    "        let t: SceneTier\n"
                    "        switch self {\n"));
    EACH (kind, kinds.array) {
        struct json tier = json_member(kind, TEXT("tier"));
        struct slice uikit = cat_name(json_get(&tier, TEXT("uikit")));
        put_format(swift, "case .{}: t = .{}\n", cat_swift_case(cat_name(kind)), cat_swift_case(uikit));
        slice_set_add(&implicit, cat_name(json_get(kind, TEXT("role"))));
    }
    put_format(swift, "        }}\n"
                      "        return flags & SceneFlag.focusable != 0 && t.rawValue < SceneTier.{}.rawValue "
                      "? .{} : t\n"
                      "    }}\n"
                      "}}\n", floor, floor);
    put(swift, TEXT("#if canImport(UIKit)\n"
                    "import UIKit\n"
                    "extension SceneRole {\n"
                    "    func traits(for kind: @autoclosure () -> UInt32?) -> UIAccessibilityTraits {\n"
                    "        switch self {\n"));
    EACH (role, roles.array)
        put_format(swift, "        case .{}: return {}\n", cat_swift_case(cat_name(role)), role_traits(role, implicit));
    put(swift, TEXT("        }\n    }\n}\n#endif\n"));
}

static void emit_access(struct builder *swift, struct slice name, const struct json *uikit) {
    struct json condition = json_member(uikit, TEXT("swift_flag"));
    if (condition.kind == JSON_STRING)
        put_format(swift, "#if {}\n", condition.string);
    put_format(swift, "        case .{}:", name);
    struct slice base = traits(json_member(uikit, TEXT("traits")));
    struct json extra = json_member(uikit, TEXT("ios17_traits"));
    if (extra.kind == JSON_ARRAY && extra.array.count) {
        put_format(swift, "\n            var t: UIAccessibilityTraits = {}\n"
                          "            if #available(iOS 17.0, *) {{ t.formUnion({}) }}\n           ",
                   base, traits(extra));
        base = TEXT("t");
    }
    struct json container = json_member(uikit, TEXT("container"));
    put_format(swift, " return SceneAccess(element: {}, traits: {}, container: .{}, named: {}, "
                      "modal: {}, percent: {})\n",
               enabled(uikit, TEXT("element")), base, container.kind == JSON_STRING ? container.string : TEXT("none"),
               enabled(uikit, TEXT("named")), enabled(uikit, TEXT("modal")),
               matches(uikit, TEXT("value"), TEXT("percent")));
    if (condition.kind == JSON_STRING)
        put(swift, TEXT("#endif\n"));
}

void cat_access(struct catalogue *cat) {
    struct builder *swift = &cat->access;
    struct json states = json_member(&cat->table, TEXT("states"));
    struct json roles = json_member(&cat->table, TEXT("roles"));
    struct slice_list selected = {}, controls = {};
    put(swift, TEXT("// Generated from scene/tables/scene.json.\nimport UIKit\nenum SceneState {\n"));
    for (uint32_t i = 0; i < states.array.count; i++) {
        const struct json *state = &states.array.at[i];
        struct slice name = cat_name(state);
        put_format(swift, "    static let {}: UInt32 = 1 << {}\n", name, i);
        if (matches(state, TEXT("uikit"), TEXT("selected")))
            PUSH(&selected, format("SceneState.{}", name));
    }
    put(swift, TEXT("}\n"
                    "/// A role's UIKit presentation: an element with traits, or a container that is no element.\n"
                    "struct SceneAccess { let element: Bool; let traits: UIAccessibilityTraits; "
                    "let container: UIAccessibilityContainerType; let named: Bool; "
                    "let modal: Bool; let percent: Bool }\n"
                    "extension SceneRole {\n"
                    "    /// The accessibility source's presentation, or nil for a role the core applier presents.\n"
                    "    var access: SceneAccess? {\n"
                    "        switch self {\n"));
    EACH (role, roles.array) {
        struct slice name = cat_swift_case(cat_name(role));
        struct json uikit = json_member(role, TEXT("uikit"));
        if (matches(&uikit, TEXT("feature"), TEXT("accessibility")))
            emit_access(swift, name, &uikit);
        if (enabled(role, TEXT("control")))
            PUSH(&controls, format(".{}", name));
    }
    put(swift, TEXT("        default: return nil\n"
                    "        }\n"
                    "    }\n"
                    "    /// A role a person operates: its content names it and is not read apart.\n"
                    "    var control: Bool { "));
    if (controls.count)
        put_format(swift, "switch self {{ case {}: return true; default: return false }}",
                   slice_join(controls, TEXT(", ")));
    else
        put(swift, TEXT("false"));
    put_format(swift, " }}\n"
                      "}}\n"
                      "/// The traits a node's state adds to its role's.\n"
                      "func stateTraits(_ state: UInt32) -> UIAccessibilityTraits {{ "
                      "state & ({}) != 0 ? .selected : [] }}\n", slice_join(selected, TEXT(" | ")));
}
