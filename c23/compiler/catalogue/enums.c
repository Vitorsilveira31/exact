// scene/images/generator/build.rs and native_build.rs
#include "catalogue.h"

struct event_case {
    uint32_t wire;
    struct slice name;
};
LIST(event_cases, struct event_case);

static struct json_list rows(const struct json *object, struct slice key) {
    const struct json *list = json_get(object, key);
    if (!list || list->kind != JSON_ARRAY)
        panic(format("Missing scene enumeration {}", key));
    return list->array;
}

static void enumeration(struct catalogue *cat, struct slice name, struct json_list entries) {
    bool observed = slice_in(name, "Tier", "Role");
    put_format(&cat->swift, "enum Scene{}: UInt32 {{\n", name);
    if (observed)
        put_format(&cat->records, "pub enum {} {{\n", name);
    for (uint32_t i = 0; i < entries.count; i++) {
        struct slice spelling = cat_name(&entries.at[i]);
        put_format(&cat->swift, "case {} = {}\n", cat_swift_case(spelling), i);
        if (observed)
            put_format(&cat->records, "{} = {},\n", cat_camel(spelling), i);
    }
    put(&cat->swift, TEXT("}\n"));
    if (observed)
        put(&cat->records, TEXT("}\n"));
}

static int wire_order(const void *a, const void *b) {
    const struct event_case *left = a, *right = b;
    return u32_order(&left->wire, &right->wire);
}

static void add_events(struct event_cases *events, struct json_list entries) {
    EACH (row, entries) {
        const struct json *wire = json_at(row, 1);
        if (!wire || wire->kind != JSON_UNSIGNED || wire->whole > UINT32_MAX)
            UNREACHABLE("Expected a UInt32 wire number for a native event");
        PUSH(events, { (uint32_t)wire->whole, cat_name(json_at(row, 0)) });
    }
    SORT(events, wire_order);
}

static void event_enum(struct builder *swift, struct event_cases events) {
    put(swift, TEXT("enum SceneNativeEvent: UInt32 {\n"));
    EACH (event, events) {
        if (event != events.at && event[-1].wire == event->wire)
            panic(format("NativeEvent repeats wire value {}", event->wire));
        put_format(swift, "case {} = {}\n", cat_swift_case(event->name), event->wire);
    }
    put(swift, TEXT("}\n"));
}

static void field_trait(struct builder *swift, struct slice name, struct json_list entries) {
    bool content = slice_is(name, "content");
    struct slice type;
    if (content)
        type = TEXT("UITextContentType?");
    else if (slice_is(name, "capitalization"))
        type = TEXT("UITextAutocapitalizationType");
    else if (slice_is(name, "keyboard"))
        type = TEXT("UIKeyboardType");
    else if (slice_is(name, "returnkey"))
        type = TEXT("UIReturnKeyType");
    else
        panic(format("Unknown scene field trait {}", name));
    struct slice suffix = content ? TEXT("Content") : format("_{}", name);
    put_format(swift, "#if canImport(UIKit)\nimport UIKit\n"
                      "func field{}(_ value: UInt32) -> {} {{ switch value {{ ", suffix, type);
    for (uint32_t i = 0; i < entries.count; i++) {
        const struct json *row = &entries.at[i];
        struct slice value = cat_name(json_at(row, 1));
        if (!content || !slice_is(value, "nil"))
            value = format(".{}", value);
        const struct json *version = json_at(row, 2);
        if (content && version && version->kind == JSON_STRING) {
            put_format(swift, "case {}: if #available(iOS {}, *) {{ return {} }}; "
                              "preconditionFailure(\"autocomplete requires iOS {}\")\n",
                       i, version->string, value, version->string);
        } else {
            put_format(swift, "case {}: return {}\n", i, value);
        }
    }
    put_format(swift, "default: preconditionFailure(\"unknown {}; regenerate scene\") }} }}\n#endif\n",
               content ? TEXT("content type") : name);
}

static void native_enums(struct catalogue *cat, bool admission) {
    if (admission) {
        enumeration(cat, TEXT("ScopeScheme"), rows(&cat->table, TEXT("scope_schemes")));
        enumeration(cat, TEXT("ScopeAccent"), rows(&cat->table, TEXT("scope_accents")));
        enumeration(cat, TEXT("ScopeCaret"), rows(&cat->table, TEXT("scope_carets")));
    }
    const struct json *native = json_get(&cat->table, TEXT("native_events"));
    if (native && native->kind == JSON_ARRAY) {
        struct event_cases events = {}, fields = {};
        add_events(&events, native->array);
        EXTEND(&fields, events);
        add_events(&fields, rows(&cat->table, TEXT("native_field_events")));
        put(&cat->swift, TEXT("#if CANVAS_FIELD_EVENTS\n"));
        event_enum(&cat->swift, fields);
        put(&cat->swift, TEXT("#else\n"));
        event_enum(&cat->swift, events);
        put(&cat->swift, TEXT("#endif\n"));
    }
    struct json traits = json_member(&cat->table, TEXT("field_traits"));
    EACH (trait, traits.object)
        field_trait(&cat->swift, trait->key, trait->value.array);
}

