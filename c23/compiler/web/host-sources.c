// web/src/viewport_rows.rs, viewport_topology.rs and wall_time.rs
#include "host-sources.h"
#include "emit-expr.h"
#include "../core-data/core-data.h"
#include "../core-plan/core-plan.h"

enum { COLD_WIDTH = 390, COLD_HEIGHT = 844 };

bool web_host_source(struct slice source) {
    return slice_in(source, "exactPage", "exactViewport", "exactTime", "exactGeometry", "exactNativeChain");
}

bool web_viewport_source(const struct plan *plan) {
    EACH (row, plan->resources)
        if (slice_is(plan_str(plan, row->source), "exactViewport"))
            return true;
    return false;
}

struct viewport_uses {
    const struct plan *plan;
    struct slice_set *fields;
};

// A projection selects one field. Passing the record to another expression
// keeps all of its fields, including those read only by a component.
static void viewport_uses(void *raw, struct plan_code code) {
    struct viewport_uses *uses = raw;
    const struct plan *plan = uses->plan;
    const struct types_row *record = nullptr;
    EACH (step, bytecode_instructions(plan_code(plan, code))) {
        if (!step->ok)
            return;
        struct bytecode_instruction op = step->value;
        if (record) {
            for (uint32_t i = 0; i < record->fields.len; i++) {
                if (op.op == OPCODE_FIELD && op.args.at[0] != i)
                    continue;
                const struct fields_row *field = plan_field(plan, record->fields.start + i);
                slice_set_add(uses->fields, plan_str(plan, field->name));
            }
            record = nullptr;
        }
        if (op.op == OPCODE_LOAD_RESOURCE) {
            const struct resources_row *row = plan_resource(plan, op.args.at[0]);
            if (slice_is(plan_str(plan, row->source), "exactViewport"))
                record = plan_type(plan, row->ty);
        }
    }
}

void web_host_select(const struct plan *plan, struct web_watches *watches) {
    if (!web_viewport_source(plan))
        return;
    watches->selected = true;
    struct viewport_uses uses = {plan, &watches->viewport_fields};
    plan_each_code(plan, viewport_uses, &uses);
    EACH (handler, plan->handlers)
        watches->order_scroll |= handler->event == EVENT_KIND_SCROLL;
}

bool web_language_read(const struct web_projection *context, struct u32_set slots) {
    const struct plan *plan = context->plan;
    return context->page.commands.locale || (plan->locale.some && u32_set_has(slots, plan->locale.value))
           || (plan->format.some && u32_set_has(slots, plan->format.value)) || web_clock_language(plan);
}

bool web_clock_language(const struct plan *plan) {
    if (plan->locales.count < 2)
        return false;
    EACH (row, plan->resources) {
        if (!slice_is(plan_str(plan, row->source), "exactTime"))
            continue;
        const struct types_row *type = plan_type(plan, row->ty);
        for (uint32_t i = 0; i < type->fields.len; i++) {
            const struct fields_row *field = plan_field(plan, type->fields.start + i);
            if (slice_in(plan_str(plan, field->name), "resolvedLocale", "direction"))
                return true;
        }
    }
    return false;
}

struct browser_fact {
    const char *name;
    const char *read;
    enum type_kind kind;
    const char *text;
    double number;
};

static const struct browser_fact page_fields[] = {
    {"#keyboard", "(p=>!p?'':/^(Mac|iPhone|iPad|iPod)/i.test(p)?'macos':/^Win/i.test(p)?"
                  "'windows':/^Android/i.test(p)?'android':'linux')"
                  "(navigator.userAgentData?.platform??navigator.platform)", TYPE_KIND_STRING, "", 0},
    {"platform", "'web'", TYPE_KIND_STRING, "web", 0},
    {"visibilityState", "document.visibilityState", TYPE_KIND_STRING, "visible", 0},
    {"navigationType", "performance.getEntriesByType?.('navigation')[0]?.type?" "?'navigate'",
     TYPE_KIND_STRING, "", 0},
    {"pictureInPictureEnabled", "document.pictureInPictureEnabled===true", TYPE_KIND_BOOL, nullptr, 0},
    {"canShare", "typeof navigator.share==='function'", TYPE_KIND_BOOL, nullptr, 0},
    {"canShareFiles", "navigator.canShare?.({files:[new File([],'a.txt',{type:'text/plain'})]})===true",
     TYPE_KIND_BOOL, nullptr, 0},
    {"canSharePictures", "false", TYPE_KIND_BOOL, nullptr, 0},
    {"hasFocus", "document.hasFocus()", TYPE_KIND_BOOL, nullptr, 1},
    {"onLine", "navigator.onLine", TYPE_KIND_BOOL, nullptr, 1},
    {"name", "window.name", TYPE_KIND_STRING, "", 0},
    {},
};

