// web/src/js_value.rs, expr_ops.rs, expr_helpers.rs, expr_calls.rs and texts.rs
#include "emit-expr.h"
#include "value-types.h"
#include "paint-parts.h"
#include "../lower/dataset.h"
#include "action-body.h"
#include "actions.h"
#include "development.h"
#include "module-views.h"
#include "modules.h"
#include "instances.h"
#include "host-sources.h"
#include "resources.h"
#include "world.h"
#include "../base/outside.h"
#include "../stdlib/stdlib.h"
#include "../../engine/number.h"

static bool refuse(struct slice *error, struct slice reason) {
    *error = reason;
    return false;
}

// An HTML parser recognizes the end of an inline script even inside a quoted string.
static void quoted(struct builder *out, struct slice text) {
    struct builder literal = {};
    value_quote_json(text, &literal);
    struct slice json = built(&literal);
    uint32_t start = 0;
    for (uint32_t i = 0; i < json.length;) {
        uint32_t at = i;
        uint32_t code = next_code_point(json, &i);
        struct slice escape;
        if (code == '<')
            escape = TEXT("\\u003c");
        else if (code == '>' && at >= 2 && json.at[at - 1] == '-' && json.at[at - 2] == '-')
            escape = TEXT("\\u003e");
        else if (code == 0x2028)
            escape = TEXT("\\u2028");
        else if (code == 0x2029)
            escape = TEXT("\\u2029");
        else
            continue;
        put(out, slice_range(json, start, at));
        put(out, escape);
        start = i;
    }
    put(out, slice_from(json, start));
}

bool web_emit_value(struct plan_value value, struct builder *out, struct slice *error) {
    switch (value.kind) {
    case PLAN_VALUE_NUMBER:
        if (!isfinite(value.number))
            return refuse(error, TEXT("Use a finite number for browser state"));
        if (value.number == 0 && signbit(value.number))
            put_byte(out, '-');
        put_number(out, value.number);
        break;
    case PLAN_VALUE_BOOL:
        put(out, value.bool_ ? TEXT("true") : TEXT("false"));
        break;
    case PLAN_VALUE_STR:
        quoted(out, value.str);
        break;
    case PLAN_VALUE_UNIT:
        put(out, TEXT("undefined"));
        break;
    case PLAN_VALUE_OPTION:
        if (value.option) {
            if (value.option->kind == PLAN_VALUE_OPTION)
                return refuse(error, TEXT("Wrap the inner option in a record"));
            return web_emit_value(*value.option, out, error);
        }
        put(out, TEXT("null"));
        break;
    case PLAN_VALUE_LIST:
    case PLAN_VALUE_RECORD: {
        struct plan_value_list values = value.kind == PLAN_VALUE_LIST ? value.list : value.record;
        put_byte(out, '[');
        EACH (item, values) {
            if (item != values.at)
                put_byte(out, ',');
            TRY(web_emit_value(*item, out, error));
        }
        put_byte(out, ']');
        break;
    }
    }
    return true;
}

#include "emit-formats.h"

struct web_expression {
    struct slice js;
    bool scalar, optional;
    struct slice_option literal;
};
LIST(web_expression_list, struct web_expression);

enum expression_mode { REGULAR, SHARE_ARGUMENTS, VIEW_PROPS, LIVE_DATA, ACTION_TAIL };

static bool live_dataset(struct slice_list pairs, struct slice *js, struct slice *error) {
    struct builder fields = {};
    put(&fields, TEXT("({"));
    for (uint32_t i = 0; i < pairs.count; i += 2) {
        struct json key;
        struct slice name;
        if (!json_parse(pairs.at[i], &key, error) || !json_is_text(&key, &name) || !dataset_is_word(name)) {
            *error = TEXT("Use the full web publisher for changing dataset");
            return false;
        }
        if (part_colors_property(name).some)
            continue;
        if (web_data_reserved(name) && !dataset_part_for_key(name)
            && !slice_in(name, "exact-gesture", "exact-pan", "markdown-source", "markdown-preview",
                         "markdown-links", "markdown-tables", "markdown-source-selection")) {
            *error = format("data-{} is reserved by the web host; choose another data word", name);
            return false;
        }
        put_format(&fields, "'data-{}':(x=>typeof x==='boolean'||Number.isFinite(x)?String(x):x)({}),", name,
                   pairs.at[i + 1]);
    }
    put(&fields, TEXT("})"));
    *js = built(&fields);
    return true;
}

struct web_emitter {
    struct web_projection *context;
    const struct plan *plan;
    const struct web_scope *scope;
    struct slice *error;
    uint32_t budget;
    uint32_t next_name;
    struct u32_option arguments;
    enum expression_mode mode;
    struct slice *format_command;
};

struct web_expr_helpers {
    struct web_formats formats;
    bool used[STDLIB_IS_IDEOGRAPHIC + 1];
    bool zones, clock_names_locale, clock_direction;
};

static struct web_expr_helpers *helpers(struct web_emitter *em) {
    struct web_page *page = &em->context->page;
    if (!page->expr_helpers)
        page->expr_helpers = NEW(struct web_expr_helpers);
    return page->expr_helpers;
}

static void math_helpers(const bool *used, struct builder *out) {
    bool trig = used[STDLIB_SIN] || used[STDLIB_COS];
    bool kernel = used[STDLIB_EXP] || used[STDLIB_POW];
    bool high = used[STDLIB_ATAN2] || used[STDLIB_LOG];
    if (trig || high)
        put(out, TEXT("/* Copyright (C) 1993 by Sun Microsystems, Inc. All rights reserved. "
                      "Developed at SunPro / SunSoft, a Sun Microsystems, Inc. business. "
                      "Permission to use, copy, modify, and distribute this software is freely granted, "
                      "provided that this notice is preserved. */\n"));
    if (high || kernel) {
        static const char source[] = {
#embed "../../../web/src/math-high.js"
        };
        put(out, (struct slice){source, sizeof source});
        put_byte(out, '\n');
    }
    if (kernel) {
        static const char source[] = {
#embed "../../../web/src/exp-kernel.js"
        };
        put(out, (struct slice){source, sizeof source});
        put_byte(out, '\n');
    }
    if (used[STDLIB_CBRT]) {
        static const char source[] = {
#embed "../../../web/src/cbrt.js"
        };
        put(out, (struct slice){source, sizeof source});
        put_byte(out, '\n');
    }
    if (used[STDLIB_ATAN2]) {
        static const char source[] = {
#embed "../../../web/src/atan2.js"
        };
        put(out, (struct slice){source, sizeof source});
        put_byte(out, '\n');
    }
    if (used[STDLIB_EXP]) {
        static const char source[] = {
#embed "../../../web/src/exp.js"
        };
        put(out, (struct slice){source, sizeof source});
        put_byte(out, '\n');
    }
    if (used[STDLIB_LOG]) {
        static const char source[] = {
#embed "../../../web/src/log.js"
        };
        put(out, (struct slice){source, sizeof source});
        put_byte(out, '\n');
    }
    if (used[STDLIB_POW]) {
        static const char source[] = {
#embed "../../../web/src/pow.js"
        };
        put(out, (struct slice){source, sizeof source});
        put_byte(out, '\n');
    }
    if (trig) {
        static const char source[] = {
#embed "../../../web/src/trig.js"
        };
        put(out, (struct slice){source, sizeof source});
        put_byte(out, '\n');
    }
    if (used[STDLIB_SIN])
        put(out, TEXT("function $sin(x){const {H,kS,kC,red}=$trig,h=H(x);"
                      "if(h<=0x3fe921fb)return h<0x3e500000?x:kS(x,0,0);"
                      "if(h>=0x7ff00000)return NaN;"
                      "const[n,a,b]=red(x,h),v=n&1?kC(a,b):kS(a,b,1);return n&2?-v:v}"));
    if (used[STDLIB_COS])
        put(out, TEXT("function $cos(x){const {H,kS,kC,red}=$trig,h=H(x);"
                      "if(h<=0x3fe921fb)return h<0x3e46a09e?1:kC(x,0);"
                      "if(h>=0x7ff00000)return NaN;"
                      "const[n,a,b]=red(x,h),v=n&1?-kS(a,b,1):kC(a,b);return n&2?-v:v}"));
    if (used[STDLIB_TO_FIXED])
        put(out, TEXT("const $fixed=(n,d)=>isFinite(n)?n.toFixed(d):'';"));
    if (used[STDLIB_FORMAT_DECIMAL])
        put(out, TEXT("const $units=(n,d)=>{if(!Number.isInteger(n))return '';"
                      "const s=BigInt(n<0?-n:n).toString().padStart(d+1,'0'),i=s.length-d;"
                      "return(n<0?'-':'')+s.slice(0,i)+(d?'.'+s.slice(i):'')};"));
    if (used[STDLIB_SORT_BY])
        put(out, TEXT("const $sort=(a,k,d)=>{const c=(x,y)=>(x=x!==x?0:x,y=y!==y?0:y,x<y?-1:x>y?1:0);"
                      "return a.map((_,i)=>i).sort((i,j)=>d?c(k[j],k[i]):c(k[i],k[j])).map(i=>a[i])};"));
}

