// HTML inputs use positive years of four or more digits and wall-clock
// times with optional seconds. Preserve the submitted spelling on success.
typedef struct {
    const char *year;
    int digits, day, millis;
} InputTime;

static bool input_digit(char c) { return c>='0' && c<='9'; }

static int input_pair(const char **cursor) {
    const char *p=*cursor;
    if (!input_digit(p[0]) || !input_digit(p[1])) return -1;
    *cursor=p+2;
    return 10*(p[0]-'0') + p[1]-'0';
}

static bool parse_input_time(const char *s, bool date, bool time, InputTime *out) {
    if (!s) return false;
    int len=0;
    while (len<CAP && s[len]) ++len;
    if (len==CAP) return false;
    const char *p=s;
    *out=(InputTime){0};
    if (date) {
        // Compare significant digits; only the residue modulo 400 is
        // needed to determine leap days, even for very long years.
        while (*p=='0') ++p;
        out->year=p;
        int year=0;
        while (input_digit(*p)) year=(year*10+*p++-'0')%400;
        out->digits=(int)(p-out->year);
        if (p-s<4 || !out->digits || *p!='-') return false;
        ++p;
        int month=input_pair(&p);
        if (month<1 || month>12 || *p!='-') return false;
        ++p;
        int day=input_pair(&p);
        static const unsigned char lengths[]={0,31,28,31,30,31,30,31,31,30,31,30,31};
        bool leap=year%4==0 && (year%100!=0 || year==0);
        if (day<1 || day>lengths[month]+(month==2 && leap)) return false;
        out->day=month*32+day;
        if (!time) return !*p;
        if (*p!='T' && *p!=' ') return false;
        ++p;
    }
    int hour=input_pair(&p);
    if (hour<0 || hour>23 || *p!=':') return false;
    ++p;
    int minute=input_pair(&p);
    if (minute<0 || minute>59) return false;
    out->millis=(hour*60+minute)*60000;
    if (*p==':') {
        ++p;
        int second=input_pair(&p);
        if (second<0 || second>59) return false;
        out->millis+=second*1000;
        if (*p=='.') {
            ++p;
            if (!input_digit(*p)) return false;
            for (int scale=100;scale && input_digit(*p);scale/=10)
                out->millis+=(*p++-'0')*scale;
        }
    }
    return !*p;
}

static int compare_input_time(InputTime a, InputTime b) {
    if (a.digits!=b.digits) return a.digits-b.digits;
    for (int i=0;i<a.digits;++i)
        if (a.year[i]!=b.year[i]) return a.year[i]-b.year[i];
    return a.day!=b.day ? a.day-b.day : a.millis-b.millis;
}

static bool input_time_ok(int i, const char *s) {
    if (!s || !*s) return s!=NULL;
    const char *type=property(i,"type");
    bool local=equal(type,"datetime-local");
    bool date=local || equal(type,"date"), time=local || equal(type,"time");
    if (!date && !time) return true;
    InputTime value, lo, hi;
    if (!parse_input_time(s,date,time,&value)) return false;
    bool min=parse_input_time(property(i,"min"),date,time,&lo);
    bool max=parse_input_time(property(i,"max"),date,time,&hi);
    bool below=min && compare_input_time(value,lo)<0;
    bool above=max && compare_input_time(value,hi)>0;
    // A reversed time interval crosses midnight. Calendar dates never wrap.
    if (!date && min && max && compare_input_time(lo,hi)>0) return !(below && above);
    return !below && !above;
}
