use windows::Win32::UI::Accessibility::*;
use windows_core::Result;

#[windows_core::implement(IUIAutomationPropertyChangedEventHandler)]
pub struct Changes(pub std::sync::mpsc::Sender<f64>);

impl IUIAutomationPropertyChangedEventHandler_Impl for Changes_Impl {
    fn HandlePropertyChangedEvent(
        &self,
        _: windows_core::Ref<IUIAutomationElement>,
        property: UIA_PROPERTY_ID,
        value: &windows::Win32::System::Variant::VARIANT,
    ) -> Result<()> {
        if property == UIA_RangeValueValuePropertyId {
            let _ = self.0.send(f64::try_from(value)?);
        }
        Ok(())
    }
}