static void translations(struct web_projection *context, struct builder *out) {
    const struct plan *plan = context->plan;
    struct json catalog = json_object();
    EACH (locale, plan->locales) {
        struct json messages = json_object();
        for (uint32_t i = 0; i < locale->texts.len; ++i) {
            const struct texts_row *row = &plan->texts.at[locale->texts.start + i];
            json_set(&messages, plan_str(plan, row->key), json_text(plan_str(plan, row->text)));
        }
        struct slice name = plan_str(plan, locale->name);
        if (locale == plan->locales.at)
            json_set(&catalog, name, messages);
        else
            slice_slice_map_put(&context->assets.files, format("exact-texts/{}.json", name), json_print(messages));
    }
    put(out, TEXT("const $texts=JSON.parse("));
    quoted(out, json_print(catalog));
    put(out, TEXT("),$baseTexts=$texts["));
    quoted(out, plan_str(plan, plan->locales.at[0].name));
    put(out, TEXT("];function $t(l,k,a){const t=$texts[l],s=t&&Object.hasOwn(t,k)?t[k]:$baseTexts[k];"
                  "if(!a.length)return s.replace(/\\\\(.)/g,'$1');"
                  "const parts=s.split(/(\\\\.|{[^}]+})/g),args=Object.create(null);"
                  "for(let i=0;i<a.length;i+=2)args[a[i]]=a[i+1];"
                  "for(let i=1;i<parts.length;i+=2){const p=parts[i];parts[i]="
                  "p[0]==='\\\\'?p[1]:args[p.match(/[\\w-]+/)[0]]??p;}"
                  "let bytes=0;const enc=new TextEncoder;for(const p of parts)"
                  "if((bytes+=enc.encode(p).length)>"));
    put_format(out, "{}", (size_t)MAX_STRING);
    put(out, TEXT(")throw Error('StringTooLong');return parts.join('')}"));
}

// Commit text, number and date changes together. The document follows an accepted render.
void web_emit_languages(const struct web_projection *context, struct u32_set slots, struct builder *out) {
    const struct plan *plan = context->plan;
    bool locale = plan->locale.some && u32_set_has(slots, plan->locale.value);
    bool formats = plan->format.some && u32_set_has(slots, plan->format.value);
    bool picker = context->page.commands.locale;
    const struct web_expr_helpers *h = context->page.expr_helpers;
    bool clock = plan->locales.count > 1 && h && (h->clock_names_locale || h->clock_direction);
    // A clock can turn the layout without changing the language of the page's words.
    bool language = picker || locale || formats || (h && h->clock_names_locale);
    if (!picker && !clock && (plan->locales.count < 2 || (!locale && !formats)))
        return;
    struct slice_list names = {}, rtl = {};
    EACH (row, plan->locales) {
        struct slice name = plan_str(plan, row->name);
        PUSH(&names, name);
        if (row->rtl)
            PUSH(&rtl, name);
    }
    put(out, TEXT("const $tags=JSON.parse("));
    quoted(out, json_print(json_texts(names)));
    bool inside = context->recording && (context->recording->embed || context->recording->has_fragment);
    bool base_override = language && !picker && !inside;
    put_byte(out, ')');
    if (base_override)
        put(out, TEXT(",$baseLang=document.documentElement.lang"));
    if (inside && language && !picker && context->manifest) {
        const struct json *lang = json_get(&context->manifest->json, TEXT("lang"));
        if (lang && lang->kind == JSON_STRING && names.count && !slice_equal(lang->string, names.at[0])) {
            put(out, TEXT(",$baseLang="));
            quoted(out, lang->string);
            base_override = true;
        }
    }
    put_byte(out, ';');
    if (rtl.count) {
        put(out, TEXT("const $textsDirection=l=>JSON.parse("));
        quoted(out, json_print(json_texts(rtl)));
        put(out, TEXT(").includes(l)?'rtl':'ltr';"));
    } else if (clock)
        put(out, TEXT("const $textsDirection=()=> 'ltr';"));
    bool loads = plan->locales.count > 1 && h && h->used[STDLIB_T];
    bool gated = clock;
    if (clock) {
        EACH (row, plan->resources) {
            if (slice_is(plan_str(plan, row->source), "exactTime") && !row->gate.len)
                gated = false;
        }
    }
    if (loads)
        put(out, TEXT("let $wanted;async "));
    put(out, TEXT("function $textsSelect(){"));
    // A field's blur handler can run inside an uncommitted history change.
    if (web_route_blur(context))
        put(out, TEXT("if(routeBlur.field){queueMicrotask($textsSelect);return}"));
    if (locale || formats || clock)
        put(out, TEXT("turn.retryTexts=null;"));
    put(out, TEXT("const p=navigator.languages;let l=$tags[0];for(let t of "));
    if (picker)
        put(out, TEXT("$textsChoice?[$textsChoice]:"));
    put(out, TEXT("p?.length?p:[navigator.language])"
                  "if(typeof t==='string'&&t.length<=64&&/^[a-z0-9]+(-[a-z0-9]+)*$/i.test(t)){"
                  "t=t.toLowerCase()+'-';let best='';"
                  "for(const k of $tags)if(k.length>best.length&&t.startsWith(k.toLowerCase()+'-'))best=k;"
                  "if(best){l=best;break}}"));
    if (loads)
        put(out, TEXT("$wanted=l;if($texts[l]===null)return;if(!$texts[l]){$texts[l]=null;"
                      "try{const res=await fetch('/exact-texts/'+l+'.json');"
                      "if(!res.ok)throw Error(res.status);$texts[l]=await res.json()}"
                      "catch(error){delete $texts[l];console.error('Exact texts did not load',l,error);return}}"
                      "if($wanted!==l||!document.body?.isConnected)return;"));
    if (locale || formats || clock) {
        if (gated)
            put(out, TEXT("if(!resources.some(r=>r.source==='exactTime'&&r.gate(state))){"
                          "turn.retryTexts=$textsSelect;return}"));
        if (clock)
            put(out, TEXT("if(($sample.locale??$tags[0])!==l){"));
        else
            put_format(out, "if(state[{}]!==l){{", locale ? plan->locale.value : plan->format.value);
        if (web_test_hooks(context)) {
            put(out, TEXT("if(globalThis.__exactTest?.staging){"));
            if (locale)
                put_format(out, "state[{}]=l;", plan->locale.value);
            if (formats)
                put_format(out, "state[{}]=l;", plan->format.value);
            put(out, TEXT("}else "));
        }
        put(out, TEXT("if(turn(saved=>{"));
        if (loads)
            put(out, TEXT("if($wanted!==l)return;"));
        put(out, TEXT("const s=saved.slice();"));
        if (context->window_mode)
            put(out, TEXT("s.mode=saved.mode;"));
        if (locale)
            put_format(out, "s[{}]=l;", plan->locale.value);
        if (formats)
            put_format(out, "s[{}]=l;", plan->format.value);
        if (clock)
            put(out, TEXT("const {locale,direction}=$sample;try{$sample.locale=l;"
                          "$sample.direction=$textsDirection(l);$sample();paint(s)}catch(error){"
                          "$sample.locale=locale;$sample.direction=direction;$sample();throw error}"));
        else
            put(out, TEXT("paint(s);"));
        put(out, TEXT("$textsShown(l)})==='CommitRefused')turn.retryTexts=$textsSelect;}"));
        if (picker && !inside)
            put(out, TEXT("else if(document.documentElement.lang!==l)$textsShown(l)"));
    } else
        put(out, TEXT("$textsShown(l)"));
    put(out, TEXT("}function $textsShown(l){"));
    // Mount scripts scope document.body to the app. A shadow root carries
    // its language and direction on its host.
    if (inside)
        put(out, TEXT("const r=document.body,n=r instanceof ShadowRoot?r.host:r;"));
    else
        put(out, TEXT("const n=document.documentElement;"));
    if (language)
        put(out, base_override ? TEXT("n.lang=l===$tags[0]?$baseLang:l;") : TEXT("n.lang=l;"));
    if (rtl.count)
        put(out, TEXT("n.dir=$textsDirection(l);"));
    else if (inside)
        put(out, TEXT("n.dir='ltr';"));
    put_byte(out, '}');
    if (inside)
        put(out, TEXT("$textsShown($tags[0]);"));
    if (web_development(context))
        put(out, TEXT("if(!globalThis.exactSessionCold){"));
    put(out, TEXT("addEventListener('languagechange',$textsSelect);queueMicrotask($textsSelect);"));
    if (web_development(context))
        put_byte(out, '}');
}

