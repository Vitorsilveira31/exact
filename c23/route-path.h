// Compiler and runtime compare decoded segments. Keep captures in patterns
// and encode incoming values once so a substitution cannot add a separator.
static bool utf8_valid(const char *s, int n);
static bool route_path_key(char *out, const char *s, bool pattern) {
    static const char hex[]="0123456789ABCDEF";
    int at=0;
    while (*s=='/') {
        if (at>=CAP-1) return false;
        out[at++]='/';
        ++s;
        if (pattern && *s==':') {
            while (*s && *s!='/') {
                if (at>=CAP-1) return false;
                out[at++]=*s++;
            }
            continue;
        }
        char bytes[CAP];
        int n=0;
        while (*s && *s!='/' && *s!='?') {
            unsigned char c=*s++;
            if (c=='%') {
                int hi=nav_hex(*s++);
                if (hi<0) return false;
                int lo=nav_hex(*s++);
                if (lo<0) return false;
                c=hi*16+lo;
            }
            if (c=='/' || c=='\\' || n==CAP) return false;
            bytes[n++]=c;
        }
        if (!utf8_valid(bytes,n) || (n==1 && bytes[0]=='.') ||
            (n==2 && bytes[0]=='.' && bytes[1]=='.')) return false;
        for (int i=0;i<n;++i) {
            unsigned char c=bytes[i];
            if ((c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9') ||
                c=='-' || c=='.' || c=='_' || c=='~') {
                if (at>=CAP-1) return false;
                out[at++]=c;
            } else {
                if (at>=CAP-3) return false;
                out[at++]='%';
                out[at++]=hex[c>>4];
                out[at++]=hex[c&15];
            }
        }
    }
    while (*s) {
        if (at>=CAP-1) return false;
        out[at++]=*s++;
    }
    out[at]=0;
    return true;
}
