// Contract elapsed-time labels use whole seconds, while relative times
// select their unit after rounding its magnitude.
#ifdef EX_ELAPSED
static int elapsed_pair(char *out,int offset,double count,const char *unit) {
    char digits[416];
    offset=append_text(out,CAP,offset,format_number(digits,count,FMT_DECIMAL,0,0,""));
    offset=append_text(out,CAP,offset," ");
    return append_text(out,CAP,offset,unit);
}
[[maybe_unused]] static const char *duration_text(char *out,double ms,bool full,int mode) {
    if (!(ms>=-DBL_MAX && ms<=DBL_MAX)) return "";
    static const char *const words[][3]={{"hr","min","sec"},{"hour","minute","second"},{"hours","minutes","seconds"}};
    double seconds=integral(integral(__builtin_fabs(ms),false)/1000.,false);
    double hours=mode==1?0:integral(seconds/3600.,false);
    double parts[]={hours,integral((seconds-hours*3600.)/60.,false),seconds-integral(seconds/60.,false)*60.};
    int last=mode==2?2:1;
    int n=0;
    if (ms<0 && seconds>0) out[n++]='-';
    bool shown=false;
    for (int i=0;i<=last;++i) {
        if (!(parts[i]>0)) continue;
        if (shown) n=append_text(out,CAP,n,full?", ":" ");
        n=elapsed_pair(out,n,parts[i],words[full?1+(parts[i]!=1):0][i]);
        shown=true;
    }
    if (!shown) {
        int i=seconds>0 ? 2 : last;
        elapsed_pair(out,n,parts[i],words[full?1+(parts[i]!=1):0][i]);
    }
    return out;
}
[[maybe_unused]] static const char *relative_time(char *out,double ms,int unit) {
    if (!(ms>=-DBL_MAX && ms<=DBL_MAX)) return "";
    static const double length[]={1000,60000,3600000,86400000,2629746000.,31556952000.};
    static const int limit[]={60,60,24,30,12};
    static const char *const names[]={"second","minute","hour","day","month","year"};
    double magnitude=__builtin_fabs(ms);
    if (unit<0 || !nearest(magnitude/length[unit])) {
        unit=0;
        while (unit<5 && nearest(magnitude/length[unit])>=limit[unit]) ++unit;
    }
    double count=nearest(magnitude/length[unit]);
    if (!count) return "now";
    int n=ms<0?0:append_text(out,CAP,0,"in ");
    n=elapsed_pair(out,n,count,names[unit]);
    if (count!=1) n=append_text(out,CAP,n,"s");
    if (ms<0) append_text(out,CAP,n," ago");
    return out;
}
#endif

#ifdef EX_TIMESTAMP
// Try both offsets around a transition. A skipped local time has no
// solution. A repeated local time has two distinct solutions.
static const Json *timestamp_at(Json *result,const char *day,const char *time,const char *zone) {
    CalendarDate date=calendar_key(day,0);
    if (!date.year) return NULL;
    for (int i=0;i<5;++i)
        if (i==2 ? time[i]!=':' : time[i]<'0' || time[i]>'9') return NULL;
    int h=(time[0]-'0')*10+time[1]-'0',m=(time[3]-'0')*10+time[4]-'0';
    if (time[5] || h>23 || m>59) return NULL;
    double wall=calendar_index(date)*86400000.+(h*60+m)*60000.;
    bool found=false;
    for (int i=-1;i<=1;i+=2) {
        Json shift={0};
        if (!utc_offset_at(&shift,wall+i*86400000.,zone)) continue;
        double stamp=wall-nearest(shift.number*60000.);
        if (!utc_offset_at(&shift,stamp,zone) || nearest(shift.number*60000.)!=wall-stamp) continue;
        if (found && result->number!=stamp) return NULL;
        *result=(Json){.kind=J_NUMBER,.number=stamp};
        found=true;
    }
    return found?result:NULL;
}
#endif
