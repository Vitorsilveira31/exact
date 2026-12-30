// web/src/formats.rs and expr_helpers.rs
#ifndef COMPILER_WEB_EMIT_FORMATS_H
#define COMPILER_WEB_EMIT_FORMATS_H
#include "../lower/lower.h"
#include "../core-eval/core-eval.h"

struct web_form {
    enum stdlib fn;
    struct slice style, detail;
};
LIST(web_form_list, struct web_form);

struct web_formats {
    struct web_form_list forms;
    bool date, weekday, month, full, date_range, day, time;
    bool decimal, styled, file, duration, relative;
    bool date_name, local_date, local_range, local_day, local_time;
    bool local_number, local_file, local_duration, local_relative;
};

static bool standalone_date(struct slice style) {
    if (slice_starts(style, TEXT("weekday")))
        return true;
    EACH (name, GENERATED_DATE_STYLES)
        if (slice_equal(style, *name))
            return !slice_is(style, "full");
    return false;
}

static struct slice select_format(struct web_formats *h, struct web_form form, bool local) {
    struct slice style = form.style;
    if (local) {
        bool known = false;
        EACH (f, h->forms)
            if (f->fn == form.fn && slice_equal(f->style, style) && slice_equal(f->detail, form.detail)) {
                known = true;
                break;
            }
        if (!known)
            PUSH(&h->forms, form);
        switch (form.fn) {
        case STDLIB_FORMAT_DATE:
            if (standalone_date(style)) {
                h->date_name = true;
                return TEXT("dateName");
            }
            h->local_date = true;
            return TEXT("localDate");
        case STDLIB_FORMAT_DATE_RANGE:
            h->local_range = true;
            return TEXT("localRange");
        case STDLIB_FORMAT_TIME:
            h->local_time = true;
            return TEXT("localTime");
        case STDLIB_FORMAT_DAY:
            h->local_day = true;
            return TEXT("localDay");
        case STDLIB_FORMAT_DURATION:
            h->local_duration = true;
            return TEXT("localDuration");
        case STDLIB_RELATIVE_TIME:
            h->local_relative = true;
            return TEXT("localRelativeTime");
        default:
            if (slice_is(style, "file")) {
                h->local_file = true;
                return TEXT("localFileSize");
            }
            h->local_number = true;
            return TEXT("localNumber");
        }
    }
    switch (form.fn) {
    case STDLIB_FORMAT_DATE:
        h->date = true;
        if (slice_starts(style, TEXT("weekday"))) {
            h->weekday = true;
            return TEXT("weekday");
        }
        h->month |= slice_in(style, "month", "month-short");
        h->full |= slice_is(style, "full");
        return TEXT("date");
    case STDLIB_FORMAT_DATE_RANGE:
        h->date_range = true;
        return TEXT("dateRange");
    case STDLIB_FORMAT_TIME:
        h->time = true;
        return TEXT("time");
    case STDLIB_FORMAT_DAY:
        h->day = true;
        return TEXT("day");
    case STDLIB_FORMAT_DURATION:
        h->duration = true;
        return TEXT("duration");
    case STDLIB_RELATIVE_TIME:
        h->relative = true;
        return TEXT("relativeTime");
    default:
        if (slice_is(style, "file")) {
            h->file = true;
            return TEXT("fileSize");
        }
        if (slice_is(style, "decimal") && !form.detail.length) {
            h->decimal = true;
            return TEXT("decimal");
        }
        h->styled = true;
        return TEXT("styled");
    }
}

struct web_format_record {
    struct slice data, cycle;
    struct slice_list fields;
    struct json page;
};

static struct slice web_format_field(const struct web_format_record *r, struct slice name) {
    for (uint32_t i = 0; i < FORMATS_FIELDS.count && i < r->fields.count; ++i)
        if (slice_equal(name, FORMATS_FIELDS.at[i]))
            return r->fields.at[i];
    return TEXT("");
}

static struct slice_list format_parts(const struct web_format_record *r, const char *name) {
    return slice_split(web_format_field(r, slice_of(name)), TEXT("\x1f"));
}

static void format_group(struct web_format_record *r, const char *group, struct slice key, struct json value) {
    struct slice name = slice_of(group);
    if (!json_get(&r->page, name))
        json_set(&r->page, name, json_object());
    json_set(json_get(&r->page, name), key, value);
}

