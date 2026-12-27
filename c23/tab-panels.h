#ifdef EX_TAB_PANELS
// Contract.Tabs selects from the mounted tree in preorder. A nested route
// belongs to its parent's zone, but its own children do not.
typedef struct { int node, root; bool *open; } TabPanel;
static bool tab_role(const Node *n,const char *role) {
    return n->visible && n->role && equal(n->role,role);
}
static bool tab_zone(const Node *nodes,int node,int root) {
    for (int i=nodes[node].parent;i>=0;i=nodes[i].parent) {
        if (i==root) return true;
        if (nodes[i].nav_key || nodes[i].list_rows) return false;
    }
    return false;
}
static int tab_target(const Node *nodes,int count,int root,const char *id) {
    for (int i=root+1;i<count;++i)
        if (tab_role(&nodes[i],"tabpanel") && nodes[i].dom_id &&
            equal(nodes[i].dom_id,id) && tab_zone(nodes,i,root)) return i;
    return -1;
}
static bool tab_marked(const Node *nodes,int count,const char *id) {
    for (int i=0;i<count;++i) {
        if (!nodes[i].visible || !nodes[i].selected || !nodes[i].controls ||
            !equal(nodes[i].controls,id)) continue;
        int j=nodes[i].parent;
        while (j>=0 && !nodes[j].list_rows) j=nodes[j].parent;
        if (j<0) return true;
    }
    return false;
}
static bool open_root_panels(const Node *nodes,int count,const TabPanel *panels,int root) {
    bool linked[EX_TAB_PANELS]={0}, found=false, held=false;
    int first=-1, selected=-1;
    for (int list=root+1;list<count && !found;++list) {
        if (!tab_role(&nodes[list],"tablist") || nodes[list].list_rows ||
            !tab_zone(nodes,list,root)) continue;
        // Only the first tablist with a link counts. A dynamic role may
        // hold the key even though its own contents are never deferred.
        for (int tab=list+1;tab<count;++tab) {
            const Node *n=&nodes[tab];
            if (n->parent!=list || !tab_role(n,"tab") || !n->controls) continue;
            int target=tab_target(nodes,count,root,n->controls);
            if (target<0) continue;
            found=true;
            for (int i=target+1;i<count && !held && !nodes[target].list_rows;++i)
                if (nodes[i].parent==target && nodes[i].visible && nodes[i].nav_key &&
                    equal(nodes[i].nav_key,nodes[root].nav_key)) held=true;
            for (int p=0;p<EX_TAB_PANELS;++p) if (panels[p].node==target) {
                linked[p]=true;
                if (!*panels[p].open) {
                    if (first<0) first=p;
                    if (selected<0 && tab_marked(nodes,count,n->controls)) selected=p;
                }
                break;
            }
        }
    }
    int chosen=held ? -1 : selected>=0 ? selected : first;
    bool changed=false;
    for (int i=0;i<EX_TAB_PANELS;++i) {
        TabPanel p=panels[i];
        if (p.root==root && nodes[p.node].visible && !*p.open && (!linked[i] || i==chosen)) {
            *p.open=true;
            changed=true;
        }
    }
    return changed;
}
static bool open_panels(const Node *nodes,int count,const TabPanel *panels) {
    bool checked[EX_TAB_PANELS]={0}, changed=false;
    for (int i=0;i<EX_TAB_PANELS;++i) {
        TabPanel p=panels[i];
        if (!nodes[p.node].visible) *p.open=false;
        else if (!*p.open) {
            int j=0;
            while (j<i && panels[j].root!=p.root) ++j;
            if (!checked[j]) {
                checked[j]=true;
                changed|=open_root_panels(nodes,count,panels,p.root);
            }
        }
    }
    return changed;
}
#endif
