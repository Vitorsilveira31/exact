// Local Caltrain data source. Distances are the rounded great-circle
// distances in metres from the Contract's fixed Mountain View location.
// No location permission, network or device clock is needed.
#if defined(EX_CALTRAIN) || defined(EX_SCHEDULE_TABLE)
static const struct {
    const char *id,*name;
    int zone,metres,offset;
} corridor[]={
    {"sf","San Francisco",1,50887,0},
    {"22nd","22nd Street",1,48987,5},
    {"millbrae","Millbrae",2,35679,20},
    {"sanmateo","San Mateo",2,29139,27},
    {"redwood","Redwood City",3,16985,38},
    {"paloalto","Palo Alto",3,9514,45},
    {"mv","Mountain View",4,0,52},
    {"sunnyvale","Sunnyvale",4,4377,57},
    {"sj","San Jose Diridon",4,16992,70},
};
// The three tiers begin seven minutes apart. At most one full day can
// be visible on a board. The stack projector exposes only its front fan.
enum {
    TRAIN_STOPS=sizeof corridor/sizeof *corridor, TRAIN_FAN_DEPTH=7,
    TRAIN_OPEN=5*60, TRAIN_CLOSE=23*60, TRAIN_GAP=7,
    TRAIN_LOCAL=30, TRAIN_LIMITED=150, TRAIN_EXPRESS=270,
    TRAIN_COUNT=(TRAIN_CLOSE-TRAIN_OPEN+TRAIN_LOCAL-1)/TRAIN_LOCAL
        +(TRAIN_CLOSE-TRAIN_OPEN-TRAIN_GAP+TRAIN_LIMITED-1)/TRAIN_LIMITED
        +(TRAIN_CLOSE-TRAIN_OPEN-2*TRAIN_GAP+TRAIN_EXPRESS-1)/TRAIN_EXPRESS
};
#endif
#ifdef EX_CALTRAIN
static Json stops[TRAIN_STOPS];
static Json train_string(const char *key,const char *s) {
    return (Json){.key=key,.kind=J_STRING,.text=s};
}
static Json train_num(const char *key,double n) {
    return (Json){.key=key,.kind=J_NUMBER,.number=n};
}
[[maybe_unused]] static Json train_list(Json *items,int count) {
    for(int i=0;i<count;++i)items[i].next=i+1<count?&items[i+1]:NULL;
    return (Json){.kind=J_ARRAY,.first=count?items:NULL,.count=count};
}
#if EX_STOP_LISTS
static int train_lower(int c){return c>='A' && c<='Z'?c+32:c;}
static int train_contains(const char *s,const char *q) {
    for(;*s;++s) {
        int n=0;
        while(s[n] && train_lower(s[n])==train_lower(q[n]))++n;
        if(!q[n])return 1;
    }
    return 0;
}
#endif
static int train_index(const char *id) {
    for (int i=0;i<TRAIN_STOPS;++i) if (equal(id,corridor[i].id)) return i;
    overflow=1;
    return -1;
}
#if EX_BOARDS
static const Json *train_board(int slot,const char *station,const char *direction,double now) {
    static Json boards[EX_BOARDS];
    int stop=train_index(station);
    bool north=equal(direction,"north");
    if (stop<0 || (!north && !equal(direction,"south"))) {
        overflow=1;
        return NULL;
    }
    static Json departures[EX_BOARDS][TRAIN_COUNT], cells[EX_BOARDS][TRAIN_COUNT][5];
    static char ids[EX_BOARDS][TRAIN_COUNT][64];
    static const char *const service[]={"Local","Limited","Express"};
    static const int period[]={TRAIN_LOCAL,TRAIN_LIMITED,TRAIN_EXPRESS};
    Json *items=departures[slot];
    int count=0;
    if (stop==(north ? 0 : TRAIN_STOPS-1)) {
        boards[slot]=train_list(items,0);
        return &boards[slot];
    }
    for(int k=0;k<3;++k) {
        int mins=TRAIN_OPEN+k*TRAIN_GAP;
        for(int j=0;mins<TRAIN_CLOSE;mins+=period[k],++j) {
            int seconds=mins*60+(north?-1:1)*corridor[stop].offset*(60-12*k);
            double at=1787875200000.+seconds*1000.;
            if(seconds<0 || seconds>=86400 || at<now)continue;
            if (count==TRAIN_COUNT) {overflow=1;return NULL;}
            int train=100+k*100+j*2+north;
            char *id=ids[slot][count];
            int n=0;
            const char *part=corridor[stop].id;
            while(*part)id[n++]=*part++;
            part=north?"-north-":"-south-";
            while(*part)id[n++]=*part++;
            integer_text(id+n,train);
            Json *v=cells[slot][count];
            v[0]=train_string("id",id);
            v[1]=train_num("train",train);
            v[2]=train_string("service",service[k]);
            v[3]=train_string("headsign",north?"San Francisco":"San Jose");
            v[4]=train_num("at",at);
            int pos=count++;
            while(pos && json_num(json_member(&items[pos-1],"at"))>at) {
                items[pos]=items[pos-1];
                --pos;
            }
            items[pos]=provider_object(v,5);
        }
    }
    boards[slot]=train_list(items,count);
    return &boards[slot];
}
#endif
static const Json *train_location(void) {
    static Json fields[TRAIN_STOPS][4],point[2],location;
    point[0]=train_num("lat",37.3947);
    point[1]=train_num("lon",-122.0763);
    location=provider_object(point,2);
    for(int i=0;i<TRAIN_STOPS;++i) {
        Json *v=fields[i];
        v[0]=train_string("id",corridor[i].id);
        v[1]=train_string("name",corridor[i].name);
        v[2]=train_num("zone",corridor[i].zone);
        v[3]=train_num("distance",corridor[i].metres);
        stops[i]=provider_object(v,4);
    }
    return &location;
}
[[maybe_unused]] static const Json *train_stop(const char *id) {
    int index=train_index(id);
    return index<0 ? NULL : &stops[index];
}
#if EX_STOP_LISTS
static const Json *train_stops(int slot,const char *query,double limit,bool nearest) {
    static Json lists[EX_STOP_LISTS],rows[EX_STOP_LISTS][TRAIN_STOPS];
    if (!(limit>=0 && limit<=TRAIN_STOPS) || (int)limit!=limit) {
        overflow=1;
        return NULL;
    }
    Json *items=rows[slot];
    int count=0;
    for (int i=0;i<TRAIN_STOPS;++i) {
        if (query && !train_contains(corridor[i].name,query)) continue;
        int j=count++;
        while (nearest && j && json_num(json_member(&items[j-1],"distance"))>corridor[i].metres) {
            items[j]=items[j-1];
            --j;
        }
        items[j]=stops[i];
    }
    lists[slot]=train_list(items,count<limit ? count : (int)limit);
    return &lists[slot];
}
#endif
[[maybe_unused]] static double train_progress(const Json *board,double now) {
    if (!json_count(board)) return -1;
    double wait=json_num(json_member(board->first,"at"))-now;
    return wait>1200000 ? 0 : 1-wait/1200000;
}
[[maybe_unused]] static void train_activity(ActivityStore *store,Result *result,int reply,int op,const char *key,const Json *obj) {
    int alert=json_member(obj,"title")!=NULL;
    activity_request(store,result,reply,op,key,
        json_text(json_member(obj,alert?"title":"station")),
        json_text(json_member(obj,alert?"message":"status")),
        json_text(json_member(obj,"headsign")),json_num(json_member(obj,alert?"updatedAt":"at")),-1,"");
}
#endif
