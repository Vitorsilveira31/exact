// Inspect a worker as data only. The Web checks below recognize two
// top-level initializers forbidden by web/src/app_data_esm.rs. This
// scanner is deliberately not a TypeScript parser or a purity proof.
typedef struct { const char *start, *end; } TsToken;

static bool ts_is(TsToken t, const char *word) {
    return (size_t)(t.end-t.start)==strlen(word) && !memcmp(t.start,word,strlen(word));
}
static bool ts_identifier(char c) {
    return alpha(c) || c=='$' || (unsigned char)c>=128;
}
static bool ts_operand_after(TsToken t) {
    char c=*t.start;
    if (ts_identifier(c))
        return ts_is(t,"return") || ts_is(t,"throw") || ts_is(t,"case") ||
               ts_is(t,"yield") || ts_is(t,"await") || ts_is(t,"typeof");
    return strchr("=,:;!?~^%*/&|+-<>",c)!=NULL;
}
static const char *ts_space(const char *s) {
    for (;;) {
        while (isspace((unsigned char)*s)) ++s;
        if (*s!='/' || (s[1]!='/' && s[1]!='*')) return s;
        if (s[1]=='/') s+=strcspn(s,"\n\r");
        else {
            s=strstr(s+2,"*/");
            if (!s) return NULL;
            s+=2;
        }
    }
}

// Balanced groups are opaque tokens. Delimiters inside a comment,
// string, regular expression or nested template do not close a scope.
static const char *ts_end(const char *s, bool operand, int depth) {
    if (depth>=MAX_DEPTH) return NULL;
    char c=*s++;
    // Escaped identifier spellings require a Unicode identifier parser.
    // Do not mistake just their prefix for an exported or referenced name.
    if (c=='\\') return NULL;
    if (c=='(' || c=='[' || c=='{') {
        char close=c=='(' ? ')' : c=='[' ? ']' : '}';
        bool next_operand=true;
        for (;;) {
            s=ts_space(s);
            if (!s || !*s) return NULL;
            if (*s==close) return s+1;
            if (strchr(")]}",*s)) return NULL;
            const char *end=ts_end(s,next_operand,depth+1);
            if (!end) return NULL;
            next_operand=ts_operand_after((TsToken){s,end});
            s=end;
        }
    }
    if (c=='"' || c==39 || c==96 || (c=='/' && operand)) {
        bool set=false;
        while (*s) {
            if (*s=='\\' && s[1]) { s+=2; continue; }
            if (c==96 && *s=='$' && s[1]=='{') {
                s=ts_end(s+1,true,depth+1);
                if (!s) return NULL;
                continue;
            }
            if (*s==c && !set) {
                ++s;
                if (c=='/') while (alpha(*s)) ++s;
                return s;
            }
            if (c=='/') {
                if (*s=='\n' || *s=='\r') return NULL;
                if (*s=='[') set=true;
                if (*s==']') set=false;
            }
            ++s;
        }
        return NULL;
    }
    if (ts_identifier(c) || digit(c)) {
        while (ts_identifier(*s) || digit(*s)) ++s;
    } else if (c=='=' && (*s=='>' || *s=='=')) ++s;
    return s;
}

// Stop on uncertain input instead of attributing a local declaration
// to the module. The trailing empty token provides one-token lookahead.
static TsToken *ts_tokens(const char *s, int *count) {
    int capacity=128;
    TsToken *words=malloc((size_t)capacity*sizeof *words);
    if (!words) fail("cannot allocate worker tokens");
    if (!strncmp(s,"\xef\xbb\xbf",3)) s+=3;
    bool operand=true;
    *count=0;
    while ((s=ts_space(s)) && *s) {
        if (strchr(")]}",*s)) break;
        const char *end=ts_end(s,operand,0);
        if (!end) break;
        if (*count+1==capacity) {
            if (capacity>INT_MAX/2) fail("too many worker tokens");
            capacity*=2;
            words=realloc(words,(size_t)capacity*sizeof *words);
            if (!words) fail("cannot allocate worker tokens");
        }
        words[*count]=(TsToken){s,end};
        operand=ts_operand_after(words[*count]);
        ++*count;
        s=end;
    }
    if (s && !*s) {
        words[*count]=(TsToken){s,s};
        return words;
    }
    free(words);
    return NULL;
}

static bool ts_boundary(const TsToken *t) {
    if (!*t->start || ts_is(*t,";") || ts_is(*t,",")) return true;
    if (!ts_is(*t,"const") && !ts_is(*t,"export") && !ts_is(*t,"import") &&
        !ts_is(*t,"type") && !ts_is(*t,"interface") && !ts_is(*t,"function") &&
        !ts_is(*t,"class") && !ts_is(*t,"let") && !ts_is(*t,"var")) return false;
    for (const char *s=t[-1].end; s<t->start; ++s) if (*s=='\n' || *s=='\r') return true;
    return false;
}

static bool ts_prior_const(TsToken value, const TsToken *known, int count) {
    if (ts_is(value,"true") || ts_is(value,"false") || ts_is(value,"null") ||
        ts_is(value,"undefined")) return true;
    size_t n=(size_t)(value.end-value.start);
    for (int i=0; i<count; ++i)
        if ((size_t)(known[i].end-known[i].start)==n && !memcmp(value.start,known[i].start,n))
            return true;
    return false;
}