// Static settlement leaves time and locale fields at their record defaults.
// The browser supplies the first sample when the page starts.
static const struct browser_fact clock_fields[] = {
    {"epochAtZero", "$wallBase()", TYPE_KIND_NUMBER, nullptr, 0},
    {"utcOffset", "-new Date().getTimezoneOffset()", TYPE_KIND_NUMBER, nullptr, 0},
    {"seed", "$seed", TYPE_KIND_NUMBER, nullptr, 0},
    {"locale", "navigator.language", TYPE_KIND_STRING, "", 0},
    {"formatLocale", "Intl.DateTimeFormat().resolvedOptions().locale", TYPE_KIND_STRING, "", 0},
    {"timeZone", "Intl.DateTimeFormat().resolvedOptions().timeZone", TYPE_KIND_STRING, "", 0},
    {"firstDayOfWeek", "$week()", TYPE_KIND_NUMBER, nullptr, 0},
    {"direction", "document.documentElement.dir||'ltr'", TYPE_KIND_STRING, "", 0},
    {"resolvedLocale", "document.documentElement.lang||navigator.language", TYPE_KIND_STRING, "", 0},
    {},
};

static const struct browser_fact viewport_fields[] = {
    {"width", "Math.round(innerWidth)", TYPE_KIND_NUMBER, nullptr, COLD_WIDTH},
    {"height", "Math.round(innerHeight)", TYPE_KIND_NUMBER, nullptr, COLD_HEIGHT},
    {"devicePixelRatio", "$ratio.read()", TYPE_KIND_NUMBER, nullptr, 0},
    {"displayMode", "$display.read()", TYPE_KIND_STRING, "standalone", 0},
    {"keyboardHeight", "$keyboard.read()", TYPE_KIND_NUMBER, nullptr, 0},
    {"fullscreen", "$fullscreen.read()", TYPE_KIND_BOOL, nullptr, 0},
    {"devicePosture", "$posture.read()", TYPE_KIND_STRING, "continuous", 0},
    {"horizontalViewportSegments", "$horizontal.read()", TYPE_KIND_NUMBER, nullptr, 1},
    {"verticalViewportSegments", "$vertical.read()", TYPE_KIND_NUMBER, nullptr, 1},
    {"safeAreaTop", "$inset.top()", TYPE_KIND_NUMBER, nullptr, 0},
    {"safeAreaRight", "$inset.right()", TYPE_KIND_NUMBER, nullptr, 0},
    {"safeAreaBottom", "$inset.bottom()", TYPE_KIND_NUMBER, nullptr, 0},
    {"safeAreaLeft", "$inset.left()", TYPE_KIND_NUMBER, nullptr, 0},
    {"prefersReducedMotion", "$mq('(prefers-reduced-motion: reduce)')", TYPE_KIND_BOOL, nullptr, 0},
    {"prefersReducedTransparency", "$mq('(prefers-reduced-transparency: reduce)')",
     TYPE_KIND_BOOL, nullptr, 0},
    {"prefersColorScheme", "$mq('(prefers-color-scheme: dark)')?'dark':'light'", TYPE_KIND_STRING, "light", 0},
    {"prefersContrast", "['more','less','custom'].filter(k=>$mq('(prefers-contrast: '+k+')'))[0]"
                        "||'no-preference'", TYPE_KIND_STRING, "no-preference", 0},
    {"pointer", "['fine','coarse','none'].filter(k=>$mq('(pointer: '+k+')'))[0]||'fine'",
     TYPE_KIND_STRING, "fine", 0},
    {"hover", "$mq('(hover: hover)')?'hover':'none'", TYPE_KIND_STRING, "hover", 0},
    {"anyHover", "$mq('(any-hover: hover)')?'hover':'none'", TYPE_KIND_STRING, "hover", 0},
    {"screenReader", "'unknown'", TYPE_KIND_STRING, "unknown", 0},
    {"accessibilityTextSize", "false", TYPE_KIND_BOOL, nullptr, 0},
    {"arrangementAvailable", "false", TYPE_KIND_BOOL, nullptr, 0},
    {"differentiateWithoutColor", "false", TYPE_KIND_BOOL, nullptr, 0},
    {"showBorders", "false", TYPE_KIND_BOOL, nullptr, 0},
    {},
};

