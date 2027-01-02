// contract/cli/src/properties.rs; source, AST and deduplication storage use the session arena.
#include "properties-sidecar.h"
#include "../../base/file.h"

struct property_sidecar_result properties_sidecar_read(struct slice app_directory) {
    struct property_sidecar_result out={};
    struct slice path=path_join(app_directory,TEXT("app.test.contract"));
    struct slice text={}; struct file_error fe={};
    if(!file_read_text(path,&text,&fe)) {
        if(fe.kind==FILE_NOT_FOUND) { out.ok=true; out.missing=true; return out; }
        out.error=format("app.test.contract: {}",fe.text); return out;
    }
    struct ast_file parsed={}; struct syntax_error se={};
    if(!parser_parse(text,&parsed,&se)) { out.error=format("app.test.contract: {}",se.message); return out; }
    EACH(property,parsed.properties) {
        if(!property->lines.count) continue;
        bool supported=true;
        EACH(line,property->lines)
            supported &= line->form.kind==PROPERTY_FORM_ONLY_WRITES || line->form.kind==PROPERTY_FORM_EXPR;
        if(supported) PUSH(&out.properties,*property);
    }
    out.ok=true;
    return out;
}
void properties_declarations_add(struct property_decl_ref_list *out, const struct ast_component *component,
                                 const struct property_decl_list *properties) {
    EACH(property,*properties) {
        bool duplicate=false;
        EACH(prior,*out) {
            bool same_component = prior->component == component;
            if (prior->component && component)
                same_component = slice_equal(prior->component->name, component->name);
            duplicate |= same_component && slice_equal(prior->property->name,property->name);
        }
        if(!duplicate) PUSH(out,((struct property_decl_ref){component,property}));
    }
}
void properties_declarations_sidecar(struct property_decl_ref_list *out, const struct ast_component *root_component,
                                     const struct property_decl_list *sidecar) {
    properties_declarations_add(out,root_component,sidecar);
}