static struct json date_form(const struct web_format_record *r, struct slice name) {
    struct json result = JSON_LIST(json_text(web_format_field(r, name)));
    struct slice_list names = slice_split(web_format_field(r, format("{}Names", name)), TEXT("\x1f"));
    EACH (item, names)
        PUSH(&result.array, json_text(*item));
    return result;
}

static struct json clock_form(const struct web_format_record *r, struct slice style) {
    struct slice key = slice_is(style, "short") ? TEXT("time") : TEXT("time2Digit");
    struct slice name = format("{}{}", key, r->cycle);
    struct json result = JSON_LIST(json_text(web_format_field(r, name)));
    struct slice_list periods = slice_split(web_format_field(r, format("{}Periods", name)), TEXT("\x1f"));
    EACH (period, periods) {
        struct slice from, label;
        uint32_t minute;
        if (slice_split_once(*period, TEXT("\x1d"), &from, &label) && slice_u32(from, &minute))
            PUSH(&result.array, JSON_LIST(json_u64(minute), json_text(label)));
    }
    return result;
}

static bool record_date(struct web_format_record *r, struct web_form form) {
    struct slice style = form.style;
    bool year = slice_is(style, "month-year"), day = slice_is(style, "month-day");
    struct slice field = year ? TEXT("monthYear") : day ? TEXT("monthDay") : TEXT("medium");
    struct slice_option names = locale_date_names(r->data, style);
    struct json row = names.some ? json_texts(slice_split(names.value, TEXT("\x1f")))
                    : slice_is(style, "full") ? json_texts(format_parts(r, "full")) : date_form(r, field);
    json_set(&r->page, style, row);
    if (form.fn != STDLIB_FORMAT_DATE_RANGE)
        return true;
    struct slice_list ranges = format_parts(r, "ranges");
    uint32_t first = year ? 3 : day ? 6 : 0;
    if (ranges.count < first + 3)
        return false;
    struct json_list pairs = {};
    for (uint32_t i = first; i < first + 3; ++i) {
        struct slice pair = ranges.at[i];
        if (slice_contains(pair, TEXT("{R}"))) {
            if (ranges.count < 9)
                return false;
            json_set(&r->page, TEXT("R"), json_texts((struct slice_list){
                .at = ranges.at + 9, .count = ranges.count - 9}));
        }
        PUSH(&pairs, pair.length ? json_texts(slice_split(pair, TEXT("\x1d"))) : json_null());
    }
    format_group(r, "ranges", style, json_array(pairs));
    return true;
}

static void record_day(struct web_format_record *r, struct slice mode) {
    format_group(r, "day", TEXT("days"), json_texts(format_parts(r, "days")));
    if (slice_is(mode, "section")) {
        format_group(r, "day", TEXT("labels"), json_texts(format_parts(r, "weekdayLabels")));
        format_group(r, "day", TEXT("thisYear"), date_form(r, TEXT("weekdayDate")));
        format_group(r, "day", TEXT("year"), date_form(r, TEXT("weekdayYear")));
    } else if (slice_is(mode, "list")) {
        format_group(r, "day", TEXT("weekdays"), json_texts(format_parts(r, "weekdays")));
        format_group(r, "day", TEXT("short"), date_form(r, TEXT("short")));
    } else {
        format_group(r, "day", TEXT("medium"), date_form(r, TEXT("medium")));
        format_group(r, "day", TEXT("both"), json_text(web_format_field(r, TEXT("dateTime"))));
    }
    if (slice_in(mode, "list", "day-time"))
        format_group(r, "times", TEXT("short"), clock_form(r, TEXT("short")));
}

// Each unit starts with its default template. Further templates carry a one-letter plural category.
static struct json unit_templates(struct slice unit, bool compact) {
    struct slice_list parts = slice_split(unit, TEXT("\x1d"));
    struct json_list result = {};
    uint32_t start = 0;
    if (compact) {
        uint32_t shown;
        if (!slice_u32(parts.at[0], &shown))
            return json_array(result);
        PUSH(&result, json_u64(shown));
        start = 1;
    }
    if (start < parts.count)
        PUSH(&result, json_text(parts.at[start]));
    struct json words = json_object();
    for (uint32_t i = start + 1; i < parts.count; ++i) {
        struct slice word = parts.at[i];
        if (word.length)
            json_set(&words, slice_range(word, 0, 1), json_text(slice_from(word, 1)));
    }
    if (words.object.count)
        PUSH(&result, words);
    return json_array(result);
}