static void ts_initializer(TsToken value,const TsToken *known,int count) {
    // Peel only single-expression parentheses, never the argument list
    // of an arrow or the condition and arms of a larger expression.
    while (*value.start=='(') {
        const char *s=ts_space(value.start+1);
        if (!s || *s==')') return;
        const char *end=ts_end(s,true,0);
        if (!end || ts_space(end)!=value.end-1) return;
        value=(TsToken){s,end};
    }
    if (*value.start=='[' || *value.start=='{')
        fail("web.static-required: top-level mutable collection/object is forbidden in app.ts");
    if (ts_identifier(*value.start) && !ts_prior_const(value,known,count))
        fail("web.static-required: a top-level const in app.ts reads '%.*s', which is not a const declared above it in this file",
             (int)(value.end-value.start),value.start);
}

// Return the first initializer token after a binding's optional type.
// A function type can contain => and generic defaults can contain =.
static int ts_initializer_start(const TsToken *t, int n, int name) {
    int i=name+1;
    if (i<n && ts_is(t[i],":")) {
        int angles=0;
        for (++i; i<n; ++i) {
            if (ts_is(t[i],"<")) ++angles;
            else if (angles && ts_is(t[i],">")) --angles;
            else if (!angles && (ts_is(t[i],"=") || ts_boundary(&t[i]))) break;
        }
    }
    return i<n && ts_is(t[i],"=") ? i+1 : n;
}

static void check_ts_worker(const char *source) {
    int n, count=0;
    TsToken *t=ts_tokens(source,&n);
    if (!t) return;
    TsToken *known=malloc((size_t)(n+1)*sizeof *known);
    if (!known) fail("cannot allocate worker declarations");
    for (int i=0; i<n; ++i) {
        if (!ts_is(t[i],"const") || (i && (ts_is(t[i-1],"as") || ts_is(t[i-1],"<")))) continue;
        bool exported=i && ts_is(t[i-1],"export");
        for (int name=i+1; name<n;) {
            int value=ts_initializer_start(t,n,name);
            if (value>=n) break;
            int end=value+1;
            while (end<n && !ts_boundary(&t[end])) ++end;
            // The grants object has a separate reader upstream.
            if (!(exported && ts_is(t[name],"grants")) &&
                (end==value+1 || ts_is(t[value+1],"as") || ts_is(t[value+1],"satisfies")))
                ts_initializer(t[value],known,count);
            if (ts_identifier(*t[name].start)) known[count++]=t[name];
            i=end-1;
            if (end==n || !ts_is(t[end],",")) break;
            name=end+1;
        }
    }
    free(known);
    free(t);
}

// A named value re-export can have a different local name. A wildcard,
// computed binding or syntax we cannot distinguish is not evidence of
// a missing export.
static bool ts_export_list(TsToken group,const char *id) {
    const char *s=group.start+1;
    while ((s=ts_space(s)) && s<group.end-1) {
        const char *end=ts_end(s,true,0);
        if (!end || !ts_identifier(*s)) return true;
        TsToken name={s,end};
        s=ts_space(end);
        if (!s) return true;
        if (ts_is(name,"type") && ts_identifier(*s) && strncmp(s,"as",2)) {
            while (s<group.end-1 && *s!=',') ++s;
        } else {
            if (!strncmp(s,"as",2) && !ts_identifier(s[2]) && !digit(s[2])) {
                s=ts_space(s+2);
                if (!s || !ts_identifier(*s)) return true;
                end=ts_end(s,true,0);
                if (!end) return true;
                name=(TsToken){s,end};
                s=ts_space(end);
            }
            if (!s || ts_is(name,id)) return true;
        }
        if (*s==',') ++s;
        else if (*s!='}') return true;
    }
    return !s;
}

[[maybe_unused]] static bool ts_worker_export(const char *source,const char *id) {
    int n;
    TsToken *t=ts_tokens(source,&n);
    if (!t) return true;
    bool found=false;
    for (int i=0; i<n && !found; ++i) {
        if (!ts_is(t[i],"export")) continue;
        int j=i+1;
        if (ts_is(t[j],"async") || ts_is(t[j],"declare")) ++j;
        if (*t[j].start=='{') found=ts_export_list(t[j],id);
        else if (ts_is(t[j],"*") || ts_is(t[j],"=")) found=true;
        else if (ts_is(t[j],"function") || ts_is(t[j],"class") || ts_is(t[j],"enum")) {
            if (ts_is(t[++j],"*")) ++j;
            found=ts_is(t[j],id);
        } else if (ts_is(t[j],"const") || ts_is(t[j],"let") || ts_is(t[j],"var")) {
            for (int name=j+1; name<n;) {
                if (!ts_identifier(*t[name].start) || ts_is(t[name],id)) { found=true; break; }
                int next=ts_initializer_start(t,n,name);
                while (next<n && !ts_boundary(&t[next])) ++next;
                if (next==n || !ts_is(t[next],",")) break;
                name=next+1;
            }
        } else if (!ts_is(t[j],"interface") && !ts_is(t[j],"type") && !ts_is(t[j],"default"))
            found=true;
    }
    free(t);
    return found;
}
