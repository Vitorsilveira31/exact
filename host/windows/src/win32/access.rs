//! UI Automation queries the last presentation on the window's STA.
use super::{Message, Port, Sender};
use crate::buttons::{Button, Id, Watch};
use std::{cell::RefCell, ptr::null_mut, sync::Arc};
use windows::Win32::{
    Foundation::{E_OUTOFMEMORY, HWND, LPARAM, WPARAM},
    System::{
        Com::SAFEARRAY,
        Ole::{SafeArrayCreateVector, SafeArrayDestroy, SafeArrayPutElement},
        Variant::{VARIANT, VT_I4},
    },
    UI::Accessibility::*,
};
use windows_core::{
    implement, ComObject, Error, IUnknown, IUnknownImpl, Interface, Result, Weak, BSTR, HRESULT,
};
use windows_sys::Win32::{
    Foundation::POINT,
    Graphics::Gdi::ClientToScreen,
    UI::{
        Input::KeyboardAndMouse::{GetFocus, IsWindowEnabled},
        WindowsAndMessaging::*,
    },
};

const UPDATED: u32 = WM_APP + 11;
#[cfg(feature = "fields")]
const PREPARE: u32 = WM_APP + 12;

pub(crate) fn changed(window: usize) {
    unsafe {
        PostMessageW(window as _, UPDATED, 0, 0);
    }
}

// UI Automation holds the root while a reader is attached. The window must
// not keep the command snapshot alive once the last provider is released.
pub(super) struct Provider(RefCell<Weak<IRawElementProviderSimple>>);

impl Provider {
    fn root(&self) -> Option<ComObject<Root>> {
        let weak = self.0.borrow().clone();
        weak.upgrade()?.cast_object().ok()
    }
}

pub(super) fn provider<C: crate::Sources>() -> Option<Provider> {
    #[cfg(feature = "fields")]
    if C::INPUTS > 1 {
        return None;
    }
    C::COMMAND_BUTTONS.then(|| Provider(RefCell::new(Weak::new())))
}

pub(super) fn handle(port: &Port, message: u32, w: usize, l: isize) -> Option<isize> {
    let provider = port.access.as_ref()?;
    match message {
        WM_GETOBJECT if l as i32 == UiaRootObjectId => {
            let root = if let Some(root) = provider.root() {
                root.to_interface()
            } else {
                let watch = port.targets.watch_buttons();
                let root = ComObject::new(Root {
                    hwnd: HWND(port.hwnd),
                    watch,
                    tx: RefCell::new(Some(port.tx.clone())),
                    previous: Default::default(),
                });
                let simple = root.to_interface::<IRawElementProviderSimple>();
                provider.0.replace(simple.downgrade().ok()?);
                root.watch.notify(port.hwnd as usize);
                port.tx
                    .try_send(port.targets.capture(crate::Input::Expose))
                    .ok()?;
                simple
            };
            Some(
                unsafe {
                    UiaReturnRawElementProvider(HWND(port.hwnd), WPARAM(w), LPARAM(l), &root)
                }
                .0,
            )
        }
        #[cfg(feature = "fields")]
        PREPARE => {
            // A UI Automation edit can still be waiting for WM_PAINT. Put it
            // ahead of the command so delivery checks the new presentation.
            Some(port.controls().all(|field| {
                field.store().edit_target().is_some() && unsafe { field.finish_input(port) }.is_ok()
            }) as isize)
        }
        UPDATED | WM_SETFOCUS => {
            if let Some(root) = provider.root() {
                Provider::changes(&root, message == WM_SETFOCUS);
            }
            (message == UPDATED).then_some(0)
        }
        _ => None,
    }
}

impl Drop for Provider {
    fn drop(&mut self) {
        if let Some(root) = self.root() {
            root.watch.notify(0);
            root.tx.take();
            let provider = root.to_interface::<IRawElementProviderSimple>();
            unsafe {
                let _ = UiaDisconnectProvider(&provider);
            }
        }
    }
}