static void shortcut_helper(struct builder *out) {
    struct json keys = json_object();
    EACH (row, KEYS)
        json_set(&keys, row->first, json_texts((struct slice_list){.at = row->second.at, .count = 3}));
    put(out, TEXT("const $keys=JSON.parse("));
    quoted(out, json_print(keys));
    put(out, TEXT(");"));
    {
        static const char source[] = {
#embed "../../../web/src/format-shortcut.js"
        };
        put(out, (struct slice){source, sizeof source});
        put_byte(out, '\n');
    }
}

static void zone_helpers(const struct web_expr_helpers *h, struct builder *out) {
    if (h->used[STDLIB_UTC_OFFSET_AT] || h->used[STDLIB_TIMESTAMP_AT]) {
        static const char source[] = {
#embed "../../../web/src/utc-offset-at.js"
        };
        put(out, (struct slice){source, sizeof source});
        put_byte(out, '\n');
    }
    if (h->used[STDLIB_TIMESTAMP_AT]) {
        static const char source[] = {
#embed "../../../web/src/timestamp-at.js"
        };
        put(out, (struct slice){source, sizeof source});
        put_byte(out, '\n');
    }
    if (h->zones) {
        put(out, TEXT("const $zones=new Set(["));
        struct slice_list zones = time_zone_names();
        EACH (zone, zones) {
            quoted(out, slice_ascii_lower(*zone));
            put_byte(out, ',');
        }
        put(out, TEXT("]);function $namedOffset(ms,z){return /^[a-z0-9_+\\/-]+$/i.test(z)"
                      "&&$zones.has(z.toLowerCase())?$utcOffsetAt(ms,z):null}"));
        if (h->used[STDLIB_TIMESTAMP_AT])
            put(out, TEXT("const $namedTimestampAt=(d,t,z)=>$timestampAt(d,t,z,$namedOffset);"));
    }
}

bool web_emit_helpers(struct web_projection *context, struct builder *out, struct slice *error) {
    const struct web_expr_helpers *h = context->page.expr_helpers;
    if (!h)
        return true;
    const bool *used = h->used;
    math_helpers(used, out);
    zone_helpers(h, out);
    if (used[STDLIB_QUERY_SELECTOR_ALL]) {
        static const char source[] = {
#embed "../../../web/src/select-ids.js"
        };
        put(out, (struct slice){source, sizeof source});
        put_byte(out, '\n');
    }
    if (used[STDLIB_ELEMENT_FROM_POINT] || used[STDLIB_ELEMENTS_FROM_POINT]) {
        static const char source[] = {
#embed "../../../web/src/element-from-point.js"
        };
        struct slice js = {source, sizeof source};
        TRY(web_alternative(&js, TEXT("one"), used[STDLIB_ELEMENT_FROM_POINT], error));
        TRY(web_alternative(&js, TEXT("all"), used[STDLIB_ELEMENTS_FROM_POINT], error));
        // Document pages retain their authored IDs, so the DOM already holds the lookup table.
        js = slice_replace_first(js, TEXT("focusEntries.get(node)?.id"), TEXT("node.id"));
        js = slice_replace_first(js, TEXT("refreshFocusRecords(focusObserver.takeRecords());"), TEXT(""));
        put(out, TEXT("const $hits=(()=>{const r=document.body;"));
        put(out, js);
        put(out, TEXT("\nreturn{"));
        if (used[STDLIB_ELEMENT_FROM_POINT])
            put(out, TEXT("elementFromPoint,"));
        if (used[STDLIB_ELEMENTS_FROM_POINT])
            put(out, TEXT("elementsFromPoint,"));
        put(out, TEXT("}})();"));
    }
    if (h->formats.forms.count)
        TRY(format_table(context->plan, &h->formats, out, error));
    date_helpers(&h->formats, out);
    number_helpers(&h->formats, out);
    if (used[STDLIB_FORMAT_SHORTCUT])
        shortcut_helper(out);
    if (used[STDLIB_T]) {
        if (!context->plan->locales.count)
            return refuse(error, TEXT("Missing translation catalog"));
        translations(context, out);
    }
    if (used[STDLIB_CANONICAL_LOCALE]) {
        static const char source[] = {
#embed "../../../web/src/canonical-locale.js"
        };
        put(out, (struct slice){source, sizeof source});
        put_byte(out, '\n');
    }
    if (used[STDLIB_CALENDAR_ADD]) {
        static const char source[] = {
#embed "../../../web/src/calendar-add.js"
        };
        put(out, (struct slice){source, sizeof source});
        put_byte(out, '\n');
    }
    if (used[STDLIB_CALENDAR_DIFF]) {
        static const char source[] = {
#embed "../../../web/src/calendar-diff.js"
        };
        put(out, (struct slice){source, sizeof source});
        put_byte(out, '\n');
    }
    if (used[STDLIB_ENCODE_ROUTE_SEGMENT]) {
        static const char source[] = {
#embed "../../../web/src/route-url-encode.js"
        };
        put(out, (struct slice){source, sizeof source});
        put_byte(out, '\n');
    }
    return true;
}

struct web_expr_body {
    struct bytecode_instruction_list ops;
    uint32_t offset, length;
};

static bool read_body(struct web_emitter *em, struct plan_code code, struct web_expr_body *out) {
    struct bytes_reader reader = bytes_reader_new(plan_code(em->plan, code));
    out->offset = code.offset;
    out->length = code.len;
    while (!bytes_reader_is_empty(&reader)) {
        struct bytecode_instruction step;
        struct bytecode_decode_error problem;
        if (!bytecode_decode(&reader, &step, &problem))
            return refuse(em->error, TEXT("Cannot decode the browser expression"));
        PUSH(&out->ops, step);
    }
    return true;
}

// Branches target byte offsets. An action can also end a range immediately before a store.
static bool position(struct web_expr_body body, uint32_t pc, uint32_t *out) {
    uint32_t low = 0, high = body.ops.count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        if (body.ops.at[mid].pc < pc)
            low = mid + 1;
        else
            high = mid;
    }
    *out = low;
    return pc == (low == body.ops.count ? body.length : body.ops.at[low].pc);
}

static struct web_expression typed(const struct plan *plan, uint32_t type, struct slice js) {
    enum type_kind kind = plan_type(plan, type)->kind;
    bool scalar = kind == TYPE_KIND_NUMBER || kind == TYPE_KIND_BOOL || kind == TYPE_KIND_STRING
                  || kind == TYPE_KIND_UNIT;
    return (struct web_expression){.js = js, .scalar = scalar, .optional = kind == TYPE_KIND_OPTION};
}

static struct slice comma(const struct web_expression *values, uint32_t count) {
    struct builder args = {};
    for (uint32_t i = 0; i < count; ++i) {
        if (i)
            put_byte(&args, ',');
        put(&args, values[i].js);
    }
    return built(&args);
}

