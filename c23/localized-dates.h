// Render a CLDR template against a Gregorian wall time. A standalone name,
// a name within a date, and a name at the start of a section can differ.
static int local_weekday(CalendarDate date) {
    int wd = (calendar_index(date) + 4) % 7;
    return wd < 0 ? wd + 7 : wd;
}
static int local_hour_cycle(const char *tag) {
    bool ext = false;
    for (const char *s = tag; s && *s; ++s) {
        if (*s != '-') continue;
        if (s[1] == 'u' && s[2] == '-') ext = true;
        if (!ext || s[1] != 'h' || s[2] != 'c' || s[3] != '-' || s[4] != 'h') continue;
        if (s[5] == '1' && s[6] == '2') return 12;
        if (s[5] == '2' && s[6] == '3') return 23;
    }
    return 0;
}
static void local_template(Label *label, CalendarDate date, Phrase pattern, int names, int start) {
    int hour = date.minutes / 60;
    for (int i = 0; i < pattern.n; ++i) {
        const char *s = pattern.s + i;
        int width = i + 2 < pattern.n && s[2] == '}' ? 1 : 2;
        if (*s != '{' || i + width + 1 >= pattern.n || s[width + 1] != '}') {
            label_char(label,*s);
            continue;
        }
        int n = 0;
        switch (s[1]) {
            case 'N': case 'R': case 'E': {
                int index = s[1] == 'E' ? 12 + local_weekday(date) : date.month - 1;
                label_append(label, s[1] == 'R' ? lang_item(LF_ranges,9 + index) : lang_item(names,start + index));
                i += width + 1;
                continue;
            }
            case 'a': {
                Phrase name = {"",0};
                for (int j = 0;; ++j) {
                    Phrase at = lang_item(names,j);
                    if (!at.n || phrase_number(lang_part(at,0)) > date.minutes) break;
                    name = lang_part(at,1);
                }
                label_append(label,name);
                i += width + 1;
                continue;
            }
            case 'y': n = width == 2 ? date.year % 100 : date.year; break;
            case 'M': n = date.month; break;
            case 'd': n = date.day; break;
            case 'm': n = date.minutes % 60; break;
            case 'h': n = (hour + 11) % 12 + 1; break;
            case 'H': n = hour; break;
            case 'K': n = hour % 12; break;
            case 'k': n = hour ? hour : 24; break;
            default: label_char(label,*s); continue;
        }
        char digits[5];
        calendar_number(digits,n,width);
        for (const char *p = digits; *p; ++p) label_digit(label,*p - '0');
        i += width + 1;
    }
}
static const char *local_name(char *out, int field, int index) {
    Label label = {out,0};
    label_append(&label,lang_item(field,index));
    return label_end(&label);
}
static const char *local_date(char *out, CalendarDate date, int field) {
    Label label = {out,0};
    if (field == LF_full) local_template(&label,date,lang_item(field,0),field,1);
    else local_template(&label,date,lang_field(field),field+1,0);
    return label_end(&label);
}
[[maybe_unused]] static const char *calendar_time(char *out, CalendarDate date, bool padded) {
    if (!date.month) return "";
    int cycle = local_hour_cycle(language_tags[language_index]);
    int field = padded ? LF_time2Digit : LF_time;
    if (cycle == 12) field += 2;
    if (cycle == 23) field += 4;
    return local_date(out,date,field);
}
[[maybe_unused]] static const char *calendar_date(char *out, CalendarDate date, enum CalendarStyle style) {
    if (!date.month) return "";
    switch (style) {
        case DATE_ISO: calendar_iso(out,date); return out;
        case DATE_MONTH: return local_name(out,LF_months,date.month - 1);
        case DATE_MONTH_SHORT: return local_name(out,LF_monthsShort,date.month - 1);
        case DATE_WEEKDAY: return local_name(out,LF_weekdays,local_weekday(date));
        case DATE_WEEKDAY_SHORT: return local_name(out,LF_weekdaysShort,local_weekday(date));
        case DATE_WEEKDAY_NARROW: return local_name(out,LF_weekdaysNarrow,local_weekday(date));
        case DATE_FULL: return local_date(out,date,LF_full);
        case DATE_MONTH_YEAR: return local_date(out,date,LF_monthYear);
        case DATE_MONTH_DAY: return local_date(out,date,LF_monthDay);
        default: return local_date(out,date,LF_medium);
    }
}
[[maybe_unused]] static const char *calendar_range(char *out, const char *from, const char *to,
                                                  enum CalendarStyle style) {
    CalendarDate a = calendar_key(from,0), b = calendar_key(to,0);
    if (!a.month || !b.month) return "";
    int first = style == DATE_MEDIUM ? 0 : style == DATE_MONTH_YEAR ? 3 : 6;
    int names = first == 0 ? LF_mediumNames : first == 3 ? LF_monthYearNames : LF_monthDayNames;
    int apart = a.year != b.year ? 2 : a.month != b.month ? 1 : a.day != b.day ? 0 : -1;
    Phrase pattern = apart < 0 ? phrase("") : lang_item(LF_ranges,first + apart);
    if (!pattern.n) return calendar_date(out,b,style);
    Label label = {out,0};
    local_template(&label,a,lang_part(pattern,0),names,0);
    local_template(&label,b,lang_part(pattern,1),names,0);
    return label_end(&label);
}
[[maybe_unused]] static const char *calendar_day(char *out, double then, double now, double offset,
                                                enum CalendarMode mode) {
    CalendarDate date = calendar_wall(then,offset), today = calendar_wall(now,offset);
    if (!date.month || !today.month) return "";
    int delta = calendar_index(date) - calendar_index(today);
    int relative = delta == 0 ? 0 : delta == -1 ? 1 : delta == 1 ? 2 : -1;
    if (mode == DAY_LIST) {
        if (!delta) return calendar_time(out,date,false);
        if (delta == -1) return local_name(out,LF_days,1);
        if (delta >= -6 && delta < -1) return local_name(out,LF_weekdays,local_weekday(date));
        return local_date(out,date,LF_short);
    }
    if (mode == DAY_SECTION && relative < 0) {
        if (delta >= -6 && delta <= 6) return local_name(out,LF_weekdayLabels,local_weekday(date));
        return local_date(out,date,date.year == today.year ? LF_weekdayDate : LF_weekdayYear);
    }
    char label[CAP], time[CAP];
    char *dest = mode == DAY_TIME ? label : out;
    if (relative >= 0) local_name(dest,LF_days,relative);
    else local_date(dest,date,LF_medium);
    if (mode != DAY_TIME) return dest;
    calendar_time(time,date,false);
    return language_pair(out,lang_field(LF_dateTime),phrase(label),phrase(time));
}
