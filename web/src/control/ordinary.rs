//! Native adoption on pages with interfering control bindings.
use super::{pick, Hooks};
use crate::control_emission::{optional, when};

// Firefox can restore fields during parsing without an input event. Capture
// edits before the first field and release the listener at activation.
pub(super) const RELOAD_EDITS: &str = "<script>{const s=document.currentScript,r=s.parentNode;\
    if(performance.getEntriesByType('navigation')[0]?.type==='reload'){\
      const edits=new WeakSet(),mark=e=>edits.add(e.target);\
      r.addEventListener('input',mark,true);\
      r._draftEdits=()=>{r.removeEventListener('input',mark,true);delete r._draftEdits;return edits};\
    }s.replaceWith('')}</script>";

impl Hooks {
    pub(crate) fn ordinary_inputs_only(&self) -> bool {
        self.ordinary && self.text_reader_only() && self.all_read()
    }

    pub(super) fn ordinary_adoption(&self) -> String {
        let (focused, queued, fields, guard) = if self.ordinary_inputs_only() {
            ("last=[n,p];", "[n,p]", "[n,p]", "")
        } else {
            (
                "if(n._input)last=[n,true,false,p];",
                "[n,!!n._input,!!n._change,p]",
                "[n,in_,ch,p]",
                pick(self.input, "if(in_)"),
            )
        };
        let input = "controlRun(n,{type:'input',_early:true,stopPropagation(){}},n._input,p);";
        let run_input = pick(self.input, input);
        let start = self.early_start();
        let run_change = pick(
            self.change,
            "if(ch)controlRun(n,{type:'change',_early:true,stopPropagation(){}},n._change,p);",
        );
        let hold_offer = pick(
            self.text && self.change,
            "else if(n._change){n._edit=(n._edit||0)+1;p.edit=n._edit;controlOffer(n,p);}",
        );
        let opening_edit = if self.change {
            "(r._ed.type==='input'||r._ed.type==='change'&&n._change)"
        } else {
            "r._ed.type==='input'"
        };
        let bound_val = pick(self.unbound_text, "value!==undefined&&");
        let persisted = when(self.persisted_text);
        let reload = persisted(if self.upgrades {
            "const upgrades=r._draftEdits?.upgrades,edited=r._draftEdits?.();\
             if(upgrades)for(const [field,n]of upgrades)if(edited.has(field))edited.add(n);"
        } else {
            "const edited=r._draftEdits?.();"
        });
        let restored = persisted("edited&&n.hasAttribute('data-exact-persist')?!edited.has(n):");
        let [item, reading, discrete] =
            if self.checked || self.range || self.calendar || self.select {
                [
                    "n,v,s",
                    "[n,value,shape,p]",
                    "if(n._control!==2){controlPublish(n,value,shape);continue;}",
                ]
            } else {
                ["n,v", "[n,value,p]", ""]
            };
        let unread = optional(self.unread_row, || {
            format!("if(!n._input&&!n._change){{if({bound_val}cur!==value)controlRepair(n,true);continue;}}")
        });
        let editable_guard = pick(
            self.editable,
            "if(!n._input&&!n._change&&!n.readOnly)continue;",
        );
        let deliver = format!("{start}{guard}{run_input}{run_change}");
        // A text that the page kept runs at its turn among the choices and presses, with the value
        // that the field had then. An event that is still on its way delivers the last one itself.
        // A change-only reader leaves its last focused draft for the native change event.
        // `sent` is the focused field once its last text has run, which the next press releases.
        let reader = if self.change {
            "&&(n._input||n._change&&!p.change&&p===t.last&&n===active)"
        } else {
            pick(!self.ordinary_inputs_only(), "&&n._input")
        };
        let ran = pick(self.change, "(n._input||p.change)&&");
        let [read, kept] = pick(
            self.picks,
            [
                "const picks=r._picks,held=picks?.held;".to_owned(),
                format!(
                    "if(t){{\
                       if(r._ed?.target===n&&{opening_edit})picks.delete(t.n);\
                       else if(cur!==t.last.value)picks.set(t.n,t.last={{t,value:cur,input:1,change:n!==active}});\
                       t.run=p=>{{{start}if(p.input{reader}){{{input}}}{}if({ran}n===active&&p===t.last&&p.value===n.value)picks.sent=n;}};\
                     }}",
                    pick(self.change, "if(p.change&&n._change)controlRun(n,{type:'change',_early:true,stopPropagation(){}},n._change,p);"),
                ),
            ],
        );
        let (lookup, open, close, logged) =
            pick(self.picks, ("const t=held?.get(n);", "!t&&(", ")", "||t"));
        // Activation holds at most the focused field it queued, and nothing holds a field
        // later, so only that field listens for the key or blur that releases it.
        format!(
            "let controlEarly=[];\
             function controlActivate(){{\
               {reload}\
               const items=controlEarly;controlEarly=null;if(!items?.length)return;\
               {read}\
               const active=document.activeElement,reads=items.map(([{item}])=>[{item},controlRead(n)]),deliveries=[];let last;\
               for(const {reading}of reads){{\
                 {discrete}\
                 n.model=value;const cur=p.value,cold=n.defaultValue;\
                 {lookup}\
                 if({open}{restored}cur===cold{close}){{if({bound_val}cur!==value)controlRepair(n,true);continue;}}\
                 {editable_guard}\
                 {unread}\
                 {kept}\
                 const seen=cur===value||r._ed?.target===n&&{opening_edit}{logged};\
                 if(n===active){{n._hold=true;n.addEventListener('keyup',e=>{{if(!e.isComposing)controlRelease(n);}});n.addEventListener('blur',()=>controlRelease(n));if(!seen){focused}{hold_offer}continue;}}\
                 if(seen)continue;\
                 deliveries.push({queued});\
               }}\
               if(last)deliveries.push(last);\
               for(const {fields}of deliveries){{{deliver}}}\
             }}"
        )
    }
}