static bool binary(enum opcode op, struct web_expression left, struct web_expression right,
                   struct web_expression *value) {
    static const char *const names[] = {
        [OPCODE_ADD] = "+", [OPCODE_SUB] = "-", [OPCODE_MUL] = "*", [OPCODE_DIV] = "/",
        [OPCODE_REM] = "%", [OPCODE_EQ] = "===", [OPCODE_NE] = "!==", [OPCODE_LT] = "<",
        [OPCODE_LE] = "<=", [OPCODE_GT] = ">", [OPCODE_GE] = ">=", [OPCODE_CONCAT] = "+",
    };
    if (op > OPCODE_CONCAT || !names[op])
        return false;
    value->scalar = true;
    if ((op == OPCODE_EQ || op == OPCODE_NE) && !left.scalar && !right.scalar) {
        struct builder test = {};
        if (op == OPCODE_NE)
            put_byte(&test, '!');
        put(&test, TEXT("(function eq(a,b){return a===b||(Array.isArray(a)&&Array.isArray(b)&&"
                        "a.length===b.length&&a.every((v,i)=>eq(v,b[i])))})"));
        put_format(&test, "({},{})", left.js, right.js);
        value->js = built(&test);
    } else {
        value->js = format("({}{}{})", left.js, slice_of(names[op]), right.js);
    }
    return true;
}

static bool call(struct web_emitter *em, enum stdlib fn, const struct web_expression *args, uint32_t count,
                 struct web_expression *value) {
    struct slice name = stdlib_name(fn);
    if (!count)
        return refuse(em->error, format("Use the full web publisher for {}", name));
    struct slice a = args[0].js;
    value->scalar = true;
    if (stdlib_localized(fn)) {
        bool detail = fn == STDLIB_FORMAT_NUMBER || fn == STDLIB_FORMAT_DURATION;
        struct slice_option style = args[count - (detail ? 3 : 2)].literal;
        if (!style.some)
            return refuse(em->error, format("Use a literal style for {}", name));
        struct web_form form = {.fn = fn, .style = style.value};
        if (detail) {
            struct web_expression arg = args[count - 2];
            form.detail = arg.literal.some ? arg.literal.value : arg.js;
        }
        struct slice_option locale = args[count - 1].literal;
        bool local = (!locale.some || locale.value.length) &&
                     !(fn == STDLIB_FORMAT_DATE && slice_is(style.value, "iso"));
        name = select_format(&helpers(em)->formats, form, local);
        if (fn == STDLIB_FORMAT_NUMBER && slice_is(style.value, "file"))
            value->js = local ? format("$localFileSize({},{})", a, args[count - 1].js)
                              : format("$fileSize({})", a);
        else
            value->js = format("${}({})", name, comma(args, local ? count : count - 1));
        return true;
    }
    switch (fn) {
    case STDLIB_QUERY_SELECTOR_ALL:
        helpers(em)->used[fn] = true;
        value->js = format("$selectIds(document.body,{})", a);
        value->scalar = false;
        break;
    case STDLIB_ELEMENT_FROM_POINT:
    case STDLIB_ELEMENTS_FROM_POINT:
        helpers(em)->used[fn] = true;
        value->js = format("$hits.{}({})", name, comma(args, count));
        value->scalar = false;
        value->optional = fn == STDLIB_ELEMENT_FROM_POINT;
        break;
    case STDLIB_FRAME:
    case STDLIB_MEASURE:
    case STDLIB_RANGE_FRAME:
    case STDLIB_SCROLL_METRICS:
    case STDLIB_LANG_OF: {
        struct web_scroll *scroll = &em->context->page.scroll;
        struct slice from = TEXT("typeof e==='undefined'?null:e?.currentTarget");
        value->scalar = fn == STDLIB_LANG_OF;
        value->optional = fn == STDLIB_SCROLL_METRICS;
        if (fn == STDLIB_LANG_OF) {
            scroll->lang = true;
            value->js = format("$scroll.langOf({},{},{})", a, from, args[1].js);
        } else if (fn == STDLIB_SCROLL_METRICS) {
            scroll->metrics = true;
            value->js = format("$scroll.scrollMetrics({},{})", a, from);
        } else if (fn == STDLIB_RANGE_FRAME) {
            scroll->range = true;
            value->js = format("$scroll.rangeFrame({},{})", comma(args, count), from);
        } else {
            scroll->geometry = true;
            value->js = format("$scroll.elementGeometry({},{},{})", a, from, fn == STDLIB_MEASURE);
        }
        break;
    }
    case STDLIB_ENCODE_ROUTE_SEGMENT:
        helpers(em)->used[fn] = true;
        value->js = format("((v)=>{{if(!v||v==='.'||v==='..'||/[\\/\\\\\\0]/.test(v))"
                           "throw Error('PathParameter: Use a path segment without separators or NUL');"
                           "return urlEncode(v)}})({})", a);
        break;
    case STDLIB_GO:
    case STDLIB_OPEN:
    case STDLIB_BACK:
    case STDLIB_PUSH:
    case STDLIB_RESET:
    case STDLIB_REPLACE:
    case STDLIB_SELECT:
        value->js = format("codec.move({},'{}',{})", a, name, fn == STDLIB_BACK ? TEXT("''") : args[1].js);
        value->scalar = false;
        break;
    case STDLIB_STACK:
    case STDLIB_PARAMS:
    case STDLIB_TOP:
    case STDLIB_DEPTH: {
        struct slice suffix = fn == STDLIB_TOP ? TEXT(".at(-1)")
                            : fn == STDLIB_DEPTH ? TEXT(".length") : TEXT("");
        if (fn == STDLIB_PARAMS) {
            struct route_tables *tables = em->context->launch.first.tables;
            if (tables && args[1].literal.some)
                for (uint32_t i = 0; i < tables->names.count; ++i)
                    if (slice_equal(tables->names.at[i], args[1].literal.value)) {
                        suffix = format(".flatMap(e=>e[4][{}]||[])", i);
                        break;
                    }
            if (!suffix.length)
                return refuse(em->error, TEXT("params() needs the literal name of a path parameter"));
        }
        value->js = format("(r=>r[1].find(t=>t[0]===r[0])[1])({}){}", a, suffix);
        value->scalar = fn == STDLIB_DEPTH;
        break;
    }
    case STDLIB_SEARCH_PARAM:
        value->js = format("((u,k)=>new URLSearchParams(u.split('#',1)[0].replace(/^[^?]*/,'')).get(k)?? '')"
                           "(({})[2],{})", a, args[1].js);
        break;
    case STDLIB_FRAGMENT:
        value->js = format("({})[5]", a);
        break;
    case STDLIB_FORMAT_SHORTCUT:
        if (args[0].literal.some) {
            struct json labels = json_object();
            struct slice_list platforms = LIST_OF(struct slice_list, TEXT("macos"), TEXT("windows"),
                                                   TEXT("linux"), TEXT("android"));
            EACH (p, platforms)
                json_set(&labels, *p, json_text(shortcut_label(args[0].literal.value, *p)));
            struct builder b = {};
            put(&b, TEXT("(JSON.parse("));
            quoted(&b, json_print(labels));
            put_format(&b, ")[{}]?? '')", args[1].js);
            value->js = built(&b);
        } else {
            helpers(em)->used[fn] = true;
            value->js = format("$shortcut({})", comma(args, count));
        }
        break;
    case STDLIB_TIMESTAMP_AT:
    case STDLIB_UTC_OFFSET_AT: {
        value->optional = true;
        value->scalar = false;
        struct slice_option zone = args[count - 1].literal;
        if (zone.some) {
            bool known = false;
            struct slice_list zones = time_zone_names();
            EACH (z, zones)
                if (slice_equal_ignore_case(*z, zone.value)) {
                    known = true;
                    break;
                }
            if (!known) {
                value->js = format("({},null)", comma(args, count - 1));
                break;
            }
        } else {
            helpers(em)->zones = true;
            name = fn == STDLIB_TIMESTAMP_AT ? TEXT("namedTimestampAt") : TEXT("namedOffset");
        }
        helpers(em)->used[fn] = true;
        value->js = format("${}({})", name, comma(args, count));
        break;
    }
    case STDLIB_T:
    case STDLIB_CALENDAR_ADD:
    case STDLIB_CALENDAR_DIFF:
    case STDLIB_SIN:
    case STDLIB_COS:
    case STDLIB_CBRT:
    case STDLIB_ATAN2:
    case STDLIB_EXP:
    case STDLIB_LOG:
    case STDLIB_POW:
    case STDLIB_TO_FIXED:
    case STDLIB_SORT_BY:
    case STDLIB_FORMAT_DECIMAL:
    case STDLIB_CANONICAL_LOCALE:
        helpers(em)->used[fn] = true;
        if (fn == STDLIB_TO_FIXED)
            name = TEXT("fixed");
        if (fn == STDLIB_FORMAT_DECIMAL)
            name = TEXT("units");
        if (fn == STDLIB_SORT_BY)
            name = TEXT("sort");
        if (fn == STDLIB_CANONICAL_LOCALE)
            name = TEXT("locale");
        value->js = format("${}({})", name, comma(args, count));
        value->optional = fn == STDLIB_CALENDAR_ADD || fn == STDLIB_CALENDAR_DIFF;
        value->scalar = !value->optional && fn != STDLIB_SORT_BY;
        break;
    case STDLIB_LENGTH:
        value->js = format("({}).length", a);
        break;
    case STDLIB_IS_EMPTY:
        value->js = format("(({}).length===0)", a);
        break;
    case STDLIB_TO_STRING:
        value->js = format("String({})", a);
        break;
    case STDLIB_FLOOR:
    case STDLIB_CEIL:
    case STDLIB_ROUND:
    case STDLIB_SQRT:
    case STDLIB_MIN:
    case STDLIB_MAX:
        value->js = format("Math.{}({})", name, comma(args, count));
        break;
    case STDLIB_FIRST:
        value->js = format("(({})[0]??null)", a);
        value->scalar = false;
        value->optional = true;
        break;
    case STDLIB_AT:
        value->js = format("(({}).at({})??null)", a, args[1].js);
        value->scalar = false;
        value->optional = true;
        break;
    case STDLIB_PARSE_NUMBER:
        value->js = format("((s)=>{{s=s.trim();if(!/^[+-]?(\\d+\\.?\\d*|\\.\\d+)([eE][+-]?\\d+)?$/.test(s))"
                           "return null;const n=+s;return isFinite(n)&&(n||!/[1-9]/.test(s.split(/e/i)[0]))"
                           "?n:null}})({})", a);
        value->scalar = false;
        value->optional = true;
        break;
    case STDLIB_ENCODE_URI_COMPONENT:
        value->js = format("encodeURIComponent({})", a);
        break;
    case STDLIB_INCLUDES:
    case STDLIB_INDEX_OF:
    case STDLIB_STARTS_WITH:
    case STDLIB_ENDS_WITH:
    case STDLIB_TRIM:
    case STDLIB_TO_LOWER_CASE:
    case STDLIB_TO_UPPER_CASE:
    case STDLIB_NORMALIZE:
    case STDLIB_JOIN:
    case STDLIB_CONCAT:
    case STDLIB_FLAT:
    case STDLIB_REPLACE_ALL:
    case STDLIB_SPLIT: {
        struct slice suffix = fn == STDLIB_REPLACE_ALL ? TEXT(".toWellFormed()")
                            : fn == STDLIB_SPLIT ? TEXT(".map(p=>p.toWellFormed())") : TEXT("");
        value->js = format("({}).{}({}){}", a, name, comma(args + 1, count - 1), suffix);
        value->scalar = fn != STDLIB_CONCAT && fn != STDLIB_FLAT && fn != STDLIB_SPLIT;
        break;
    }
    case STDLIB_SLICE:
        value->js = format("((v,a,b)=>typeof v=='string'?v.slice(a,b).toWellFormed():v.slice(a,b))({})",
                           comma(args, count));
        value->scalar = args[0].scalar;
        break;
    case STDLIB_SUM:
        value->js = format("({}).reduce((s,x)=>s+x,0)", a);
        break;
    case STDLIB_FOLD_ACCENTS:
        value->js = format("({}).replace(/[^\\uac00-\\ud7a3]+/g,p=>p.normalize('NFD').replace(/\\p{{Mn}}/gu,''))", a);
        break;
    case STDLIB_IS_IDEOGRAPHIC:
        value->js = format("/\\p{{Ideographic}}/u.test({})", a);
        break;
    case STDLIB_GRAPHEMES:
        value->js = format("Array.from(new Intl.Segmenter('en').segment({}),c=>[c.segment,c.index])", a);
        value->scalar = false;
        break;
    case STDLIB_FIRST_GRAPHEMES:
        value->js = format("((s,n)=>{{let i=0;n=Math.trunc(n);for(const c of new Intl.Segmenter('en')"
                           ".segment(s))if(!(i++<n))return s.slice(0,c.index);return s}})({})",
                           comma(args, count));
        break;
    case STDLIB_ESCAPE_HTML:
        value->js = format("((s)=>{{const e={{'&':'&amp;','<':'&lt;','>':'&gt;','\"':'&quot;',\"'\":'&#39;'}};"
                           "let b=0;for(const c of s){{const n=c.codePointAt(0);"
                           "b+=e[c]?.length?? (n<128?1:n<2048?2:n<65536?3:4);"
                           "if(b>{})throw Error('StringTooLong')}}return s.replace(/[&<>\"']/g,c=>e[c])}})({})",
                           (size_t)MAX_STRING, a);
        break;
    case STDLIB_RANGE:
        value->js = format("((n)=>{{if(!(n>=0&&n%1===0))throw Error('RangeCount');"
                           "if(n>{})throw Error('IterationLimit');return Array.from({{length:n}},(_,i)=>i)}})({})",
                           (uint32_t)MAX_LISTS, a);
        value->scalar = false;
        break;
    default:
        return refuse(em->error, format("Use the full web publisher for {}", name));
    }
    return true;
}

