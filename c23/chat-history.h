// Local document binding for the Chat history app. Keep parsed field chains
// alive across renders and borrow binary strings without copying them into List.
#ifdef EX_CHAT_HISTORY
enum { CHAT_MESSAGES=4096 };
typedef struct { Json root, rows[CHAT_MESSAGES]; } MessageSelection;
static DeviceEvent shortcut_event;
static Json document_input, parsed_history;
static int document_valid, document_revision;
static const Json *select_messages(MessageSelection *selection, const Json *list, Numbers numbers) {
    int n=0;
    for (int i=0;i<numbers.count;++i) {
        const Json *value=json_at(list,(int)numbers.items[i]-1);
        if (!value) continue;
        Json *row=&selection->rows[n];
        *row=*value;
        if (n++) row[-1].next=row;
        row->next=NULL;
    }
    selection->root=(Json){.kind=J_ARRAY,.first=n?selection->rows:NULL,.count=n};
    return &selection->root;
}
static bool has_number(Numbers numbers, double value) {
    for (int i=0;i<numbers.count;++i) if(numbers.items[i]==value)return true;
    return false;
}
static Numbers sort_numbers(Numbers values) {
    for (int j=1;j<values.count;++j) {
        int k=j;
        double v=values.items[j];
        while (k>0 && values.items[k-1]>v) {
            values.items[k]=values.items[k-1];
            --k;
        }
        values.items[k]=v;
    }
    return values;
}
#endif
#if defined(EX_SHEET) || defined(EX_FILES) || defined(EX_CHAT_HISTORY)
[[maybe_unused]] static const Json *word_at(Json *dst,const Words *w,int i) {
    if (i<0) i+=w->count;
    if (i<0 || i>=w->count) return NULL;
    *dst=(Json){.kind=J_STRING,.text=w->word[i]};
    return dst;
}
static const Json *list_at(Json *dst,const List *l,int i) {
    if (l->source) return json_at(l->source,i);
    if (i<0) i+=l->count;
    if (i<0 || i>=l->count) return NULL;
    *dst=(Json){.kind=J_STRING,.text=l->item[i]};
    return dst;
}
[[maybe_unused]] static const Words *words_from_list(Words *w,const List *l) {
    w->count=l->count;
    for (int i=0;i<l->count;++i) w->word[i]=l->item[i];
    return words_done(w);
}
[[maybe_unused]] static const Words *slice_words(Words *w,const Words *xs,int start,int end) {
    w->count=0;
    int limit=offset(end,xs->count);
    for(int i=offset(start,xs->count);i<limit;++i) w->word[w->count++]=xs->word[i];
    return words_done(w);
}
static const char *join_words(char *out,const Words *w,const char *sep) {
    int n=0;
    for (int i=0;i<w->count;++i) {
        if(i)n=append_text(out,CAP,n,sep);
        n=append_text(out,CAP,n,w->word[i]);
        if(overflow)break;
    }
    out[n]=0;
    return out;
}
static const char *row_word(const Json *indices,int row) {
    if (!indices || row<0 || row>=indices->count) return "";
    const Words *words=(const Words *)((const char *)indices - offsetof(Words,indices));
    return words->word[row];
}
#endif
#if defined(EX_CHAT_HISTORY) || defined(EX_PLAYER)
static int text_index(const char *s,const char *needle) {
    int before=0;
    while(*s) {
        int k=0;
        while (needle[k] && needle[k]==s[k]) ++k;
        if (!needle[k]) return before;
        unsigned c=(unsigned char)*s++;
        if ((c&192)!=128) before+=1+(c>=240);
    }
    return *needle?-1:before;
}
#endif
#ifdef EX_CHAT_HISTORY
static const Json *document_history(const char *text) {
    (void)text;
    return &parsed_history;
}
static const Json *document_picture(const char *data);
static void parse_conversation(const char *data,int length);
#endif
#ifdef EX_CHAT_HISTORY
static void make_preview(char *dst,const char *s) {
    int n=0, used=0, space=0;
    while (*s && used<96) {
        const char *start=s;
        unsigned c=(unsigned char)*s++;
        if (c>=192) {
            c &= c<224?31:c<240?15:7;
            while ((*s&192)==128) c=c*64+(*s++&63);
        }
        if (whitespace(c)) {space=n>0;continue;}
        if (space) {dst[n++]=' ';space=0;++used;}
        used+=1+(c>65535);
        if (used>96) break;
        while (start<s) dst[n++]=*start++;
    }
    dst[n]=0;
}
static const char *message_error(int number,const char *message) {
    static char out[160];
    char digits[16];
    int n=append_text(out,sizeof out,0,"Message ");
    n=append_text(out,sizeof out,n,integer_text(digits,number));
    n=append_text(out,sizeof out,n,message);
    out[n]=0;return out;
}
static bool truthy(const Json *v) {
    if(!v)return false;
    if(v->kind==J_STRING)return *v->text;
    if(v->kind==J_NUMBER || v->kind==J_BOOL)return v->number!=0;
    return true;
}
static int base64_value(unsigned char c) {
    if (c>='A' && c<='Z')return c-'A';
    if (c>='a' && c<='z')return c-'a'+26;
    if (c>='0' && c<='9')return c-'0'+52;
    return c=='+'?62:c=='/'?63:-1;
}
// Same schema and diagnostics as apps/chat/app.ts. No user code is run.
static const char *read_messages(const Json *root,Json *messages) {
    static Json fields[CHAT_MESSAGES][6], rows[CHAT_MESSAGES];
    static char previews[CHAT_MESSAGES][289];
    if (!root) return "This file is not valid JSON.";
    const Json *items=json_member(root,"messages");
    if (!items || items->kind!=J_ARRAY || !items->count)
        return "Choose a JSON conversation with a nonempty messages array.";
    if (items->count>CHAT_MESSAGES) return "Open up to 4,096 messages at a time.";
    int n=0;
    for (const Json *m=items->first;m;m=m->next,++n) {
        const Json *v=json_member(m,"content"), *pictures=json_member(m,"images");
        if (!v || v->kind!=J_STRING || truthy(json_member(m,"tool_calls")) || truthy(json_member(m,"thinking")))
            return message_error(n+1," needs plain text without tools or reasoning.");
        if (pictures && (pictures->kind!=J_ARRAY || pictures->count>8))
            return message_error(n+1," can have up to eight images.");
        for (const Json *pic=pictures?pictures->first:NULL;pic;pic=pic->next) {
            const char *data=json_text(pic);
            int k=0;
            while (data[k] && (data[k]=='=' || base64_value(data[k])>=0)) ++k;
            if (!k || data[k] || k%4) return message_error(n+1," needs base64 image data.");
        }
        const char *role=json_text(json_member(m,"role"));
        const char *author=equal(role,"user")?"You":equal(role,"assistant")?"Assistant":
                           equal(role,"system")?"System":NULL;
        if (!author) return message_error(n+1," has an unsupported role.");
        const char *body=json_text(v);
        if (units(body)>16384)
            return message_error(n+1," must fit in 16,384 UTF-16 units and contain no null characters.");
        int bytes=0;
        while (body[bytes]) ++bytes;
        make_preview(previews[n],body);
        Json *f=fields[n];
        f[0]=(Json){.key="number",.kind=J_NUMBER,.number=n+1};
        f[1]=(Json){.key="author",.kind=J_STRING,.text=author};
        f[2]=(Json){.key="body",.kind=J_STRING,.text=body};
        f[3]=(Json){.key="bytes",.kind=J_NUMBER,.number=bytes};
        f[4]=(Json){.key="preview",.kind=J_STRING,.text=previews[n]};
        f[5]=pictures?nested_object("images",pictures):(Json){.key="images",.kind=J_ARRAY};
        rows[n]=provider_object(f,6);
        if(n)rows[n-1].next=&rows[n];
    }
    messages->count=n; messages->first=rows;
    return "";
}
static void parse_conversation(const char *data,int length) {
    static Document file;
    static Json fields[2];
    if (length>=3 && (unsigned char)data[0]==239 && (unsigned char)data[1]==187 &&
        (unsigned char)data[2]==191) { data+=3; length-=3; }
    fields[0]=(Json){.key="messages",.kind=J_ARRAY};
    const char *error=read_messages(json_read(&file,data,length),fields);
    fields[1]=(Json){.key="error",.kind=J_STRING,.text=error};
    parsed_history=provider_object(fields,2);
}
static unsigned big16(const unsigned char *s) { return (unsigned)s[0]*256+s[1]; }
static unsigned little24(const unsigned char *s) {return s[0]+256u*s[1]+65536u*s[2];}
// Only raster formats. The host decoder receives an inline URI, never a
// filesystem path or a user-supplied URL.
static const Json *document_picture(const char *data) {
    static char uri[JSON_BYTES+32];
    static unsigned char bytes[JSON_BYTES];
    static Json fields[3], picture;
    int n=0,k=0,pad=0,bits=0;
    unsigned value=0;
    for (;data[k];++k) {
        if (k>=JSON_BYTES-1) return NULL;
        if (data[k]=='=') {if (++pad>2) return NULL;continue;}
        int digit=base64_value(data[k]);
        if (pad || digit<0) return NULL;
        value=(value<<6)|(unsigned)digit;
        bits+=6;
        if(bits>=8) {bits-=8;bytes[n++]=(unsigned char)(value>>bits);}
    }
    if (k%4 || bits!=pad*2 || (value&((1u<<bits)-1))) return NULL;
    unsigned w=0,h=0;
    const char *prefix;
    const unsigned char *b=bytes;
    if(n>=33 && big16(b)==0x8950 && big16(b+2)==0x4e47 && big16(b+4)==0x0d0a &&
       big16(b+6)==0x1a0a && big16(b+12)==0x4948 && big16(b+14)==0x4452) {
        w=(big16(b+16)<<16)+big16(b+18);h=(big16(b+20)<<16)+big16(b+22);
        prefix="data:image/png;base64,";
    } else if(n>=12 && big16(b)==0xffd8) {
        int j=2;
        while(j+4<n && b[j]==255) {
            int marker=b[j+1];
            if(marker==255) {++j;continue;}
            int size=(int)big16(b+j+2);
            if (size<2 || size>n-j-2) return NULL;
            if (marker>=0xc0 && marker<=0xc3 && size>=8) {
                h=big16(b+j+5); w=big16(b+j+7); break;
            }
            j+=size+2;
        }
        prefix="data:image/jpeg;base64,";
    } else if(n>=30 && big16(b)==0x5249 && big16(b+2)==0x4646 && big16(b+8)==0x5745 &&
              big16(b+10)==0x4250 && big16(b+12)==0x5650 && b[14]=='8') {
        if (b[15]=='X' && !(b[20]&2)) {
            w=1+little24(b+24); h=1+little24(b+27);
        } else if (b[15]=='L' && b[20]==47) {
            w=1+(little24(b+21)&16383);h=1+((little24(b+22)>>6)&16383);
        } else if (b[15]==' ' && b[23]==157 && big16(b+24)==0x012a) {
            w=b[26]+((b[27]&63)<<8);h=b[28]+((b[29]&63)<<8);
        }
        prefix="data:image/webp;base64,";
    } else return NULL;
    if (!w || !h || w>4000000u/h) return NULL;
    int j=append_text(uri,sizeof uri,0,prefix);
    j=append_text(uri,sizeof uri,j,data);
    uri[j]=0;
    fields[0]=(Json){.key="source",.kind=J_STRING,.text=uri};
    fields[1]=(Json){.key="width",.kind=J_NUMBER,.number=w};
    fields[2]=(Json){.key="height",.kind=J_NUMBER,.number=h};
    picture=provider_object(fields,3);
    return &picture;
}
#endif
