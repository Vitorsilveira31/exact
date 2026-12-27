// Use only local test strings, never an actual conversation.
static void chat_history(void) {
    CHECK(find("failed")>=0 && EQ(ex_effect_kind(),"openDocument"));
    ex_effect_pop();
    CHECK(ex_open_document(NULL,0));
    press("retry");
    CHECK(EQ(ex_effect_kind(),"openDocument"));
    ex_effect_pop();
    CHECK(ex_open_document("[]",2) && find("error")>=0);
    CHECK(ex_open_document("{",1) && text("This file is not valid JSON.")>=0);
    const char *body="\xef\xbb\xbf{\"messages\":["
        "{\"role\":\"user\",\"content\":\"First\"},"
        "{\"role\":\"assistant\",\"content\":\"Tea\\r\\nGreen tea\",\"images\":["
        "\"iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mNk+A8AAQUBAScY42YAAAAASUVORK5CYII=\"]},"
        "{\"role\":\"assistant\",\"content\":\"Third\"}]}";
    CHECK(ex_open_document(body,(int)strlen(body)));
    int list=find("timeline");
    CHECK(ex_list_count(list)==3 && EQ(ex_list_key(list,1),"2"));
    CHECK(ex_list_bind(list,1));
    press("choose-1");
    CHECK(EQ(ex_text(find("body")),"Tea\r\nGreen tea"));
    press("format-reply");
    CHECK(EQ(style(find("body"),"markup"),"markdown"));
    press("copy");
    CHECK(EQ(ex_effect_kind(),"copyText"));
    ex_effect_pop();
    press("star");
    press("view-image");
    CHECK(text("1 × 1")>=0 && !strncmp(ex_text(find("photo")),"data:image/png;base64,",22));
    press("size");
    CHECK(find("timeline")==-1);
    press("hide-image");
    while (*ex_effect_kind()) ex_effect_pop();
    press("stars");
    CHECK(ex_list_count(list)==1 && EQ(ex_list_key(list,0),"2"));
    press("save-stars");
    if(EQ(ex_effect_kind(),"scrollIntoView"))ex_effect_pop();
    CHECK(EQ(ex_effect_kind(),"saveFile") && strstr(ex_effect_args(),"1 image omitted") && strstr(ex_effect_args(),"Green tea"));
    ex_effect_pop();
    press("stars");
    CHECK(ex_shortcut(0,"f",2) && ex_prevented() && ex_take_focus_target()==find("search"));
    CHECK(ex_input(find("search"),"TEA"));
    CHECK(ex_list_count(list)==1 && EQ(ex_list_key(list,0),"2"));
    press("next-hit");
    press("read-here");
    int lines=find("detail");
    CHECK(ex_list_count(lines)==2 && EQ(ex_list_key(lines,0),"0"));
    CHECK(ex_list_bind(lines,1) && EQ(ex_text(find("matched-line")),"Green tea"));
    press("context");
    CHECK(ex_list_count(list)==3);
    press("read");
    int thread=find("thread");
    CHECK(ex_list_count(thread)==3 && ex_list_bind(thread,0) && EQ(ex_text(find("text-1")),"First"));
    press("details-1");
    CHECK(ex_shortcut(0,"End",0) && EQ(ex_text(find("body")),"Third"));
}
static void drain(void) {
    while (*ex_effect_kind()) ex_effect_pop();
}
static void player(void) {
    CHECK(EQ(ex_effect_kind(),"openPlaylist"));
    drain();
    CHECK(ex_open_document("{}",2) && text("Could not open your playlist")>=0);
    const char *q="{\"tracks\":["
       "{\"id\":\"a\",\"title\":\"A\",\"format\":\"WAV\",\"name\":\"a.wav\"},"
       "{\"id\":\"b\",\"title\":\"B\",\"format\":\"MP3\",\"name\":\"b.mp3\"},"
       "{\"id\":\"c\",\"title\":\"C\",\"format\":\"MP4\",\"name\":\"c.mp4\"}],\"seed\":3485638245}";
    CHECK(ex_open_document(q,(int)strlen(q)));
    int list=find("queue");
    CHECK(ex_list_count(list)==3 && EQ(ex_list_key(list,2),"c"));
    CHECK(text("A")>=0);
    int audio=find("audio");
    CHECK(EQ(ex_text(audio),"a") && EQ(style(audio,"paused"),"true"));
    press("toggle");
    CHECK(EQ(style(audio,"paused"),"false"));
    int revision=ex_list_version(list);
    CHECK(ex_video_event(audio,EX_DURATIONCHANGE,134.1,""));
    CHECK(ex_video_event(audio,EX_TIMEUPDATE,65.9,"") && text("1:05 / 2:14")>=0);
    CHECK(ex_list_version(list)==revision);
    press("mark");
    press("ahead10");
    CHECK(EQ(ex_effect_kind(),"fastSeek") && strstr(ex_effect_args(),"75"));
    drain();
    CHECK(ex_video_event(audio,EX_TIMEUPDATE,75,""));
    press("go-to-mark");
    CHECK(EQ(ex_effect_kind(),"fastSeek") && strstr(ex_effect_args(),"65"));
    drain();
    CHECK(ex_video_event(audio,EX_TIMEUPDATE,65,""));
    CHECK(ex_input(find("volume"),"40") && EQ(style(audio,"volume"),"0.4"));
    press("mute");
    CHECK(EQ(style(audio,"muted"),"true"));
    press("speed");
    CHECK(EQ(style(audio,"playbackRate"),"1.25"));
    CHECK(ex_video_event(audio,EX_MEDIA_ERROR,0,"playbackRate"));
    CHECK(EQ(style(audio,"playbackRate"),"1"));
    CHECK(ex_video_event(audio,EX_ENDED,0,""));
    CHECK(EQ(ex_text(audio),"b"));
    press("next");
    int video=find("video");
    CHECK(EQ(ex_text(video),"c"));
    press("expand");
    CHECK(find("queue")<0 && ex_shortcut(0,"Escape",0));
    CHECK(ex_list_bind(list,0));
    press("play-0");
    CHECK(EQ(ex_text(audio),"a"));
    drain();
    CHECK(ex_reorder(list,"c","b","tracks") && EQ(ex_list_key(list,1),"c"));
    press("undo-order");
    CHECK(EQ(ex_list_key(list,1),"b"));
    press("redo-order");
    CHECK(EQ(ex_list_key(list,1),"c"));
    press("restore-order");
    CHECK(EQ(ex_list_key(list,1),"b"));
    press("shuffle");
    CHECK(EQ(ex_list_key(list,0),"a") && EQ(ex_list_key(list,1),"c"));
    CHECK(ex_list_bind(list,2));
    press("move-2");
    CHECK(ex_list_bind(list,2));
    press("first-2");
    CHECK(EQ(ex_list_key(list,0),"b"));
    drain();
    press("save-playlist");
    CHECK(EQ(ex_effect_kind(),"saveFile") && strstr(ex_effect_args(),"b.mp3\\u000aa.wav\\u000ac.mp4\\u000a"));
    drain();
    CHECK(ex_shortcut(0,"End",0) && EQ(ex_take_focus_id(),"c"));
    press("stop-at-end");
    CHECK(ex_video_event(audio,EX_ENDED,0,"") && text("Finished")>=0);
}
static void sdui_demo(void) {
    CHECK(find("demo-remote-feed")>=0 && strstr(ex_demo_text(0),"Overview Feed"));
    CHECK(ex_demo_size(0)>100 && !memcmp(ex_demo_data(0),"X3RS",4));
    CHECK(!ex_demo_data(6) && !ex_demo_size(-1));
    CHECK(ex_demo_value(7)==1 && ex_demo_value(8)==0 && !*ex_demo_text(4));
    CHECK(ex_demo_action(1) && ex_demo_action(2));
    CHECK(ex_demo_value(7)==3 && ex_demo_value(8)==1 && strstr(ex_demo_text(1),"v3"));
    CHECK(ex_demo_action(3) && strstr(ex_demo_text(4),"FutureChartV9"));
    press("section-finance");
    CHECK(strstr(ex_demo_text(0),"Finance") && strstr(ex_demo_text(2),"finance, clicks=1"));
    press("section-study");
    CHECK(strstr(ex_demo_text(1),"Section: study"));
    press("nav-widgets");
    CHECK(find("demo-widget-quiz")>=0 && find("demo-widget-mortgage")>=0 && find("demo-remote-feed")==-1);
    for(int i=1;i<=2;++i) CHECK(ex_demo_size(i)>0 && !memcmp(ex_demo_data(i),"X3WD",4));
    CHECK(ex_demo_size(3)>0 && strstr((const char *)ex_demo_data(3),"mathWireBytes"));
    CHECK(ex_demo_value(3)>2528 && ex_demo_value(3)<2529);
    CHECK(ex_demo_slider(2,20) && ex_demo_value(3)>2982 && ex_demo_value(3)<2983);
    CHECK(!ex_demo_slider(0,1) && !ex_demo_slider(1,70));
    CHECK(!ex_demo_action(7) && strstr(ex_demo_text(5),"wire profile"));
    CHECK(ex_demo_action(4) && ex_demo_action(5) && ex_demo_action(4));
    CHECK(ex_demo_value(6)==3 && !ex_demo_action(4));
    CHECK(ex_demo_action(7) && strstr(ex_demo_text(9),"submit_quiz_score"));
    CHECK(ex_demo_action(6) && ex_demo_value(6)==0 && ex_demo_value(5)==0);
    press("nav-artifacts");
    CHECK(find("demo-artifact-preview")>=0 && strstr((const char *)ex_demo_data(4),"artifact_checkpoint"));
    CHECK(!strstr((const char *)ex_demo_data(4),"fetch("));
    CHECK(ex_go("/unknown") && find("not-found")>=0);
    press("not-found-home");
    CHECK(find("demo-remote-feed")>=0);
}
static void fieldbook(void) {
    CHECK(find("empty-list")>=0 && find("empty-editor")>=0);
    CHECK(!ex_book_restore("{}",2));
    CHECK(ex_book_focus(0) && ex_book_focus(1));
    press("new-note-btn");
    CHECK(ex_dialog()==find("new-entry-sheet"));
    CHECK(ex_input(find("sheet-title-input"),"Draft 1"));
    CHECK(ex_input(find("sheet-tags-input"),"test"));
    press("sheet-create");
    CHECK(ex_dialog()<0 && ex_book_version()>0 && !ex_book_dirty());
    CHECK(EQ(ex_text(find("editor-title")),"Draft 1"));
    CHECK(ex_input(find("editor-body"),"Bun chá\n![hello](data:image/png;base64,YQ==)"));
    CHECK(ex_book_dirty() && text("3 words")>=0);
    char saved[8192];
    CHECK(strlen(ex_book_data())<sizeof saved);
    snprintf(saved,sizeof saved,"%s",ex_book_data());
    CHECK(!ex_book_restore(saved,(int)strlen(saved)));
    ex_init();
    CHECK(ex_book_restore(saved,(int)strlen(saved)) && ex_book_dirty());
    CHECK(strstr(ex_text(find("editor-body")),"Bun chá"));
    int ver=ex_book_version();
    press("save-note");
    CHECK(!ex_book_dirty() && ex_book_version()>ver && strstr(ex_book_data(),"Bun chá"));
    press("preview-btn");
    CHECK(find("markdown-preview")>=0 && !ex_input(find("markdown-preview"),"x"));
    press("preview-btn");
    CHECK(ex_input(find("editor-title"),"Revert this"));
    press("revert-note");
    CHECK(!ex_book_dirty() && EQ(ex_text(find("editor-title")),"Draft 1"));
    press("pin-btn");
    CHECK(ex_book_dirty() && ex_timer_fire(0) && !ex_book_dirty());
    press("folder-pinned");
    CHECK(EQ(ex_text(find("editor-title")),"Draft 1"));
    press("duplicate-btn");
    CHECK(EQ(ex_text(find("editor-title")),"Draft 1 (Copy)"));
    press("delete-btn");
    press("delete-cancel");
    CHECK(ex_dialog()<0 && strstr(ex_book_data(),"(Copy)"));
    press("delete-btn");
    press("delete-confirm-btn");
    CHECK(ex_dialog()<0 && !strstr(ex_book_data(),"(Copy)"));
    CHECK(ex_input(find("search-input"),"unrelated"));
    CHECK(text("No matching notes")>=0);
    press("clear-search");
    CHECK(text("25:00")>=0);
    press("timer-toggle");
    CHECK(ex_timer_fire(0) && text("24:59")>=0);
    press("timer-reset");
    press("mode-short");
    CHECK(text("05:00")>=0);
}