static bool block(struct web_emitter *em, struct web_expr_body body, uint32_t first, uint32_t end,
                  struct web_expression_list locals, const struct web_expression *input, uint32_t depth,
                  uint32_t *remaining, struct web_expression *out);

static bool whole(struct web_emitter *em, struct plan_code code, struct web_expression_list locals,
                  uint32_t depth, struct web_expression *out) {
    struct web_expr_body body = {};
    TRY(read_body(em, code, &body));
    return block(em, body, 0, body.ops.count, locals, nullptr, depth, nullptr, out);
}

// A comparison or interpolation can hide a non-finite result before the turn
// checks its writes. Runtime slot initializers can produce one before the derive runs.
static bool numeric_derive(const struct web_emitter *em, uint32_t ty, struct plan_code code) {
    const struct plan *plan = em->plan;
    const struct types_row *type = plan_type(plan, ty);
    if (type->kind == TYPE_KIND_OPTION && type->elem.some)
        type = plan_type(plan, type->elem.value);
    if (type->kind != TYPE_KIND_NUMBER)
        return false;
    EACH (step, bytecode_instructions(plan_code(plan, code))) {
        if (!step->ok)
            continue;
        enum opcode op = step->value.op;
        if (op == OPCODE_LOAD_SLOT) {
            uint32_t id = step->value.args.at[0];
            const struct slots_row *slot = plan_slot(plan, id);
            if (slot->owner.some || slot->late || u32_set_has(em->context->actions->hydration, id))
                return true;
        }
        if (op == OPCODE_ADD || op == OPCODE_SUB || op == OPCODE_MUL || op == OPCODE_DIV
            || op == OPCODE_REM || op == OPCODE_CALL_FN)
            return true;
        if (op == OPCODE_CALL) {
            enum stdlib fn = step->value.args.at[0];
            if (fn == STDLIB_SQRT || fn == STDLIB_EXP || fn == STDLIB_LOG || fn == STDLIB_POW || fn == STDLIB_SUM)
                return true;
        }
    }
    return false;
}

// A prop reads its argument in the caller. An ordinary derive reads at the frame of its owner.
static bool derive(struct web_emitter *em, uint32_t id, uint32_t depth, struct web_expression *value) {
    const struct plan *plan = em->plan;
    const struct derives_row *row = plan_derive(plan, id);
    struct plan_code code = row->body;
    struct u32_u32_pair_option prop = plan_component_prop(plan, id);
    const struct web_scope *frame = em->scope;
    if (prop.some) {
        for (; frame; frame = frame->caller) {
            if (frame->region.some)
                continue;
            const struct component_uses_row *use = plan_component_use(plan, frame->use_id);
            if (use->def != prop.value.first)
                continue;
            if (prop.value.second >= use->args.len)
                return refuse(em->error, TEXT("Missing browser component argument"));
            code = plan_arg(plan, use->args.start + prop.value.second)->expr;
            break;
        }
        if (!frame)
            return refuse(em->error, TEXT("Component property outside its caller"));
        frame = frame->caller;
    } else if (row->owner.some) {
        uint32_t region = plan_arm(plan, row->owner.value)->region;
        for (; frame; frame = frame->caller) {
            if (frame->region.some) {
                if (frame->region.value == region)
                    break;
            } else {
                uint32_t def = plan_component_use(plan, frame->use_id)->def;
                if (plan_arm(plan, plan_component_def(plan, def)->arm)->region == region)
                    break;
            }
        }
        if (!frame)
            return refuse(em->error, TEXT("Derived value outside its owning region"));
    } else {
        frame = nullptr;
    }
    const struct web_scope *saved = em->scope;
    em->scope = frame;
    struct web_expression derived;
    bool ok = whole(em, code, (struct web_expression_list){}, depth + 1, &derived);
    em->scope = saved;
    if (ok && em->context->actions && numeric_derive(em, row->ty, code)) {
        u32_set_add(&em->context->actions->checks, row->ty);
        derived.js = format("check{}({})", web_check_id(plan, row->ty), derived.js);
    }
    if (ok)
        *value = typed(plan, row->ty, derived.js);
    return ok;
}

