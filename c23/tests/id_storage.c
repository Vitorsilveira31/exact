#include "exact.h"
#include <assert.h>
#include <string.h>

static int field(const char *id) {
    for (int i=0;i<ex_count();++i) if (!strcmp(ex_id(i),id)) return i;
    assert(0);
    return -1;
}
static int restore(int slot,const char *json) {
    return ex_persist_load(slot,json,(int)strlen(json));
}
int main(void) {
    ex_init();
    assert(ex_ready() && ex_persist_count()==6);
    assert(!strcmp(ex_persist_json(0),"41"));
    assert(!strcmp(ex_persist_json(1),"42"));
    assert(!strcmp(ex_persist_json(2),"[\"{id:n,value:?n,}\",[43,null]]"));
    assert(!strcmp(ex_persist_json(3),"[\"{item:{id:n,value:?n,},}\",[[44,45]]]"));
    assert(!strcmp(ex_persist_json(4),"[\"*{id:n,value:?n,}\",[[46,47]]]"));
    assert(!strcmp(ex_persist_json(5),"\"041\""));
    assert(ex_input(field("select"),"43"));
    assert(!strcmp(ex_text(field("chosen")),"43"));
    assert(!strcmp(ex_persist_json(5),"\"43\""));
    const char *nested="[\"{item:{id:n,value:?n,},}\",[[3,4]]]";
    const char *rows="[\"*{id:n,value:?n,}\",[[6,7],[8,null]]]";
    ex_persist_begin();
    assert(!restore(0,"\"001\""));
    assert(!restore(1,"\"7\""));
    assert(!restore(2,"[\"{id:n,value:?n,}\",[\"3\",4]]"));
    assert(!restore(5,"41"));
    assert(restore(0,"5000000001"));
    assert(restore(1,"1.25"));
    assert(restore(3,nested));
    assert(restore(4,rows));
    assert(restore(5,"\"041\""));
    assert(ex_persist_apply());
    assert(!strcmp(ex_text(field("key")),"5000000001"));
    assert(!strcmp(ex_text(field("optional")),"1.25"));
    assert(!strcmp(ex_text(field("nested")),"4"));
    assert(!strcmp(ex_text(field("chosen")),"041"));
    assert(!strcmp(ex_persist_json(3),nested));
    assert(!strcmp(ex_persist_json(4),rows));
    ex_persist_begin();
    assert(restore(1,"null"));
    assert(ex_persist_apply());
    assert(!strcmp(ex_persist_json(1),"null"));
    assert(!strcmp(ex_text(field("optional")),"5000000001"));
}
