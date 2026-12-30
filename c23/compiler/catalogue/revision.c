// scene/images/generator/build.rs, codegen_swift.rs and codegen_tiers.rs
#include "catalogue.h"

static uint64_t table_bit(uint32_t index) {
    return UINT64_C(1) << (index < 63 ? index : 63);
}

static uint64_t named_bit(struct json_list tables, const char *name) {
    for (uint32_t i = 0; i < tables.count; ++i)
        if (slice_is(cat_name(&tables.at[i]), name))
            return table_bit(i);
    return 0;
}

static uint32_t state_index(const struct json *table, const char *name) {
    struct json_list states = json_member(table, TEXT("states")).array;
    for (uint32_t i = 0; i < states.count; ++i)
        if (slice_is(cat_name(&states.at[i]), name))
            return i;
    panic(format("missing scene state {}", name));
}

static bool raises_tier(const struct json *row) {
    struct json raises = json_member(row, TEXT("raises"));
    if (raises.kind == JSON_OBJECT) {
        EACH (entry, raises.object)
            if (!slice_is(entry->key, "android"))
                return true;
    }
    return false;
}

static struct slice array_case(struct slice field) {
    return slice_replace(field, TEXT("_"), TEXT(""));
}

static void revision_records(struct builder *records, struct json_list tables,
                             struct catalogue_arrays arrays) {
    struct builder common = {}, sparse = {};
    EACH (row, tables) {
        struct slice name = cat_name(row);
        if (slice_is(name, "Node"))
            continue;
        bool few = json_equal(json_member(row, TEXT("sparse_extension")), json_bool(true));
        put_format(few ? &sparse : &common, "pub {}: Rows<{}>,\n", cat_name(json_get(row, TEXT("rows"))),
                   name);
    }
    if (built(&sparse).length) {
        put_format(records, "pub struct SparseSides {{\n{}}}\n", sparse);
        put_text(&common, "#[serde(default)]\npub sparse: Sparse,\n");
    }
    put_text(records, "pub struct Revision {\npub header: Header,\n");
    EACH (array, arrays) {
        if (array->sparse)
            put_text(records, "#[serde(default, skip_serializing_if = \"Vec::is_empty\")]\n");
        put_format(records, "pub {}: Vec<{}>,\n", array->field, array->rust);
    }
    put_format(records, "}}\npub struct Sides {{\n{}}}\n", common);
}

