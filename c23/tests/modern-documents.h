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
