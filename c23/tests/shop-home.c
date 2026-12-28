#include "exact.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int node(const char *id) {
    for (int i=0;i<ex_count();++i)
        if (ex_visible(i) && !strcmp(ex_id(i),id)) return i;
    return -1;
}
int main(int argc,char **argv) {
    ex_init();
    if (argc==2 && !strcmp(argv[1],"local")) {
        assert(ex_request_count()==0);
        assert(node("featured-collection")>=0 && node("error-state")<0);
        return 0;
    }
    assert(ex_request_count()==1);
    int first=ex_request_token(0);
    assert(first>0 && !strcmp(ex_request_url(0),"https://shop.example/api"));
    assert(!strcmp(ex_request_method(0),"POST"));
    const char *body=ex_request_body(0);
    assert(strstr(body,"query Home") && strstr(body,"\"variables\":{}") && strstr(body,"\"operationName\":\"Home\""));
    assert(node("home-loading")>=0 && node("error-state")<0);
    if (argc==2 && !strcmp(argv[1],"full")) {
        // The operation asks for up to 20 collections, more than the local catalog.
        char reply[4096]="{\"data\":{\"collections\":{\"nodes\":[";
        for (int i=0;i<20;++i) {
            char row[128];
            snprintf(row,sizeof row,"%s{\"id\":\"%d\",\"handle\":\"c%d\",\"title\":\"Name %d\",\"image\":null}",
                     i?",":"",i,i,i);
            strcat(reply,row);
        }
        strcat(reply,"]},\"products\":{\"nodes\":[]}}}");
        assert(ex_respond(0,first,reply,strlen(reply)));
        assert(node("collection-chip-19")>=0 && node("collection-card-19")>=0);
        assert(node("collection-chip-20")<0 && node("collection-card-20")<0);
        puts("Shop Home displays all 20 collections");
        return 0;
    }
    assert(ex_respond_status(0,first,503,"",0));
    assert(node("error-state")>=0 && node("home-scroll")<0);
    assert(ex_press(node("error-retry")));
    int second=ex_request_token(0);
    assert(second>0 && second!=first);
    assert(!ex_respond(0,first,"{}",2));
    assert(ex_respond(0,second,"{}",2));
    assert(node("error-state")>=0 && ex_press(node("error-retry")));
    int third=ex_request_token(0);
    assert(third>0 && third!=second);
    char bytes[65536];FILE *f=fopen("../apps/shop/data/home.json","rb");assert(f);
    int n=fread(bytes,1,sizeof bytes,f);fclose(f);
    assert(ex_respond(0,third,bytes,n));
    assert(node("home-scroll")>=0 && node("featured-collection")>=0 && node("error-state")<0);
    puts("Shop Home POST, retry and recovery passed");
}
