// scene/images/generator/codegen_kotlin.rs and codegen_layout.rs
#include "catalogue.h"

struct kotlin_field {
    struct catalogue_field stored;
    uint64_t offset, width;
};
LIST(kotlin_fields, struct kotlin_field);

struct kotlin_layout {
    struct slice name;
    uint64_t size, alignment, extent;
    struct kotlin_fields fields;
};
LIST(kotlin_layouts, struct kotlin_layout);

static struct json_list rows(const struct json *owner, const char *name) {
    const struct json *list = json_get(owner, slice_of(name));
    if (!list || list->kind != JSON_ARRAY)
        panic(format("Expected a scene array for {}", name));
    return list->array;
}

static struct slice constant(struct slice name) {
    struct builder out = {};
    char previous = ' ';
    for (uint32_t i = 0; i < name.length; i++) {
        char ch = name.at[i];
        if (is_ascii_alphanumeric(ch)) {
            if (is_ascii_upper(ch) && is_ascii_lower(previous))
                put_byte(&out, '_');
            put_byte(&out, (char)ascii_upper(ch));
        } else if (!out.length || out.at[out.length - 1] != '_') {
            put_byte(&out, '_');
        }
        previous = ch;
    }
    return built(&out);
}

static struct slice method(struct slice name) {
    struct slice word = cat_camel(name);
    if (!word.length)
        panic(TEXT("A scene field needs a name"));
    return format("{}{}", CHAR(ascii_lower(word.at[0])), slice_from(word, 1));
}

static const struct kotlin_layout *find_layout(struct kotlin_layouts layouts, struct slice type) {
    EACH (layout, layouts)
        if (slice_equal(layout->name, type))
            return layout;
    return nullptr;
}

static uint64_t aligned(uint64_t end, uint64_t alignment) {
    if (end > UINT64_MAX - (alignment - 1))
        panic(TEXT("Scene layout overflow"));
    return (end + alignment - 1) & ~(alignment - 1);
}

static void place(struct kotlin_layout *layout, struct kotlin_layouts prior, struct catalogue_field field) {
    uint64_t size, alignment;
    if (slice_in(field.type, "u32", "f32", "ColourRole")) {
        size = alignment = 4;
    } else if (slice_in(field.type, "u64", "i64")) {
        size = alignment = 8;
    } else {
        const struct kotlin_layout *nested = find_layout(prior, field.type);
        if (!nested)
            panic(format("{}.{}: {} has no published scene layout", layout->name, field.name, field.type));
        size = nested->size;
        alignment = nested->alignment;
    }
    uint64_t offset = aligned(layout->extent, alignment);
    if (!field.count || size > (UINT64_MAX - offset) / field.count)
        panic(format("Invalid width for {}.{}", layout->name, field.name));
    uint64_t width = size * field.count;
    PUSH(&layout->fields, {field, offset, width});
    layout->extent = offset + width;
    if (layout->alignment < alignment)
        layout->alignment = alignment;
}

// Focus records travel without padding over the wire.
static void check_focus(const struct kotlin_layout *layout) {
    uint64_t bytes = 0;
    EACH (field, layout->fields) {
        struct slice type = field->stored.type;
        if (!slice_in(type, "u32", "u64", "i64") || bytes != field->offset)
            panic(format("Invalid focus wire layout for {}.{}", layout->name, field->stored.name));
        bytes += slice_is(type, "u32") ? 4 : 8;
    }
    if (bytes != layout->size)
        panic(format("Invalid focus wire stride for {}", layout->name));
}

static void record(struct kotlin_layouts *layouts, const struct json *row, bool native, bool focus) {
    struct kotlin_layout layout = {.name = cat_name(row), .alignment = 1};
    EACH (decl, rows(row, "fields"))
        EACH (field, cat_stored(decl))
            place(&layout, *layouts, *field);
    const struct json *extra = json_get(row, TEXT("native_fields"));
    if (native && extra && extra->kind == JSON_ARRAY)
        EACH (decl, extra->array)
            EACH (field, cat_stored(decl))
                place(&layout, *layouts, *field);
    layout.size = aligned(layout.extent, layout.alignment);
    if (focus)
        check_focus(&layout);
    PUSH(layouts, layout);
}

