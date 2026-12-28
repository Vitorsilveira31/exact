// cli/src/ops/check_admit.rs delegates the Android app.ts check to
// apple/tool/src/build/app_bytecode.rs. It uses the plan's app sources
// directly, without Linux or macOS store partitioning.
static void check_worker_exports(const char *source) {
    const char *missing="";
    for (int i=0;i<app_worker_count;++i) {
        const char *name=app_worker_names[i];
        if (!ts_worker_export(source,name))
            missing=format("%s%s%s",missing,*missing?", ":"",name);
    }
    if (*missing)
        fail("app.ts [contract-ts-typecheck]: missing value exports for %s",missing);
}
