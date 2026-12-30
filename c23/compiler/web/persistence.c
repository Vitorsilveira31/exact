// web/src/web_persist.rs and web_settings.rs (LLP 1116 D5)
#include "persistence.h"
#include "value-types.h"
#include "development.h"
#include "account.h"
#include "resources.h"
#include "emit-expr.h"
#include "../observe/observe.h"

static struct slice app_id(const struct manifest *manifest) {
    struct json app = json_member(&manifest->json, TEXT("app"));
    struct json id = json_member(&app, TEXT("id"));
    return id.kind == JSON_STRING ? id.string : (struct slice){};
}

static struct slice setting_namespace(const struct manifest *manifest, const struct json *settings) {
    const struct json *space = json_get(settings, TEXT("namespace"));
    return !space ? app_id(manifest) : space->kind == JSON_STRING ? space->string : (struct slice){};
}

static bool persisted(const struct plan *plan, uint32_t id) {
    const struct slots_row *slot = plan_slot(plan, id);
    return slot->persist && !slot->owner.some;
}

static bool names_root(const struct plan *plan, struct slice name) {
    if (slice_starts(name, DIAL_SLOT))
        return false;
    EACH (slot, plan->slots)
        if (slot->persist && !slot->owner.some && slice_equal(plan_str(plan, slot->name), name))
            return true;
    return false;
}

static bool valid_import(const struct json *entry) {
    if (entry->kind != JSON_OBJECT)
        return false;
    EACH (member, entry->object)
        if (!slice_in(member->key, "key", "path"))
            return false;
    struct json key = json_member(entry, TEXT("key"));
    if (key.kind != JSON_STRING || !key.string.length || slice_starts(key.string, TEXT("exact:settings:")))
        return false;
    const struct json *path = json_get(entry, TEXT("path"));
    if (!path)
        return true;
    if (path->kind != JSON_ARRAY)
        return false;
    EACH (field, path->array)
        if (field->kind != JSON_STRING)
            return false;
    return true;
}

static bool valid_namespace(struct slice space) {
    for (uint32_t i = 0; i < space.length; i++) {
        uint8_t c = space.at[i];
        if (!is_ascii_alphanumeric(c) && c != '.' && c != '-' && c != '_')
            return false;
    }
    return space.length != 0;
}

bool web_settings_validate(const struct manifest *manifest, const struct plan *plan, struct slice *error) {
    const struct json *settings = json_get(&manifest->json, TEXT("web_settings"));
    if (!settings)
        return true;
    if (settings->kind != JSON_OBJECT) {
        *error = TEXT("web_settings must be an object");
        return false;
    }
    EACH (member, settings->object)
        if (!slice_in(member->key, "version", "namespace", "slots")) {
            *error = format("Unknown field web_settings.{}", member->key);
            return false;
        }
    struct json version = json_member(settings, TEXT("version"));
    if (version.kind != JSON_UNSIGNED || !version.whole || version.whole > UINT32_MAX) {
        *error = TEXT("web_settings.version must be a nonzero unsigned 32-bit integer");
        return false;
    }
    if (!valid_namespace(setting_namespace(manifest, settings))) {
        *error = TEXT("web_settings.namespace needs letters, digits, dots, hyphens or underscores");
        return false;
    }
    struct json slots = json_member(settings, TEXT("slots"));
    if (slots.kind != JSON_OBJECT || !slots.object.count) {
        *error = TEXT("web_settings.slots needs at least one root persisted state");
        return false;
    }
    EACH (entry, slots.object) {
        if (!names_root(plan, entry->key)) {
            *error = format("web_settings.slots.{} must name a root state declared persist", entry->key);
            return false;
        }
        if (entry->value.kind != JSON_OBJECT) {
            *error = format("web_settings.slots.{} must be an object", entry->key);
            return false;
        }
        EACH (member, entry->value.object)
            if (!slice_in(member->key, "scope", "from")) {
                *error = format("Unknown field web_settings.slots.{}.{}", entry->key, member->key);
                return false;
            }
        const struct json *scope = json_get(&entry->value, TEXT("scope"));
        if (scope && (scope->kind != JSON_STRING || !slice_in(scope->string, "origin", "window"))) {
            *error = format("web_settings.slots.{}.scope must be origin or window", entry->key);
            return false;
        }
        const struct json *from = json_get(&entry->value, TEXT("from"));
        if (!from)
            continue;
        if (from->kind != JSON_ARRAY) {
            *error = format("web_settings.slots.{}.from must be an array", entry->key);
            return false;
        }
        EACH (source, from->array)
            if (!valid_import(source)) {
                *error = format("web_settings.slots.{}.from needs a named legacy key outside the stable "
                                "settings namespace and an optional path of field names", entry->key);
                return false;
            }
    }
    return true;
}

