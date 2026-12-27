// Browser platform data. Components share a session seed and epoch, including
// when one reads a projection and another reads the entire exactTime record.
#ifdef EX_WALL_TIME
typedef struct {
    double values[4];
    char text[5][128];
    bool ready,refresh;
} WallTime;
static const Json *wall_record(const WallTime *wall) {
    static const char *keys[]={"epochAtZero","utcOffset","seed","firstDayOfWeek",
                               "locale","formatLocale","resolvedLocale","timeZone","direction"};
    static const char *initial[]={"en-US","en-US","","UTC","ltr"};
    static Json fields[9],record;
    for (int j=0;j<4;++j)
        fields[j]=(Json){.kind=J_NUMBER,.key=keys[j],
            .number=wall->ready ? wall->values[j] : j==3 ? 7 : 0};
    for (int j=0;j<5;++j)
        fields[4+j]=(Json){.kind=J_STRING,.key=keys[4+j],
            .text=wall->ready ? wall->text[j] : initial[j]};
    record=provider_object(fields,9);
    return &record;
}
static bool read_wall(WallTime *wall,const char *data,int length) {
    char bytes[1024];
    Json fields[10];
    const Json *list=json_read_into(bytes,sizeof bytes,fields,10,data,length);
    if (!list || list->kind!=J_ARRAY || list->count!=9) return false;
    const Json *v=list->first;
    for (int j=0;j<4;++j,v=v->next) {
        if (v->kind!=J_NUMBER) return false;
        wall->values[j]=v->number;
    }
    double seed=wall->values[2],week=wall->values[3];
    if (!(wall->values[0]>=0 && wall->values[0]<=9007199254740991. &&
          wall->values[1]>=-1080 && wall->values[1]<=1080 &&
          seed>=0 && seed<4294967296. && seed==(unsigned)seed &&
          week>=1 && week<=7 && week==(int)week)) return false;
    for (int j=0;j<5;++j,v=v->next) {
        if (v->kind!=J_STRING) return false;
        for (size_t k=0;;++k) {
            if (k==sizeof wall->text[j]) return false;
            if (!(wall->text[j][k]=v->text[k])) break;
        }
    }
    wall->ready=true;
    return true;
}
#define request_wall_sample() (pending.wall.refresh=true)
#else
#define request_wall_sample() ((void)0)
#endif

#ifdef EX_UTC_OFFSETS
#ifdef EX_DYNAMIC_ZONES
#include "zone-names.h"
#endif
// The browser's time zone database covers dates and zones beyond the
// current sample, including historical offsets with fractional minutes.
__attribute__((import_module("exact"),import_name("utcOffsetAt")))
extern double host_utc_offset(double ms,const char *zone);
static const Json *utc_offset_at(Json *result,double ms,const char *zone) {
#ifdef EX_DYNAMIC_ZONES
    if (!zone || !known_zone(zone)) return NULL;
#endif
    double minutes=host_utc_offset(ms,zone);
    if (!(minutes>=-1440 && minutes<=1440)) return NULL;
    *result=(Json){.kind=J_NUMBER,.number=minutes};
    return result;
}
#endif