#[implement(
    IRawElementProviderSimple,
    IRawElementProviderFragment,
    IRawElementProviderFragmentRoot,
    Agile = false
)]
struct Root {
    hwnd: HWND,
    watch: Watch,
    tx: RefCell<Option<Sender<Message>>>,
    previous: RefCell<Arc<[Button]>>,
}

#[implement(
    IRawElementProviderSimple,
    IRawElementProviderFragment,
    IInvokeProvider,
    Agile = false
)]
struct Command {
    root: ComObject<Root>,
    id: Id,
}

fn retired() -> Error {
    HRESULT(UIA_E_ELEMENTNOTAVAILABLE as i32).into()
}

fn options() -> ProviderOptions {
    ProviderOptions_ServerSideProvider | ProviderOptions_UseComThreading
}

impl Root {
    fn live(&self) -> Result<()> {
        self.tx.borrow().is_some().then_some(()).ok_or_else(retired)
    }

    fn active(&self) -> bool {
        unsafe { GetForegroundWindow() == self.hwnd.0 && GetFocus() == self.hwnd.0 }
    }

    fn origin(&self) -> Result<POINT> {
        self.live()?;
        let mut point = POINT::default();
        if unsafe { ClientToScreen(self.hwnd.0, &mut point) } == 0 {
            return Err(retired());
        }
        Ok(point)
    }
}

impl Root_Impl {
    fn item(&self, button: Option<&Button>) -> Result<IRawElementProviderFragment> {
        let id = button.ok_or_else(Error::empty)?.id;
        Ok(ComObject::new(Command {
            root: self.to_object(),
            id,
        })
        .to_interface())
    }
}

impl IRawElementProviderSimple_Impl for Root_Impl {
    fn ProviderOptions(&self) -> Result<ProviderOptions> {
        Ok(options())
    }

    fn GetPatternProvider(&self, _: UIA_PATTERN_ID) -> Result<IUnknown> {
        Err(Error::empty())
    }

    fn GetPropertyValue(&self, _: UIA_PROPERTY_ID) -> Result<VARIANT> {
        self.live()?;
        Ok(VARIANT::default())
    }

    fn HostRawElementProvider(&self) -> Result<IRawElementProviderSimple> {
        self.live()?;
        unsafe { UiaHostProviderFromHwnd(self.hwnd) }
    }
}

impl IRawElementProviderFragment_Impl for Root_Impl {
    fn Navigate(&self, direction: NavigateDirection) -> Result<IRawElementProviderFragment> {
        self.live()?;
        let buttons = self.watch.current();
        self.item(if direction == NavigateDirection_FirstChild {
            buttons.first()
        } else if direction == NavigateDirection_LastChild {
            buttons.last()
        } else {
            None
        })
    }

    fn GetRuntimeId(&self) -> Result<*mut SAFEARRAY> {
        Ok(null_mut())
    }

    fn BoundingRectangle(&self) -> Result<UiaRect> {
        Ok(UiaRect::default())
    }

    fn GetEmbeddedFragmentRoots(&self) -> Result<*mut SAFEARRAY> {
        Ok(null_mut())
    }

    fn SetFocus(&self) -> Result<()> {
        self.live()
    }

    fn FragmentRoot(&self) -> Result<IRawElementProviderFragmentRoot> {
        Ok(self.to_interface())
    }
}

impl IRawElementProviderFragmentRoot_Impl for Root_Impl {
    fn ElementProviderFromPoint(&self, x: f64, y: f64) -> Result<IRawElementProviderFragment> {
        let p = self.origin()?;
        let buttons = self.watch.current();
        self.item(buttons.iter().rev().find(|b| {
            b.bounds.contains(
                (x - p.x as f64).floor() as i32,
                (y - p.y as f64).floor() as i32,
            )
        }))
    }

    fn GetFocus(&self) -> Result<IRawElementProviderFragment> {
        self.live()?;
        if !self.active() {
            return Err(Error::empty());
        }
        self.item(self.watch.current().iter().find(|b| b.focused))
    }
}