bool web_persisted_field(const struct plan *plan, uint32_t site) {
    EACH (binding, sites_node_bindings(plan, &plan->nodes.at[site])) {
        if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_VALUE))
            continue;
        EACH (step, bytecode_input_instructions(plan, plan_code(plan, binding->expr)))
            if (step->ok && step->value.op == OPCODE_LOAD_SLOT
                && persisted(plan, (uint32_t)step->value.args.at[0]))
                return true;
    }
    return false;
}

// A later declaration can start from a value read from the browser's store.
struct u32_set web_persistence_slots(const struct plan *plan) {
    struct u32_set slots = {};
    for (uint32_t i = 0; i < plan->slots.count; i++) {
        const struct slots_row *slot = plan_slot(plan, i);
        if (persisted(plan, i)) {
            u32_set_add(&slots, i);
            continue;
        }
        if (!slots.count || !slot->init.len || slot->owner.some)
            continue;
        EACH (step, bytecode_input_instructions(plan, plan_code(plan, slot->init)))
            if (step->ok && step->value.op == OPCODE_LOAD_SLOT
                && u32_set_has(slots, (uint32_t)step->value.args.at[0])) {
                u32_set_add(&slots, i);
                break;
            }
    }
    return slots;
}

static bool quote(struct builder *out, struct slice text, struct slice *error) {
    return web_emit_value(plan_value_str(text), out, error);
}

static bool imports(const struct json *from, struct builder *out, struct slice *error) {
    put_byte(out, '[');
    EACH (source, from->array) {
        if (source != from->array.at)
            put_byte(out, ',');
        put_byte(out, '[');
        TRY(quote(out, json_member(source, TEXT("key")).string, error));
        put(out, TEXT(",["));
        const struct json *path = json_get(source, TEXT("path"));
        if (path) {
            EACH (field, path->array) {
                if (field != path->array.at)
                    put_byte(out, ',');
                TRY(quote(out, field->string, error));
            }
        }
        put(out, TEXT("]]"));
    }
    put_byte(out, ']');
    return true;
}