static struct kotlin_layouts records(const struct json *table) {
    struct kotlin_layouts layouts = {};
    struct json_list tables = rows(table, "tables");
    bool native = false;
    EACH (row, tables) {
        struct json feature = json_member(row, TEXT("feature"));
        native |= feature.kind == JSON_STRING && slice_is(feature.string, "native");
    }
    EACH (row, rows(table, "records"))
        if (!slice_is(cat_name(row), "GradientLayer"))
            record(&layouts, row, native, false);
    EACH (row, tables)
        record(&layouts, row, native, false);
    struct json focus = json_member(table, TEXT("focus_extension"));
    EACH (row, rows(&focus, "records"))
        record(&layouts, row, native, true);
    return layouts;
}

static void entry(struct builder *out, struct slice name, uint32_t value) {
    put_format(out, "    const val {}: Int = {}\n", constant(name), (int32_t)value);
}

static void numbered(struct builder *out, struct slice name, struct json_list values, bool bits) {
    put_format(out, "object Scene{} {{\n", name);
    if (bits && values.count > 32)
        panic(format("Scene{} exceeds 32 bits", name));
    for (uint32_t i = 0; i < values.count; i++)
        entry(out, cat_name(&values.at[i]), bits ? UINT32_C(1) << i : i);
    put(out, TEXT("}\n\n"));
}

static struct slice codes(const struct catalogue *cat, struct catalogue_arrays arrays) {
    struct builder out = {};
    static const struct {
        const char *name, *key;
    } groups[] = {{"Tier", "tiers"},   {"Host", "hosts"},           {"Kind", "kinds"},
                  {"Role", "roles"},   {"Table", "tables"},         {"Presentation", "presentations"},
                  {"Phase", "phases"}, {"Observed", "observations"}};
    for (size_t i = 0; i < sizeof groups / sizeof groups[0]; i++)
        numbered(&out, slice_of(groups[i].name), rows(&cat->table, groups[i].key), false);
    put(&out, TEXT("object SceneArray {\n"));
    EACH (array, arrays)
        entry(&out, array->field, array->id);
    put(&out, TEXT("}\n\n"));
    numbered(&out, TEXT("Flag"), rows(&cat->table, "flags"), true);
    numbered(&out, TEXT("State"), rows(&cat->table, "states"), true);
    put(&out, TEXT("object SceneColourRole {\n"));
    entry(&out, TEXT("none"), 0);
    uint32_t colour = 0;
    EACH (row, rows(&cat->kernel, "colors"))
        entry(&out, cat_name(json_at(row, 0)), ++colour);
    put(&out, TEXT("}\n\n"));
    struct json enums = json_member(&cat->kernel, TEXT("enums"));
    EACH (name, TEXTS(TEXT("TextAlign"), TEXT("FontStyle"), TEXT("Direction"), TEXT("WhiteSpace"),
                      TEXT("TextOverflow"), TEXT("FontVariantNumeric"))) {
        struct json group = json_member(&enums, *name);
        numbered(&out, format("Kernel{}", *name), rows(&group, "values"), false);
    }
    return built(&out);
}

// The catalogue identity uses FNV-1a. Numbers and string lengths are always eight little-endian bytes.
static void hash(uint64_t *state, uint64_t number, struct slice name) {
    uint64_t prime = UINT64_C(0x100000001b3);
    for (unsigned i = 0; i < 8; i++)
        *state = (*state ^ (uint8_t)(number >> (8 * i))) * prime;
    for (unsigned i = 0; i < 8; i++)
        *state = (*state ^ (uint8_t)((uint64_t)name.length >> (8 * i))) * prime;
    for (uint32_t i = 0; i < name.length; i++)
        *state = (*state ^ (uint8_t)name.at[i]) * prime;
}

static uint64_t fingerprint(struct catalogue_arrays arrays, struct kotlin_layouts layouts,
                            struct slice constants) {
    uint64_t state = UINT64_C(0xcbf29ce484222325);
    hash(&state, arrays.count, TEXT("arrays"));
    EACH (array, arrays) {
        hash(&state, array->id, array->field);
        hash(&state, 0, array->rust);
    }
    hash(&state, layouts.count, TEXT("records"));
    EACH (layout, layouts) {
        hash(&state, layout->size, layout->name);
        hash(&state, layout->fields.count, TEXT("fields"));
        EACH (field, layout->fields) {
            hash(&state, field->offset, field->stored.name);
            hash(&state, field->width, field->stored.type);
        }
    }
    hash(&state, 0, constants);
    return state;
}

