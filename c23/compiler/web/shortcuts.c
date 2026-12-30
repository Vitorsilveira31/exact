// web/src/shortcuts.rs
#include "shortcuts.h"
#include "head.h"
#include "inert.h"

void web_shortcut_attribute(struct web_page *page, struct slice tag, struct slice text) {
    struct slice_list kept = {};
    bool mod = slice_contains(text, TEXT("Mod"));
    EACH (chord, slice_split_whitespace(text)) {
        struct slice_list_slice_pair split;
        struct slice error;
        if (!mod || shortcut_split_chord(*chord, TEXT("Mod"), &split, &error))
            PUSH(&kept, *chord);
    }
    page->shortcuts = true;
    page->shortcut_links |= slice_is(tag, "a");
    struct slice keys = slice_join(kept, TEXT(" "));
    if (!slice_contains(keys, TEXT("Mod+"))) {
        web_attribute(&page->markup, TEXT("aria-keyshortcuts"), keys);
        return;
    }
    page->command_key = true;
    struct slice control = slice_replace(keys, TEXT("Mod+"), TEXT("Control+"));
    struct slice meta = slice_replace(keys, TEXT("Mod+"), TEXT("Meta+"));
    web_attribute(&page->markup, TEXT("data-exact-keys"), json_print(json_texts(TEXTS(control, meta))));
}

static bool gamepad_chord(struct slice keys) {
    if (!slice_contains(keys, TEXT("Gamepad")))
        return false;
    EACH (chord, slice_split_whitespace(keys))
        if (slice_list_has(GAMEPAD, *chord))
            return true;
    return false;
}

// A computed shortcut may draw its key from any string in the plan.
static bool gamepad(const struct plan *plan) {
    EACH (binding, plan->bindings) {
        if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_ACCESSIBILITY_KEY_SHORTCUTS))
            continue;
        struct slice_option keys = native_tables_literal_string(plan, binding->expr);
        if (!keys.some) {
            EACH (word, plan->strings)
                if (gamepad_chord(*word))
                    return true;
            return false;
        }
        if (gamepad_chord(keys.value))
            return true;
    }
    return false;
}

static bool policy_for(const struct json *policy, struct slice modifier, struct slice *out,
                       struct slice *error) {
    if (policy->kind != JSON_OBJECT) {
        *error = TEXT("web_shortcuts needs an object");
        return false;
    }
    struct json flags = json_object();
    EACH (field, policy->object) {
        if (!slice_in(field->key, "in_editors", "repeat", "when_hidden") || field->value.kind != JSON_ARRAY) {
            *error = format("Unexpected field or type at web_shortcuts.{}", field->key);
            return false;
        }
    }
    EACH (key, TEXTS(TEXT("in_editors"), TEXT("repeat"), TEXT("when_hidden"))) {
        bool hidden = slice_is(*key, "when_hidden");
        struct json value = json_member(policy, *key);
        struct slice_list strings = {};
        if (value.kind == JSON_ARRAY)
            EACH (item, value.array) {
                if (item->kind != JSON_STRING) {
                    *error = format("web_shortcuts.{} needs an array of strings", *key);
                    return false;
                }
                PUSH(&strings, hidden ? item->string : slice_replace(item->string, TEXT("Mod+"), modifier));
            }
        if (!hidden || strings.count)
            json_set(&flags, *key, json_texts(strings));
    }
    *out = slice_replace(json_print(flags), TEXT("<"), TEXT("\\u003C"));
    return true;
}

bool web_shortcut_setup(struct web_projection *context, bool press_keys, struct slice *error) {
    struct web_page *page = &context->page;
    const struct json *policy = json_get(&context->manifest->json, TEXT("web_shortcuts"));
    if (!page->shortcuts || (!page->command_key && !policy))
        return true;
    struct builder *out = &page->markup;
    put(out, TEXT("<script>(()=>{"));
    if (page->command_key)
        put(out, TEXT("const i=+" WEB_SHORTCUT_APPLE ";"
                      "function init(root){for(const n of root.querySelectorAll('[data-exact-keys]')){"
                      "n.setAttribute('aria-keyshortcuts',JSON.parse(n.dataset.exactKeys)[i]);delete "
                      "n.dataset.exactKeys}"
                      "for(const t of root.querySelectorAll('template'))init(t.content)}"
                      "init(document.currentScript.parentElement);"));
    if (policy) {
        struct slice control, meta;
        TRY(policy_for(policy, TEXT("Control+"), &control, error));
        TRY(policy_for(policy, TEXT("Meta+"), &meta, error));
        put(out, TEXT("const policy="));
        if (!slice_equal(control, meta))
            put_format(out, WEB_SHORTCUT_APPLE "?{}:", meta);
        put(out, control);
        put_byte(out, ';');
        static const char source[] = {
#embed "../../../web/src/shortcuts.js"
        };
        struct slice script = {source, sizeof source};
        TRY(web_script_branch(&script, TEXT("/*links{*/"), TEXT("/*}links*/"), page->shortcut_links, error));
        TRY(web_script_branch(&script, TEXT("/*press-keys{*/"), TEXT("/*}press-keys*/"), press_keys, error));
        TRY(web_script_branch(&script, TEXT("/*modal-keys{*/"), TEXT("/*}modal-keys*/"), page->dialogs.bound,
                              error));
        TRY(web_script_branch(&script, TEXT("/*pads{*/"), TEXT("/*}pads*/"), gamepad(context->plan), error));
        script = slice_replace(script, TEXT("button.closest('[inert]')"), web_inert_blocks(context, TEXT("button")));
        put(out, script);
    }
    put(out, TEXT("})()</script>"));
    return true;
}

void web_shortcut_runtime(const struct web_page *page, struct builder *out) {
    if (!page->live_shortcuts)
        return;
    put(out,
        TEXT("let $commandKey;function $shortcuts(value){"
             "const text=String(value).trim(),keys=text.split(/\\s+/);"
             "if(!text.includes('Mod'))return keys.join(' ');"
             "return keys.filter(c=>/^(?:(?:Mod|Control|Alt|Shift|Meta)\\+)*(?!Mod$)(?:[^+]+|\\+)$/.test(c)"
             "&&!(c.includes('Mod+')&&/(^|\\+)(Control|Meta)\\+/.test(c)))"
             ".join(' ').replace(/Mod\\+/g,()=>($commandKey?"
             "?=" WEB_SHORTCUT_APPLE "?'Meta+':'Control+'))}"));
}
