// Linux local v1 (host/linux/api/src/local.rs). The URL is a key in a
// closed set of requests. No request may fall through to the network.
#ifndef _WIN32
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
// glibc exposes realpath under XSI, not _POSIX_C_SOURCE alone.
#if defined(__GLIBC__) && !defined(__USE_XOPEN_EXTENDED)
extern char *realpath(const char *,char *);
#endif

static int local_seed_read(const char *name,char bytes[JSON_BYTES]) {
    char *dir=format("%.*s.",(int)directory_length(entry_path),entry_path);
    char *root=realpath(dir,NULL);
    char *file=realpath(*name=='/' ? name : format("%s/%s",dir,name),NULL);
    if (!root || !file) fail("local seed: %s",strerror(errno));
    size_t n=strlen(root);
    if (strncmp(root,file,n) || (n>1 && file[n]!='/') || !file[n])
        fail("local seed must be an app file");
    // Canonicalization permits aliases inside the app. Reopen components
    // relative to the app directory without following replacement symlinks.
    int fd=open(root,O_RDONLY|O_CLOEXEC|O_DIRECTORY|O_NOFOLLOW);
    if (fd<0) fail("local seed: cannot open app directory");
    for (char *part=file+n+(n>1);;) {
        char *slash=strchr(part,'/');
        if (slash) *slash=0;
        int next=openat(fd,part,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC|(slash?O_DIRECTORY:0));
        if (next<0) fail("local seed must be an app file");
        close(fd);
        fd=next;
        if (!slash) break;
        part=slash+1;
    }
    free(root);
    free(file);
    struct stat st;
    if (fstat(fd,&st) || !S_ISREG(st.st_mode)) fail("local seed must be an app file");
    FILE *input=fdopen(fd,"rb");
    if (!input) fail("local seed: cannot read file");
    int size=(int)fread(bytes,1,JSON_BYTES,input);
    if (ferror(input)) fail("local seed: cannot read file");
    fclose(input);
    if (size==JSON_BYTES) fail("local seed exceeds %d bytes",JSON_BYTES-1);
    return size;
}
#else
static int local_seed_read(const char *name,char bytes[JSON_BYTES]) {
    (void)name; (void)bytes;
    fail("Linux local data requires a POSIX build host");
}
#endif

// A null or shadowed declaration must not silently enable HTTP. Only
// inspect the path to this binding, leaving other host settings alone.
static const Json *local_field(const Json *obj,const char *const *keys) {
    if (!*keys) return obj;
    if (!obj || obj->kind!=J_OBJECT) return NULL;
    const Json *value=NULL;
    int matches=0;
    for (const Json *field=obj->first;field;field=field->next) if (eq(field->key,*keys)) {
        ++matches;
        const Json *child=local_field(field,keys+1);
        if (child) value=child;
    }
    if (value && matches!=1) fail("duplicate local data binding field '%s'",*keys);
    return value;
}

static void local_app_identity(const char *id,const char *name) {
    bool valid=strlen(id)<=120 && strchr(id,'.') && account_text(name,false) && !strchr(name,'\\');
    for (const char *part=id; valid;) {
        if (*part<'a' || *part>'z') { valid=false; break; }
        part+=strspn(part,"abcdefghijklmnopqrstuvwxyz0123456789-");
        if (!*part) break;
        if (*part++!='.') valid=false;
    }
    if (!valid) fail("use a lowercase dotted app id and a single-line app name");
}

static void local_requests(const char *url) {
    const SourceDecl *used[MAX_REQUESTS];
    int count=0;
    for (int i=0;i<resource_count;++i) {
        const SourceDecl *s=resources[i].source;
        int j=0;
        while (j<count && used[j]!=s) ++j;
        if (j==count) used[count++]=s; // Multiple readers can share one source.
    }
    if (count!=3 || remote_name)
        fail("local v1 requires a nonempty list with distinct positive ids and three sources");
    const char *item=format("%s/{id}",url);
    unsigned matched=0;
    for (int i=0;i<count;++i) {
        const SourceDecl *s=used[i];
        char address[CAP];
        if (!s || !s->url_literal || !decoded_bytes(s->url,address))
            fail("unbound local source");
        int op=s->patch ? 2 : eq(address,item) ? 1 : 0;
        if (s->post!=s->patch || s->json!=s->patch || !eq(address,op ? item : url) ||
            (matched & (1u<<op))) fail("unbound local request");
        if (s->accept_json || s->header_count || s->explicit_json || s==account_profile ||
            s->count!=op || (op && !eq(s->params[0],"id")) || (op==2 && !eq(s->params[1],"title")))
            fail("unexpected local request options");
        matched|=1u<<op;
    }
    if (matched!=7) fail("missing local request");
}

static void local_literal(const char *key,const char *bytes,int size) {
    printf("#define EX_LOCAL_%s \"",key);
    for (int i=0;i<size;++i) {
        unsigned char c=(unsigned char)bytes[i];
        if (c>=32 && c<127 && c!='"' && c!='\\' && c!='?') putchar(c);
        else printf("\\%03o",c);
    }
    puts("\"");
}

static void emit_local_resource(void) {
    const Json *local=local_field(manifest,(const char *[]){"host","linux","local",NULL});
    if (!local) return;
    if (!modern) fail("local resources require a component view");
    const char *id=json_text(local_field(manifest,(const char *[]){"app","id",NULL}));
    const char *name=json_text(local_field(manifest,(const char *[]){"app","name",NULL}));
    local_app_identity(id,name);
    const Json *version=json_member(local,"version");
    const char *url=json_text(json_member(local,"url"));
    const char *seed=json_text(json_member(local,"seed"));
    if (local->count!=3 || !version || !version->u32 || !*url || !*seed)
        fail("local data binding: expected version, url and seed");
    if (version->number!=1 || strncmp(url,"https://",8) || url[strlen(url)-1]=='/' ||
        strpbrk(url,"#\\{}") || strlen(url)+5>=CAP)
        fail("local v1 requires an HTTPS URL without a trailing slash");
    for (const unsigned char *p=(const unsigned char *)url;*p;++p)
        if (*p<=32 || *p==127) fail("invalid local resource URL");
    local_requests(url);
    char bytes[JSON_BYTES];
    int size=local_seed_read(seed,bytes);
    Document doc;
    const Json *rows=json_read(&doc,bytes,size);
    if (!rows || rows->kind!=J_ARRAY || !rows->count)
        fail("local seed: expected a nonempty list of rows");
    if (rows->count>EX_ROWS) fail("local seed exceeds %d rows",EX_ROWS);
    for (const Json *row=rows->first;row;row=row->next) {
        const Json *key=json_member(row,"id"), *title=json_member(row,"title");
        if (row->count!=2 || !key || !key->u32 || !key->number || !title || title->kind!=J_STRING ||
            strpbrk(title->text,"\n\r")) fail("local seed: expected a positive id and single-line title");
        if (strlen(title->text)>=CAP) fail("local title exceeds %d bytes",CAP-1);
        for (const Json *prev=rows->first;prev!=row;prev=prev->next)
            if (json_member(prev,"id")->number==key->number) fail("local v1 requires distinct positive ids");
    }
    linux_local_resource=true;
    puts("#define EX_LOCAL_RESOURCE 1");
    local_literal("APP_ID",id,(int)strlen(id));
    local_literal("URL",url,(int)strlen(url));
    local_literal("SEED",bytes,size);
}
