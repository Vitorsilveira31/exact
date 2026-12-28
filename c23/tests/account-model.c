// Drive the unmodified account-partitioned Notes Contract. Only the host
// supplies the authenticated identity, its profile and the opened snapshot.
#include "exact.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int lookup(const char *id) {
    for (int i=0;i<ex_count();++i)
        if (ex_visible(i) && !strcmp(ex_id(i),id)) return i;
    return -1;
}

static int find(const char *id) {
    int i=lookup(id);
    if (i<0) fprintf(stderr,"missing %s\n",id);
    assert(i>=0);
    return i;
}

static bool reads(const char *text) {
    for (int i=0;i<ex_count();++i)
        if (ex_visible(i) && !strcmp(ex_text(i),text)) return true;
    return false;
}

static void press(const char *id) { assert(ex_press(find(id))); }
static const char key[]="0123456789abcdef0123456789abcdef";
static double epoch=1712345678000.;

static void sign_in(const char *subject,const char *rows) {
    press("sign-in");
    assert(ex_account_request()==EX_SIGN_IN);
    find("cancel-sign-in");
    assert(ex_account_open(subject,rows,rows?(int)strlen(rows):0,epoch));
    assert(!ex_account_request());
    find("sign-out");
    assert(lookup("sign-in")<0);
}

static void sign_out(void) {
    press("sign-out");
    assert(ex_account_request()==EX_SIGN_OUT);
    ex_account_close(EX_SIGNED_OUT);
    assert(!ex_account_request() && !ex_origin_pending());
    assert(lookup("notes")<0 && lookup("title")<0);
    assert(!reads("Signed in as alice") && !reads("Profile alice"));
    find("sign-in");
}

int main(void) {
    static char copy[EX_ORIGIN_BYTES];
    ex_init();
    assert(ex_ready() && !ex_account_request());
    assert(lookup("notes")<0);
    press("sign-in");
    press("cancel-sign-in");
    assert(ex_account_request()==EX_SIGN_OUT);
    ex_account_close(EX_SIGNED_OUT);
    press("sign-in");
    ex_account_refuse(EX_AUTH_REFUSED);
    assert(!ex_account_request());
#ifdef TEST_OUTCOMES
    assert(reads("authorization_refused"));
    assert(reads("Check the authorization server configuration and try again."));
    press("sign-in");
    ex_account_refuse(EX_AUTH_CANCELLED);
    assert(reads("access_denied") && reads("Sign-in was cancelled."));
    press("sign-in");
    ex_account_close(EX_LOCKED);
    assert(reads("locked") && reads("Unlock the device to read or change credentials."));
#endif
    sign_in("alice",NULL);
#ifdef TEST_OUTCOMES
    assert(reads("signed_in"));
#endif
    assert(reads("Signed in as alice") && !reads("Profile alice"));
    assert(!ex_account_profile("other") && !reads("Profile other"));
    assert(ex_account_profile("alice") && reads("Profile alice"));
    assert(!ex_list_count(find("notes")));
    assert(ex_input(find("draft"),"  "));
    press("add");
    assert(!ex_origin_pending());
    assert(ex_input(find("draft"),"Birch"));
    press("add");
    assert(ex_origin_pending() && ex_origin_stage(key) && ex_origin_finish(1));
    int list=find("notes");
    assert(ex_list_count(list)==1 && ex_list_bind(list,0));
    press("open-0123456789abcdef0123456789abcdef");
    assert(ex_list_bind(list,-1));
    assert(!strcmp(ex_text(find("title")),"Birch"));
    assert(ex_input(find("title"),"Cedar"));
    press("save");
    assert(lookup("saving")>=0 && lookup("title")<0);
    const char *snapshot=ex_origin_stage(NULL);
    assert(snapshot && strlen(snapshot)<sizeof copy);
    strcpy(copy,snapshot);
    assert(ex_origin_finish(1));
    assert(!strcmp(ex_text(find("title")),"Cedar"));
    sign_out();
#ifdef TEST_OUTCOMES
    assert(reads("signed_out"));
#endif
    assert(!ex_account_profile("alice"));
    sign_in("bob",NULL);
    assert(reads("Signed in as bob") && !reads("Cedar"));
    assert(!*ex_text(find("draft")) && !ex_list_count(find("notes")));
    assert(!ex_account_profile("alice"));
    sign_out();
    sign_in("alice",copy);
    assert(!*ex_text(find("draft")) && !reads("Profile alice"));
    list=find("notes");
    assert(ex_list_count(list)==1 && ex_list_bind(list,0) && reads("Cedar"));
    assert(ex_list_bind(list,-1));
    ex_account_close(EX_LOCKED);
    assert(!reads("Cedar") && !reads("Signed in as alice") && lookup("notes")<0);
    assert(!ex_account_open("bob","{}",2,epoch));
    assert(!reads("Signed in as bob") && lookup("notes")<0);
    puts("Account Notes passed cancellation, identity, writes, switching, offline reopen and lock");
}