static struct json record_units(const struct web_format_record *r, const char *field, struct slice style) {
    struct slice_list parts = format_parts(r, field);
    struct json result = JSON_LIST(json_text(parts.at[0]));
    for (uint32_t i = 1; i < parts.count; ++i) {
        if (style.length && ((i <= 6) == slice_is(style, "long")))
            continue;
        PUSH(&result.array, unit_templates(parts.at[i], false));
    }
    return result;
}

static bool record_number(struct web_format_record *r, struct slice style, struct slice detail) {
    struct slice key = format("{}{}", style, detail);
    const struct json *numbers = json_get(&r->page, TEXT("numbers"));
    if (numbers && json_get(numbers, key))
        return true;
    struct json symbols = JSON_LIST(json_text(web_format_field(r, TEXT("decimal"))),
                                    json_text(web_format_field(r, TEXT("group"))),
                                    json_text(web_format_field(r, TEXT("grouping"))));
    struct slice_list signs = format_parts(r, "decimalStyle");
    uint32_t digits = 0;
    bool explicit_digits = slice_u32(detail, &digits);
    uint32_t max = explicit_digits ? digits : 3;
    if (slice_is(style, "currency")) {
        uint32_t i = 0;
        while (i < CURRENCIES.count && !slice_equal(CURRENCIES.at[i].first, detail))
            ++i;
        struct slice_list currencies = format_parts(r, "currencies");
        if (i == CURRENCIES.count || i >= currencies.count)
            return false;
        struct slice_list row = slice_split(currencies.at[i], TEXT("\x1d"));
        struct slice_list forms = format_parts(r, "currencyTemplates");
        uint32_t template_index;
        if (row.count < 5 || !slice_u32(row.at[0], &template_index) || template_index >= forms.count)
            return false;
        signs = slice_split(forms.at[template_index], TEXT("\x1d"));
        EACH (sign, signs)
            *sign = slice_replace(*sign, TEXT("{¤}"), row.at[1]);
        max = digits = CURRENCIES.at[i].third;
        symbols = json_texts((struct slice_list){.at = row.at + 2, .count = row.count - 2});
    } else if (slice_is(style, "percent")) {
        signs = format_parts(r, "percent");
        if (signs.count < 5)
            return false;
        symbols = json_texts((struct slice_list){.at = signs.at + 2, .count = signs.count - 2});
        signs.count = 2;
        max = digits;
    } else if (slice_is(style, "compact")) {
        if (signs.count < 2)
            return false;
        signs.at[0] = TEXT("{#}");
        max = digits = 0;
    }
    struct json row = JSON_LIST(json_texts(signs), json_u64(digits), json_u64(max), symbols);
    if (slice_is(style, "compact")) {
        struct slice_list compact = format_parts(r, "compact");
        struct json_list entries = {};
        EACH (entry, compact)
            PUSH(&entries, unit_templates(*entry, true));
        PUSH(&row.array, json_array(entries));
        PUSH(&row.array, json_texts(format_parts(r, "plurals")));
    }
    format_group(r, "numbers", key, row);
    return true;
}

static bool record_form(struct web_format_record *r, struct web_form form) {
    switch (form.fn) {
    case STDLIB_FORMAT_TIME:
        format_group(r, "times", form.style, clock_form(r, form.style));
        return true;
    case STDLIB_FORMAT_DAY:
        record_day(r, form.style);
        return true;
    case STDLIB_FORMAT_NUMBER:
        if (!slice_is(form.style, "file"))
            return record_number(r, form.style, form.detail);
        json_set(&r->page, TEXT("file"), record_units(r, "fileSizes", TEXT("")));
        break;
    case STDLIB_RELATIVE_TIME:
        json_set(&r->page, TEXT("relative"), record_units(r, "relativeTimes", TEXT("")));
        break;
    case STDLIB_FORMAT_DURATION:
        format_group(r, "durations", form.style, record_units(r, "durations", form.style));
        break;
    default:
        return record_date(r, form);
    }
    return record_number(r, TEXT("decimal"), TEXT(""));
}