static bool scalar(const struct plan *plan, uint32_t ty, struct slice name, const struct browser_fact *fields,
                   struct plan_value *initial, struct builder *sample) {
    const struct types_row *type = plan_type(plan, ty);
    for (const struct browser_fact *fact = fields; fact->name; fact++) {
        if (!slice_is(name, fact->name))
            continue;
        if (slice_is(name, "devicePixelRatio")) {
            if (type->kind != TYPE_KIND_NUMBER
                && !(type->kind == TYPE_KIND_OPTION && type->elem.some
                     && plan_type(plan, type->elem.value)->kind == TYPE_KIND_NUMBER))
                return false;
            // The layout sample has no display scale until the browser reports one.
            *initial = PLAN_VALUE_NONE;
        } else if (type->kind != fact->kind) {
            return false;
        } else if (fact->kind == TYPE_KIND_STRING) {
            *initial = plan_value_str(slice_of(fact->text));
        } else if (fact->kind == TYPE_KIND_NUMBER) {
            *initial = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = fact->number};
        } else {
            *initial = (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = fact->number != 0};
        }
        if (slice_is(name, "direction") || slice_is(name, "resolvedLocale")) {
            bool direction = slice_is(name, "direction");
            if (!plan->locales.count) {
                if (direction)
                    *initial = plan_value_str(TEXT("ltr"));
                put(sample, direction ? TEXT("'ltr'") : TEXT("navigator.language"));
                return true;
            }
            const struct locales_row *base = plan->locales.at;
            *initial = plan_value_str(direction ? (base->rtl ? TEXT("rtl") : TEXT("ltr"))
                                                : plan_str(plan, base->name));
            if (plan->locales.count > 1)
                put(sample, direction ? TEXT("$sample.direction??") : TEXT("$sample.locale??"));
            value_quote_json(initial->str, sample);
        } else
            put(sample, slice_of(fact->read));
        return true;
    }
    return false;
}

static bool composite(const struct plan *plan, uint32_t ty, struct slice name, struct plan_value *initial,
                      struct builder *sample) {
    const struct types_row *type = plan_type(plan, ty);
    if (slice_is(name, "anyPointer")) {
        if (type->kind != TYPE_KIND_LIST || !type->elem.some
            || plan_type(plan, type->elem.value)->kind != TYPE_KIND_STRING)
            return false;
        *initial = plan_value_list(LIST_OF(struct plan_value_list, plan_value_str(TEXT("fine"))));
        put(sample, TEXT("['coarse','fine'].filter(k=>$mq('(any-pointer: '+k+')'))"));
        return true;
    }
    bool frames = slice_is(name, "segments");
    if (frames) {
        if (type->kind != TYPE_KIND_LIST || !type->elem.some)
            return false;
        type = plan_type(plan, type->elem.value);
    } else if (!slice_is(name, "visualViewport")) {
        return false;
    }
    if (type->kind != TYPE_KIND_RECORD || !type->fields.len)
        return false;
    struct slice_list fields = frames ? TEXTS(TEXT("x"), TEXT("y"), TEXT("width"), TEXT("height"))
                                      : TEXTS(TEXT("width"), TEXT("height"), TEXT("offsetLeft"),
                                              TEXT("offsetTop"), TEXT("scale"));
    struct plan_value_list defaults = {};
    put(sample, frames ? TEXT("platformSegmentFrames().map(s=>[") : TEXT("(s=>["));
    for (uint32_t i = 0; i < type->fields.len; i++) {
        const struct fields_row *field = plan_field(plan, type->fields.start + i);
        struct slice key = plan_str(plan, field->name);
        uint32_t index = 0;
        while (index < fields.count && !slice_equal(fields.at[index], key))
            index++;
        if (index == fields.count || plan_type(plan, field->ty)->kind != TYPE_KIND_NUMBER)
            return false;
        if (i)
            put_byte(sample, ',');
        put_format(sample, "s[{}]", index);
        double zero = slice_is(key, "width") ? COLD_WIDTH
                      : slice_is(key, "height") ? COLD_HEIGHT : slice_is(key, "scale");
        PUSH(&defaults, {.kind = PLAN_VALUE_NUMBER, .number = zero});
    }
    put(sample, frames ? TEXT("])") : TEXT("])($visual.read())"));
    *initial = frames ? plan_value_list((struct plan_value_list){}) : plan_value_record(defaults);
    return true;
}

