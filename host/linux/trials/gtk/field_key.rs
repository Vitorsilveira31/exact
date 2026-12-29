use super::gdk;

pub(super) fn field_key(key: gdk::Key, mods: gdk::ModifierType) -> Option<String> {
    use gdk::ModifierType as M;
    if mods.intersects(M::CONTROL_MASK | M::ALT_MASK | M::SUPER_MASK | M::META_MASK | M::HYPER_MASK)
    {
        return None;
    }
    super::keydown::editing_name(key)
}
