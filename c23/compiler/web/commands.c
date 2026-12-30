// web/src/commands.rs. A browser command runs only after its view accepts the writes.
#include "commands.h"
#include "action-body.h"
#include "address-check.h"
#include "emit-expr.h"
#include "publish.h"
#include "../location/location.h"

static bool refuse(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

static bool quote(struct builder *out, struct slice value, struct slice *error) {
    return web_emit_value((struct plan_value){PLAN_VALUE_STR, .str = value}, out, error);
}

static struct slice app_id(const struct web_projection *context) {
    struct json app = json_member(&context->manifest->json, TEXT("app"));
    struct json id = json_member(&app, TEXT("id"));
    return id.kind == JSON_STRING ? id.string : TEXT("");
}

// The cookie spans the common literal prefix of all routable pages.
static bool scheme(struct web_projection *context, struct slice *error) {
    struct web_commands *commands = &context->page.commands;
    if (commands->scheme_cookie.length)
        return true;
    struct slice id = app_id(context);
    if (!id.length)
        return refuse(error, TEXT("setScheme needs an app id"));
    struct u8_x32 digest = sha256(id);
    commands->scheme_cookie = format("exact-scheme-{}", hex_text(digest.at, sizeof digest.at));
    struct slice_list prefix = {};
    bool first = true;
    EACH (route, context->plan->routes) {
        if (route->notfound)
            continue;
        struct slice pattern = plan_str(context->plan, route->pattern);
        struct slice_list path = slice_split(pattern, TEXT("/"));
        uint32_t shared = 0;
        for (uint32_t i = 1; i < path.count; i++) {
            struct slice segment = path.at[i];
            if (!segment.length || segment.at[0] == ':')
                break;
            if (first)
                PUSH(&prefix, segment);
            else if (shared >= prefix.count || !slice_equal(segment, prefix.at[shared]))
                break;
            ++shared;
        }
        prefix.count = shared;
        first = false;
    }
    if (!first) {
        commands->scheme_path = url_canonical(format("/{}", slice_join(prefix, TEXT("/"))));
        if (slice_contains(commands->scheme_path, TEXT(";")))
            return refuse(error, TEXT("setScheme needs an app base path without a cookie attribute delimiter"));
    }
    return true;
}

void web_scheme_head(const struct web_commands *commands, struct builder *out) {
    if (!commands->scheme_cookie.length)
        return;
    put(out, TEXT("<style>html{color-scheme:light dark}</style><script>(()=>{try{"
                  "const v=document.cookie.match(/(?:^|; )"));
    put(out, commands->scheme_cookie);
    put(out, TEXT("=(light|dark|system)(?:;|$)/)?.[1];if(v&&v!=='system')document.documentElement.style.colorScheme=v;"
                  "}catch(error){console.error('Cannot read the kept scheme',error);}})();</script>"));
}

static bool jump(enum opcode op) {
    return op == OPCODE_JUMP || op == OPCODE_JUMP_IF_FALSE || op == OPCODE_JUMP_IF_NONE;
}

// A computed path can refer to any declared file. Prune files only for a single
// literal producer whose value does not come from another branch.
static struct slice_option literal_source(const struct plan *plan, struct bytecode_instruction_list ops,
                                          uint32_t command) {
    size_t wanted = ops.at[command].args.at[1];
    uint32_t end = wanted == 1 ? command : UINT32_MAX;
    for (uint32_t i = command; i-- > 0;) {
        struct bytecode_instruction op = ops.at[i];
        uint32_t taken;
        bool produced;
        if (jump(op.op) || !address_stack_effect(plan, op, &taken, &produced) || wanted < produced)
            break;
        wanted = wanted - produced + taken;
        if (wanted == 1 && end == UINT32_MAX)
            end = i;
        if (wanted)
            continue;
        if (i + 1 != end || op.op != OPCODE_STR)
            break;
        for (uint32_t j = 0; j < i; j++)
            if (jump(ops.at[j].op) && ops.at[j].args.at[0] > op.pc
                && ops.at[j].args.at[0] <= ops.at[command].pc)
                return (struct slice_option){};
        return (struct slice_option){true, plan_str(plan, (struct str_id){(uint32_t)op.args.at[0]})};
    }
    return (struct slice_option){};
}

bool web_page_command(struct slice name) {
    return slice_in(name, "setScheme", "setLocale", "setRootFontSize", "haptic", "motion")
           || slice_list_has(SOUND_COMMANDS, name);
}

bool web_emit_page_command(struct web_projection *context, struct plan_code code, uint32_t start,
                           uint32_t locals, struct bytecode_instruction_list ops, uint32_t at,
                           struct builder *out, struct slice *error) {
    const struct plan *plan = context->plan;
    struct web_commands *commands = &context->page.commands;
    struct bytecode_instruction op = ops.at[at];
    uint32_t count = (uint32_t)op.args.at[1];
    struct slice name = plan_str(plan, (struct str_id){(uint32_t)op.args.at[0]});
    if (context->recording && (context->recording->has_fragment || context->recording->embed)) {
        if (slice_is(name, "setLocale"))
            return refuse(error, TEXT("setLocale needs a live standalone document"));
        if (slice_in(name, "setRootFontSize", "setScheme"))
            return refuse(error, format("Plan needs {} on a live standalone document", name));
    }
    if (slice_list_has(SOUND_COMMANDS, name)) {
        if (page_skips_command(plan, ops, at, TEXT("web")))
            return true;
        if (!plan->sounds.count) {
            if (slice_in(name, "setSounds", "stopSounds"))
                return true;
            return refuse(error, TEXT("Declare a WAV file with `sound \"assets/kick.wav\"` before using sound commands."));
        }
        commands->sound = true;
        commands->all_sounds |= slice_is(name, "playSounds");
        if (slice_is(name, "playSound")) {
            struct slice_option path = literal_source(plan, ops, at);
            if (path.some)
                slice_set_add(&commands->played, path.value);
            else
                commands->all_sounds = true;
            if (count == 7) {
                commands->loops = true;
                if (plan->router.some)
                    u32_set_add(&context->actions->slots, plan->router.value);
            }
        }
        context->page.scroll.pending = true;
        put_format(out, "browserCommands.push([$sounds,['{}',...", name);
        TRY(web_emit_arguments(context, code, start, op.pc, locals, count, out, error));
        put(out, TEXT("]]);"));
        return true;
    }
    if (count != 1)
        return refuse(error, format("browser Command {} needs one argument", name));
    if (slice_is(name, "motion")) {
        context->page.scroll.pending = commands->still = true;
        put(out, TEXT("browserCommands.still?" "?=beginStill();"));
        return true;
    }
    struct builder argument = {};
    TRY(web_emit_range_locals(context, code, start, op.pc, locals, &argument, error));
    if (slice_is(name, "setScheme")) {
        TRY(scheme(context, error));
        put_format(out, "chooseScheme({});", built(&argument));
        return true;
    }
    context->page.scroll.pending = true;
    if (slice_is(name, "setLocale")) {
        if (!app_id(context).length)
            return refuse(error, TEXT("setLocale needs app.id in app.json"));
        if (!plan->locales.count)
            return refuse(error, TEXT("setLocale needs a language catalog"));
        commands->locale = true;
        put_format(out, "setLocale({});", built(&argument));
    } else {
        bool haptic = slice_is(name, "haptic");
        commands->haptic |= haptic;
        commands->root_font |= !haptic;
        put_format(out, "browserCommands.push([{},{}]);", haptic ? TEXT("hapticCue") : TEXT("setRootFontSize"),
                   built(&argument));
    }
    return true;
}

static bool sounds(struct web_projection *context, struct builder *out, struct slice *error) {
    const struct web_commands *commands = &context->page.commands;
    struct builder files = {};
    put_byte(&files, '[');
    EACH (sound, context->plan->sounds) {
        struct slice path = plan_str(context->plan, sound->src);
        if (!commands->all_sounds && !slice_set_has(commands->played, path))
            continue;
        if (!slice_slice_map_has(context->assets.urls, path))
            TRY(web_asset_collect(&context->assets, context->directory, path, true, error));
        put_byte(&files, '[');
        TRY(quote(&files, path, error));
        put(&files, TEXT(",["));
        TRY(quote(&files, web_asset_url_for(&context->assets.urls, path), error));
        put_format(&files, ",{}/{}", sound->frames, sound->rate);
        if (commands->loops)
            put_format(&files, ",{}", sound->rate);
        put(&files, TEXT("]],"));
    }
    put_byte(&files, ']');
    static const char source[] = {
#embed "../../../web/src/sounds.js"
    };
    struct slice script = {source, sizeof source};
    bool routes = commands->loops && context->plan->router.some;
    TRY(web_alternative(&script, TEXT("loop-modal"), context->declared_modals.count != 0, error));
    TRY(web_alternative(&script, TEXT("loop-routes"), routes, error));
    TRY(web_alternative(&script, TEXT("loop"), commands->loops, error));
    put(out, TEXT("const $sounds=(()=>{const r=document.body;"));
    if (routes) {
        put_format(out, "const nav={{get stack(){{const [tab,tabs]=state[{}];"
                        "return tabs.find(t=>t[0]===tab)?.[1]||[]}}}};", context->plan->router.value);
        if (context->declared_modals.count) {
            put(out, TEXT("const routeRows=JSON.parse("));
            TRY(quote(out, json_print(json_texts(context->declared_modals)), error));
            put(out, TEXT(").map(name=>({name,presentation:true}));"));
        }
    }
    put(out, slice_replace(script, TEXT("SOUND_FILES"), built(&files)));
    put(out, TEXT("return soundCommand})();"));
    return true;
}

bool web_commands_runtime(struct web_projection *context, struct builder *out, struct slice *error) {
    const struct web_commands *commands = &context->page.commands;
    if (commands->result_frames) {
        // A row can remove itself before its exit finishes. Its callback keeps
        // the old private values, but cannot write to another row's recycled slot.
        put(out, TEXT("function $resultFrames(source,owners,run){"
                      "const saved=new Map(owners.map(o=>[o,$frames.get(o)]));"
                      "return(...x)=>state=>{let s=state;const slots=new Map;"
                      "for(const [o,f]of saved){if($frames.get(o)===f)continue;"
                      "if(s===state){s=state.slice();s.mode=state.mode}"
                      "slots.set(o,f.ids.map(i=>{const k=Symbol();s[k]=source[i];return k}))}"
                      "run(s,(o,i)=>slots.get(o)?.[i]??$slot(o,i),x)}}"));
    }
    if (commands->root_font) {
        static const char root[] = {
#embed "../../../web/src/root-font.js"
        };
        put(out, (struct slice){root, sizeof root});
    }
    if (commands->haptic) {
        static const char haptic[] = {
#embed "../../../web/src/haptic.js"
        };
        put_format(out, "const hapticKinds={};", json_print(json_texts(HAPTIC_KINDS)));
        put(out, (struct slice){haptic, sizeof haptic});
    }
    if (commands->scheme_cookie.length) {
        static const char update[] = {
#embed "../../../web/src/scheme.js"
        };
        put_format(out, "const schemeCookie='{}=',schemePath=", commands->scheme_cookie);
        if (commands->scheme_path.length)
            TRY(quote(out, commands->scheme_path, error));
        else
            put(out, TEXT("(location.pathname.replace(/(?:\\/index\\.html|\\/)$/,'')||'/')"));
        put_byte(out, ';');
        put(out, (struct slice){update, sizeof update});
    }
    if (commands->locale) {
        static const char locale[] = {
#embed "../../../web/src/locale.js"
        };
        put(out, TEXT("const $textsKey="));
        TRY(quote(out, format("exact:locale:{}", app_id(context)), error));
        put_byte(out, ';');
        put(out, (struct slice){locale, sizeof locale});
    }
    if (commands->still) {
        static const char still[] = {
#embed "../../../web/src/still-update.js"
        };
        put(out, TEXT("const {beginStill,endStill}=(()=>{const r=document.body;"));
        put(out, (struct slice){still, sizeof still});
        put(out, TEXT("return {beginStill,endStill}})();"));
    }
    if (commands->sound)
        TRY(sounds(context, out, error));
    return true;
}