bool web_host_answer(const struct plan *plan, const struct resources_row *row, struct plan_value *initial,
                     struct builder *sample, struct web_watches *watches, struct slice *error) {
    struct slice source = plan_str(plan, row->source);
    if (slice_in(source, "exactGeometry", "exactNativeChain")) {
        struct plan_value_option absent = geometry_checked(plan, row, geometry_project);
        if (!absent.some || row->args.len != 1) {
            *error = format("Use a literal target and optional native readings for {}", source);
            return false;
        }
        *initial = absent.value;
        return web_emit_value(*initial, sample, error);
    }
    bool viewport = slice_is(source, "exactViewport");
    watches->viewport |= viewport;
    bool page = slice_is(source, "exactPage");
    const struct browser_fact *fields = viewport ? viewport_fields : page ? page_fields : clock_fields;
    const struct types_row *type = plan_type(plan, row->ty);
    if (type->kind != TYPE_KIND_RECORD || row->args.len || row->keep || row->initial.len || row->reader
        || row->each.len || row->placeholder.some || row->placeholder_value.len || (page && row->gate.len)) {
        *error = format("Declare {}() as a host record without arguments, keep or a placeholder", source);
        return false;
    }
    struct plan_value_list defaults = {};
    if (viewport && slice_equal(plan_str(plan, type->name), PLAN_SPLIT_READ)) {
        struct core_data_viewport_sample cold =
            core_data_viewport_sample_from_points((struct f32_x2){{COLD_WIDTH, COLD_HEIGHT}});
        struct plan_value_option baked = viewport_project_splits(plan, row->ty, &cold);
        uint32_t index;
        if (!baked.some
            || !slice_u32(plan_str(plan, plan_field(plan, type->fields.start)->name), &index)
            || index >= plan->route_splits.count) {
            *error = TEXT("splitCollapsed needs a declared split");
            return false;
        }
        uint32_t route = plan->route_splits.at[index].route;
        *initial = baked.value;
        put(sample, TEXT("[!$split.open("));
        TRY(web_emit_value(plan_value_str(plan_str(plan, plan->routes.at[route].name)), sample, error));
        put(sample, TEXT(")]"));
        return true;
    }
    put_byte(sample, '[');
    for (uint32_t i = 0; i < type->fields.len; i++) {
        const struct fields_row *field = plan_field(plan, type->fields.start + i);
        struct slice name = plan_str(plan, field->name);
        struct plan_value item = {};
        if (i)
            put_byte(sample, ',');
        uint32_t start = sample->length;
        if (!scalar(plan, field->ty, name, fields, &item, sample)
            && !(viewport && composite(plan, field->ty, name, &item, sample))) {
            *error = format("Check the name and type of {}().{} against the web host fields", source, name);
            return false;
        }
        if (row->gate.len && slice_is(source, "exactTime") && slice_in(name, "resolvedLocale", "direction"))
            item = plan_value_str(TEXT(""));
        PUSH(&defaults, item);
        if (viewport && watches->selected && !slice_set_has(watches->viewport_fields, name)) {
            sample->length = start;
            TRY(web_emit_value(item, sample, error));
            continue;
        }
        slice_set_add(&watches->fields, name);
    }
    put_byte(sample, ']');
    *initial = plan_value_record(defaults);
    return true;
}