static struct slice tier(struct slice row, const struct json *value) {
    if (!value || value->kind != JSON_STRING || !slice_in(value->string, "Nothing", "Layer", "View"))
        panic(format("{}: set the Android tier to Nothing, Layer or View", row));
    return format("SceneTier.{}", constant(value->string));
}

struct raising {
    struct builder keys, args, scans, removals;
};

static void raising_table(struct raising *parts, const struct json *row) {
    struct slice name = cat_name(row);
    struct slice range = method(cat_name(json_get(row, TEXT("rows"))));
    struct json_list keys = rows(row, "key");
    if (!keys.count)
        panic(format("{} needs a key", name));
    struct slice key = cat_name(&keys.at[0]);
    put_format(&parts->args, "        {}: SceneReader.Range<Scene{}>,\n", range, name);
    put_format(&parts->scans, "        for (index in 0 until {}.size / Scene{}.STRIDE) {{\n", range, name);
    put_format(&parts->removals, "                SceneTable.{} -> ", constant(name));
    if (slice_is(key, "node")) {
        put_format(&parts->scans, "            add(Scene{}.node({}, index))\n", name, range);
        put(&parts->removals, TEXT("add(SceneRemoval.key(removals, index).toUInt())\n"));
    } else {
        put_format(&parts->keys, "    interface Held{} {{ val node: UInt }}\n", name);
        put_format(&parts->args, "        held{}: (ULong) -> Held{}?,\n", name, name);
        put_format(&parts->scans,
                   "            val previous = held{}(Scene{}.{}({}, index))?.node\n"
                   "            val node = Scene{}.node({}, index)\n"
                   "            if (previous != null && previous != node) add(previous)\n"
                   "            add(node)\n",
                   name, name, method(key), range, name, range);
        put_format(&parts->removals, "held{}(SceneRemoval.key(removals, index))?.let {{ add(it.node) }}\n",
                   name);
    }
    put(&parts->scans, TEXT("        }\n"));
}

static void android_tiers(struct builder *out, const struct json *table) {
    struct json_list tiers = rows(table, "tiers");
    if (tiers.count != 3 || !slice_is(cat_name(&tiers.at[0]), "Nothing")
        || !slice_is(cat_name(&tiers.at[1]), "Layer") || !slice_is(cat_name(&tiers.at[2]), "View"))
        panic(TEXT("Android requires exactly Nothing, Layer and View tiers"));
    uint32_t mask = 0;
    struct builder raises = {};
    struct raising parts = {};
    struct json_list tables = rows(table, "tables");
    for (uint32_t i = 0; i < tables.count; i++) {
        const struct json *row = &tables.at[i];
        struct json raised = json_member(row, TEXT("raises"));
        if (raised.kind != JSON_OBJECT)
            continue;
        struct slice name = cat_name(row);
        const struct json *android = json_get(&raised, TEXT("android"));
        struct slice selected = tier(name, android);
        if (slice_is(android->string, "Nothing"))
            continue;
        if (i >= 32)
            panic(TEXT("Android uses the published 32-bit table mask"));
        mask |= UINT32_C(1) << i;
        put_format(&raises, "        if (tableMask and (1 shl SceneTable.{}) != 0) tier = maxOf(tier, {})\n",
                   constant(name), selected);
        raising_table(&parts, row);
    }
    put_format(out,
               "object SceneAndroidTier {{\n"
               "    const val RAISING_TABLES_MASK: Int = {}\n"
               "    fun tier(kind: Int, tableMask: Int, listRowRoot: Boolean): Int {{\n"
               "        var tier = when (kind) {{\n",
               (int32_t)mask);
    EACH (kind, rows(table, "kinds")) {
        struct slice name = cat_name(kind);
        struct json tiers = json_member(kind, TEXT("tier"));
        put_format(out, "            SceneKind.{} -> {}\n", constant(name),
                   tier(name, json_get(&tiers, TEXT("android"))));
    }
    struct slice floor = tier(TEXT("list row root"), json_get(table, TEXT("android_list_row_root")));
    put_format(out,
               "            else -> throw IllegalArgumentException(\"Unknown scene kind: $kind\")\n"
               "        }}\n"
               "        if (listRowRoot) tier = maxOf(tier, {})\n"
               "{}        return tier\n"
               "    }}\n",
               floor, raises);
    put_format(out,
               "{}\n"
               "    // Use the rows held before applying the revision for its visit keys.\n"
               "    fun raisingNodes(\n"
               "        removals: SceneReader.Range<SceneRemoval>,\n"
               "{}    ): List<UInt> = buildList {{\n"
               "{}        for (index in 0 until removals.size / SceneRemoval.STRIDE) {{\n"
               "            when (SceneRemoval.table(removals, index).toInt()) {{\n"
               "{}            }}\n"
               "        }}\n"
               "    }}\n"
               "}}\n",
               parts.keys, parts.args, parts.scans, parts.removals);
}