static bool branch(struct web_emitter *em, struct web_expr_body body, uint32_t *next, uint32_t end,
                   struct web_expression_list *locals, struct web_expression condition, bool option,
                   uint32_t target, uint32_t depth, struct web_expression *out) {
    uint32_t otherwise, after;
    if (!position(body, target, &otherwise) || otherwise <= *next || otherwise > end)
        return refuse(em->error, TEXT("Invalid conditional jump in a browser expression"));
    const struct bytecode_instruction *jump = &body.ops.at[otherwise - 1];
    if (jump->op != OPCODE_JUMP || !position(body, (uint32_t)jump->args.at[0], &after)
        || after < otherwise || after > end)
        return refuse(em->error, TEXT("Expected two arms of a browser expression"));
    struct web_expression yes, no;
    // Both arms receive the option. A successful match unwraps it and the other arm pops it.
    struct web_expression saved = {.js = format("$o{}", em->next_name++), .optional = true};
    // Short-circuit operators bind the left operand before the jump. Both arms drop that local.
    uint32_t left, right;
    TRY(block(em, body, *next, otherwise - 1, *locals, option ? &saved : nullptr, depth + 1, &left, &yes));
    TRY(block(em, body, otherwise, after, *locals, option ? &saved : nullptr, depth + 1, &right, &no));
    if (left != right)
        return refuse(em->error, TEXT("Mismatched local scopes after a conditional expression"));
    locals->count = left;
    if (option)
        out->js = format("(({})=>{}!==null?{}:{})({})", saved.js, saved.js, yes.js, no.js, condition.js);
    else
        out->js = format("({}?{}:{})", condition.js, yes.js, no.js);
    out->scalar = yes.scalar && no.scalar;
    out->optional = yes.optional || no.optional;
    *next = after;
    return true;
}

static bool function_call(struct web_emitter *em, const struct functions_row *fn,
                          const struct web_expression *args, uint32_t depth, struct web_expression *out) {
    struct web_expression_list params = {};
    for (uint32_t i = 0; i < fn->arity; ++i)
        PUSH(&params, ((struct web_expression){.js = format("$f{}", i), .scalar = true}));
    struct web_expression body;
    TRY(whole(em, fn->body, params, depth + 1, &body));
    out->js = format("(({})=>{})({})", comma(params.at, params.count), body.js, comma(args, fn->arity));
    out->scalar = true;
    return true;
}

// Web Share receives title, plain text and URL. HTML has no receiver in that API.
static bool share_arguments(struct web_projection *context, struct web_expression_list *args, bool keyed,
                            struct slice *error) {
    if (keyed && args->count)
        --args->count;
    if ((args->count == 4 || args->count == 5) && slice_is(args->at[3].js, "null")) {
        if (keyed)
            args->at[3] = args->at[args->count];
        args->count = 3 + keyed;
        return true;
    }
    struct json files;
    struct slice problem;
    if (args->count >= 4 && json_parse(args->at[3].js, &files, &problem) && files.kind == JSON_ARRAY) {
        EACH (file, files.array)
            if (file->kind == JSON_STRING && slice_starts(file->string, TEXT("#")))
                return refuse(error, TEXT("The web cannot share a picture of an element. Share one only where "
                                          "the `canSharePictures` field of `exactPage()` is true. "
                                          "It is false on the web."));
    }
    if ((args->count == 4 || args->count == 5) && web_app_sources(context)) {
        context->page.share_files = true;
        if (keyed)
            args->at[4] = args->at[args->count];
        args->count = 4 + keyed;
        return true;
    }
    return refuse(error, TEXT("Web share gets its files from the app. Add `\"modules\": [\"app-sources\"]` "
                              "to app.json and export `shareFiles(paths)` from app.ts, which returns "
                              "a `File` for each path."));
}

static bool captured(struct web_emitter *em, enum opcode op, uint32_t distance, struct web_expression *value) {
    const struct web_scope *scope = em->scope;
    for (uint32_t i = 0; i < distance && scope; ++i)
        scope = scope->caller;
    enum region_kind expected = op == OPCODE_LOAD_BOUND ? REGION_KIND_MATCH : REGION_KIND_EACH;
    if (!scope || !scope->region.some || plan_region(em->plan, scope->region.value)->kind != expected)
        return refuse(em->error, TEXT("Missing row or matched value in the browser expression"));
    if (op == OPCODE_LOAD_INDEX) {
        value->js = scope->index_js.length ? scope->index_js : format("{}", scope->index);
        value->scalar = true;
    } else if (scope->item_js.length) {
        value->js = scope->item_js;
    } else {
        struct builder b = {};
        TRY(web_emit_value(scope->item, &b, em->error));
        value->js = built(&b);
    }
    return true;
}

