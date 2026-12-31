// Admission only. Inspect provider inputs; never compile or execute them.
// See modules/schema/src/local/provider_sources.rs and codegen::worker_operations.
static const char *package_id;
[[noreturn]] static void package_error(const char *why) {
    fail("[contract-module-target-unsupported] %s on %s: %s",package_id,target,why);
}

static bool package_target(void) {
    return web_target || apple_target || eq(target,"linux") || eq(target,"android");
}

static void package_slug(const char *id) {
    bool first=true;
    for (const char *s=id+6; *s; ++s) {
        if ((*s<'a' || *s>'z') && (first || (!digit(*s) && *s!='-')))
            fail("invalid local module %s",id);
        first=*s=='-';
    }
    if (first) fail("invalid local module %s",id);
}

#ifndef _WIN32
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

// Use directory descriptors, including for nested SDK and Web assets.
// Namespace checks must never follow a symlink outside the app.
enum { PKG_MISSING, PKG_FILE, PKG_DIR };
static int package_kind(int dir,const char *name) {
    struct stat st;
    if (fstatat(dir,name,&st,AT_SYMLINK_NOFOLLOW)) {
        if (errno==ENOENT) return PKG_MISSING;
    } else if (S_ISREG(st.st_mode)) return PKG_FILE;
    else if (S_ISDIR(st.st_mode)) return PKG_DIR;
    package_error("expected a regular file or directory inside the app");
}