static void leaf(struct builder *out, struct slice owner, struct slice path, struct slice type,
                 struct slice offset) {
    const char *kotlin, *read, *convert = "";
    if (slice_in(type, "u32", "ColourRole")) {
        kotlin = "UInt";
        read = "Int";
        convert = ".toUInt()";
    } else if (slice_is(type, "f32")) {
        kotlin = read = "Float";
    } else if (slice_is(type, "u64")) {
        kotlin = "ULong";
        read = "Long";
        convert = ".toULong()";
    } else if (slice_is(type, "i64")) {
        kotlin = read = "Long";
    } else {
        panic(format("{}.{}: {} has no Kotlin reader", owner, path, type));
    }
    put_format(out,
               "    fun {}(range: SceneReader.Range<Scene{}>, index: Int): {} =\n"
               "        range.bytes.get{}(rowOffset(index, STRIDE, {})){}\n",
               method(path), owner, kotlin, read, offset, convert);
}

static void leaves(struct builder *out, struct kotlin_layouts layouts, const struct kotlin_layout *layout,
                   struct slice owner, struct slice prefix, struct slice prior) {
    EACH (field, layout->fields) {
        const struct kotlin_layout *child = find_layout(layouts, field->stored.type);
        struct slice base = format("{}{}", prefix, field->stored.name);
        struct slice start = format("{}Scene{}.OFFSET_{}", prior, layout->name, constant(field->stored.name));
        for (uint32_t i = 0; i < field->stored.count; i++) {
            struct slice path = base, offset = start;
            if (field->stored.count > 1) {
                path = format("{}_{}", base, i);
                offset = format("{} + {}", start, i * (field->width / field->stored.count));
            }
            if (child)
                leaves(out, layouts, child, owner, format("{}_", path), format("{} + ", offset));
            else
                leaf(out, owner, path, field->stored.type, offset);
        }
    }
}

static void padding(struct builder *out, struct slice name, uint64_t start, uint64_t end) {
    struct slice code = constant(name);
    put_format(out,
               "    const val PADDING_{}_OFFSET: Int = {}\n"
               "    const val PADDING_{}_SIZE: Int = {}\n",
               code, start, code, end - start);
}

static void reader(struct builder *out, struct kotlin_layouts layouts, const struct kotlin_layout *layout) {
    put_format(out, "object Scene{} {{\n    const val STRIDE: Int = {}\n    const val ALIGNMENT: Int = {}\n",
               layout->name, layout->size, layout->alignment);
    if (slice_is(layout->name, "Header"))
        put_format(out, "    const val LENT_EXTENT: Int = {}\n", layout->extent);
    put_format(out,
               "    fun range(reader: SceneReader, bytes: ByteBuffer): SceneReader.Range<Scene{}> = "
               "reader.table(bytes, STRIDE)\n",
               layout->name);
    EACH (field, layout->fields)
        put_format(out, "    const val OFFSET_{}: Int = {}\n", constant(field->stored.name), field->offset);
    uint64_t end = 0;
    EACH (field, layout->fields) {
        if (end < field->offset)
            padding(out, format("before_{}", field->stored.name), end, field->offset);
        end = field->offset + field->width;
    }
    if (end < layout->size)
        padding(out, TEXT("tail"), end, layout->size);
    leaves(out, layouts, layout, layout->name, (struct slice){}, (struct slice){});
    put(out, TEXT("}\n\n"));
}