static void file_reply(int slot,const char *s) {
    int token=ex_files_token(slot);
    CHECK(token>0 && ex_files_reply(slot,token,s,(int)strlen(s)));
    CHECK(!ex_files_reply(slot,token,s,(int)strlen(s)));
}
static void files(void) {
    const char *page="{\"location\":\"Demo\",\"up\":\"\",\"skipped\":0,\"entries\":["
        "{\"id\":\"p\",\"name\":\"z.png\",\"file\":true,\"size\":3300000000,\"modified\":1709164800000},"
        "{\"id\":\"d\",\"name\":\"Books\",\"folder\":true},"
        "{\"id\":\"f\",\"name\":\"a.md\",\"file\":true,\"size\":2048}]}";
    CHECK(ex_files_token(0)>0 && strstr(ex_files_args(0),"\"id\":\"\""));
    CHECK(!ex_files_token(-1) && !ex_files_token(3));
    file_reply(0,"{}");
    CHECK(text("Cannot open this folder")>=0);
    press("refresh");
    file_reply(0,page);
    int list=find("entries");
    CHECK(ex_list_count(list)==3 && EQ(ex_list_key(list,0),"f"));
    CHECK(ex_list_bind(list,0) && text("a.md")>=0 && text("2 KiB")>=0);
    press("open-0");
    CHECK(EQ(ex_take_focus_id(),"preview"));
    CHECK(ex_list_bind(list,2) && ex_mouse_press(list+1,1));
    CHECK(text("3 selected on this page")>=0);
    CHECK(ex_list_bind(list,1) && ex_mouse_press(list+1,2));
    CHECK(text("2 selected on this page")>=0 && text("3.1 GiB")>=0);
    while (*ex_effect_kind())ex_effect_pop();
    press("copy-range");
    CHECK(EQ(ex_effect_kind(),"copyText") && strstr(ex_effect_args(),"a.md") && strstr(ex_effect_args(),"z.png"));
    ex_effect_pop();
    press("clear-range");
    press("newest");
    CHECK(ex_list_bind(list,0) && text("2024-02-29 00:00 UTC")>=0 && text("3.1 GiB")>=0);
    CHECK(ex_event(list+1,256,""));
    press("preview");
    CHECK(strstr(ex_files_args(2),"\"p\""));
    file_reply(2,"{\"source\":\"p\",\"width\":32,\"height\":28}");
    CHECK(text("32 × 28")>=0 && EQ(ex_text(find("photo")),"p"));
    press("expand");
    press("collapse");
    press("photos");
    CHECK(find("thumb-0")>=0 && EQ(ex_text(find("thumb-0")),"p"));
    tap("List");
    press("newest");
    CHECK(ex_list_bind(list,1) && ex_press(list+1));
    CHECK(strstr(ex_files_args(0),"\"d\""));
    file_reply(0,"{\"location\":\"Demo / Books\",\"up\":\"\",\"entries\":[]}");
    press("back");
    file_reply(0,page);
    CHECK(strstr(ex_text(find("detail")),"Books"));
    CHECK(ex_input(find("filter"),"A.MD"));
    CHECK(ex_list_count(list)==1 && ex_list_bind(list,0));
    press("open-0");
    press("preview");
    file_reply(1,"\"# File\"");
    CHECK(text("# File")>=0);
    press("expand");
    press("format");
    CHECK(EQ(style(find("content"),"markup"),"markdown"));
    press("expand");
    CHECK(ex_input(find("filter"),"note"));
    press("find-text");
    CHECK(strstr(ex_files_args(0),"\"inText\":true"));
    file_reply(0,"{\"location\":\"Demo\",\"up\":\"\",\"entries\":[{\"id\":\"f\",\"file\":true,"
        "\"name\":\"a.md\",\"line\":1,\"excerpt\":\"Note\"}]}");
    CHECK(ex_list_bind(list,0) && text("1 · Note")>=0);
    press("open-0");
    press("preview");
    file_reply(1,"\"Note\\r\\nmore\\rNOTE\"");
    press("expand");
    CHECK(text("1 of 2 · Line 1")>=0);
    while (*ex_effect_kind())ex_effect_pop();
    press("next-line");
    CHECK(text("2 of 2 · Line 3")>=0);
    int reader=find("reader");
    CHECK(ex_list_count(reader)==3 && ex_list_offset(reader,2)==52);
    CHECK(ex_list_bind(reader,2) && text("NOTE")>=0);
    ex_init();
    static char data[131072];
    int n=snprintf(data,sizeof data,"{\"location\":\"Large\",\"entries\":[");
    for(int i=0;i<1024;++i)n+=snprintf(data+n,sizeof data-n,"%s{\"name\":\"file-%04d\",\"id\":\"row%d\",\"file\":true}",i?",":"",i,i);
    snprintf(data+n,sizeof data-n,"]}");
    file_reply(0,data);
    CHECK(ex_list_count(list)==128);
    CHECK(ex_shortcut(0,"a",2) && text("128 selected on this page")>=0);
    press("clear-range");
    press("all-names");
    int all=find("names");
    CHECK(ex_list_count(all)==1024 && ex_list_bind(all,900) && text("file-0900")>=0);
    CHECK(ex_list_offset(all,900)==36000);
    press("pick-900");
    file_reply(0,data);
    CHECK(text("Page 8")>=0 && strstr(ex_text(find("detail")),"file-0900"));
}

