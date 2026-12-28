use super::gdk;

pub(super) fn field_key(key: gdk::Key, mods: gdk::ModifierType) -> Option<String> {
    use gdk::{Key as K, ModifierType as M};
    if mods.intersects(M::CONTROL_MASK | M::ALT_MASK | M::SUPER_MASK | M::META_MASK | M::HYPER_MASK)
    {
        return None;
    }
    let name = match key {
        K::Return | K::KP_Enter => "Enter",
        K::BackSpace => "Backspace",
        K::Delete | K::KP_Delete => "Delete",
        K::Tab | K::ISO_Left_Tab => "Tab",
        K::Up | K::KP_Up => "ArrowUp",
        K::Down | K::KP_Down => "ArrowDown",
        K::Left | K::KP_Left => "ArrowLeft",
        K::Right | K::KP_Right => "ArrowRight",
        K::Home | K::KP_Home => "Home",
        K::End | K::KP_End => "End",
        K::Page_Up | K::KP_Page_Up => "PageUp",
        K::Page_Down | K::KP_Page_Down => "PageDown",
        _ => {
            return key
                .to_unicode()
                .filter(|c| !c.is_control())
                .map(|c| c.to_string())
        }
    };
    Some(name.into())
}
