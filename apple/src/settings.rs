//! Preferences for named Apple apps (LLP 1172.009 E3, E4).
use core_foundation::{base::TCFType, propertylist::CFPropertyList, string::CFString};
use core_foundation_sys::{
    bundle::{CFBundleGetIdentifier, CFBundleGetMainBundle},
    preferences::{
        kCFPreferencesCurrentApplication, CFPreferencesCopyAppValue, CFPreferencesSetAppValue,
    },
    string::CFStringRef,
};
use exact_core_plan::RootSettings;
use exact_plan::{Plan, SlotsId, Value};
use exact_plan_observe::{not_saved, restore_state, save, PERSIST_LIMIT};
use std::sync::Arc;

#[cfg(all(exact_host_appkit, exact_root_settings))]
mod probe;

pub(super) fn install(engine: &mut crate::CoreEngine) {
    if let Some(store) = store() {
        engine.set_root_settings(store);
    }
}

/// The app's preferences, or the directory that a macOS probe names. None without a bundle.
pub fn store() -> Option<Arc<dyn RootSettings>> {
    let preferences = preferences()?;
    #[cfg(all(exact_host_appkit, exact_root_settings))]
    if let Some(directory) = probe::directory() {
        return Some(Arc::new(probe::Probe(preferences, directory)));
    }
    Some(Arc::new(preferences))
}

fn preferences() -> Option<Preferences> {
    // SAFETY: Get returns a borrowed reference. Retain it only for conversion.
    let bundle = unsafe {
        let main = CFBundleGetMainBundle();
        if main.is_null() {
            return None;
        }
        let id = CFBundleGetIdentifier(main);
        if id.is_null() {
            return None;
        }
        CFString::wrap_under_get_rule(id).to_string()
    };
    Some(Preferences { bundle })
}

struct Preferences {
    bundle: String,
}

impl Preferences {
    fn key(&self, plan: &Plan, id: SlotsId) -> Option<CFString> {
        self.named_key(&plan.app_id, plan.str(plan.slot(id).name))
    }

    // Standalone installs retain existing keys. A shared host keeps each named
    // app in its own namespace within the host's preferences domain.
    fn named_key(&self, app: &str, name: &str) -> Option<CFString> {
        if app.is_empty() {
            return None;
        }
        Some(CFString::new(&if app == self.bundle {
            format!("exact.state.{name}")
        } else {
            format!("exact.app.{app}.state.{name}")
        }))
    }

    fn read(key: CFString) -> Option<String> {
        // SAFETY: The key is alive for the call. Copy transfers one owned
        // reference of an unknown property-list type, or null for an absent key.
        let value = unsafe {
            let raw = CFPreferencesCopyAppValue(
                key.as_concrete_TypeRef(),
                kCFPreferencesCurrentApplication,
            );
            if raw.is_null() {
                return None;
            }
            CFPropertyList::wrap_under_create_rule(raw)
        };
        // No state takes an empty text, so another type and a longer value read as one.
        Some(
            value
                .downcast_into::<CFString>()
                .filter(|s| s.char_len() as usize <= PERSIST_LIMIT)
                .map_or_else(String::new, |s| s.to_string()),
        )
    }
}

#[cfg(all(exact_root_settings, not(exact_core_product)))]
pub fn account_settings(key: &str) -> Arc<dyn RootSettings> {
    Arc::new(Account(key.to_owned()))
}

#[cfg(all(exact_root_settings, not(exact_core_product)))]
struct Account(String);

#[cfg(all(exact_root_settings, not(exact_core_product)))]
impl Account {
    fn key(&self, plan: &Plan, id: SlotsId) -> CFString {
        let name = plan.str(plan.slot(id).name);
        CFString::new(&format!("exact.account.{}.state.{name}", self.0))
    }
}

#[cfg(all(exact_root_settings, not(exact_core_product)))]
impl RootSettings for Account {
    fn load(&self, plan: &Plan, id: SlotsId) -> Option<Value> {
        let text = Preferences::read(self.key(plan, id))?;
        restore_state(plan, id, text.as_bytes(), log)
    }

    fn save(&self, plan: &Plan, id: SlotsId, value: &Value) {
        write(self.key(plan, id), plan, id, value)
    }
}

impl RootSettings for Preferences {
    fn load(&self, plan: &Plan, id: SlotsId) -> Option<Value> {
        let text = Self::read(self.key(plan, id)?)?;
        restore_state(plan, id, text.as_bytes(), log)
    }

    fn save(&self, plan: &Plan, id: SlotsId, value: &Value) {
        let Some(key) = self.key(plan, id) else {
            return;
        };
        write(key, plan, id, value)
    }
}

fn write(key: CFString, plan: &Plan, id: SlotsId, value: &Value) {
    let Some(text) = save(plan, plan.slot(id).ty, value) else {
        return log(&not_saved(plan.str(plan.slot(id).name)));
    };
    let value = CFString::new(&text);
    // SAFETY: Both immutable strings live through Set. Preferences schedules
    // the disk write so a UI turn never forces a synchronous flush.
    unsafe {
        CFPreferencesSetAppValue(
            key.as_concrete_TypeRef(),
            value.as_CFTypeRef(),
            kCFPreferencesCurrentApplication,
        );
    }
    // Preferences reports no save under a key that contains dots.
    #[cfg(exact_watch_state)]
    unsafe {
        exact_watch_state_saved();
    }
}

pub(crate) fn log(message: &str) {
    let message = CFString::new(&message.replace('%', "%%"));
    // SAFETY: The string is live and holds no format specifier.
    unsafe { NSLog(message.as_concrete_TypeRef()) }
}

#[link(name = "Foundation", kind = "framework")]
unsafe extern "C" {
    fn NSLog(format: CFStringRef, ...);
}

#[cfg(exact_watch_state)]
unsafe extern "C" {
    fn exact_watch_state_saved();
}

#[cfg(test)]
mod tests;
