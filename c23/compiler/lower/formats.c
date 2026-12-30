// contract/lower/src/formats.rs
#include "lower.h"

#define NO_OFFSET 1e99
static const struct slice FORMATS_FIELDS_1[] = {
    TEXT("digits"),
    TEXT("decimal"),
    TEXT("group"),
    TEXT("grouping"),
    TEXT("decimalStyle"),
    TEXT("percent"),
    TEXT("currencyTemplates"),
    TEXT("currencies"),
    TEXT("compact"),
    TEXT("plurals"),
    TEXT("medium"),
    TEXT("mediumNames"),
    TEXT("monthYear"),
    TEXT("monthYearNames"),
    TEXT("short"),
    TEXT("shortNames"),
    TEXT("weekdays"),
    TEXT("time"),
    TEXT("timePeriods"),
    TEXT("time12"),
    TEXT("time12Periods"),
    TEXT("time23"),
    TEXT("time23Periods"),
    TEXT("dateTime"),
    TEXT("days"),
    TEXT("weekdayDate"),
    TEXT("weekdayDateNames"),
    TEXT("weekdayYear"),
    TEXT("weekdayYearNames"),
    TEXT("weekdayLabels"),
    TEXT("monthDay"),
    TEXT("monthDayNames"),
    TEXT("time2Digit"),
    TEXT("time2DigitPeriods"),
    TEXT("time2Digit12"),
    TEXT("time2Digit12Periods"),
    TEXT("time2Digit23"),
    TEXT("time2Digit23Periods"),
    TEXT("weekdaysNarrow"),
    TEXT("months"),
    TEXT("monthsShort"),
    TEXT("weekdaysShort"),
    TEXT("ranges"),
    TEXT("full"),
    TEXT("fileSizes"),
    TEXT("durations"),
    TEXT("relativeTimes"),
};
const struct slice_list FORMATS_FIELDS = {(void *)FORMATS_FIELDS_1, 47, 0};

static struct slice formats_record_for(struct slice tag, struct used_fields selected);

// formats.rs:58-75
bool lower_lowerer_keyboard(struct lower_lowerer *self, uint32_t *out, struct lower_error *error) {
    struct plan *plan = &self->b.plan;
    for (uint32_t i = 0; i < plan->resources.count; i++) {
        if (slice_equal(plan_str(plan, plan->resources.at[i].name), KEYBOARD)) {
            *out = i;
            return true;
        }
    }
    bool declared = false;
    for (uint32_t i = 0; i < plan->sources.count && !declared; i++)
        declared = slice_equal(plan_str(plan, plan->sources.at[i].name), PAGE_SOURCE);
    struct types_ty string = {.kind = TYPES_TY_STRING};
    uint32_t text;
    TRY(lower_lowerer_ty_id(self, &string, &text, error));
    struct slice_u32_pair_list fields = {};
    PUSH(&fields, {KEYBOARD, text});
    uint32_t ty = plan_builder_record(&self->b, KEYBOARD, fields);
    if (!declared)
        plan_builder_source(&self->b, PAGE_SOURCE, (struct u32_list){}, ty);
    *out = plan_builder_resource(&self->b, KEYBOARD, PAGE_SOURCE, (struct plan_code_list){}, ty, nullptr);
    return true;
}

// formats.rs:78-95
void formats_time_zones(struct plan_builder *builder, const struct expr *zone) {
    struct slice_list all = time_zone_names();
    if (builder->plan.time_zones.count == all.count)
        return;
    struct slice_list names = all;
    if (zone->kind == EXPR_STR)
        names = LIST_OF(struct slice_list, zone->str.text);
    struct slice_u8_list_pair_list zones = {};
    EACH (name, names) {
        struct u8_list raw = {};
        if (time_zone_data(*name, &raw))
            PUSH(&zones, {*name, raw});
    }
    plan_builder_time_zones(builder, zones);
}

// The offset of a zone at `instant` (a local, or the zero instant when none), by the zone's name
// when it is written in the call (`named`), else by the zone's local `bound[at]`.
static void formats_zone_offset(struct asm_ *asm_, struct u16_option instant, struct str_id_option named,
                                const uint16_t bound[3], size_t at) {
    struct label unknown = asm__label(asm_);
    struct label end = asm__label(asm_);
    if (instant.some)
        asm__load_local(asm_, instant.value);
    else
        asm__number(asm_, 0.0);
    if (named.some)
        asm__str(asm_, named.value);
    else
        asm__load_local(asm_, bound[at]);
    asm__call(asm_, STDLIB_UTC_OFFSET_AT);
    asm__jump_if_none(asm_, unknown);
    asm__simple(asm_, OPCODE_UNWRAP);
    asm__jump(asm_, end);
    asm__place(asm_, unknown);
    asm__simple(asm_, OPCODE_POP);
    asm__number(asm_, NO_OFFSET);
    asm__place(asm_, end);
}