static bool format_table(const struct plan *plan, const struct web_formats *h, struct builder *out,
                         struct slice *error) {
    struct json names = json_object();
    EACH (row, plan->locales) {
        struct slice name = plan_str(plan, row->name);
        struct slice_slice_option_pair_option record = plan_format_data(plan, name);
        if (!record.some)
            return refuse(error, format("Missing format data for {}", name));
        struct web_format_record r = {.data = record.value.first, .page = json_object()};
        if (record.value.second.some)
            r.cycle = slice_from(record.value.second.value, 1);
        r.fields = slice_split(r.data, TEXT("\x1e"));
        bool written = false;
        EACH (form, h->forms) {
            if (!record_form(&r, *form))
                return refuse(error, format("Missing {} format data for {}", form->style, name));
            written |= form->fn != STDLIB_FORMAT_DATE || !standalone_date(form->style);
        }
        struct slice digits = web_format_field(&r, TEXT("digits"));
        if (digits.length && written) {
            struct slice_list chars = {};
            for (uint32_t i = 0; i < digits.length;) {
                uint32_t begin = i;
                next_code_point(digits, &i);
                PUSH(&chars, slice_range(digits, begin, i));
            }
            json_set(&r.page, TEXT("digits"), json_texts(chars));
        }
        json_set(&names, name, r.page);
    }
    put(out, TEXT("const $names=JSON.parse("));
    quoted(out, json_print(names));
    put(out, TEXT(");"));
    return true;
}

static void date_helpers(const struct web_formats *h, struct builder *out) {
    if (h->date || h->date_range || h->day || h->date_name || h->local_date || h->local_range) {
        static const char source[] = {
#embed "../../../web/src/format-date.js"
        };
        struct slice date = {source, sizeof source};
        if (h->month || h->full) {
            struct builder extra = {};
            if (h->month)
                put(&extra, TEXT("if(style==='month')return month;if(style==='month-short')return month.slice(0,3);"));
            if (h->full)
                put(&extra, TEXT("if(style==='full')return ['Sunday','Monday','Tuesday','Wednesday','Thursday',"
                                 "'Friday','Saturday'][d.getUTCDay()]+', '+month+' '+d.getUTCDate()+', '+year;"));
            struct slice anchor = TEXT("if(style==='month-year')");
            put(&extra, anchor);
            date = slice_replace_first(date, anchor, built(&extra));
        }
        put(out, date);
    }
    if (h->weekday)
        put(out, TEXT("function $weekday(v,o,s){const key=$date(v,o,'iso');if(!key)return '';"
                      "const name=['Sunday','Monday','Tuesday','Wednesday','Thursday','Friday','Saturday']"
                      "[new Date(key).getUTCDay()];"
                      "return s==='weekday'?name:s==='weekday-short'?name.slice(0,3):name[0]}"));
    if (h->time || h->day)
        put(out, TEXT("const $time=(t,o,s)=>{const w=Math.trunc(t)+o*6e4;"
                      "if(!(Math.abs(o)<=1080&&w>=-621355968e5&&w<=253402300799999))return '';"
                      "const m=(w%864e5+(w<0?864e5:0))%864e5/6e4|0,h=m/60|0,d=h%12||12;"
                      "return(s=='2-digit'&&d<10?'0':'')+d+':'+String(m%60).padStart(2,'0')+(h<12?' AM':' PM')};"));
    if (h->date_range) {
        static const char source[] = {
#embed "../../../web/src/format-date-range.js"
        };
        put(out, (struct slice){source, sizeof source});
        put_byte(out, '\n');
    }
    if (h->day) {
        static const char source[] = {
#embed "../../../web/src/format-day.js"
        };
        put(out, (struct slice){source, sizeof source});
        put_byte(out, '\n');
    }
    if (h->date_name)
        put(out, TEXT("function $dateName(v,o,s,l){const key=$date(v,o,'iso');if(!key)return '';"
                      "const d=new Date(key);return $names[l][s][s[0]==='m'?d.getUTCMonth():d.getUTCDay()]}"));
    if (h->local_time || h->local_day || h->local_date || h->local_range) {
        static const char source[] = {
#embed "../../../web/src/local-fill.js"
        };
        put(out, (struct slice){source, sizeof source});
        put_byte(out, '\n');
    }
    if (h->local_date)
        put(out, TEXT("function $localDate(v,o,s,l){const key=$date(v,o,'iso'),all=$names[l],[form,...names]=all[s];"
                      "return key&&$fill(all,form,names,Date.parse(key))}"));
    if (h->local_range)
        put(out, TEXT("function $localRange(a,b,s,l){const from=$date(a,0,'iso'),to=$date(b,0,'iso');"
                      "if(!from||!to)return '';"
                      "const same=n=>from.slice(0,n)===to.slice(0,n),all=$names[l],[form,...names]=all[s];"
                      "const pair=!same(10)&&all.ranges[s][same(7)?0:same(4)?1:2]||['',form];"
                      "return pair.map((form,i)=>$fill(all,form,names,Date.parse(i?to:from))).join('')}"));
    if (h->local_time || h->local_day)
        put(out, TEXT("const $wall=(t,o)=>{const w=Math.trunc(t)+o*6e4;"
                      "return Math.abs(o)<=1080&&w>=-621355968e5&&w<=253402300799999?Math.floor(w):NaN};"
                      "function $localTime(t,o,s,l){const w=$wall(t,o),all=$names[l],[form,...periods]=all.times[s];"
                      "return w===w?$fill(all,form,[],w,periods):''}"));
    if (h->local_day) {
        static const char source[] = {
#embed "../../../web/src/local-day.js"
        };
        put(out, (struct slice){source, sizeof source});
        put_byte(out, '\n');
    }
}

