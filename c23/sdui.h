// The showcase embeds the demo server's public widget frames. The local
// session owns the revision and recomputes the two text slots on demand.
#ifdef EX_SDUI
#include "sdui-data.h"
static const char *demo_section;
// The demo server increments one global counter but publishes each
// stream update only in the channel on which the action was sent.
typedef struct { int version, clicks, fallback; } DemoChannel;
static DemoChannel demo_channels[3];
static DemoChannel *demo_channel(void) {
    return &demo_channels[equal(demo_section,"finance") ? 1 : equal(demo_section,"study") ? 2 : 0];
}
static struct {
    int version, clicks, fallback, question, score, reported;
#ifdef EX_SDUI_FEED
    DemoChannel *mounted;
    int mount_revision;
#endif
    double loan, apr, years;
    char summary[160], status[160], quiz[100], log[152];
    unsigned char frame[4096];
    int size;
} demo;
static void demo_init(void) {
    demo_section="overview";
    for (int i=0;i<3;i++) demo_channels[i]=(DemoChannel){.version=1};
#ifdef EX_SDUI_FEED
    demo.mounted=NULL;
    demo.version=demo.mount_revision=0;
#else
    demo.version=1;
#endif
    demo.clicks=demo.fallback=demo.question=demo.score=demo.reported=0;
    demo.loan=400000;
    demo.apr=6.5;
    demo.years=30;
}
static const char *demo_name(void) {
    return equal(demo_section,"finance")?"finance":equal(demo_section,"study")?"study":"overview";
}
static const char *demo_join(char *out,int capacity,const char **parts) {
    int n=0;
    for (int j=0;parts[j];++j) n=append_text(out,capacity,n,parts[j]);
    out[n]=0;
    return out;
}
static const char *demo_content(int i,int version,int actions) {
    char rev[14], clicks[14], position[14], score[14];
    integer_text(rev,version);
    integer_text(clicks,actions);
    integer_text(position,demo.question+1);
    integer_text(score,demo.score);
    const char *section=demo_name();
    switch(i) {
        case 0:
            if (equal(section,"finance"))return "Finance Feed — Server-driven amortization & scenario stream";
            if (equal(section,"study"))return "Study Feed — Adaptive flashcard & formula coaching stream";
            return "Overview Feed — Live FirstParty X3RS screen from Rust server";
        case 1:
            return demo_join(demo.summary,sizeof demo.summary,(const char *[]){
                "Section: ",section," | Server revision: v",rev," | Server action clicks: ",clicks,NULL});
        case 2:
            return demo_join(demo.status,sizeof demo.status,(const char *[]){
                "Server slot updated -> rev v",rev," (",section,", clicks=",clicks,")",NULL});
        case 3: return demo.fallback?"Hide Unknown Component":"Test Unknown Component Fallback";
        case 4: return demo.fallback?
            "Fallback: FutureChartV9 is unknown on this binary and degraded safely to primitive text.":"";
        case 5: case 6: case 7: return demo.question>=3?"":quiz_rows[demo.question][i-5];
        case 8:
            if(demo.question>=3)
                return demo_join(demo.quiz,sizeof demo.quiz,(const char *[]){"Quiz complete! Final score: ",score,"/3",NULL});
            return demo_join(demo.quiz,sizeof demo.quiz,(const char *[]){
                "Question ",position," of 3 | Score: ",score,NULL});
        case 9:
            if(!demo.reported)return "WidgetEvent channel idle (gesture-gated, <= 4 KiB).";
            return demo_join(demo.log,sizeof demo.log,(const char *[]){
                "Received gesture-gated WidgetEvent: action=submit_quiz_score payload={\"score\":",score,"}",NULL});
        default: return "";
    }
}
// Fixed upper bound of 360 monthly instalments. Avoid libm in the
// freestanding Wasm build.
static double demo_payment(void) {
    double r=demo.apr/1200,compound=1;
    for(int j=0;j<(int)demo.years*12;++j) compound*=1+r;
    return demo.loan*r*compound/(compound-1);
}
#endif
const char *ex_demo_text(int i) {
#ifdef EX_SDUI
    return demo_content(i,demo.version,demo.clicks);
#else
    (void)i;
    return "";
#endif
}
double ex_demo_value(int i) {
#ifdef EX_SDUI
    switch(i) {
        case 0:return demo.loan;
        case 1:return demo.apr;
        case 2:return demo.years;
        case 3:return demo_payment();
        case 4:return demo_payment()*demo.years*12-demo.loan;
        case 5:return demo.question;
        case 6:return demo.score;
        case 7:return demo.version;
        case 8:return demo.clicks;
#ifdef EX_SDUI_FEED
        case 9:return demo.mount_revision;
#endif
    }
#else
    (void)i;
#endif
    return 0;
}
int ex_demo_slider(int i,double value) {
#ifdef EX_SDUI
    static const double min[]={50000,3,10}, max[]={1000000,10,30}, step[]={10000,.25,5};
    if (i<0 || i>2 || !(value>=min[i] && value<=max[i])) return 0;
    int n=(int)((value-min[i])/step[i]+.5);
    value=min[i]+step[i]*n;
    if (!i)demo.loan=value;
    else if (i==1)demo.apr=value;
    else demo.years=value;
    return 1;
#else
    (void)i;(void)value;
    return 0;
#endif
}
int ex_demo_action(int kind) {
#ifdef EX_SDUI
    if (kind>=1 && kind<=3) {
        if (demo.version==2147483647) return 0;
        ++demo.version;
        if (kind==1)++demo.clicks;
        DemoChannel *channel=demo_channel();
        channel->version=demo.version;
        channel->clicks=demo.clicks;
        if (kind==3) channel->fallback=demo.fallback=!demo.fallback;
        return 1;
    }
    if (kind==4 || kind==5) {
        if (demo.question>=3) return 0;
        if (quiz_rows[demo.question][3][0]==(kind==4?'a':'b')) ++demo.score;
        ++demo.question;
        return 1;
    }
    if (demo.question==3 && kind==6) {
        demo.question=demo.score=demo.reported=0;
        return 1;
    }
    if (demo.question==3 && kind==7) {demo.reported=1;return 1;}
#else
    (void)kind;
#endif
    return 0;
}