static const char reader_template[] =
    "/** Read while the JNI loan is live. The caller gives each range its own buffer view. */\n"
    "class SceneReader private constructor(header: ByteBuffer) {\n"
    "    @JvmInline value class Range<T> internal constructor(internal val bytes: ByteBuffer) {\n"
    "        internal val size: Int get() = bytes.limit()\n"
    "    }\n"
    "\n"
    "    class Catalogue private constructor() {\n"
    "        fun revision(header: ByteBuffer): SceneReader = SceneReader(header)\n"
    "\n"
    "        companion object {\n"
    "            fun connect(): Catalogue {\n"
    "                val actual = SceneCatalogueJni.fingerprint().toULong()\n"
    "                require(actual == SCENE_CATALOGUE_FINGERPRINT) {\n"
    "                    \"Scene catalogue fingerprint mismatch: expected "
    "${SCENE_CATALOGUE_FINGERPRINT.toString(16).padStart(16, '0')}, found ${actual.toString(16).padStart(16, "
    "'0')}\"\n"
    "                }\n"
    "                return Catalogue()\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "\n"
    "    init {\n"
    "        require(header.limit() >= SceneHeader.OFFSET_SCHEMA + Int.SIZE_BYTES) {\n"
    "            \"Scene schema version is missing from the revision header\"\n"
    "        }\n"
    "        val raw = header.getInt(SceneHeader.OFFSET_SCHEMA)\n"
    "        val schema = if (header.order() == ByteOrder.LITTLE_ENDIAN) raw else Integer.reverseBytes(raw)\n"
    "        require(schema == SCENE_SCHEMA_VERSION) {\n"
    "            \"Scene schema version mismatch: expected $SCENE_SCHEMA_VERSION, found $schema\"\n"
    "        }\n"
    "        require(header.limit() == SceneHeader.LENT_EXTENT) {\n"
    "            \"Scene revision header length must be ${SceneHeader.LENT_EXTENT} bytes\"\n"
    "        }\n"
    "    }\n"
    "\n"
    "    val header: Range<SceneHeader> = Range(header.order(ByteOrder.LITTLE_ENDIAN))\n"
    "\n"
    "    internal fun <T> table(bytes: ByteBuffer, stride: Int): Range<T> {\n"
    "        require(bytes.limit() % stride == 0) {\n"
    "            \"Scene table length ${bytes.limit()} is not a whole number of $stride-byte records\"\n"
    "        }\n"
    "        return Range(bytes.order(ByteOrder.LITTLE_ENDIAN))\n"
    "    }\n"
    "}\n"
    "\n"
    "private object SceneCatalogueJni {\n"
    "    external fun fingerprint(): Long\n"
    "}\n"
    "\n"
    "private fun rowOffset(index: Int, stride: Int, field: Int): Int =\n"
    "    Math.addExact(Math.multiplyExact(index, stride), field)\n"
    "\n";

void cat_kotlin(struct catalogue *cat) {
    struct kotlin_layouts layouts = records(&cat->table);
    struct catalogue_arrays arrays = cat_arrays(&cat->table);
    struct slice constants = codes(cat, arrays);
    cat->fingerprint = fingerprint(arrays, layouts, constants);
    struct builder *out = &cat->kotlin;
    put_format(out,
               "// Generated from the scene and kernel tables.\n"
               "package dev.exact.core\n\n"
               "import java.nio.ByteBuffer\n"
               "import java.nio.ByteOrder\n\n"
               "const val SCENE_SCHEMA_VERSION: Int = {}\n"
               "const val SCENE_CATALOGUE_FINGERPRINT: ULong = 0x{:016x}uL\n\n",
               json_member(&cat->table, TEXT("version")).whole, cat->fingerprint);
    put(out, (struct slice){reader_template, sizeof reader_template - 1});
    put(out, constants);
    android_tiers(out, &cat->table);
    EACH (layout, layouts)
        reader(out, layouts, layout);
}