static void node_ids(struct builder *swift, struct json_list tables) {
    uint64_t presented = 0, raising = 0;
    struct builder cases = {}, overflow = {};
    uint32_t shared = 0;
    struct slice_list removals = {};
    for (uint32_t i = 0; i < tables.count; ++i) {
        const struct json *row = &tables.at[i];
        bool visible = json_equal(json_member(row, TEXT("presented")), json_bool(true));
        bool raises = raises_tier(row);
        struct slice name = cat_name(row);
        if (slice_is(name, "Node") || !(visible || raises))
            continue;
        const struct json *field = json_at(json_get(row, TEXT("fields")), 0);
        if (!slice_is(cat_name(json_at(field, 0)), "node") || !slice_is(cat_name(json_at(field, 1)), "u32"))
            panic(format("{} must start with a u32 node ID for Swift revision scans", name));
        if (visible)
            presented |= table_bit(i);
        if (raises) {
            raising |= table_bit(i);
            PUSH(&removals, format("SceneTable.{}.rawValue", slice_lower(name)));
        }
        struct slice array = array_case(cat_name(json_get(row, TEXT("rows"))));
        struct slice read = format("collect(.{}, MemoryLayout<ExactScene{}>.stride)", array, name);
        struct json arena = json_member(row, TEXT("exclusive_arena"));
        if (arena.kind == JSON_STRING)
            read = format("if !{}.isEmpty {{ return {}.map(\\.node) }}\n                    {}",
                          arena.string, arena.string, read);
        if (i < 63)
            put_format(&cases, "                case {}: {}\n", i, read);
        else {
            ++shared;
            if (visible && raises)
                put_format(&overflow, "                    {}\n", read);
            else
                put_format(&overflow, "                    if raising == {} {{ {} }}\n", raises, read);
        }
    }
    if (shared)
        put_format(&cases, "                case 63:\n{}", overflow);
    struct slice capacity = shared > 1
        ? format("active.nonzeroBitCount + (active >> 63 == 0 ? 0 : {})", shared - 1)
        : TEXT("active.nonzeroBitCount");
    put_format(swift,
               "extension SceneRevision {{\n"
               "    var presented: [UInt32] {{ nodeIDs(tableMask & 0x{:x}, raising: false) }}\n"
               "    /// A removal can lower the tier even when the revision has no upserts.\n"
               "    var raising: [UInt32] {{ nodeIDs(tableMask & 0x{:x}, raising: true) }}\n"
               "\n"
               "    private func nodeIDs(_ active: UInt64, raising: Bool) -> [UInt32] {{\n"
               "        guard active != 0 else {{ return [] }}\n"
               "        // Each table supplies at most one slice. The revision owns its rows through the copy.\n"
               "        typealias Slice = (UnsafeRawPointer, Int, Int)\n"
               "        let capacity = {}\n"
               "        return withUnsafeTemporaryAllocation(of: Slice.self, capacity: capacity) {{ slices in\n"
               "            var used = 0\n"
               "            var total = 0\n"
               "            func collect(_ array: SceneArray, _ stride: Int) {{\n"
               "                var count = 0\n"
               "                guard let base = rows(array, &count), count > 0 else {{ return }}\n"
               "                slices.baseAddress!.advanced(by: used).initialize(to: (base, count, stride))\n"
               "                used += 1\n"
               "                total += count\n"
               "            }}\n"
               "            var bits = active\n"
               "            while bits != 0 {{\n"
               "                let bit = bits.trailingZeroBitCount\n"
               "                bits &= bits - 1\n"
               "                switch bit {{\n"
               "{}                default: break\n"
               "                }}\n"
               "            }}\n"
               "            func raisesTier(_ table: UInt32) -> Bool {{\n"
               "                switch table {{\n"
               "                case {}: return true\n"
               "                default: return false\n"
               "                }}\n"
               "            }}\n"
               "            let removed = raising ? removals : UnsafeBufferPointer(start: nil, count: 0)\n"
               "            let upserts = total\n"
               "            for row in removed where raisesTier(row.table) {{ total += 1 }}\n"
               "            guard total > 0 else {{ return [] }}\n"
               "            return Array(unsafeUninitializedCapacity: total) {{ buffer, initialized in\n"
               "                var dst = buffer.baseAddress!\n"
               "                for i in 0..<used {{\n"
               "                    let (base, count, stride) = slices[i]\n"
               "                    var src = base\n"
               "                    for _ in 0..<count {{\n"
               "                        dst.initialize(to: src.load(as: UInt32.self))\n"
               "                        dst += 1\n"
               "                        src += stride\n"
               "                    }}\n"
               "                }}\n"
               "                if total > upserts {{\n"
               "                    for row in removed where raisesTier(row.table) {{\n"
               "                        dst.initialize(to: UInt32(truncatingIfNeeded: row.key))\n"
               "                        dst += 1\n"
               "                    }}\n"
               "                }}\n"
               "                initialized = total\n"
               "            }}\n"
               "        }}\n"
               "    }}\n"
               "}}\n",
               presented, raising, capacity, cases, slice_join(removals, TEXT(", ")));
}

