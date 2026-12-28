// The terminal example has a deterministic log, so it only needs a line
// counter and the current scroll position. Format the visible rows on demand.
#ifdef EX_TERMINAL
enum { HISTORY_ROWS = 10000, MAX_PANES = 4 };
typedef struct {
    char name[CAP], title[CAP];
    int node, mode, count, frame, shown, longest;
    unsigned newest, gaps[1001];
    double top, size, start, last;
} Terminal;
static Terminal panes[MAX_PANES];
static bool terminal_tag(int i) {
    return ex_visible(i) && equal(property(i,"surface"),"terminal");
}
static Terminal *terminal_at(int i) {
    if (!terminal_tag(i)) return NULL;
    for (int j=0; j<MAX_PANES; ++j)
        if (*panes[j].name && equal(panes[j].name,property(i,"name"))) return &panes[j];
    return NULL;
}
static Terminal *mount_terminal(int i, double ms) {
    Terminal *pane = terminal_at(i);
    if (pane) return pane;
    for (int j=0; j<MAX_PANES; ++j) {
        Terminal *v=&panes[j];
        bool mounted=false;
        if (*v->name) {
            for (int k=0; k<ex_count(); ++k) {
                if (terminal_tag(k) && equal(property(k,"name"),v->name)) {
                    mounted=true;
                    break;
                }
            }
        }
        if (mounted) continue;
        *v=(Terminal){.node=-1,.mode=-1,.size=13,.top=-1,.last=ms,.start=ms};
        copy_text(v->name,property(i,"name"));
        return v;
    }
    return NULL;
}
static void measure_frame(Terminal *v, double ms) {
    if (v->frame) {
        double elapsed=ms-v->last;
        int gap=elapsed>2147483647. ? 2147483647 : (int)elapsed;
        ++v->gaps[gap>1000?1000:gap];
        if (gap>v->longest) v->longest=gap;
    }
    v->last=ms;
    ++v->frame;
    if (ms-v->start<60000) return;
    unsigned n=0;
    int median=0;
    for (; median<1000; ++median) {
        n+=v->gaps[median];
        if (n>(unsigned)(v->frame-1)/2) break;
    }
    double expected=(ms-v->start)/(median?median:1);
    int missed=expected>2147483646.? 2147483647 : (int)(expected+.5)+1-v->frame;
    char a[32], b[32], c[32];
    int at=append_text(v->title,CAP,0,integer_text(a,v->frame));
    at=append_text(v->title,CAP,at," frames, ");
    at=append_text(v->title,CAP,at,integer_text(b,missed>0?missed:0));
    at=append_text(v->title,CAP,at," missed, longest gap ");
    at=append_text(v->title,CAP,at,integer_text(c,v->longest));
    append_text(v->title,CAP,at," ms");
    v->mode=3;
    v->frame=0;
}
static int terminal_header(int i) {
    for (int j=i-1; j>=0; --j)
        if (ex_visible(j) && ex_kind(j)==EX_TEXT) return j;
    return -1;
}
int ex_terminal_tick(int i, double ms) {
    if (!terminal_tag(i) || !(ms>=0 && ms<9007199254740991.)) return 0;
    Terminal *v=mount_terminal(i,ms);
    int header=terminal_header(i);
    const char *failure="Only four terminals can run at once.";
    if (!v) return !equal(ex_text(header),failure) && ex_event(i,EX_IMAGE_ERROR,failure);
    if (v->node!=i || equal(ex_text(header),failure)) {
        v->node=i;
        ex_event(i,EX_IMAGE_ERROR,"");
    }
    const char *work=property(i,"work");
    int mode=equal(work,"lines") ? 1 : equal(work,"measure") ? 2 : 0;
    if (mode!=v->mode && !(v->mode==3 && mode==2)) {
        v->mode=mode;
        v->start=v->last=ms;
        v->frame=v->longest=0;
        for (int j=0;j<=1000;++j) v->gaps[j]=0;
    }
    if (ms<v->last) return 0;
    if (v->mode==2) measure_frame(v,ms);
    if (v->mode==1 && ms-v->last>=100) {
        double added=(ms-v->last)/100;
        int steps=added>2147483647. ? 2147483647 : (int)added;
        int before=v->count;
        if (!before) { v->count=HISTORY_ROWS; --steps; }
        if (steps>2147483647-v->count) steps=2147483647-v->count;
        v->count+=steps;
        v->last+=(steps+(before==0))*100.;
        if (before/100!=v->count/100) {
            char digits[32];
            int at=append_text(v->title,CAP,0,v->name);
            at=append_text(v->title,CAP,at,": ");
            at=append_text(v->title,CAP,at,integer_text(digits,v->count/100*100));
            append_text(v->title,CAP,at," lines");
        }
    }
    if (v->newest!=model.newest) {
        v->newest=model.newest;
        v->top=-1;
    }
    return !equal(ex_text(header),v->title) && ex_message(i,v->title);
}
static int two_digits(char *s, int n) {
    s[0]='0'+n/10;
    s[1]='0'+n%10;
    return 2;
}
static const char *terminal_line(int n) {
    static char text[96];
    static const char *requests[]={"GET /","GET /feed?page=2","POST /messages","GET /images/café.png","PUT /profile"};
    unsigned long long mixed=((unsigned long long)n*2654435761u)>>7;
    int seconds=n/10;
    char *p=text;
    p+=two_digits(p,seconds/3600%24); *p++=':';
    p+=two_digits(p,seconds/60%60); *p++=':';
    p+=two_digits(p,seconds%60);
    *p++=' '; *p++=mixed%23?'2':'5'; *p++='0'; *p++='0'; *p++=' ';
    int width=0;
    for (const char *s=requests[mixed%5]; *s; ++s) {
        *p++=*s;
        if (((unsigned char)*s&0xc0)!=0x80) ++width;
    }
    while (width++<23) *p++=' ';
    int took=3+mixed%180;
    *p++=' ';
    *p++=took>=100?'1':' ';
    *p++=took>=10?'0'+took/10%10:' ';
    *p++='0'+took%10;
    *p++=' '; *p++='m'; *p++='s'; *p++=' '; *p++=' '; *p++='#';
    integer_text(p,n);
    return text;
}
static double terminal_top(const Terminal *v, int shown) {
    int end=v->count>shown ? v->count-shown : 0;
    int first=v->count>HISTORY_ROWS ? v->count-HISTORY_ROWS : 0;
    return v->top<0 || v->top>end ? end : v->top<first ? first : v->top;
}
double ex_terminal_offset(int i, int shown) {
    Terminal *v=terminal_at(i);
    if (!v || v->frame || shown<1 || shown>HISTORY_ROWS) return 0;
    double top=terminal_top(v,shown);
    return top-(int)top;
}
const char *ex_terminal_row(int i, int row, int shown) {
    Terminal *v=terminal_at(i);
    if (!v || row<0 || shown<1 || shown>HISTORY_ROWS || row>shown+1) return "";
    if (v->frame) {
        static char line[201];
        if (row>=60) return "";
        for (int x=0;x<200;++x) line[x]=33+((row*31+x*7+v->frame)%94);
        return line;
    }
    v->shown=shown;
    int top=(int)terminal_top(v,shown);
    return row<v->count-top ? terminal_line(top+row) : "";
}
int ex_terminal_frame(int i) {
    Terminal *v=terminal_at(i);
    return v?v->frame:-1;
}
double ex_terminal_size(int i) {
    Terminal *v=terminal_at(i);
    return v?v->size:13;
}
void ex_terminal_zoom(int i,double factor) {
    Terminal *v=terminal_at(i);
    if (!v || !(factor>0)) return;
    double size=v->size*factor;
    v->size=size<6?6:size>40?40:size;
}
void ex_terminal_scroll(int i,double lines) {
    Terminal *v=terminal_at(i);
    if (!v || !v->shown || v->frame || !(lines>=-1e9 && lines<=1e9)) return;
    int end=v->count>v->shown ? v->count-v->shown : 0;
    int first=v->count>HISTORY_ROWS ? v->count-HISTORY_ROWS : 0;
    double top=terminal_top(v,v->shown)+lines;
    v->top=top>=end?-1:top<first?first:top;
}
#else
int ex_terminal_tick(int i,double ms) { (void)i; (void)ms; return 0; }
int ex_terminal_frame(int i) { (void)i; return -1; }
double ex_terminal_size(int i) { (void)i; return 13; }
void ex_terminal_zoom(int i,double factor) { (void)i; (void)factor; }
void ex_terminal_scroll(int i,double lines) { (void)i; (void)lines; }
double ex_terminal_offset(int i,int shown) { (void)i; (void)shown; return 0; }
const char *ex_terminal_row(int i,int row,int shown) { (void)i; (void)row; (void)shown; return ""; }
#endif
