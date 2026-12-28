// The test issuer authorizes disposable identities on loopback. The
// production GTK host receives the same callback twice and consumes it once.
#include "exact.h"
#include <gtk/gtk.h>
#include <curl/curl.h>
#include <string.h>
#define EX_CONFIG
#include <app.h>
#include "account-test-vault.h"

bool test_account_installed(void) {
    GDBusConnection *bus = test_vault_bus();
    if (!bus) return false;
    g_object_unref(bus);
    return true;
}

static void delivered(GObject *process, GAsyncResult *result, gpointer done) {
    g_assert_true(g_subprocess_wait_check_finish(G_SUBPROCESS(process),result,NULL));
    *(bool *)done=true;
}

static void deliver(const char *uri) {
    // A second process must forward only. It has no account lease.
    GSubprocess *p=g_subprocess_new(G_SUBPROCESS_FLAGS_NONE,NULL,"/proc/self/exe",uri,NULL);
    g_assert_nonnull(p);
    bool done=false;
    g_subprocess_wait_check_async(p,NULL,delivered,&done);
    while (!done) g_main_context_iteration(NULL,TRUE);
    g_object_unref(p);
}

static bool upstream;
static unsigned visits;

bool test_account_launch(GApplication *app,const char *uri) {
    g_assert_false(g_application_get_is_remote(app));
    g_assert_true(g_str_has_prefix(uri,EX_ACCOUNT_ISSUER "/oauth/authorize?"));
    CURL *request=curl_easy_init();
    g_assert_nonnull(request);
    // Match the choices made by browser() in the upstream Linux trial.
    const char *choices[]={"alice","bob","alice"};
    if (upstream) g_assert_cmpuint(visits,<,G_N_ELEMENTS(choices));
    char *selected=upstream?g_strconcat(uri,"&account=",choices[visits++],NULL):NULL;
    curl_easy_setopt(request,CURLOPT_URL,selected?selected:uri);
    g_free(selected);
    curl_easy_setopt(request,CURLOPT_PROXY,"");
    curl_easy_setopt(request,CURLOPT_TIMEOUT,5L);
    g_assert_cmpint(curl_easy_perform(request),==,CURLE_OK);
    long status=0;
    curl_easy_getinfo(request,CURLINFO_RESPONSE_CODE,&status);
    g_assert_cmpint(status,==,302);
    struct curl_header *location=NULL;
    g_assert_cmpint(curl_easy_header(request,"Location",0,CURLH_HEADER,-1,&location),==,CURLHE_OK);
    g_assert_nonnull(location);
    deliver(EX_ORIGIN_APP ":/elsewhere?state=unrelated&code=ignored");
    deliver(EX_ACCOUNT_CALLBACK "?state=unrelated&code=ignored");
    deliver(location->value);
    deliver(location->value);
    curl_easy_cleanup(request);
    return true;
}

static GtkWidget *find(GtkWidget *w,const char *id) {
    if (!gtk_widget_get_visible(w)) return NULL;
    if (!g_strcmp0(id,gtk_buildable_get_name(GTK_BUILDABLE(w)))) return w;
    if (!GTK_IS_CONTAINER(w)) return NULL;
    GList *children=gtk_container_get_children(GTK_CONTAINER(w));
    GtkWidget *found=NULL;
    for (GList *p=children;p && !found;p=p->next) found=find(p->data,id);
    g_list_free(children);
    return found;
}

static GtkWidget *wait_for(GtkWidget *window,const char *id) {
    gint64 deadline=g_get_monotonic_time()+10*G_USEC_PER_SEC;
    GtkWidget *found;
    while (!(found=find(window,id)) || !gtk_widget_get_mapped(found)) {
        if (g_get_monotonic_time()>deadline) g_error("Missing mounted %s",id);
        g_main_context_iteration(NULL,FALSE);
        g_usleep(1000);
    }
    return found;
}

static void press(GtkWidget *window,const char *id) {
    GtkWidget *w=wait_for(window,id);
    g_assert_true(GTK_IS_BUTTON(w) && gtk_widget_is_sensitive(w));
    gtk_button_clicked(GTK_BUTTON(w));
}