static struct json_list kernel_values(const struct catalogue *cat, struct slice name) {
    struct json enums = json_member(&cat->kernel, TEXT("enums"));
    struct json row = json_member(&enums, name);
    return rows(&row, TEXT("values"));
}

static uint32_t decoration_bit(struct json_list values, struct slice name) {
    for (uint32_t i = 0; i < values.count; i++)
        if (slice_equal(cat_name(&values.at[i]), name))
            return i;
    panic(format("Missing text decoration {}", name));
}

static void decoration(struct catalogue *cat) {
    struct json_list values = kernel_values(cat, TEXT("TextDecorationLine"));
    uint32_t both = decoration_bit(values, TEXT("underline")) | decoration_bit(values, TEXT("line-through"));
    if (decoration_bit(values, TEXT("underline line-through")) != both)
        UNREACHABLE("Text decoration values must combine as flags");
    struct json attributes = json_member(&cat->table, TEXT("uikit_decoration"));
    struct builder *swift = &cat->swift;
    put(swift, TEXT("#if canImport(UIKit) || canImport(AppKit)\n"
                    "func textDecoration(_ raw: UInt32) -> [NSAttributedString.Key: Any] { switch raw { "));
    for (uint32_t i = 0; i < values.count; i++) {
        struct slice name = cat_name(&values.at[i]);
        bool underline = false, strike = false;
        EACH (key, rows(&attributes, name)) {
            underline |= slice_is(cat_name(key), "underlineStyle");
            strike |= slice_is(cat_name(key), "strikethroughStyle");
        }
        struct slice single = TEXT("NSUnderlineStyle.single.rawValue");
        put_format(swift, "case {}: return [.underlineStyle: {}, .strikethroughStyle: {}]\n", i,
                   underline ? single : TEXT("0"), strike ? single : TEXT("0"));
    }
    put(swift, TEXT("default: preconditionFailure(\"unknown text decoration; extend the scene table\") } }\n#endif\n"));
}

static void kernel_styles(struct catalogue *cat, bool paragraphs) {
    const char *const base[] = {"TextAlign", "FontStyle", "Direction", "BorderStyle"};
    const char *const text[] = {"WhiteSpace", "TextOverflow", "FontVariantNumeric", "Hyphens", "TextBoxTrim",
                                "TextBoxEdge"};
    for (size_t i = 0; i < sizeof base / sizeof *base; i++)
        enumeration(cat, format("Kernel{}", base[i]), kernel_values(cat, slice_of(base[i])));
    if (paragraphs) {
        for (size_t i = 0; i < sizeof text / sizeof *text; i++)
            enumeration(cat, format("Kernel{}", text[i]), kernel_values(cat, slice_of(text[i])));
        decoration(cat);
    }
    put(&cat->swift, TEXT("enum SceneStyle {\n"));
    EACH (style, rows(&cat->kernel, TEXT("styles"))) {
        struct slice field = json_member(style, TEXT("field")).string;
        uint64_t bit = json_member(style, TEXT("bit")).whole;
        put_format(&cat->swift, "static let {}: UInt32 = {}\n", field, bit);
    }
    put(&cat->swift, TEXT("}\n#if canImport(UIKit) || canImport(AppKit)\n"
                          "func textAlignment(_ raw: UInt32) -> NSTextAlignment { "
                          "switch SceneKernelTextAlign(rawValue:raw)! { "));
    struct json alignment = json_member(&cat->table, TEXT("uikit_alignment"));
    EACH (entry, alignment.object)
        put_format(&cat->swift, "case .{}: return .{}\n", entry->key, cat_name(&entry->value));
    put(&cat->swift, TEXT("case .end: preconditionFailure(\"unresolved text-align end; "
                          "resolve its direction in the scene\") } }\n#endif\n"));
}

void cat_enums(struct catalogue *cat) {
    const struct {
        const char *name, *key;
    } groups[] = {
        {"Tier", "tiers"}, {"Role", "roles"}, {"Presentation", "presentations"}, {"Host", "hosts"},
        {"Kind", "kinds"}, {"Table", "tables"}, {"Phase", "phases"}, {"Observed", "observations"},
    };
    for (size_t i = 0; i < sizeof groups / sizeof *groups; i++)
        enumeration(cat, slice_of(groups[i].name), rows(&cat->table, slice_of(groups[i].key)));
    bool native = false, admission = false, paragraphs = false;
    EACH (table, rows(&cat->table, TEXT("tables"))) {
        struct json feature = json_member(table, TEXT("feature"));
        if (feature.kind == JSON_STRING) {
            native |= slice_is(feature.string, "native");
            admission |= slice_is(feature.string, "admission");
        }
        if (slice_is(cat_name(table), "TextStyle")) {
            EACH (field, rows(table, TEXT("fields")))
                paragraphs |= slice_is(cat_name(json_at(field, 0)), "clamp");
        }
    }
    kernel_styles(cat, paragraphs);
    if (native)
        native_enums(cat, admission);
    struct json_list flags = rows(&cat->table, TEXT("flags"));
    put(&cat->swift, TEXT("enum SceneFlag {\n"));
    for (uint32_t i = 0; i < flags.count; i++)
        put_format(&cat->swift, "static let {}: UInt32 = 1 << {}\n", cat_name(&flags.at[i]), i);
    put(&cat->swift, TEXT("}\n"));
}