void web_host_observe(const struct web_watches *watches, struct builder *script) {
    static const char resolution[] = {
#embed "../../../web/src/viewport-resolution.js"
    };
    static const char posture[] = {
#embed "../../../web/src/viewport-posture.js"
    };
    static const char segments[] = {
#embed "../../../web/src/viewport-segments.js"
    };
    static const char frames[] = {
#embed "../../../web/src/viewport-segment-frames.js"
    };
    static const char visual[] = {
#embed "../../../web/src/viewport-visual.js"
    };
    static const char fullscreen[] = {
#embed "../../../web/src/viewport-fullscreen.js"
    };
    static const char window_fact[] = {
#embed "../../../web/src/viewport-window.js"
    };
    static const char safe[] = {
#embed "../../../web/src/viewport-safe-area.js"
    };
#define HAS(name) slice_set_has(watches->fields, TEXT(name))
#define EMBED(code) put(script, (struct slice){code, sizeof code})
    put(script, TEXT("const $events=new AbortController(),$close=[];"
                     "function $watch(t,e,f=$changed){t.addEventListener(e,f,{signal:$events.signal})}"
                     "function $stopWatching(){if($events.signal.aborted)return;"
                     "$events.abort(null);for(const v of $close)v.close()}"
                     "$watch(window,'pagehide',e=>{if(!e.persisted)$stopWatching()});"
                     "$watch($owner,'exact-retire',$stopWatching);"
                     "function $changed(){if(!$owner.isConnected)return $stopWatching();"
                     "if($sample())paint(state)}"
                     "function $sample(){if($events.signal.aborted)return false;"
                     "let changed=false;for(const r of resources){"
                     "if(!r.sample)continue;if(!r.gate(state)){r.key=null;continue}"
                     "const v=r.sample(),key=JSON.stringify(v);"
                     "if(key!==r.key){r.value=v;r.key=key;changed=true}}return changed}"
                     "$watch(window,'pageshow',e=>{if(e.persisted)for(const v of $close)v.refresh?.();$changed()});"));
    if (watches->viewport)
        put(script, TEXT("let $viewportFrame=null;"
                         "function $viewportChanged(){if($viewportFrame===null)"
                         "$viewportFrame=requestAnimationFrame(()=>{$viewportFrame=null;$changed()})}"));
    // A resize may drop the scroller. Let its last queued report read the still-mounted rows first.
    if (watches->viewport && watches->order_scroll)
        put(script, TEXT("function viewportAfterScroll(){if($viewportFrame!==null&&!$events.signal.aborted){"
                         "cancelAnimationFrame($viewportFrame);$viewportFrame=null;$viewportChanged()}}"));
    if (HAS("width") || HAS("height") || HAS("segments"))
        put(script, TEXT("$watch(window,'resize',$viewportChanged);"));
    if (HAS("pointer") || HAS("hover") || HAS("anyHover") || HAS("anyPointer") || HAS("prefersContrast")
        || HAS("prefersReducedMotion") || HAS("prefersReducedTransparency") || HAS("prefersColorScheme"))
        put(script, TEXT("const $media=new Map();function $mq(q){if(!$media.has(q)){const m=matchMedia(q);"
                         "$watch(m,'change',$viewportChanged);$media.set(q,m)}return $media.get(q).matches}"));
    if (HAS("devicePixelRatio")) {
        EMBED(resolution);
        put(script, TEXT("const $ratio=watchViewportResolution($viewportChanged);$close.push($ratio);"));
    }
    if (HAS("devicePosture")) {
        EMBED(posture);
        put(script, TEXT("const $posture=watchViewportPosture($viewportChanged);$close.push($posture);"));
    }
    if (HAS("displayMode") || HAS("keyboardHeight")) {
        EMBED(window_fact);
        if (HAS("displayMode"))
            put(script, TEXT("const $display=watchWindowFact('displayMode',$viewportChanged);$close.push($display);"));
        if (HAS("keyboardHeight"))
            put(script,
                TEXT("const $keyboard=watchWindowFact('keyboardHeight',$viewportChanged);$close.push($keyboard);"));
    }
    if (HAS("fullscreen")) {
        EMBED(fullscreen);
        put(script, TEXT("const $fullscreen=watchFullscreen($viewportChanged);$close.push($fullscreen);"));
    }
    if (HAS("safeAreaTop") || HAS("safeAreaBottom") || HAS("safeAreaLeft") || HAS("safeAreaRight")) {
        EMBED(safe);
        put(script, TEXT("const $inset=watchSafeArea($viewportChanged,{"));
        if (HAS("safeAreaTop"))
            put(script, TEXT("top:'env(safe-area-inset-top,0px)',"));
        if (HAS("safeAreaBottom"))
            put(script, TEXT("bottom:'env(safe-area-inset-bottom,0px)',"));
        if (HAS("safeAreaLeft"))
            put(script, TEXT("left:'env(safe-area-inset-left,0px)',"));
        if (HAS("safeAreaRight"))
            put(script, TEXT("right:'env(safe-area-inset-right,0px)',"));
        put(script, TEXT("});$close.push($inset);"));
    }
    if (HAS("segments"))
        EMBED(frames);
    if (HAS("horizontalViewportSegments") || HAS("verticalViewportSegments") || HAS("segments")) {
        EMBED(segments);
        if (HAS("horizontalViewportSegments") || HAS("segments"))
            put(script, TEXT("const $horizontal=watchViewportSegments('horizontal',$viewportChanged);"
                             "$close.push($horizontal);"));
        if (HAS("verticalViewportSegments") || HAS("segments"))
            put(script, TEXT("const $vertical=watchViewportSegments('vertical',$viewportChanged);"
                             "$close.push($vertical);"));
    }
    if (HAS("visualViewport")) {
        EMBED(visual);
        put(script, TEXT("const $visual=watchVisualViewport($viewportChanged);$close.push($visual);"));
    }
    if (HAS("visibilityState") || HAS("hasFocus") || HAS("name"))
        put(script, TEXT("$watch(document,'visibilitychange');$watch(window,'focus');$watch(window,'blur');"));
    if (HAS("onLine"))
        put(script, TEXT("$watch(window,'online');$watch(window,'offline');"));
    if (HAS("seed"))
        put(script, TEXT("const $seed=crypto.getRandomValues(new Uint32Array(1))[0];"));
    if (HAS("epochAtZero"))
        put(script, TEXT("let $epoch;const $start=performance.now();"
                         "function $wallBase(){const e=Math.round(Date.now()-(performance.now()-$start));"
                         "if($epoch===undefined||Math.abs(e-$epoch)>1)$epoch=e;return $epoch}"));
    if (HAS("firstDayOfWeek"))
        put(script, TEXT("function $week(){const p=new Intl.Locale(Intl.DateTimeFormat().resolvedOptions().locale);"
                         "return (p.getWeekInfo?.()??p.weekInfo)?.firstDay??7}"));
    if (HAS("firstDayOfWeek") || HAS("locale") || HAS("formatLocale") || HAS("resolvedLocale")
        || HAS("direction"))
        put(script, TEXT("$watch(window,'languagechange');"));
    if (HAS("epochAtZero") || HAS("timeZone") || HAS("utcOffset"))
        put(script, TEXT("let $minute;function $tick(){clearTimeout($minute);$changed();"
                         "if(!document.hidden&&$owner.isConnected)"
                         "$minute=setTimeout($tick,60000-Date.now()%60000)}"
                         "for(const [t,e]of [[window,'focus'],[window,'pageshow'],[document,'visibilitychange']])"
                         "t.addEventListener(e,$tick,{signal:$events.signal});"
                         "$close.push({close:()=>clearTimeout($minute)});"
                         "$watch(window,'pagehide',()=>clearTimeout($minute));"
                         "$minute=setTimeout($tick,60000-Date.now()%60000);"));
#undef EMBED
#undef HAS
}