static void sheet_reply(int slot,const char *json) {
    int token=ex_sheet_token(slot);
    CHECK(token>0 && ex_sheet_reply(slot,token,json,(int)strlen(json)));
    CHECK(!ex_sheet_reply(slot,token,json,(int)strlen(json)));
}
static void sheet(void) {
    const char *reply="{\"start\":0,\"firstFormula\":2,\"forward\":[],\"columns\":[\"A\"],"
        "\"rows\":[{\"index\":0,\"cells\":[{\"address\":\"A1\",\"source\":\"9\",\"result\":\"\","
        "\"issue\":false,\"numeric\":true,\"sourceBytes\":2,\"valueBytes\":2}]},"
        "{\"index\":1,\"cells\":[{\"address\":\"A2\",\"source\":\"5\",\"result\":\"\","
        "\"issue\":false,\"numeric\":true,\"sourceBytes\":4,\"valueBytes\":4}]}],"
        "\"limits\":[],\"formulas\":0,\"errors\":[],\"error\":\"\",\"tsv\":\"9\\n5\"}";
    CHECK(EQ(ex_sheet_args(0),"[]") && !ex_sheet_token(1) && !ex_sheet_token(-1));
    sheet_reply(0,"{\"text\":\"9\\n5\",\"csv\":false}");
    CHECK(strstr(ex_sheet_args(1),"[],false,[],0]"));
    sheet_reply(1,reply);
    CHECK(EQ(ex_text(find("address")),"A1"));
    int list=find("grid");
    CHECK(ex_list_count(list)==2 && ex_list_bind(list,1));
    CHECK(EQ(ex_text(find("value-A2")),"5"));
    CHECK(ex_mouse_press(find("A2"),1));
    CHECK(text("Sum 14 · Avg 7 · 2 numbers")>=0);
    press("sort");
    CHECK(EQ(ex_sheet_args(2),"[[\"9\",\"5\"]]"));
    sheet_reply(2,"{\"ascending\":\"10\",\"descending\":\"\"}");
    CHECK(ex_disabled(find("descending")));
    press("cancel-sort");
    CHECK(ex_shortcut(0,"Escape",0));
    CHECK(ex_input(find("draft"),"=1+2"));
    press("commit");
    CHECK(strstr(ex_sheet_args(1),"\"text\":\"=1+2\"") && ex_disabled(find("undo")));
    sheet_reply(1,"{}");
    CHECK(find("failed")>=0);
    press("retry");
    sheet_reply(1,reply);
    press("undo");
    CHECK(strstr(ex_sheet_args(1),"[],false,[],0]"));
    sheet_reply(1,reply);
    press("redo");
    CHECK(strstr(ex_sheet_args(1),"\"text\":\"=1+2\""));
    sheet_reply(1,reply);
    CHECK(ex_event(0,131072,"") && ex_prevented());
    press("keep");
    CHECK(ex_input(find("find"),"a1:a2"));
    press("go-to");
    CHECK(EQ(ex_text(find("range")),"A1:A2"));
    press("export");
    while(*ex_effect_kind() && !EQ(ex_effect_kind(),"saveFile"))ex_effect_pop();
    CHECK(EQ(ex_effect_kind(),"saveFile") && strstr(ex_effect_args(),"Table.tsv"));
    ex_effect_pop();
}