impl Command {
    fn read<T>(&self, f: impl FnOnce(&Button) -> T) -> Result<T> {
        self.root.live()?;
        let buttons = self.root.watch.current();
        Ok(f(buttons
            .iter()
            .find(|b| b.id == self.id)
            .ok_or_else(retired)?))
    }

    fn send(&self, focus: bool) -> Result<()> {
        if !self.read(|b| b.enabled)? {
            return Err(HRESULT(UIA_E_ELEMENTNOTENABLED as i32).into());
        }
        let watch = &self.root.watch;
        let event = if focus {
            watch.focus(self.id)
        } else {
            watch.invoke(self.id)
        }
        .ok_or_else(retired)?;
        let hwnd = self.root.hwnd.0;
        let mut info = GUITHREADINFO {
            cbSize: size_of::<GUITHREADINFO>() as u32,
            ..Default::default()
        };
        let thread = unsafe { GetWindowThreadProcessId(hwnd, null_mut()) };
        if thread == 0
            || unsafe { GetGUIThreadInfo(thread, &mut info) } == 0
            || info.flags & GUI_INMENUMODE != 0
            || unsafe { IsWindowEnabled(hwnd) } == 0
        {
            return Err(HRESULT(UIA_E_INVALIDOPERATION as i32).into());
        }
        #[cfg(feature = "fields")]
        if unsafe { SendMessageW(hwnd, PREPARE, 0, 0) } == 0 {
            return Err(HRESULT(UIA_E_INVALIDOPERATION as i32).into());
        }
        #[cfg(feature = "copy-text")]
        let event = {
            let mut event = event;
            if !focus && self.root.active() && unsafe { IsWindowVisible(self.root.hwnd.0) } != 0 {
                event.press = Some(event.window.copies.lock().unwrap().interval());
            }
            event
        };
        self.root
            .tx
            .borrow()
            .as_ref()
            .ok_or_else(retired)?
            .try_send(event)
            .map_err(|_| HRESULT(UIA_E_INVALIDOPERATION as i32).into())
    }
}

impl IRawElementProviderSimple_Impl for Command_Impl {
    fn ProviderOptions(&self) -> Result<ProviderOptions> {
        Ok(options())
    }

    fn GetPatternProvider(&self, id: UIA_PATTERN_ID) -> Result<IUnknown> {
        if id == UIA_InvokePatternId {
            self.to_interface::<IInvokeProvider>().cast()
        } else {
            Err(Error::empty())
        }
    }

    #[allow(non_upper_case_globals)]
    fn GetPropertyValue(&self, id: UIA_PROPERTY_ID) -> Result<VARIANT> {
        self.read(|b| match id {
            UIA_ControlTypePropertyId => UIA_ButtonControlTypeId.0.into(),
            UIA_NamePropertyId => BSTR::from(&b.name[..]).into(),
            UIA_AcceleratorKeyPropertyId => BSTR::from(&b.shortcuts[..]).into(),
            UIA_IsControlElementPropertyId | UIA_IsContentElementPropertyId => true.into(),
            UIA_IsKeyboardFocusablePropertyId | UIA_IsEnabledPropertyId => b.enabled.into(),
            UIA_HasKeyboardFocusPropertyId => (b.focused && self.root.active()).into(),
            UIA_IsOffscreenPropertyId => unsafe { IsIconic(self.root.hwnd.0) != 0 }.into(),
            _ => VARIANT::default(),
        })
    }

    fn HostRawElementProvider(&self) -> Result<IRawElementProviderSimple> {
        Err(Error::empty())
    }
}

impl IInvokeProvider_Impl for Command_Impl {
    fn Invoke(&self) -> Result<()> {
        self.send(false)?;
        if unsafe { UiaClientsAreListening() }.as_bool() {
            let element = self.to_interface::<IRawElementProviderSimple>();
            unsafe {
                let _ = UiaRaiseAutomationEvent(&element, UIA_Invoke_InvokedEventId);
            }
        }
        Ok(())
    }
}