#ifdef EX_SDUI
#ifdef EX_SDUI_FEED
// host/linux/src/samples/frames.rs runs one private feed. A new section
// or remount loads another revision. Repainting the same route does not.
static void demo_load(const char *section) {
    if (!section) { demo.mounted=NULL; return; }
    demo_section=section;
    demo_section=demo_name(); // A navigation buffer may be reused on the next render.
    DemoChannel *channel=demo_channel();
    if (channel==demo.mounted || !ex_demo_action(2)) return;
    channel->fallback=demo.fallback;
    demo.mounted=channel;
    demo.mount_revision=demo.version;
}
#endif

// The X3RS skeleton is constant for each section and fallback choice.
// Only mutate its little-endian version and length-prefixed text slots.
static bool demo_starts(const unsigned char *p,int n,const char *s) {
    int j=0;
    for (;s[j];++j) if(j>=n || (unsigned char)s[j]!=p[j])return false;
    return true;
}
static void demo_build(void) {
    const char *name=demo_name();
    const DemoChannel *channel=demo_channel();
    int n;
    const unsigned char *src;
#define TEMPLATE(section) do { \
    src=channel->fallback?demo_##section##_true:demo_##section##_false; \
    n=(int)(channel->fallback?sizeof demo_##section##_true:sizeof demo_##section##_false)-1; \
} while (0)
    if (equal(name,"finance")) TEMPLATE(finance);
    else if (equal(name,"study")) TEMPLATE(study);
    else TEMPLATE(overview);
#undef TEMPLATE
    int out=0,seen=0;
    demo.size=0;
    for(int j=0;j<n;) {
        if(out>=(int)sizeof demo.frame)return;
        if (j>=14 && j<18) {
            demo.frame[out++]=(unsigned char)((unsigned)channel->version>>(8*(j-14)));
            ++j;
            continue;
        }
        if (j+2<n && seen<2 && demo_starts(src+j+2,n-j-2,seen?"Server slot updated -> ":"Section: ")) {
            int old=src[j]+256*src[j+1];
            const char *replacement=demo_content(++seen,channel->version,channel->clicks);
            int length=0;
            while (replacement[length])++length;
            if (j+old+2>n || out+length+2>(int)sizeof demo.frame)return;
            demo.frame[out++]=(unsigned char)length;
            demo.frame[out++]=(unsigned char)(length>>8);
            for(int k=0;k<length;++k)demo.frame[out++]=(unsigned char)replacement[k];
            j+=old+2;
        } else demo.frame[out++]=src[j++];
    }
    if (seen==2)demo.size=out;
}
static const struct {const unsigned char *bytes;int len;} demo_data[]={
    {demo_mortgage,sizeof demo_mortgage-1},{demo_quiz,sizeof demo_quiz-1},
    {demo_diagram,sizeof demo_diagram-1},{demo_pendulum,sizeof demo_pendulum-1},
    {demo_digest,sizeof demo_digest-1}
};
#endif
const unsigned char *ex_demo_data(int i) {
#ifdef EX_SDUI
    if(!i) {demo_build();return demo.frame;}
    if(i>0 && i<=5)return demo_data[i-1].bytes;
#else
    (void)i;
#endif
    return NULL;
}
int ex_demo_size(int i) {
#ifdef EX_SDUI
    if(!i) {demo_build();return demo.size;}
    if(i>0 && i<=5)return demo_data[i-1].len;
#else
    (void)i;
#endif
    return 0;
}