static int package_dir(int dir,const char *name) {
    int fd=openat(dir,name,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if (fd<0) package_error("missing or unsafe provider directory");
    return fd;
}

static const char *package_next(DIR *dir) {
    for (;;) {
        errno=0;
        struct dirent *file=readdir(dir);
        if (!file) {
            if (errno) package_error("cannot read provider directory");
            return NULL;
        }
        const char *name=file->d_name;
        if (eq(name,".") || eq(name,"..")) continue;
        if (!utf8_valid(name,(int)strlen(name))) package_error("invalid provider filename");
        return name;
    }
}

static void package_tree(int dir,const char *name,int depth) {
    if (eq(name,".git") || (web_target && eq(name,"node_modules"))) return;
    if (eq(target,"android") && depth==1 && (eq(name,"build") || eq(name,".gradle") || eq(name,".kotlin"))) return;
    if (apple_target && (eq(name,".build") || eq(name,".swiftpm"))) return;
    if (depth>=64) package_error("provider input path is too deep");
    if (package_kind(dir,name)==PKG_FILE) return;
    DIR *tree=fdopendir(package_dir(dir,name));
    if (!tree) package_error("cannot open provider inputs");
    const char *file;
    while ((file=package_next(tree))) package_tree(dirfd(tree),file,depth+1);
    closedir(tree);
}

static bool package_suffix(const char *name,const char *suffix) {
    size_t n=strlen(name), m=strlen(suffix);
    return n>=m && eq(name+n-m,suffix);
}

static bool package_sources(int dir,int shared) {
    DIR *folder=fdopendir(dir);
    if (!folder) package_error("cannot read provider folder");
    bool found=false;
    const char *file;
    while ((file=package_next(folder))) {
        bool source=true;
        if (web_target) {
            package_tree(dir,file,0);
            if (!eq(file,"index.js") && !eq(file,"index.mjs") && !eq(file,"index.ts")) continue;
            if (found) package_error("select one web entry file");
        } else if (eq(target,"android")) {
            if (eq(file,"SDK")) package_tree(dir,file,0);
            source=package_suffix(file,".kt");
            if (!source && !eq(file,"AndroidManifest.xml") &&
                !package_suffix(file,".aar") && !package_suffix(file,".jar")) continue;
        } else if (apple_target) {
            if (dir!=shared && (eq(file,"SDK") || eq(file,"Frameworks") ||
                eq(file,"Resources") || eq(file,"Package.resolved"))) package_tree(dir,file,0);
            source=package_suffix(file,".swift");
            if (!source && !package_suffix(file,".metal") && !package_suffix(file,".h")) continue;
            if (source && shared>=0 && dir!=shared && package_kind(shared,file))
                package_error("duplicate Swift filename in shared and platform sources");
        } else if (!eq(file,"lib.rs")) package_error("Linux providers require a single lib.rs");
        if (package_kind(dir,file)!=PKG_FILE || (source && strpbrk(file,"\n\r\\")))
            package_error("invalid provider source");
        found|=source;
    }
    closedir(folder);
    return found;
}

static bool package_native(int root) {
    int shared=apple_target && package_kind(root,"apple") ? package_dir(root,"apple") : -1;
    bool found=package_kind(root,target) && package_sources(package_dir(root,target),shared);
    if (shared>=0) found|=package_sources(shared,shared);
    return found;
}

static bool package_rust(int root) {
    if (web_target || !package_kind(root,"rust")) return false;
    int dir=package_dir(root,"rust");
    bool found=package_kind(dir,"lib.rs")==PKG_FILE;
    int manifest=found?package_kind(dir,"Cargo.toml"):PKG_MISSING;
    if (manifest && (manifest!=PKG_FILE || package_kind(dir,"Cargo.lock")!=PKG_FILE))
        package_error("shared Cargo provider needs a manifest and lockfile");
    close(dir);
    return found;
}

static int package_app(void) {
    char *base=format("%.*s.",(int)directory_length(entry_path),entry_path);
    int app=open(base,O_RDONLY|O_DIRECTORY|O_CLOEXEC);
    if (app<0) fail("cannot access local packages");
    return app;
}

static char *package_document(int dir,const char *name) {
    int fd=openat(dir,name,O_RDONLY|O_NONBLOCK|O_NOFOLLOW|O_CLOEXEC);
    struct stat st;
    if (fd<0 || fstat(fd,&st) || !S_ISREG(st.st_mode) || st.st_size<0 || st.st_size>=(off_t)sizeof source)
        package_error("missing, invalid or oversized package input");
    FILE *file=fdopen(fd,"rb");
    if (!file) package_error("cannot open package input");
    size_t n=(size_t)st.st_size;
    char *bytes=malloc(n+1);
    if (!bytes || fread(bytes,1,n+1,file)!=n || ferror(file) || memchr(bytes,0,n) ||
        !utf8_valid(bytes,(int)n)) package_error("invalid package input");
    fclose(file);
    bytes[n]=0;
    return bytes;
}

static void package_provider(const char *id,bool used) {
    package_id=id;
    int app=package_app();
    int modules=package_dir(app,"modules");
    int root=package_dir(modules,id+6);
    close(modules);
    close(app);
    char *api=package_document(root,"module.contract");
    bool worker=true,declared=false;
    for (char *s=api;*s;s+=strcspn(s,"\n\r")) {
        s+=strspn(s," \t\n\r");
        if (!strncmp(s,"module:",7)) declared=true;
        if (!strncmp(s,"view ",5) || !strncmp(s,"present ",8)) worker=false;
        if (used && !strncmp(s,"requires ",9)) {
            const char *grant=s+9;
            if ((!eq(target,"ios") && !strncmp(grant,"group:group.",12)) ||
                (!eq(target,"linux") && !strncmp(grant,"process.run",11)) ||
                ((eq(target,"android") || apple_target) && !strncmp(grant,"notifications.push",18)))
                package_error("unsupported module capability");
        }
    }
    free(api);
    if (!declared) package_error("missing module declaration");
    if (used && !package_native(root)) {
        if (!package_rust(root)) package_error("no provider for this target");
        if (!worker) package_error("shared Rust workers cannot present views or run present operations");
    }
    close(root);
}
#else
static void package_provider(const char *id,bool used) {
    package_id=id;
    if (used) package_error("provider folder checks require a POSIX build host");
}
#endif

// An import alone does not bind a provider. Recognize calls and view tags
// in the importing Contract, ignoring literals, comments and type names.
static const char *package_skip_quote(const char *s) {
    char quote=*s++;
    while (*s && *s!=quote) {
        if (*s=='\\' && s[1]) ++s;
        ++s;
    }
    return *s ? s+1 : s;
}

static bool package_bound(char **aliases,int n) {
    for (const char *row=cursor;row<limit;row+=strlen(row)+1) {
        const char *start=row+strspn(row," \t");
        for (const char *s=start;*s;) {
            if (*s=='/' && s[1]=='/') break;
            if (*s=='"' || *s==96) { s=package_skip_quote(s); continue; }
            if (!alpha(*s)) { ++s; continue; }
            const char *word=s++;
            while (part(s)) ++s;
            if (word!=start && s[strspn(s," \t")]!='(') continue;
            for (int j=0;j<n;++j) if ((size_t)(s-word)==strlen(aliases[j]) &&
                                        !strncmp(word,aliases[j],s-word)) {
                return true;
            }
        }
    }
    return false;
}

static const char *package_name(const Json *packages,const Json *item) {
    return packages->kind==J_OBJECT?item->key:json_text(item);
}

static void check_package_reference(const char *value,char **aliases,int n) {
    if (!package_target() || strncmp(value,"\"local/",7)) return;
    const char *end=strchr(value+1,'"');
    if (!end) return;
    const char *id=format("%.*s",(int)(end-value-1),value+1);
    package_slug(id);
    const Json *list=json_member(manifest,"packages");
    for (const Json *item=list?list->first:NULL;item;item=item->next) {
        if (!eq(package_name(list,item),id)) continue;
        // Check the declaration before the Web scalar read loader opens it.
        package_provider(id,package_bound(aliases,n));
        return;
    }
    fail("add %s to packages in app.json",id);
}

#ifndef _WIN32
// app.ts is a separate carrier. Only recognize static imports with an
// explicit quoted package id. Do not infer dependencies from a worker's existence.
static bool package_worker_reference(const char *worker,const char *id) {
    bool importing=false,from=false;
    for (const char *s=worker;*s;) {
        if (isspace((unsigned char)*s)) { ++s; continue; }
        if (!strncmp(s,"//",2)) { s+=strcspn(s,"\r\n"); continue; }
        if (!strncmp(s,"/*",2)) {
            s=strstr(s+2,"*/");
            if (!s) break;
            s+=2;
        } else if (*s=='"' || *s==39 || *s==96) {
            const char *end=package_skip_quote(s);
            if (importing && from && *s!=96 && (size_t)(end-s)==strlen(id)+2 &&
                !strncmp(s+1,id,strlen(id))) return true;
            importing=from=false;
            s=end;
        } else if (alpha(*s)) {
            const char *word=s++;
            while (alpha(*s) || digit(*s)) ++s;
            if (s-word==6 && !strncmp(word,"import",6)) importing=true;
            from=s-word==4 && !strncmp(word,"from",4);
        } else {
            if (*s==';' || *s=='(') importing=false;
            ++s;
        }
    }
    return false;
}

static char *worker_source(void) {
    package_id="app.ts";
    int app=package_app();
    char *worker=package_kind(app,"app.ts") ? package_document(app,"app.ts") : NULL;
    close(app);
    return worker;
}
#endif

// Read app.ts once, either for used worker operations or to check direct
// imports of local packages. The caller owns the optional source buffer.
static char *check_local_packages(void) {
    if (!package_target()) return NULL;
    char *worker=NULL;
    const Json *packages=json_member(manifest,"packages");
#ifndef _WIN32
    bool inspected=app_worker_count && (web_target || apple_target || eq(target,"android"));
    if (inspected) worker=worker_source();
#endif
    for (const Json *item=packages?packages->first:NULL;item;item=item->next) {
        const char *id=package_name(packages,item);
        if (strncmp(id,"local/",6)) continue;
        package_id=id;
        package_slug(id);
#ifndef _WIN32
        if (!inspected) {
            worker=worker_source();
            inspected=true;
        }
        if (worker && package_worker_reference(worker,id)) package_provider(id,true);
#endif
    }
    return worker;
}