// formats.rs:105-164
bool formats_zoned(struct lower_lowerer *l, struct asm_ *asm_, enum stdlib f, struct expr_list args,
                   const struct types_scope *scope, uint16_t *locals, size_t *out,
                   struct lower_error *error) {
    struct size_option offset_index = checks_offset_param(f);
    if (!offset_index.some) {
        *out = 0;
        return true;
    }
    size_t at = offset_index.value;
    const struct expr *zone = &args.at[at];
    struct types_ty zone_ty;
    struct type_error ignored;
    if (!inference_infer(zone, scope, &l->types->shapes, &zone_ty, &ignored)
        || !types_ty_is_string(&zone_ty)) {
        *out = 0;
        return true;
    }
    formats_time_zones(&l->b, zone);
    // A zone written in the call stays a constant, so a web page looks up that zone alone.
    struct str_id_option named = {};
    if (zone->kind == EXPR_STR)
        named = (struct str_id_option){true, plan_builder_str(&l->b, zone->str.text)};
    uint16_t bound[3] = {};
    bool key = false;
    size_t count = at + (named.some ? 0 : 1);
    for (size_t i = 0; i < count; i++) {
        const struct expr *arg = &args.at[i];
        struct types_ty ty;
        TRY(expr_compile(l, asm_, arg, scope, locals, &ty, error));
        key |= i == 0 && types_ty_is_string(&ty);
        asm__bind_local(asm_);
        TRY(error_next_local(locals, expr_span(arg), &bound[i], error));
    }
    asm__load_local(asm_, bound[0]);
    if (at == 1) {
        // A day key keeps its day in every zone.
        struct u16_option instant = {};
        if (!key)
            instant = (struct u16_option){true, bound[0]};
        formats_zone_offset(asm_, instant, named, bound, at);
        *out = 2;
        return true;
    }
    formats_zone_offset(asm_, (struct u16_option){true, bound[0]}, named, bound, at);
    asm__bind_local(asm_);
    uint16_t then;
    TRY(error_next_local(locals, expr_span(zone), &then, error));
    asm__load_local(asm_, bound[1]);
    formats_zone_offset(asm_, (struct u16_option){true, bound[1]}, named, bound, at);
    asm__load_local(asm_, then);
    asm__simple(asm_, OPCODE_SUB);
    asm__number(asm_, 60000.0);
    asm__simple(asm_, OPCODE_MUL);
    asm__simple(asm_, OPCODE_ADD);
    asm__load_local(asm_, then);
    *out = 3;
    return true;
}

// formats.rs:229-236
const struct used_fields USED_FIELDS_ALL = {
    .narrow = true,
    // Every date style: `1 << DATE_STYLES.len()`, minus one, with four styles.
    .styles = (1u << 4) - 1,
    .ranges = true,
    .file_sizes = true,
    .durations = true,
    .relative_times = true,
};

// formats.rs:238-243
void used_fields_select(struct used_fields *self, struct slice style) {
    self->narrow |= slice_is(style, "weekday-narrow");
    for (uint32_t i = 0; i < GENERATED_DATE_STYLES.count; i++) {
        if (slice_equal(GENERATED_DATE_STYLES.at[i], style)) {
            self->styles |= 1u << i;
            break;
        }
    }
}

// formats.rs:248-255
struct slice_json_map formats_locales(void) {
    static const char FORMATS[] = {
#embed "../../../contract/lower/cldr/formats.json"
    };
    static thread_local struct slice_json_map LOCALES;
    if (!LOCALES.count) {
        clear_at_end(&LOCALES, sizeof LOCALES);
        struct json file;
        struct slice wrong;
        if (!json_parse((struct slice){FORMATS, sizeof FORMATS}, &file, &wrong))
            UNREACHABLE("formats.json parses");
        LOCALES = *json_is_object(json_get(&file, TEXT("locales")));
    }
    return LOCALES;
}

