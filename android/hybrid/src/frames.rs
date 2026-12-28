//! The pages of an app's `iframe`s and the commands to them, after the video records of a scene.
use crate::{
    delta::{push_str, push_u32, MASK_META_STR},
    Session,
};
use exact_core_engine::FrameCommand::{Clear, Navigate, Reload, Reply, Stop, Traverse};
use exact_core_engine::HostCommand::Frame;
use exact_core_plan::{node_bindings, vocab::PropId, BindingKey, FRAME_EVENTS};
use exact_scene::{Target, WebViewSource};

impl Session {
    pub(crate) fn encode_frames(&mut self, buf: &mut Vec<u8>, entries: &[(u32, u8)]) {
        let plan = self.engine.plan();
        let header = &self.snapshot.header;
        for &(id, mask) in entries {
            if mask & MASK_META_STR == 0 {
                continue;
            }
            let Some((_, source)) = self.snapshot.row::<WebViewSource>(id) else {
                continue;
            };
            let target = Target::new(
                header.revision,
                id,
                self.snapshot.item(id).unwrap().node.generation,
            );
            let Some(site) = self.engine.webview_policy(header.session, target) else {
                continue;
            };
            let node = plan.node(exact_plan::NodesId(site - 1));
            let text = |prop| {
                let mut bindings = node_bindings(plan, &node);
                bindings.find(|b| b.is_prop(prop))?.direct_text(plan)
            };
            // A partition runs scripts as a browser tab does. A computed name that is none gets a
            // mark that the page host refuses, so the page never uses the storage of the app.
            let has = node_bindings(plan, &node).any(|b| b.is_prop(PropId::Partition));
            let (source, name) = match source.split_once('\n') {
                Some((source, name)) if has => (source, name),
                _ => (source.as_str(), ""),
            };
            let partition = has.then(|| exact_core_link::reader::kept(name).unwrap_or("?"));
            let origins = text(PropId::MessageOrigins);
            let scripts = partition.is_some() || text(PropId::Sandbox) == Some("allow-scripts");
            let tab = partition.is_some() || origins.is_some();
            buf.extend_from_slice(b"EXWF");
            push_u32(buf, id);
            let fits = exact_core_plan::presentation::fits_document(plan, &node);
            let mut flags = u8::from(scripts) | u8::from(fits) << 7;
            for id in node.handlers.iter() {
                let event = plan.handler(id).event;
                if let Some(row) = FRAME_EVENTS.iter().position(|e| *e == event) {
                    flags |= 2 << row;
                }
            }
            buf.push(flags | if tab { 64 } else { 0 });
            push_str(buf, source);
            if tab {
                push_str(buf, partition.unwrap_or_default());
                push_str(buf, origins.unwrap_or_default());
                let opens = exact_core_plan::handles(plan, &node, exact_plan::EventKind::Newwindow);
                buf.push(u8::from(opens));
            }
        }
        self.host_commands.retain(|command| {
            let Frame(id, command) = command else {
                return true;
            };
            let (kind, delta, url) = match command {
                Reload => (0, 0, ""),
                Navigate(url) => (1, 0, &**url),
                Traverse(delta) => (2, *delta, ""),
                Stop => (3, 0, ""),
                Reply(message, text) => (4, *message, &**text),
                Clear => (5, 0, ""),
            };
            buf.extend_from_slice(b"EXWR");
            push_u32(buf, *id);
            buf.push(kind);
            push_u32(buf, delta as u32);
            push_str(buf, url);
            false
        });
    }
}
