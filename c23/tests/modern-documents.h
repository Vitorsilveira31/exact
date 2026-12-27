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
