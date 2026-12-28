// The Android model passes image addresses through as strings. A dynamic
// address must not become a local asset or an additional data request.
#include "exact.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); } } while (0)

static int find(const char *id) {
    for (int i=0;i<ex_count();++i)
        if (ex_visible(i) && !strcmp(ex_id(i),id)) return i;
    return -1;
}

static void image(const char *id,const char *url,const char *alt,int width,int height) {
    int i=find(id);
    CHECK(i>=0 && !strcmp(ex_tag(i),"image"));
    CHECK(!strcmp(ex_text(i),url));
    CHECK(ex_width(i)==width && ex_height(i)==height);
    CHECK(!ex_asset_data(i) && !ex_asset_size(i));
    for (int j=0;j<ex_style_count(i);++j)
        if (!strcmp(ex_style_key(i,j),"alt")) {
            CHECK(!strcmp(ex_style_value(i,j),alt));
            return;
        }
    CHECK(0 && "missing alt");
}

static void respond(const char *data) {
    CHECK(ex_request_count()==1);
    CHECK(!strcmp(ex_request_url(0),"https://wprops.example/rows"));
    CHECK(ex_respond(0,ex_request_token(0),data,(int)strlen(data)));
    CHECK(ex_ready() && !ex_request_token(0));
}

int main(int argc,char **argv) {
    CHECK(argc==2);
    ex_init();
    CHECK(ex_ready());
    if (!strcmp(argv[1],"nodes")) {
        image("image","/image.svg","An orange square and a blue circle",80,40);
        CHECK(!ex_request_count());
    } else {
        CHECK(!strcmp(argv[1],"wprops"));
        image("state-image","/first.svg","State image",40,20);
        respond("[{\"id\":\"a\",\"image\":\"/product-a.svg\"},{\"id\":\"b\",\"image\":\"assets/b.png\"}]");
        image("image-a","/product-a.svg","Product",40,20);
        image("image-b","assets/b.png","Product",40,20);
        CHECK(ex_press(find("change")));
        image("state-image","/second.svg","State image",40,20);
        CHECK(ex_press(find("refresh")));
        respond("[{\"id\":\"b\",\"image\":\"/updated.svg\"}]");
        CHECK(find("image-a")==-1);
        image("image-b","/updated.svg","Product",40,20);
    }
    printf("Android %s image sources passed\n",argv[1]);
}