static void revision_protocol(struct builder *swift, struct catalogue_arrays arrays) {
    put_text(swift,
               "protocol SceneRevision {\n"
               "    var tableMask: UInt64 { get }\n"
               "    func rows(_ array: SceneArray, _ count: inout Int) -> UnsafeRawPointer?\n"
               "}\n"
               "extension SceneRevision {\n"
               "    @inline(__always) var tableMask: UInt64 { ~0 }\n"
               "    @inline(__always) private func rows<T>(_ array: SceneArray) -> UnsafeBufferPointer<T> {\n"
               "        var n = 0\n"
               "        return UnsafeBufferPointer(start: rows(array, &n)?.assumingMemoryBound(to: T.self), count: n)\n"
               "    }\n");
    EACH (array, arrays)
        put_format(swift, "@inline(__always) var {}: UnsafeBufferPointer<{}> {{ rows(.{}) }}\n",
                   array->field, array->swift, array_case(array->field));
    put_text(swift, "}\n");
}

static bool integer_field(const struct json *table, struct slice name) {
    struct json_list fields = json_member(table, TEXT("fields")).array;
    EACH (field, fields)
        if (slice_equal(cat_name(json_at(field, 0)), name))
            return slice_in(cat_name(json_at(field, 1)), "u32", "i64");
    return false;
}

static struct slice row_check(struct builder *conditions, const struct json *table, struct slice low) {
    const struct json *exception = json_get(table, TEXT("raises_unless"));
    if (!exception) {
        put_format(conditions, "        case .{}: return true\n", low);
        return format("row(.{}) != nil", low);
    }
    struct slice name = cat_name(table);
    struct slice_json_map *fields = json_is_object(exception);
    if (!fields || !fields->count)
        panic(format("empty raises_unless on {}", name));
    struct slice_list predicate = {};
    EACH (field, *fields) {
        int64_t value;
        if (!integer_field(table, field->key) || !json_is_i64(&field->value, &value))
            panic(format("{}.{} must be an integer field", name, field->key));
        PUSH(&predicate, format("row.{} != {}", field->key, value));
    }
    put_format(conditions, "        case .{}:\n"
                           "            let row = raw.assumingMemoryBound(to: ExactScene{}.self).pointee\n"
                           "            return {}\n",
               low, name, slice_join(predicate, TEXT(" || ")));
    return format("SceneTable.{}.raisesTier(row(.{}))", low, low);
}

// Swift shares the UIKit tier with every host that inherits it.
static struct slice uikit_tier(const struct json *row, struct json_list hosts) {
    const struct json *tiers = json_get(row, TEXT("raises"));
    EACH (host, hosts) {
        struct slice name = cat_name(host);
        struct json base = json_member(host, TEXT("inherits"));
        const struct json *own = json_get(tiers, name);
        if (base.kind != JSON_STRING) {
            cat_name(own);
            continue;
        }
        struct slice inherited = cat_name(json_get(tiers, base.string));
        if (own && own->kind == JSON_STRING && !slice_equal(own->string, inherited))
            panic(format("Table {} cannot override the {} tier for {}", cat_name(row), base.string, name));
    }
    return slice_lower(cat_name(json_get(tiers, TEXT("uikit"))));
}

