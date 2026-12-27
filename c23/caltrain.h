// Local Caltrain data source. Distances are the rounded great-circle
// distances in metres from the Contract's fixed Mountain View location.
// No location permission, network or device clock is needed.
#ifdef EX_CALTRAIN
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
enum { TRAIN_STOPS=sizeof corridor/sizeof *corridor, TRAIN_COUNT=48 };
static Json train_north,train_south,train_stations,train_nearby,train_matches;
static const Json *train_station;
static double train_progress;
static Json train_string(const char *key,const char *s) {
    return (Json){.key=key,.kind=J_STRING,.text=s};
}
static Json train_num(const char *key,double n) {
    return (Json){.key=key,.kind=J_NUMBER,.number=n};
}
[[maybe_unused]] static const Json *train_option(Json *slot,const char *value) {
    *slot=train_string(NULL,value);
    return slot;
}
static Json train_list(Json *items,int count) {
    for(int i=0;i<count;++i)items[i].next=i+1<count?&items[i+1]:NULL;
    return (Json){.kind=J_ARRAY,.first=count?items:NULL,.count=count};
}
static int train_lower(int c){return c>='A' && c<='Z'?c+32:c;}
static int train_contains(const char *s,const char *q) {
    for(;*s;++s) {
        int n=0;
        while(s[n] && train_lower(s[n])==train_lower(q[n]))++n;
        if(!q[n])return 1;
    }
    return 0;
}
static Json train_board(int stop,int north,double now) {
    static Json departures[2][TRAIN_COUNT], cells[2][TRAIN_COUNT][5];
    static char ids[2][TRAIN_COUNT][64];
    static const char *const service[]={"Local","Limited","Express"};
    static const int period[]={30,150,270};
    Json *items=departures[north];
    int count=0;
    if(stop==(north?0:TRAIN_STOPS-1))return train_list(items,0);
    for(int k=0;k<3;++k) {
        int mins=300+k*7;
        for(int j=0;mins<23*60;mins+=period[k],++j) {
            int seconds=mins*60+(north?-1:1)*corridor[stop].offset*(60-12*k);
            double at=1787875200000.+seconds*1000.;
            if(seconds<0 || seconds>=86400 || at<now)continue;
            if(count==TRAIN_COUNT){overflow=1;return train_list(items,0);}
            int train=100+k*100+j*2+north;
            char *id=ids[north][count];
            int n=0;
            const char *part=corridor[stop].id;
            while(*part)id[n++]=*part++;
            part=north?"-north-":"-south-";
            while(*part)id[n++]=*part++;
            integer_text(id+n,train);
            Json *v=cells[north][count];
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
    return train_list(items,count);
}
static void train_render(const char *id,const char *query,double now) {
    static Json stops[TRAIN_STOPS], fields[TRAIN_STOPS][4], matches[TRAIN_STOPS], closest[TRAIN_STOPS];
    int found=0,selected=0;
    for(int i=0;i<TRAIN_STOPS;++i) {
        Json *v=fields[i];
        v[0]=train_string("id",corridor[i].id);
        v[1]=train_string("name",corridor[i].name);
        v[2]=train_num("zone",corridor[i].zone);
        v[3]=train_num("distance",corridor[i].metres);
        stops[i]=provider_object(v,4);
        if(equal(id,corridor[i].id))selected=i;
        if(train_contains(corridor[i].name,query))matches[found++]=stops[i];
        int j=i;
        while(j && json_num(json_member(&closest[j-1],"distance"))>corridor[i].metres) {
            closest[j]=closest[j-1];
            --j;
        }
        closest[j]=stops[i];
    }
    train_stations=train_list(stops,TRAIN_STOPS);
    train_station=stops+selected;
    train_nearby=train_list(closest,3);
    train_matches=train_list(matches,found);
    train_north=train_board(selected,1,now);
    train_south=train_board(selected,0,now);
    train_progress=-1;
    if(train_north.count) {
        double wait=json_num(json_member(train_north.first,"at"))-now;
        train_progress=wait>1200000?0:1-wait/1200000;
    }
}
static void train_activity(ActivityStore *store,Result *result,int reply,int op,const char *key,const Json *obj) {
    int alert=json_member(obj,"title")!=NULL;
    activity_request(store,result,reply,op,key,
        json_text(json_member(obj,alert?"title":"station")),
        json_text(json_member(obj,alert?"message":"status")),
        json_text(json_member(obj,"headsign")),json_num(json_member(obj,alert?"updatedAt":"at")),-1,"");
}
#endif