bool web_persistence_runtime(struct web_projection *context, struct u32_set slots, struct u32_set *checks,
                             struct builder *out, struct slice *error) {
    const struct manifest *manifest = context->manifest;
    const struct plan *plan = context->plan;
    struct json settings = json_member(&manifest->json, TEXT("web_settings"));
    struct json choices = json_member(&settings, TEXT("slots"));
    bool account = web_account_declared(plan);
    bool legacy = false, records = false, windows = false, origin = false, plain = false, shared = false;
    struct builder rows = {};
    EACH (id, slots) {
        if (!persisted(plan, *id))
            continue;
        const struct slots_row *slot = plan_slot(plan, *id);
        struct slice name = plan_str(plan, slot->name);
        if (plan_type(plan, slot->ty)->kind == TYPE_KIND_UNIT) {
            *error = format("persisted slot {} has unsupported static-web type", name);
            return false;
        }
        if (rows.length)
            put_byte(&rows, ',');
        put_format(&rows, "[{},", *id);
        const struct json *choice = json_get(&choices, name);
        if (choice) {
            shared = true;
            struct slice space = setting_namespace(manifest, &settings);
            uint32_t version = (uint32_t)json_member(&settings, TEXT("version")).whole;
            TRY(quote(&rows, format("exact:settings:{}:{}:{}", space, version, name), error));
        } else {
            plain = true;
            put(&rows, TEXT("PERSIST_PRE+"));
            TRY(quote(&rows, name, error));
        }
        // persistDecode catches the same checks as a slot write. Record field
        // names are significant even when the value is a positional array.
        u32_set_add(checks, slot->ty);
        struct slice_option shape = observe_record_shape(plan, slot->ty);
        if (shape.some) {
            records = true;
            put(&rows, TEXT(",v=>v?.[0]==="));
            TRY(quote(&rows, shape.value, error));
            put_format(&rows, "?check{}(v[1]):undefined", web_check_id(plan, slot->ty));
        } else
            put_format(&rows, ",check{}", web_check_id(plan, slot->ty));
        bool window = false;
        if (choice) {
            struct json scope = json_member(choice, TEXT("scope"));
            window = scope.kind == JSON_STRING && slice_is(scope.string, "window");
            windows |= window;
            struct json from = json_member(choice, TEXT("from"));
            if (account || from.kind != JSON_ARRAY)
                from = json_array((struct json_list){});
            legacy |= from.array.count > 0;
            put_byte(&rows, ',');
            TRY(imports(&from, &rows, error));
        }
        origin |= !window;
        if (shape.some || window) {
            if (!choice)
                put_byte(&rows, ',');
            put(&rows, window ? TEXT(",1,") : TEXT(",,"));
            if (shape.some)
                TRY(quote(&rows, shape.value, error));
        }
        put_byte(&rows, ']');
    }
    if (!rows.length)
        return true;
    static const char runtime[] = {
#embed "../../../web/src/web-settings.js"
    };
    struct slice script = {runtime, sizeof runtime};
    TRY(web_alternative(&script, TEXT("account"), account, error));
    TRY(web_alternative(&script, TEXT("record"), records, error));
    TRY(web_alternative(&script, TEXT("legacy"), legacy, error));
    TRY(web_alternative(&script, TEXT("window"), windows, error));
    TRY(web_alternative(&script, TEXT("origin"), origin, error));
    TRY(web_alternative(&script, TEXT("settings"), shared, error));
    put(out, TEXT("let $persistDepth=0;const $persistence=(()=>{const "));
    if (plain) {
        put(out, TEXT("PERSIST_PRE="));
        TRY(quote(out, format("exact:persist:v1:{}:", app_id(manifest)), error));
        put_byte(out, ',');
    }
    put_format(out, "PERSIST_SLOTS=[{}];\n", built(&rows));
    if (origin) {
        put(out, TEXT("const r=document.body;let hidden=false;"
                      "addEventListener('pagehide',e=>{if(!e.persisted)hidden=true});"));
        script = slice_replace(script, TEXT("turn(() => {"),
                               TEXT("turn(s=>{const w=s.slice();w.mode=s.mode;"));
        script = slice_replace(script, TEXT("write(row[0], value);"), TEXT("w[row[0]]=value;"));
        script = slice_replace(script, TEXT("  });\n  if (result !== 'Accepted')"),
                               TEXT("paint(w);});\n  if (result !== 'Accepted')"));
    }
    script = slice_replace(script, TEXT("const values = read();"), TEXT("const values = state;"));
    if (account)
        script = slice_replace(script, TEXT("write(row[0], persistHydrate(row[0], row.initial));"),
                               TEXT("state[row[0]]=persistHydrate(row[0],row.initial);"));
    put(out, script);
    put(out, TEXT("return{persistHydrate,persistSave"));
    if (web_test_hooks(context))
        put(out, TEXT(",rows:PERSIST_SLOTS"));
    if (account)
        put(out, TEXT(",persistOpen"));
    put(out, TEXT("}})();"));
    return true;
}