static void raises(struct builder *swift, const struct json *table, struct json_list tables) {
    struct builder conditions = {}, uikit = {}, cases = {}, overflow = {};
    struct json_list hosts = json_member(table, TEXT("hosts")).array;
    uint64_t mask = 0;
    bool has_non_view = false;
    for (uint32_t i = 0; i < tables.count; ++i) {
        const struct json *row = &tables.at[i];
        if (!raises_tier(row))
            continue;
        mask |= table_bit(i);
        struct slice low = slice_lower(cat_name(row));
        struct slice up = uikit_tier(row, hosts);
        struct slice check = row_check(&conditions, row, low);
        bool view = slice_is(up, "view");
        has_non_view |= !view;
        struct slice action = view ? TEXT("return .view") : format("t = .{}", up);
        struct slice test = format("t.rawValue < SceneTier.{}.rawValue && ", up);
        put_format(&uikit, "        if {}has(.{}) {{ {} }}\n", test, low, action);
        struct slice direct = format("if {}{} {{ {} }}", view ? TEXT("") : test, check, action);
        if (i < 63)
            put_format(&cases, "            case {}: {}\n", i, direct);
        else
            put_format(&overflow, "                {}\n", direct);
    }
    if (built(&overflow).length)
        put_format(&cases, "            case 63:\n{}", overflow);
    const char *binding = has_non_view ? "var t = tier" : "let t = tier";
    struct slice active = TEXT("        return tier\n");
    if (mask)
        active = format(
               "        {}\n"
               "        if t == .view {{ return .view }}\n"
               "        let active = activeTables & 0x{:x}\n"
               "        if active == 0 {{ return t }}\n"
               "        if activeTables == ~0 {{ return tier {{ $0.raisesTier(row($0)) }} }}\n"
               "        var rem = active\n"
               "        while rem != 0 {{\n"
               "            let bit = rem.trailingZeroBitCount\n"
               "            rem &= rem - 1\n"
               "            switch bit {{\n"
               "{}            default: break\n"
               "            }}\n"
               "        }}\n"
               "        return t\n",
               binding, mask, cases);
    put_format(swift,
               "extension SceneTable {{\n"
               "    static let authoredBit: UInt64 = 0x{:x}\n"
               "    static let advisoryTitleBit: UInt64 = 0x{:x}\n"
               "    static let contextMenuBit: UInt64 = 0x{:x}\n"
               "    static let pointerTargetBit: UInt64 = 0x{:x}\n"
               "    @inline(__always)\n"
               "    func raisesTier(_ raw: UnsafeRawPointer?) -> Bool {{\n"
               "        guard let raw else {{ return false }}\n"
               "        switch self {{\n"
               "{}        default: return false\n"
               "        }}\n"
               "    }}\n"
               "}}\n"
               "extension ExactSceneAuthored {{\n"
               "    /// The `state` bit of a `display: none` node, for apps without `SceneState`.\n"
               "    static let displayNone: UInt32 = 1 << {}\n"
               "}}\n"
               "extension ExactSceneNode {{\n"
               "    /// The node's UIKit tier, raised by its active rows.\n"
               "    @inline(__always)\n"
               "    func tier(_ has: (SceneTable) -> Bool) -> SceneTier {{\n"
               "        {}\n"
               "        if t == .view {{ return .view }}\n"
               "{}        return t\n"
               "    }}\n"
               "    /// The node's UIKit tier, probing only tables present in `activeTables`.\n"
               "    @inline(__always)\n"
               "    func tier(activeTables: UInt64, row: (SceneTable) -> UnsafeRawPointer?) -> SceneTier {{\n"
               "{}    }}\n"
               "}}\n",
               named_bit(tables, "Authored"), named_bit(tables, "AdvisoryTitle"),
               named_bit(tables, "ContextMenu"), named_bit(tables, "PointerTarget"), conditions,
               state_index(table, "displayNone"), binding, uikit, active);
}

