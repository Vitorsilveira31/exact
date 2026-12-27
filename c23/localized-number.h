// Render the rounded digits with the active record's primary and secondary
// group sizes. Monetary and percent signs can use different separators.
static Phrase local_digits(char *out, const NumberParts *p, int least,
                           Phrase decimal, Phrase group, Phrase grouping) {
    int primary = grouping.n >= 1 ? grouping.s[0] - '0' : 3;
    int secondary = grouping.n >= 2 ? grouping.s[1] - '0' : 3;
    int minimum = grouping.n >= 3 ? grouping.s[2] - '0' : 1;
    bool grouped = secondary > 0 && p->point - p->first >= primary + (least > minimum ? least : minimum);
    Label label = {out,0};
    for (int i = p->first; i < p->end; ++i) {
        int left = p->point - i;
        if (left == 0) label_append(&label,decimal);
        else if (i > p->first && grouped && left >= primary && (left - primary) % secondary == 0)
            label_append(&label,group);
        label_digit(&label,p->digits[i] - '0');
    }
    return (Phrase){label_end(&label), label.n};
}
static char local_plural(const NumberParts *p, int field) {
    if (p->end != p->point) {
        if (field == LF_fileSizes) return 'x';
        Phrase tenths = lang_item(field,1);
        int i = (p->digits[p->point - 1] - '0') * 10 + p->digits[p->point] - '0' - 10;
        return i >= 0 && i < tenths.n ? tenths.s[i] : 'x';
    }
    int n = 0;
    for (int i = p->first; i < p->point; ++i) n = (n * 10 + p->digits[i] - '0') % 1000;
    if (p->point - p->first > 3 || n >= 200) n = 100 + n % 100;
    Phrase whole = lang_item(field,0);
    return n < whole.n ? whole.s[n] : 'x';
}
static Phrase local_variant(Phrase forms, int start, char category) {
    for (int i = start + 1;; ++i) {
        Phrase form = lang_part(forms,i);
        if (!form.n) return lang_part(forms,start);
        if (form.s[0] == category) return (Phrase){form.s + 1,form.n - 1};
    }
}
[[maybe_unused]] static const char *local_number(char *out, double value, enum NumberStyle style,
                                                int minimum, int maximum, int currency) {
    if (!(value >= -DBL_MAX && value <= DBL_MAX)) return "";
    bool negative = ((Binary64){.value=value}).bits >> 63;
    double x = negative ? -value : value;
    NumberParts p;
    Phrase symbol = phrase(""), pattern = lang_item(LF_decimalStyle,negative);
    Phrase decimal = lang_field(LF_decimal), group = lang_field(LF_group), grouping = lang_field(LF_grouping);
    char body[CAP], unit[CAP];
    if (style == FMT_FILE) {
        static const double sizes[] = {1,1e3,1e6,1e9,1e12,1e15};
        int i = 0;
        for (;; ++i) {
            number_parts(&p,x / sizes[i],style,0,i < 2 ? 0 : i == 2 ? 1 : 2);
            if (i == 5 || p.point - p.first <= 3) break;
        }
        Phrase form = local_variant(lang_item(LF_fileSizes,i + 1),0,local_plural(&p,LF_fileSizes));
        Phrase amount = local_digits(body,&p,1,decimal,group,grouping);
        if (negative && p.digits[p.first] != '0')
            amount = phrase(language_pair(unit,pattern,amount,symbol));
        return language_pair(out,form,amount,symbol);
    }
    number_parts(&p,x,style,minimum,maximum);
    if (style == FMT_COMPACT) {
        Phrase entry = lang_item(LF_compact,p.scale);
        Phrase form = entry.n ? local_variant(entry,1,local_plural(&p,LF_plurals)) : phrase("{#}");
        Phrase digits = local_digits(body,&p,2,decimal,group,grouping);
        if (value >= 0) return language_pair(out,form,digits,symbol);
        return language_pair(out,pattern,phrase(language_pair(unit,form,digits,symbol)),symbol);
    }
    if (style == FMT_PERCENT) {
        pattern = lang_item(LF_percent,negative);
        decimal = lang_item(LF_percent,2);
        group = lang_item(LF_percent,3);
        grouping = lang_item(LF_percent,4);
    } else if (currency >= 0) {
        Phrase amount = lang_item(LF_currencies,currency);
        int index = phrase_number(lang_part(amount,0));
        pattern = lang_part(lang_item(LF_currencyTemplates,index),negative);
        symbol = lang_part(amount,1);
        decimal = lang_part(amount,2);
        group = lang_part(amount,3);
        grouping = lang_part(amount,4);
    }
    return language_pair(out,pattern,local_digits(body,&p,1,decimal,group,grouping),symbol);
}