static bool reads(const char *text) {
    for (int i=0;i<ex_count();++i)
        if (ex_visible(i) && !strcmp(ex_text(i),text)) return true;
    return false;
}

static void profile(const char *expected) {
    gint64 deadline=g_get_monotonic_time()+10*G_USEC_PER_SEC;
    while (!reads(expected)) {
        if (g_get_monotonic_time()>deadline) g_error("Missing verified profile");
        g_main_context_iteration(NULL,FALSE);
        g_usleep(1000);
    }
}

static void saved(void) {
    gint64 deadline=g_get_monotonic_time()+10*G_USEC_PER_SEC;
    while (ex_origin_pending()) {
        g_assert_true(g_get_monotonic_time()<deadline);
        g_main_context_iteration(NULL,FALSE);
        g_usleep(1000);
    }
    g_assert_cmpint(ex_list_count(EX_ORIGIN_LIST),==,1);
}

static void row(GtkWidget *window,const char *title,bool open) {
    const char *key=ex_list_key(EX_ORIGIN_LIST,0);
    g_assert_nonnull(key);
    char *id=g_strconcat("open-",key,NULL);
    GtkWidget *item=wait_for(window,id);
    g_assert_cmpstr(atk_object_get_name(gtk_widget_get_accessible(item)),==,title);
    if (open) press(window,id);
    g_free(id);
}

static void add(GtkWidget *window,const char *title) {
    GtkEntry *draft=GTK_ENTRY(wait_for(window,"draft"));
    g_assert_cmpstr(gtk_entry_get_text(draft),==,"");
    g_assert_cmpint(ex_list_count(EX_ORIGIN_LIST),==,0);
    gtk_entry_set_text(draft,title);
    press(window,"add");
    saved();
}

static void logout(GtkWidget *window) {
    press(window,"sign-out");
    wait_for(window,"sign-in");
    g_assert_null(find(window,"notes"));
    g_assert_false(reads("Profile alice") || reads("Profile bob"));
}

int test_window(GtkWidget *window,const char *phase) {
    upstream=!strcmp(phase,"upstream-issuer");
    if (upstream || !strcmp(phase,"accessibility")) {
        gtk_main();
        if (upstream) g_assert_cmpuint(visits,==,3);
        return 0;
    }
    if (!strcmp(phase,"add")) {
        press(window,"sign-in");
        press(window,"cancel-sign-in");
        wait_for(window,"sign-in");
        press(window,"sign-in");
        profile("Profile alice");
        add(window,"Birch");
        row(window,"Birch",true);
        GtkEntry *edit=GTK_ENTRY(wait_for(window,"title"));
        g_assert_cmpstr(gtk_entry_get_text(edit),==,"Birch");
        gtk_entry_set_text(edit,"Cedar");
        press(window,"save");
        saved();
        press(window,"done");
        row(window,"Cedar",false);
    } else if (!strcmp(phase,"offline")) {
        wait_for(window,"notes");
        gint64 deadline=g_get_monotonic_time()+10*G_USEC_PER_SEC;
        while (ex_account_loading()) {
            g_assert_true(g_get_monotonic_time()<deadline);
            g_main_context_iteration(NULL,FALSE);
            g_usleep(1000);
        }
        g_assert_true(reads("Signed in as alice"));
        g_assert_false(reads("Profile alice"));
        row(window,"Cedar",false);
    } else if (!strcmp(phase,"switch")) {
        profile("Profile alice");
        row(window,"Cedar",false);
        logout(window);
        press(window,"sign-in");
        profile("Profile bob");
        add(window,"Oak");
        row(window,"Oak",false);
        logout(window);
    } else {
        g_assert_cmpstr(phase,==,"reopen");
        press(window,"sign-in");
        profile("Profile alice");
        g_assert_cmpint(ex_list_count(EX_ORIGIN_LIST),==,1);
        row(window,"Cedar",false);
        logout(window);
    }
    return 0;
}