// formats.rs:259-267
struct slice_option formats_lookup(struct slice tag) {
    struct slice before, after;
    if (slice_split_once(tag, TEXT("-u-"), &before, &after))
        tag = before;
    struct slice_json_map locales = formats_locales();
    for (;;) {
        EACH (locale, locales) {
            if (slice_equal_ignore_case(locale->key, tag))
                return (struct slice_option){true, locale->key};
        }
        uint32_t dash = slice_rfind(tag, TEXT("-"));
        if (dash == NONE)
            return (struct slice_option){};
        tag = slice_to(tag, dash);
    }
}

// formats.rs:271-291
struct json formats_fields(struct slice name) {
    struct json merged = json_object();
    struct slice parent, last;
    if (slice_rsplit_once(name, TEXT("-"), &parent, &last)) {
        struct slice_option canonical = formats_lookup(parent);
        if (canonical.some)
            merged = formats_fields(canonical.value);
    }
    struct slice_json_map locales = formats_locales();
    const struct json *locale = slice_json_map_get(locales, name);
    if (!locale)
        UNREACHABLE("no locale of this name in formats.json");
    EACH (entry, locale->object) {
        struct json *old = json_get(&merged, entry->key);
        struct json_list *items = old ? json_is_array(old) : nullptr;
        struct slice_json_map *patch = json_is_object(&entry->value);
        if (items && patch) {
            EACH (patched, *patch) {
                uint64_t index = 0;
                if (!slice_u64(patched->key, &index))
                    UNREACHABLE("a patch of a list is keyed by its index");
                if (index >= items->count)
                    UNREACHABLE("a patch of a list is past its end");
                items->at[index] = json_clone(patched->value);
            }
        } else {
            json_set(&merged, entry->key, json_clone(entry->value));
        }
    }
    return merged;
}

// formats.rs:293-307
void formats_join(const struct json *value, size_t depth, struct builder *out) {
    if (value->kind == JSON_STRING) {
        put(out, value->string);
        return;
    }
    if (value->kind == JSON_ARRAY) {
        char separator = depth >= 1 ? 0x1d : 0x1f;
        for (uint32_t i = 0; i < value->array.count; i++) {
            if (i > 0)
                put_byte(out, separator);
            formats_join(&value->array.at[i], depth + 1, out);
        }
        return;
    }
    UNREACHABLE("formats.json holds a value that is neither text nor a list");
}

// Whether the style at `i` of DATE_STYLES is among those a selection uses.
static bool formats_style_used(struct used_fields selected, uint32_t i) {
    return selected.styles & (1u << i);
}

// formats.rs:315-342
static struct slice formats_record_for(struct slice tag, struct used_fields selected) {
    struct slice_option name = formats_lookup(tag);
    struct json fields = formats_fields(name.some ? name.value : TEXT("en"));
    struct builder out = {};
    // The last style, "full", has its form after the ranges.
    bool wanted[] = {
        selected.narrow,
        formats_style_used(selected, 0),
        formats_style_used(selected, 1),
        formats_style_used(selected, 2),
        selected.ranges,
        formats_style_used(selected, 3),
        selected.file_sizes,
        selected.durations,
        selected.relative_times,
    };
    const uint32_t wanted_count = (uint32_t)(sizeof wanted / sizeof wanted[0]);
    const uint32_t optional = FORMATS_FIELDS.count - wanted_count;
    uint32_t used = 0;
    for (uint32_t i = wanted_count; i-- > 0;) {
        if (wanted[i]) {
            used = i + 1;
            break;
        }
    }
    const uint32_t count = optional + used;
    for (uint32_t i = 0; i < count; i++) {
        if (i > 0)
            put_byte(&out, 0x1e);
        if (i < optional || wanted[i - optional]) {
            struct json value = json_member(&fields, FORMATS_FIELDS.at[i]);
            formats_join(&value, 0, &out);
        }
    }
    return built(&out);
}

// formats.rs:347-349
struct slice_list_option formats_records(struct slice_list tables) {
    return formats_records_for(tables, USED_FIELDS_ALL);
}

// formats.rs:351-360
struct slice_list_option formats_records_for(struct slice_list tables, struct used_fields selected) {
    struct slice_list all = {};
    EACH (table, tables)
        PUSH(&all, formats_record_for(*table, selected));
    if (!all.count)
        return (struct slice_list_option){};
    struct slice en = formats_record_for(TEXT("en"), selected);
    bool differs = false;
    EACH (record, all) {
        if (!slice_equal(*record, en)) {
            differs = true;
            break;
        }
    }
    return differs ? (struct slice_list_option){true, all} : (struct slice_list_option){};
}
