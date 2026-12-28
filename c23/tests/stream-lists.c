// Compile the runtime with an actual stream document. A list must own
// its bytes across copies without reserving one whole response per row.
#include <assert.h>
#include <string.h>
#include "../exact.c"

int main(void) {
    static_assert(sizeof(List)<2*JSON_BYTES);
    static List list,copy,tail;
    static char value[JSON_BYTES];
    memset(value,'x',sizeof value-2);
    literal_list(&list,(const char *[]){"",value,NULL});
    assert(!overflow && list.count==2);
    copy=list;
    literal_list(&list,(const char *[]){"changed",NULL});
    slice_list(&tail,&copy,1,2);
    assert(!overflow && tail.count==1 && list_index(&tail,value)==0);
    assert(list_index(&copy,"")==0 && list_index(&copy,value)==1);
    literal_list(&list,(const char *[]){"a",value,NULL});
    assert(overflow);
    overflow=0;
    literal_list(&list,(const char *[]){"ok",NULL});
    assert(!overflow && list.count==1 && list_index(&list,"ok")==0);
}