static void number_helpers(const struct web_formats *h, struct builder *out) {
    if (h->decimal)
        put(out, TEXT("const $group=Intl.NumberFormat('en-US').format;"
                      "const $decimal=n=>Number.isFinite(n)?$group(n):'';"));
    if (h->styled)
        put(out, TEXT("const $formats=Object.create(null);"
                      "const $styled=(n,s,c)=>Number.isFinite(n)?($formats[s+c]?" "?=Intl.NumberFormat('en-US',"
                      "s==='compact'?{notation:s,roundingMode:'trunc',signDisplay:'negative'}:"
                      "s==='currency'?{style:s,currency:c}:"
                      "{style:s,minimumFractionDigits:+c,maximumFractionDigits:+c}).format)(n):'';"));
    bool plural = h->local_file || h->local_relative || h->local_duration;
    if (h->local_number || plural) {
        static const char source[] = {
#embed "../../../web/src/local-number.js"
        };
        put(out, (struct slice){source, sizeof source});
        put_byte(out, '\n');
    }
    if (plural)
        put(out, TEXT("const $localForm=(x,letters,[other,words],l)=>{const n=Math.abs(x);"
                      "return (words?.[n%1?'':letters[n<200?n:100+n%100]]??other)"
                      ".replace('{#}',()=>$localNumber(x,'decimal','',l))};"));
    if (h->file || h->local_file) {
        static const char source[] = {
#embed "../../../web/src/file-size.js"
        };
        put(out, (struct slice){source, sizeof source});
        put_byte(out, '\n');
    }
    if (h->file)
        put(out, TEXT("const $fileSize=n=>$bytes(n,(x,i)=>Intl.NumberFormat('en-US').format(x)+' '+"
                      "(i?' KMGTP'[i]+'B':Math.abs(x)===1?'byte':'bytes'));"));
    if (h->local_file)
        put(out, TEXT("const $localFileSize=(n,l)=>$bytes(n,(x,i)=>$localForm(x,$names[l].file[0],"
                      "$names[l].file[i+1],l));"));
    if (h->duration || h->local_duration) {
        static const char source[] = {
#embed "../../../web/src/duration.js"
        };
        put(out, (struct slice){source, sizeof source});
        put_byte(out, '\n');
    }
    if (h->duration)
        put(out, TEXT("const $duration=(ms,style,units)=>$elapsed(ms,units,(parts,minus)=>"
                      "(minus?'-':'')+parts.map(([n,i])=>Intl.NumberFormat('en-US').format(n)+' '+"
                      "(style==='long'?['hour','minute','second'][i]+(n===1?'':'s'):"
                      "['hr','min','sec'][i])).join(style==='long'?', ':' '));"));
    if (h->local_duration) {
        static const char source[] = {
#embed "../../../web/src/local-duration.js"
        };
        put(out, (struct slice){source, sizeof source});
        put_byte(out, '\n');
    }
    if (h->relative || h->local_relative) {
        static const char source[] = {
#embed "../../../web/src/relative-time.js"
        };
        put(out, (struct slice){source, sizeof source});
        put_byte(out, '\n');
    }
    if (h->relative)
        put(out, TEXT("const $relativeTime=(ms,unit)=>$relative(ms,unit,(n,i,name,past)=>{if(!n)return 'now';"
                      "const text=Intl.NumberFormat('en-US').format(n)+' '+(n===1?name.slice(0,-1):name);"
                      "return past?text+' ago':'in '+text});"));
    if (h->local_relative)
        put(out, TEXT("const $localRelativeTime=(ms,unit,l)=>$relative(ms,unit,(n,i,name,past)=>{"
                      "const [letters,now,...forms]=$names[l].relative;"
                      "return $localForm(n,letters,n?forms[i+(past?6:0)]:now,l)});"));
}
#endif