static void shop(void) {
    CHECK(ex_ready() && text("Alder & Spindle")>=0 && text("Breakwater Jacket")>=0);
    CHECK(EQ(ex_location(),"/") && find("best-seller-9")>=0);
    press("collection-chip-0");
    CHECK(EQ(ex_location(),"/collection/outer-layers"));
    int grid=find("product-grid");
    CHECK(ex_list_count(grid)==12 && ex_list_bind(grid,0));
    CHECK(text("Hearthline Jacket")>=0 && find("product-card-1")>=0);
    CHECK(ex_shop_more(grid) && ex_list_count(grid)==24);
    CHECK(ex_shop_more(grid) && ex_shop_more(grid) && !ex_shop_more(grid));
    CHECK(ex_list_count(grid)==42 && ex_list_bind(grid,41) && find("product-card-83")>=0);
    press("sort-price-asc");
    CHECK(ex_list_count(grid)==12 && ex_list_bind(grid,0));
    press("sort-featured");
    CHECK(ex_list_bind(grid,0));
    press("product-card-0");
    CHECK(EQ(ex_location(),"/product/hearthline-jacket"));
    CHECK(find("tabs")<0 && find("tab-search")<0);
    CHECK(EQ(ex_text(find("product-price")),"$123.58"));
    CHECK(ex_shop_scroll(find("product-carousel"),375,375));
    press("option-Finish-Slate");
    CHECK(EQ(ex_text(find("option-label-Finish")),"Slate"));
    press("add-to-cart");
    CHECK(EQ(ex_location(),"/cart") && text("Slate")>=0);
    CHECK(find("checkout")>=0 && EQ(style(find("checkout"),"href"),""));
    press("qty-inc-0");
    CHECK(EQ(ex_text(find("cart-subtotal")),"$247.16"));
    press("qty-dec-0");
    press("qty-dec-0");
    CHECK(find("cart-empty")>=0);
    press("start-shopping");
    CHECK(EQ(ex_location(),"/"));
    press("tab-search");
    int entry=-1;
    for(int j=0;j<ex_count();++j)
        if(ex_visible(j) && EQ(ex_tag(j),"item-entry"))entry=j;
    CHECK(entry>=0 && ex_input(entry,"  jkt-12 "));
    CHECK(EQ(ex_text(find("search-input")),"JKT-12"));
    CHECK(ex_timer_delay(0)==300 && ex_timer_fire(0));
    int results=find("search-results");
    CHECK(ex_list_count(results)>0 && ex_list_bind(results,0));
    CHECK(text("Hearthline Jacket")>=0);
    CHECK(ex_input(find("search-input"),"Jacket") && ex_timer_fire(0));
    CHECK(text("81 results")>=0 && ex_list_count(results)==24);
    CHECK(ex_shop_more(results) && ex_shop_more(results) && ex_shop_more(results));
    CHECK(ex_list_count(results)==81 && ex_list_bind(results,80) && find("search-result-80")>=0);
    CHECK(ex_input(find("search-input"),"unknown term") && ex_timer_fire(0) && text("0 results")>=0);
    CHECK(ex_go("/products/breakwater-jacket") && text("Breakwater Jacket")>=0);
    CHECK(ex_go("/product/missing") && find("error-state")>=0);
}