static void scene_helpers(struct builder *swift, const struct json *table) {
    put_format(swift, "private let sceneHidden: UInt32 = 1 << {}\n", state_index(table, "hidden"));
    put_text(swift,
               "@inline(__always)\n"
               "func sceneTableMask(_ tables: UInt64) -> UInt64 {\n"
               "    tables == 0 ? ~0 : tables\n"
               "}\n"
               "@inline(__always)\n"
               "func sceneLiveTables(_ header: UnsafePointer<ExactSceneHeader>) -> UInt64 {\n"
               "    // A delta names only changed tables. Older rows can still raise a node's tier.\n"
               "    header.pointee.whole != 0 ? sceneTableMask(header.pointee.tables) : ~0\n"
               "}\n"
               "@inline(__always)\n"
               "func sceneApplyHiddenRoots<R: SceneRevision>(\n"
               "    _ revision: R, _ header: UnsafePointer<ExactSceneHeader>, into hiddenRoots: inout Set<UInt32>\n"
               ") -> [UInt32] {\n"
               "    let whole = header.pointee.whole != 0\n"
               "    let mask = sceneTableMask(header.pointee.tables)\n"
               "    var changed: [UInt32] = []\n"
               "    if whole {\n"
               "        hiddenRoots = []\n"
               "    } else if !hiddenRoots.isEmpty, mask & (SceneTable.authoredBit | (1 << SceneTable.node.rawValue)) != 0 {\n"
               "        for r in revision.removals\n"
               "        where r.table == SceneTable.authored.rawValue || r.table == SceneTable.node.rawValue {\n"
               "            let id = UInt32(truncatingIfNeeded: r.key)\n"
               "            if hiddenRoots.remove(id) != nil { changed.append(id) }\n"
               "        }\n"
               "    }\n"
               "    if mask & SceneTable.authoredBit != 0 {\n"
               "        for r in revision.roles {\n"
               "            if r.state & sceneHidden != 0 {\n"
               "                if hiddenRoots.insert(r.node).inserted && !whole { changed.append(r.node) }\n"
               "            } else if hiddenRoots.remove(r.node) != nil {\n"
               "                changed.append(r.node)\n"
               "            }\n"
               "        }\n"
               "    }\n"
               "    guard !changed.isEmpty else { return changed }\n"
               "    if hiddenRoots.isEmpty {\n"
               "        hiddenRoots = []\n"
               "    } else if hiddenRoots.capacity > 32 && hiddenRoots.count * 4 <= hiddenRoots.capacity {\n"
               "        var compact = Set<UInt32>(minimumCapacity: hiddenRoots.count)\n"
               "        for id in hiddenRoots { compact.insert(id) }\n"
               "        hiddenRoots = compact\n"
               "    }\n"
               "    return changed\n"
               "}\n"
               "@inline(__always)\n"
               "func sceneNodes(\n"
               "    _ all: (UnsafeMutablePointer<Int>) -> UnsafePointer<UInt32>?,\n"
               "    _ node: (UInt32) -> UnsafePointer<ExactSceneNode>?\n"
               ") -> [ExactSceneNode] {\n"
               "    var count = 0\n"
               "    guard let ptr = all(&count), count > 0 else { return [] }\n"
               "    var out: [ExactSceneNode] = []\n"
               "    out.reserveCapacity(count)\n"
               "    for i in 0..<count {\n"
               "        if let n = node(ptr[i]) { out.append(n.pointee) }\n"
               "    }\n"
               "    return out\n"
               "}\n"
               "@inline(__always)\n"
               "func sceneString(_ arena: UnsafeBufferPointer<UInt8>, _ offset: UInt32, _ count: UInt32) -> String {\n"
               "    guard count > 0 else { return \"\" }\n"
               "    let start = Int(offset)\n"
               "    let bytes = UnsafeBufferPointer(rebasing: arena[start..<(start + Int(count))])\n"
               "    return String(decoding: bytes, as: UTF8.self)\n"
               "}\n"
               "extension ExactSceneNode {\n"
               "    @inline(__always) var tier: SceneTier { SceneKind(rawValue: kind)!.tier(flags) }\n"
               "    @inline(__always) var frame: CGRect { CGRect(x: Double(x), y: Double(y), width: Double(width), height: Double(height)) }\n"
               "}\n");
}

void cat_revision(struct catalogue *cat) {
    struct json_list tables = json_member(&cat->table, TEXT("tables")).array;
    struct catalogue_arrays arrays = cat_arrays(&cat->table);
    revision_records(&cat->records, tables, arrays);
    struct builder *swift = &cat->swift;
    put_text(swift, "enum SceneArray: UInt32 {\n");
    EACH (array, arrays)
        put_format(swift, "case {} = {}\n", cat_swift_case(cat_camel(array->field)), array->id);
    put_text(swift, "}\n");
    node_ids(swift, tables);
    revision_protocol(swift, arrays);
    raises(swift, &cat->table, tables);
    scene_helpers(swift, &cat->table);
}