impl IRawElementProviderFragment_Impl for Command_Impl {
    fn Navigate(&self, direction: NavigateDirection) -> Result<IRawElementProviderFragment> {
        self.root.live()?;
        let buttons = self.root.watch.current();
        let i = buttons
            .iter()
            .position(|b| b.id == self.id)
            .ok_or_else(retired)?;
        if direction == NavigateDirection_Parent {
            return Ok(self.root.to_interface());
        }
        let next = if direction == NavigateDirection_PreviousSibling {
            i.checked_sub(1)
        } else if direction == NavigateDirection_NextSibling {
            Some(i + 1)
        } else {
            None
        };
        let id = next
            .and_then(|index| buttons.get(index))
            .ok_or_else(Error::empty)?
            .id;
        Ok(ComObject::new(Command {
            root: self.root.clone(),
            id,
        })
        .to_interface())
    }

    fn GetRuntimeId(&self) -> Result<*mut SAFEARRAY> {
        let id = self.id;
        let parts = [
            UiaAppendRuntimeId,
            id.node,
            id.generation,
            id.appeared as u32,
            (id.appeared >> 32) as u32,
        ];
        unsafe {
            let ids = SafeArrayCreateVector(VT_I4, 0, parts.len() as u32);
            if ids.is_null() {
                return Err(E_OUTOFMEMORY.into());
            }
            for (i, part) in parts.iter().enumerate() {
                if let Err(error) =
                    SafeArrayPutElement(ids, &(i as i32), std::ptr::from_ref(part).cast())
                {
                    let _ = SafeArrayDestroy(ids);
                    return Err(error);
                }
            }
            Ok(ids)
        }
    }

    fn BoundingRectangle(&self) -> Result<UiaRect> {
        let p = self.root.origin()?;
        self.read(|b| UiaRect {
            left: p.x as f64 + b.bounds.x as f64,
            top: p.y as f64 + b.bounds.y as f64,
            width: b.bounds.w as f64,
            height: b.bounds.h as f64,
        })
    }

    fn GetEmbeddedFragmentRoots(&self) -> Result<*mut SAFEARRAY> {
        Ok(null_mut())
    }

    fn SetFocus(&self) -> Result<()> {
        self.send(true)
    }

    fn FragmentRoot(&self) -> Result<IRawElementProviderFragmentRoot> {
        Ok(self.root.to_interface())
    }
}

impl Provider {
    fn changes(root: &ComObject<Root>, active: bool) {
        let current = root.watch.current();
        let previous = root.previous.replace(current.clone());
        if !unsafe { UiaClientsAreListening() }.as_bool() {
            return;
        }
        if current
            .iter()
            .map(|b| b.id)
            .ne(previous.iter().map(|b| b.id))
        {
            let window = root.to_interface::<IRawElementProviderSimple>();
            unsafe {
                let _ = UiaRaiseStructureChangedEvent(
                    &window,
                    StructureChangeType_ChildrenInvalidated,
                    null_mut(),
                    0,
                );
            }
        }
        for b in current.iter() {
            let last = previous.iter().find(|p| p.id == b.id);
            if !active && last == Some(b) {
                continue;
            }
            let element = ComObject::new(Command {
                root: root.clone(),
                id: b.id,
            })
            .to_interface::<IRawElementProviderSimple>();
            unsafe {
                if b.focused && root.active() && (active || !last.is_some_and(|p| p.focused)) {
                    let _ = UiaRaiseAutomationEvent(&element, UIA_AutomationFocusChangedEventId);
                }
                if let Some(old) = last {
                    if old.name != b.name {
                        let _ = UiaRaiseAutomationPropertyChangedEvent(
                            &element,
                            UIA_NamePropertyId,
                            &BSTR::from(&old.name[..]).into(),
                            &BSTR::from(&b.name[..]).into(),
                        );
                    }
                    if old.enabled != b.enabled {
                        let _ = UiaRaiseAutomationPropertyChangedEvent(
                            &element,
                            UIA_IsEnabledPropertyId,
                            &old.enabled.into(),
                            &b.enabled.into(),
                        );
                    }
                }
            }
        }
    }
}
