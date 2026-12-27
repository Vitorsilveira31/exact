// A bare carriage return inside a literal is data. Preserve that byte,
// but still allow CR-only source files and normalize CRLF lines.
static void split_lines(char *src, char *stop) {
    char quote=0;
    for (char *q=src;q<stop;++q) {
        if (*q=='\n' || (*q=='\r' && !quote)) {
            if (*q=='\r' && q[1]=='\n') *q=' ';
            else *q=0;
            quote=0;
        } else if (quote) {
            if (*q==quote) quote=0;
            else if (*q=='\\' && q+1<stop && q[1]!='\n') ++q;
        } else if (*q=='"' || *q==96) quote=*q;
        else if (*q=='/' && q[1]=='/') {
            while (q+1<stop && q[1]!='\r' && q[1]!='\n') ++q;
        }
    }
}
// Normalize the parenthesized spelling of built-in views to the attribute
// spelling. Keep nested expressions intact and preserve source line numbers.
static void view_arguments(char *src, size_t size) {
    static const char *const tags[]={"guide-list","guide-segments","guide-search","guide-query","link","item-entry","row","column","text","input","button","image",
        "h1","h2","h3","head","main","list","scroll","item-label","camera-box","badge-preview","svg","path","circle","camera-preview","view","textarea","rect","line","dialog","hr","box","progress","ellipse","polyline","polygon","section",NULL};
    char *stop=src+size;
    for(char *line_start=src;line_start<stop;) {
        char *start=line_start;
        while(start<stop && *start==' ')++start;
        char *q=start;
        while(q<stop && part(q))++q;
        bool match=false;
        for(int i=0;tags[i] && *q=='('; ++i)
            if((size_t)(q-start)==strlen(tags[i]) && !strncmp(start,tags[i],q-start))match=true;
        bool component=*start>='A' && *start<='Z' && *q=='(';
        if(match || component) {
            char *open=q;
            int depth=0,newlines=0;
            char quote=0;
            for(;q<stop;++q) {
                if(quote){
                    if(*q=='\\' && q+1<stop) ++q;
                    else if(*q==quote)quote=0;
                    continue;
                }
                if(*q=='"' || *q==96) {quote=*q;continue;}
                if(*q=='(' || *q=='[' || *q=='{')++depth;
                if(*q==')' || *q==']' || *q=='}') {
                    if(--depth==0)break;
                }
                if(!component && *q==',' && depth==1)*q=' ';
                if(*q=='\n'){++newlines;*q=' ';}
                if(*q=='\r')*q=' ';
            }
            if(q>=stop)fail("unterminated view arguments");
            if(!component)*open=*q=' ';
            if(newlines) {
                // Blank lines replace the line breaks consumed by the arguments.
                // Reserve their bytes by collapsing whitespace between attributes.
                char *dst=open;
                quote=0;
                for (char *at=open;at<=q;++at) {
                    if(quote) {
                        *dst++=*at;
                        if(*at=='\\' && at<q)*dst++=*++at;
                        else if(*at==quote)quote=0;
                        continue;
                    }
                    if(*at=='"' || *at==96) quote=*at;
                    if(*at==' ' && dst>open && dst[-1]==' ')continue;
                    *dst++=*at;
                }
                char *endline=q+1;
                while(endline<stop && *endline!='\n')++endline;
                size_t n=(size_t)(endline-(q+1));
                memmove(dst,q+1,n);
                dst+=n;
                while(dst<endline)*dst++=newlines-->0 ? '\n':' ';
                q=endline;
            }
        }
        while(q<stop && *q!='\n')++q;
        line_start=q<stop?q+1:stop;
    }
}