static bool block(struct web_emitter *em, struct web_expr_body body, uint32_t first, uint32_t end,
                  struct web_expression_list locals, const struct web_expression *input, uint32_t depth,
                  uint32_t *remaining, struct web_expression *out) {
    if (depth > MAX_CALL_DEPTH)
        return refuse(em->error, TEXT("Reduce the nesting of the browser expression"));
    const struct plan *plan = em->plan;
    uint32_t floor = locals.count;
    if (remaining && floor) {
        locals.at = copied(locals.at, floor * sizeof *locals.at);
        locals.room = floor;
    }
    struct web_expression_list stack = {};
    struct builder prefix = {};
    if (input)
        PUSH(&stack, *input);
    for (uint32_t next = first; next < end;) {
        struct bytecode_instruction step = body.ops.at[next++];
        uint32_t id = (uint32_t)step.args.at[0];
        struct web_expression value = {};
        switch (step.op) {
        case OPCODE_NUMBER: {
            struct builder b = {};
            if (signbit(step.number))
                put_byte(&b, '(');
            TRY(web_emit_value((struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = step.number},
                               &b, em->error));
            if (signbit(step.number))
                put_byte(&b, ')');
            value.js = built(&b);
            value.scalar = true;
            break;
        }
        case OPCODE_STR: {
            if (id >= plan->strings.count)
                goto invalid;
            struct builder b = {};
            value.literal = (struct slice_option){true, plan_str(plan, (struct str_id){id})};
            quoted(&b, value.literal.value);
            value.js = built(&b);
            value.scalar = true;
            break;
        }
        case OPCODE_BOOL:
            value.js = id ? TEXT("true") : TEXT("false");
            value.scalar = true;
            break;
        case OPCODE_UNIT:
            value.js = TEXT("undefined");
            value.scalar = true;
            break;
        case OPCODE_NONE:
            value.js = TEXT("null");
            value.optional = true;
            break;
        case OPCODE_SOME:
        case OPCODE_UNWRAP:
            if (!stack.count)
                goto invalid;
            value = *POP(&stack);
            if (step.op == OPCODE_SOME && value.optional)
                return refuse(em->error, TEXT("Wrap the inner option in a record"));
            value.optional = step.op == OPCODE_SOME;
            break;
        case OPCODE_LOAD_SLOT: {
            if (id >= plan->slots.count)
                goto invalid;
            if (em->scope && em->scope->visit_js.length && plan_slot(plan, id)->owner.some) {
                value = typed(plan, plan_slot(plan, id)->ty,
                              format("visitSlot(s,{},{})", id, em->scope->visit_js));
                break;
            }
            struct slice local;
            TRY(web_instance_slot(plan, em->scope, id, &local, em->error));
            value = typed(plan, plan_slot(plan, id)->ty, format("s[{}]", local));
            break;
        }
        case OPCODE_LOAD_DERIVE:
            if (id >= plan->derives.count)
                goto invalid;
            TRY(derive(em, id, depth, &value));
            break;
        case OPCODE_LOAD_RESOURCE:
        case OPCODE_PENDING_RESOURCE:
        case OPCODE_CURRENT_RESOURCE:
        case OPCODE_HAS_MORE_RESOURCE:
        case OPCODE_CAPPED_RESOURCE:
        case OPCODE_PENDING_MORE_RESOURCE:
        case OPCODE_FAILED_MORE_RESOURCE:
        case OPCODE_FAILURE_MORE_RESOURCE:
        case OPCODE_FAILED_RESOURCE:
        case OPCODE_FAILURE_RESOURCE:
            if (id >= plan->resources.count)
                goto invalid;
            if (step.op == OPCODE_LOAD_RESOURCE) {
                const struct resources_row *resource = &plan->resources.at[id];
                if (slice_is(plan_str(plan, resource->source), "exactTime")) {
                    const struct types_row *clock = plan_type(plan, resource->ty);
                    bool field = next < end && body.ops.at[next].op == OPCODE_FIELD;
                    for (uint32_t i = 0; i < clock->fields.len; i++) {
                        if (field && i != body.ops.at[next].args.at[0])
                            continue;
                        const struct fields_row *f = plan_field(plan, clock->fields.start + i);
                        struct slice name = plan_str(plan, f->name);
                        if (slice_is(name, "resolvedLocale"))
                            helpers(em)->clock_names_locale = true;
                        if (slice_is(name, "direction"))
                            helpers(em)->clock_direction = true;
                    }
                }
                value = typed(plan, resource->ty, format("resources[{}].value", id));
            } else if (step.op == OPCODE_CURRENT_RESOURCE) {
                value.js = web_resource_current(plan, id);
                value.scalar = true;
            } else if (step.op == OPCODE_FAILURE_RESOURCE || step.op == OPCODE_FAILURE_MORE_RESOURCE) {
                value.js = format("resources[{}].{}", id,
                                  step.op == OPCODE_FAILURE_RESOURCE ? TEXT("failure") : TEXT("failureMore"));
                value.optional = true;
            } else {
                struct slice flag;
                switch (step.op) {
                case OPCODE_HAS_MORE_RESOURCE: flag = TEXT("hasMore"); break;
                case OPCODE_CAPPED_RESOURCE: flag = TEXT("capped"); break;
                case OPCODE_PENDING_MORE_RESOURCE: flag = TEXT("pendingMore"); break;
                case OPCODE_FAILED_MORE_RESOURCE: flag = TEXT("failedMore"); break;
                case OPCODE_FAILED_RESOURCE: flag = TEXT("failed"); break;
                default: flag = TEXT("pending"); break;
                }
                value.js = format("resources[{}].{}", id, flag);
                value.scalar = true;
            }
            break;
        case OPCODE_PENDING_MUTATION:
        case OPCODE_FAILED_MUTATION:
        case OPCODE_FAILURE_MUTATION:
        case OPCODE_PENDING_KEY:
            if (id >= plan->mutations.count)
                goto invalid;
            value.optional = step.op == OPCODE_FAILURE_MUTATION;
            value.scalar = !value.optional;
            if (step.op == OPCODE_PENDING_KEY) {
                if (!stack.count)
                    goto invalid;
                value.js = format("sendKeys(mutations[{}]).includes({})", id, POP(&stack)->js);
            } else if (step.op == OPCODE_PENDING_MUTATION) {
                value.js = format("mutations[{}].pending", id);
            } else if (step.op == OPCODE_FAILED_MUTATION) {
                value.js = format("(mutations[{}].failure!==null)", id);
            } else {
                value.js = format("mutations[{}].failure", id);
            }
            break;
        case OPCODE_LOAD_PARAM:
            value.js = format("p[{}]", id);
            break;
        case OPCODE_LOAD_ITEM:
        case OPCODE_LOAD_INDEX:
        case OPCODE_LOAD_BOUND:
            TRY(captured(em, step.op, id, &value));
            break;
        case OPCODE_LOAD_LOCAL:
            if (id >= locals.count)
                goto invalid;
            value = locals.at[id];
            break;
        case OPCODE_BIND_LOCAL: {
            if (!stack.count)
                goto invalid;
            struct web_expression local = *POP(&stack);
            struct slice name = format("$l{}", em->next_name++);
            put_format(&prefix, "const {}={};", name, local.js);
            local.js = name;
            PUSH(&locals, local);
            continue;
        }
        case OPCODE_DROP_LOCAL:
            if (!locals.count || (!remaining && locals.count <= floor))
                goto invalid;
            --locals.count;
            continue;
        case OPCODE_POP:
            if (!stack.count)
                goto invalid;
            --stack.count;
            continue;
        case OPCODE_FIELD:
            if (!stack.count)
                goto invalid;
            value.js = format("({})[{}]", POP(&stack)->js, id);
            break;
        case OPCODE_NATIVE_PROPS: {
            if ((em->mode != VIEW_PROPS && em->mode != LIVE_DATA) || id > stack.count / 2)
                goto invalid;
            struct slice_list pairs = {};
            uint32_t first_pair = stack.count - 2 * id;
            for (uint32_t i = first_pair; i < stack.count; i++)
                PUSH(&pairs, stack.at[i].js);
            stack.count = first_pair;
            if (em->mode == LIVE_DATA)
                TRY(live_dataset(pairs, &value.js, em->error));
            else
                TRY(web_module_view_props(pairs, &value.js, em->error));
            break;
        }
        case OPCODE_RECORD:
        case OPCODE_LIST: {
            if (step.op == OPCODE_RECORD && id >= plan->types.count)
                goto invalid;
            uint32_t n = step.op == OPCODE_LIST ? id : plan_type(plan, id)->fields.len;
            if (n > stack.count)
                goto invalid;
            stack.count -= n;
            value.js = n ? format("[{}]", comma(stack.at + stack.count, n)) : TEXT("[]");
            break;
        }
        case OPCODE_NEG:
        case OPCODE_NOT:
        case OPCODE_COUNT_SCALARS: {
            if (!stack.count)
                goto invalid;
            struct web_expression arg = *POP(&stack);
            if (step.op == OPCODE_COUNT_SCALARS)
                value.js = format("Array.from({}).length", arg.js);
            else
                value.js = format("({}{})", step.op == OPCODE_NEG ? TEXT("-") : TEXT("!"), arg.js);
            value.scalar = true;
            break;
        }
        case OPCODE_JUMP_IF_FALSE:
        case OPCODE_JUMP_IF_NONE: {
            if (!stack.count)
                goto invalid;
            struct web_expression condition = *POP(&stack);
            TRY(branch(em, body, &next, end, &locals, condition, step.op == OPCODE_JUMP_IF_NONE,
                       id, depth, &value));
            break;
        }
        case OPCODE_MAP:
        case OPCODE_FILTER: {
            uint32_t after;
            if (!stack.count || !position(body, id, &after) || after <= next || after > end)
                goto invalid;
            struct web_expression source = *POP(&stack), callback;
            struct web_expression_list params = locals;
            struct slice item = format("$v{}", em->next_name++);
            struct slice index = format("$i{}", em->next_name++);
            PUSH(&params, ((struct web_expression){.js = item}));
            PUSH(&params, ((struct web_expression){.js = index, .scalar = true}));
            TRY(block(em, body, next, after, params, nullptr, depth + 1, nullptr, &callback));
            value.js = format("({}).{}(({}, {})=>{})", source.js,
                              step.op == OPCODE_MAP ? TEXT("map") : TEXT("filter"), item, index, callback.js);
            next = after;
            break;
        }
        case OPCODE_CALL: {
            struct stdlib_option fn = stdlib_from_wire((uint8_t)id);
            if (!fn.some)
                goto invalid;
            if (fn.value == STDLIB_PERFORMANCE_NOW) {
                EACH (action, plan->actions)
                    if (action->body.offset == body.offset && action->body.len == body.length) {
                        value.js = TEXT("actionElapsed()");
                        value.scalar = true;
                        break;
                    }
                if (!value.js.length)
                    return refuse(em->error, TEXT("Read performanceNow() in an action"));
                break;
            }
            uint32_t n = (uint32_t)stdlib_arity(fn.value);
            if (n > stack.count)
                goto invalid;
            stack.count -= n;
            TRY(call(em, fn.value, n ? stack.at + stack.count : nullptr, n, &value));
            break;
        }
        case OPCODE_CALL_FN: {
            if (id >= plan->functions.count)
                goto invalid;
            const struct functions_row *fn = &plan->functions.at[id];
            if (fn->arity > stack.count)
                goto invalid;
            stack.count -= fn->arity;
            TRY(function_call(em, fn, fn->arity ? stack.at + stack.count : nullptr, depth, &value));
            break;
        }
        case OPCODE_RETURN:
            if (next != end)
                goto invalid;
            continue;
        default:
            if (stack.count < 2 || !binary(step.op, stack.at[stack.count - 2], stack.at[stack.count - 1], &value)) {
                struct builder name = {};
                opcode_debug(&name, step.op);
                return refuse(em->error, format("Use the full web publisher for {}", built(&name)));
            }
            stack.count -= 2;
        }
        if (value.js.length > em->budget)
            return refuse(em->error, TEXT("Reduce the size of the browser expression"));
        em->budget -= value.js.length;
        PUSH(&stack, value);
    }
    // A trailing discard can leave the action without a value. Nested expressions
    // still have to produce exactly one value for their caller.
    if (!depth && em->mode == ACTION_TAIL && !stack.count)
        PUSH(&stack, ((struct web_expression){.js = TEXT("undefined")}));
    bool arguments = depth == 0 && em->arguments.some;
    if (stack.count != (arguments ? em->arguments.value : 1) ||
        (remaining ? locals.count > floor : locals.count != floor))
        goto invalid;
    if (remaining)
        *remaining = locals.count;
    if (arguments && em->mode == SHARE_ARGUMENTS) {
        bool keyed = end < body.ops.count && body.ops.at[end].op == OPCODE_SEND_KEY;
        TRY(share_arguments(em->context, &stack, keyed, em->error));
    }
    struct slice command = {};
    if (arguments && end < body.ops.count && body.ops.at[end].op == OPCODE_COMMAND) {
        uint32_t id = (uint32_t)body.ops.at[end].args.at[0];
        if (id < plan->strings.count)
            command = plan_str(plan, (struct str_id){id});
        if (em->format_command && stack.count >= 2 && slice_is(command, "format") && stack.at[1].literal.some)
            *em->format_command = stack.at[1].literal.value;
        if (stack.count == 7 && slice_is(command, "scrollIntoView") && !slice_is(stack.at[5].js, "null"))
            return refuse(em->error, TEXT("The web cannot use row= with scrollIntoView"));
    }
    if (slice_is(command, "sendGameMessage")) {
        if (stack.count != 4 && stack.count != 5)
            return refuse(em->error, TEXT("sendGameMessage needs a surface, topic and typed payload"));
        struct slice args[5] = {};
        for (uint32_t i = 0; i < stack.count; ++i)
            args[i] = stack.at[i].js;
        TRY(web_world_send(em->context, args, &out->js, em->error));
    } else if (arguments)
        *out = (struct web_expression){.js = format("[{}]", comma(stack.at, stack.count))};
    else
        *out = stack.at[0];
    if (prefix.length)
        out->js = format("(()=>{{{}return {};}})()", built(&prefix), out->js);
    return true;

invalid:
    return refuse(em->error, format("Invalid browser expression stack or operand at byte {} in body {} "
                                    "({} instructions, {} values, {} locals)",
                                    first < body.ops.count ? body.ops.at[first].pc : body.length, body.offset,
                                    end - first, stack.count, locals.count));
}

