// Check source values not asserted in the upstream scripts.
// Goldens from Rust routines in semantics/difftest/src/. For
// each "corpus/<file>.contract: <test title>" use lib.rs::seed_of, then
// oracle.rs::hash(seed, "source(canonical_args)") and generate with
// rng.rs::Rng::new(hash) and the declared shape. observe.rs::value spells
// primitive arguments, including +0 and -0. Check the UI after the scripted
// inputs and on repeat queries, without altering the fixture or its seed.
#define main run_script
#include "../headless.c"
#undef main

static int failures;
static void expect(const char *id, const char *wanted) {
    int i=find(id);
    if (i<0 || strcmp(ex_text(i),wanted)) {
        fprintf(stderr,"expected %s = '%s', got '%s'\n",id,wanted,i<0 ? "<missing>" : ex_text(i));
        ++failures;
    }
}

int main(int argc, char **argv) {
    if (argc!=2 || run_script()) return 1;
    if (!strcmp(argv[1],"primitive")) {
        // count, title, enabled, lookup for q="c", then "a" and "b".
        expect("n","100"); expect("s","0"); expect("flag","false"); expect("maybe","(none)");
        if (!ex_input(find("q"),"a")) return 1;
        expect("n","100"); expect("s","ü"); expect("flag","true"); expect("maybe","-");
        if (!ex_input(find("q"),"b")) return 1;
        expect("n","5"); expect("s"," padded "); expect("flag","true"); expect("maybe"," padded ");
    } else if (!strcmp(argv[1],"forged")) {
        // Reboot with the last script seed. Refused state replacement,
        // navigation and reads leave the current visit and history intact.
        ex_init();
        if (!ex_ready() || !ex_press(find("push-post"))) return 1;
        const char *invalid[]={"adopt","push-forged","read-forged","depth-forged"};
        for (int i=0;i<4;++i) {
            int node=find(invalid[i]);
            if (node<0 || ex_press(node) || !ex_ready() || !ex_can_back()) return 1;
            expect("id","1");
            expect("url","/post/1");
        }
        if (!ex_press(find("save")) || !ex_press(find("back")) || ex_can_back()) return 1;
        expect("url","/");
        if (!ex_press(find("restore")) || !ex_can_back()) return 1;
        expect("id","1");
        expect("url","/post/1");
        if (!ex_press(find("back")) || ex_can_back()) return 1;
        expect("url","/");
    } else if (!strcmp(argv[1],"device-facts")) {
        if (!ex_page_online(0) || !ex_viewport(640,480,1,1)) return 1;
        expect("direct-a","true offline 6");
        expect("label-b","true offline true offline");
        expect("fill-a","true offline");
        if (!ex_press(find("update-a")) || !ex_page_online(1)) return 1;
        expect("shown-a","true offline true offline");
        expect("shown-b","true online true online");
        expect("direct-b","true online 6");
    } else if (!strcmp(argv[1],"each")) {
        // After add, drop and twice, receive("b","callback") occurs twice.
        expect("phases","ü,Hello,a,b,ü"); expect("count","4 2");
        if (!ex_press(find("add"))) return 1;
        expect("phases","ü,Hello,a,b,ü,a,b"); expect("count","5 2");
    } else if (!strcmp(argv[1],"resource-in-rows")) {
        // posts() returns three rows. Only the third author's flag is true.
        expect("verified","1/3"); expect("likes","2+-5+246.912");
        expect("author-0","x y"); expect("tags-0","ab#a,b#日本#ü");
        expect("author-1","ü"); expect("tags-1","\"q\"#日本#b#ab");
        expect("author-2"," padded "); expect("tags-2","Hello#-");
        if (find("check-0")>=0 || find("check-1")>=0) return 1;
        expect("check-2","✓");
    } else if (!strcmp(argv[1],"record-args")) {
        // search({"x",4},some(1)) then limits 5 and 6, same cursor.
        expect("ids"," padded ");
        if (!ex_press(find("more"))) return 1;
        expect("ids","");
        if (!ex_press(find("more"))) return 1;
        expect("ids","a,-,a,b");
    } else if (!strcmp(argv[1],"resource-chain")) {
        // page("") -> {"a",13}, page("a/") -> {"\"q\"",11}.
        expect("cursor","a/"); expect("total","24");
        if (!ex_input(find("start"),"b")) return 1;
        expect("cursor"," padded /b"); expect("total","142");
        if (!ex_input(find("start"),"a")) return 1;
        expect("cursor"," padded /a"); expect("total","1e+300");
    } else if (!strcmp(argv[1],"resource-arg-signed-zero")) {
        // items(n0000000000000000) and items(n8000000000000000).
        expect("n","1");
        if (!ex_press(find("negate"))) return 1;
        expect("n","4");
        if (!ex_press(find("negate"))) return 1;
        expect("n","1");
    } else if (!strcmp(argv[1],"send-in-branch")) {
        // save({"t",false},some(3)), then savePinned({"t",true}).
        expect("id","\"q\"");
        if (!ex_press(find("pin")) || !ex_press(find("save"))) return 1;
        expect("id","-");
    } else if (!strcmp(argv[1],"queue-two-sends")) {
        // The script drained ping("second",1). A raw press lands
        // ping("first",2) and leaves its successor for the next turn.
        expect("label","😀");
        if (!ex_press(find("twice"))) return 1;
        expect("label","x y");
    } else if (!strcmp(argv[1],"keyed-reorder")) {
        // items(0) and items(1) yield distinct singletons, then items(2)
        // contains three new IDs. Returning to a removed key starts fresh.
        expect("cell-0","ü#0");
        if (!ex_press(find("hit-0"))) return 1;
        expect("cell-0","ü#1");
        if (!ex_press(find("prev"))) return 1;
        expect("cell-0","😀#0");
        if (!ex_press(find("next"))) return 1;
        expect("cell-0","ü#0");
    } else if (!strcmp(argv[1],"input-in-rows")) {
        // The fixture selects the longer of two generated lists. Its first
        // field edits row state, the second forwards the index and string.
        expect("echo-0","zero again");
        if (!ex_input(find("report-0"),"forwarded")) return 1;
        expect("last","0=forwarded");
        expect("echo-0","zero again");
    } else if (!strcmp(argv[1],"bool-keys")) {
        // items(2) is the longest list, keyed false, false, true, true.
        // The script flips all four keys twice and hits the first false
        // occurrence while the two pairs are swapped.
        expect("row-0","0:2"); expect("row-1","1:2");
        expect("row-2","2:0"); expect("row-3","3:0");
        if (!ex_press(find("toggle"))) return 1;
        expect("row-0","0:0"); expect("row-1","1:0");
        expect("row-2","2:2"); expect("row-3","3:2");
    } else return 1;
    return failures!=0;
}
