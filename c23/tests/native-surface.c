// Exercise the original Contract surface and canvas corpus with the Android model.
#include "exact.h"
#include <assert.h>
#include <string.h>

static int node(const char *id) {
    for (int i=0;i<ex_count();++i) if (!strcmp(ex_id(i),id)) return i;
    assert(false);
    return -1;
}

static void argument(int i,int j,const char *name,const char *type,const char *json) {
    assert(j<ex_surface_count(i));
    assert(!strcmp(ex_surface_arg_name(i,j),name));
    assert(!strcmp(ex_surface_arg_type(i,j),type));
    assert(!strcmp(ex_surface_arg_json(i,j),json));
}

static void children(void) {
    int map=node("map"), sky=node("sky"), input=node("sky-label");
    assert(!strcmp(ex_surface_name(map),"map") && ex_surface_count(map)==2);
    assert(!strcmp(ex_surface_name(sky),"aurora") && ex_surface_count(sky)==1);
    assert(!*ex_surface_name(node("bare")) && !ex_surface_count(node("bare")));
    assert(ex_parent(node("map-children"))==map);
    assert(ex_parent(node("zoom-label"))==node("map-children"));
    assert(ex_parent(ex_parent(input))==sky);
    argument(map,0,"","number","1");
    argument(map,1,"","string","\"caltrain\"");
    argument(sky,0,"","string","\"1\"");
    assert(ex_press(node("zoom")));
    argument(map,0,"","number","2");
    argument(sky,0,"","string","\"2\"");
    assert(ex_press(node("sky-zoom")));
    argument(map,0,"","number","3");
    assert(!strcmp(ex_text(node("zoom-label")),"Zoom 3"));
    assert(ex_message(map,"from the surface"));
    assert(!strcmp(ex_text(input),"from the surface"));
    assert(!ex_pressable(map) && !ex_press(map));
    assert(!ex_message(sky,"wrong sender"));
    assert(!ex_message(node("bare"),"wrong sender"));
    assert(!strcmp(ex_text(input),"from the surface"));
    assert(ex_input(input,"manual edit"));
    assert(!strcmp(ex_text(input),"manual edit"));
}

static void projections(void) {
    int hud=node("hud");
    assert(!strcmp(ex_surface_name(ex_parent(hud)),"world"));
    assert(!strcmp(ex_text(hud),"Beacons 0 / 3"));
    assert(ex_surface_update("world","{\"beacons\":2,\"ready\":true}"));
    assert(!strcmp(ex_text(hud),"Beacons 2 / 3"));
    assert(ex_surface_update("status","{\"ready\":false}"));
    assert(!ex_surface_update("status","{\"ready\":2}"));
    // Two different declared records read the same publication.
    assert(!ex_surface_update("world","{\"beacons\":1}"));
    assert(!ex_surface_update("world","{\"beacons\":1,\"ready\":true,\"ready\":false}"));
    assert(!ex_surface_update("world","{\"beacons\":\"1\",\"ready\":true}"));
    assert(!ex_surface_update("world","{"));
    assert(!strcmp(ex_text(hud),"Beacons 2 / 3"));
    assert(ex_surface_update("world",NULL));
    assert(!strcmp(ex_text(hud),"Beacons 0 / 3"));
    assert(ex_surface_update("world","{\"ready\":false,\"beacons\":3}"));
    assert(!strcmp(ex_text(hud),"Beacons 3 / 3"));
    ex_init();
    assert(!strcmp(ex_text(hud),"Beacons 0 / 3"));
}

// Same named call in a component, in literal rows and in live record rows.
static void rows(void) {
    const char *names[]={"alone","left","right","inner","own"};
    const char *sides[]={"\"alone\"","\"left\"","\"right\"","\"inner\"","\"own\""};
    for (int step=0;step<2;++step) {
        if (step) assert(ex_press(node("raise")));
        for (int j=0;j<5;++j) {
            int i=node(names[j]);
            assert(!strcmp(ex_surface_name(i),"meter") && ex_surface_count(i)==3);
            argument(i,0,"level","number",step?"0.75":"0.25");
            argument(i,1,"side","string",sides[j]);
            argument(i,2,"on","boolean","true");
        }
    }
}

int main(int argc,char **argv) {
    assert(argc==2);
    ex_init();
    assert(ex_ready());
    assert(!*ex_surface_name(-1) && !ex_surface_count(ex_count()));
    assert(!*ex_surface_arg_json(-1,0) && !*ex_surface_arg_type(0,-1));
    if (!strcmp(argv[1],"canvas")) children();
    else if (!strcmp(argv[1],"surface")) projections();
    else if (!strcmp(argv[1],"rows")) rows();
    else {
        assert(ex_count()==1 && !strcmp(ex_surface_name(0),"world"));
        if (!strcmp(argv[1],"surface-empty")) assert(ex_surface_count(0)==0);
        else if (!strcmp(argv[1],"surface-short")) {
            assert(ex_surface_count(0)==1);
            argument(0,0,"","number","7");
        } else {
            assert(!strcmp(argv[1],"surface-named") && ex_surface_count(0)==2);
            argument(0,0,"seed","number","7");
            argument(0,1,"paused","boolean","false");
        }
    }
    return 0;
}