static bool emit_expression(struct web_projection *context, struct plan_code code, uint32_t start, uint32_t end,
                            uint32_t locals, struct u32_option argc, enum expression_mode mode, struct builder *out,
                            struct slice *format_command, struct slice *error) {
    struct web_emitter em = {.context = context, .plan = context->plan, .scope = context->scope,
                             .error = error, .budget = 16 << 20, .arguments = argc, .mode = mode,
                             .format_command = format_command};
    struct web_expr_body body = {};
    TRY(read_body(&em, code, &body));
    uint32_t first, last;
    if (start > end || !position(body, start, &first) || !position(body, end, &last))
        return refuse(error, TEXT("Expected a browser expression between instruction boundaries"));
    struct web_expression_list params = {};
    for (uint32_t i = 0; i < locals; ++i)
        PUSH(&params, ((struct web_expression){.js = format("l{}", i)}));
    struct web_expression value;
    TRY(block(&em, body, first, last, params, nullptr, 0, nullptr, &value));
    put(out, value.js);
    return true;
}

static bool emit_range(struct web_projection *context, struct plan_code code, uint32_t start, uint32_t end,
                       uint32_t locals, struct u32_option argc, enum expression_mode mode, struct builder *out,
                       struct slice *error) {
    return emit_expression(context, code, start, end, locals, argc, mode, out, nullptr, error);
}

bool web_emit_format_arguments(struct web_projection *context, struct plan_code code, uint32_t start,
                               uint32_t end, uint32_t locals, uint32_t argc, struct builder *out,
                               struct slice *command, struct slice *error) {
    *command = (struct slice){};
    return emit_expression(context, code, start, end, locals, (struct u32_option){true, argc}, REGULAR,
                           out, command, error);
}

bool web_emit_arguments(struct web_projection *context, struct plan_code code, uint32_t start,
                        uint32_t end, uint32_t locals, uint32_t argc, struct builder *out, struct slice *error) {
    return emit_range(context, code, start, end, locals, (struct u32_option){true, argc}, REGULAR, out, error);
}

bool web_emit_share_arguments(struct web_projection *context, struct plan_code code, uint32_t start,
                              uint32_t end, uint32_t locals, uint32_t argc, struct builder *out,
                              struct slice *error) {
    return emit_range(context, code, start, end, locals, (struct u32_option){true, argc}, SHARE_ARGUMENTS, out, error);
}

bool web_emit_range_locals(struct web_projection *context, struct plan_code code, uint32_t start,
                           uint32_t end, uint32_t locals, struct builder *out, struct slice *error) {
    return emit_range(context, code, start, end, locals, (struct u32_option){}, REGULAR, out, error);
}

bool web_emit_action_tail(struct web_projection *context, struct plan_code code, uint32_t start,
                          uint32_t end, uint32_t locals, struct builder *out, struct slice *error) {
    struct builder tail = {};
    TRY(emit_range(context, code, start, end, locals, (struct u32_option){}, ACTION_TAIL, &tail, error));
    // Evaluate the expression before committing the turn, even if nobody consumes its value.
    if (!slice_is(built(&tail), "undefined"))
        put_format(out, "void({});", built(&tail));
    return true;
}

bool web_emit_native_props(struct web_projection *context, struct plan_code code, struct builder *out,
                           struct slice *error) {
    return emit_range(context, code, 0, code.len, 0, (struct u32_option){}, VIEW_PROPS, out, error);
}

bool web_emit_live_dataset(struct web_projection *context, struct plan_code code, uint32_t node, uint32_t value,
                           struct builder *values, struct builder *updates, struct slice guard,
                           struct slice *error) {
    put_format(values, "const v{}=", value);
    if (guard.length)
        put_format(values, "{}?", guard);
    TRY(emit_range(context, code, 0, code.len, 0, (struct u32_option){}, LIVE_DATA, values, error));
    put(values, guard.length ? TEXT(":null;") : TEXT(";"));
    put_format(values, "if(v{})for(const t of Object.values(v{}))", value, value);
    put(values, TEXT("if(t!==null&&(typeof t!=='string'||t.includes('\\0')))throw Error('Invalid dataset');"));
    // An optional data attribute, including the switch for a layout pan, disappears on null.
    // A redundant setAttribute would invalidate an unchanged source selection.
    put_format(updates, "if(v{})for(const [k,t]of Object.entries(v{}))"
                        "if(n{}.getAttribute(k)!==t){{if(t===null)n{}.removeAttribute(k);else n{}.setAttribute(k,t);}}",
               value, value, node, node, node);
    return true;
}

bool web_emit_range(struct web_projection *context, struct plan_code code, uint32_t start, uint32_t end,
                    struct builder *out, struct slice *error) {
    return web_emit_range_locals(context, code, start, end, 0, out, error);
}

bool web_emit_expr(struct web_projection *context, struct plan_code code, struct builder *out, struct slice *error) {
    return web_emit_range(context, code, 0, code.len, out, error);
}
